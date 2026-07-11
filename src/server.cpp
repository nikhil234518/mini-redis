#include "server.h"
#include "parser.h"
#include <iostream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/epoll.h>
#include <cstring>

#define MAX_EVENTS 64
#define BUFFER_SIZE 4096

// RedisServer::RedisServer(int port, KeyValueStore& store, size_t thread_count)
//     : port(port), store(store), pool(thread_count), running(false), server_fd(-1), epoll_fd(-1) {}

RedisServer::RedisServer(int port, KeyValueStore& store, size_t thread_count)
    : server_fd(-1), epoll_fd(-1), port(port), running(false), store(store), pool(thread_count) {}
void RedisServer::set_nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

void RedisServer::start() {
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("Socket creation failed");
        return;
    }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in address;
    std::memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(port);

    if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
        perror("Bind failed");
        return;
    }

    if (listen(server_fd, SOMAXCONN) < 0) {
        perror("Listen failed");
        return;
    }

    set_nonblocking(server_fd);

    epoll_fd = epoll_create1(0);
    if (epoll_fd < 0) {
        perror("Epoll creation failed");
        return;
    }

    struct epoll_event ev;
    ev.events = EPOLLIN; // Monitor read events
    ev.data.fd = server_fd;
    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, server_fd, &ev) < 0) {
        perror("Epoll_ctl server failed");
        return;
    }

    running = true;
    std::cout << "Mini-Redis server running on port " << port << " with epoll..." << std::endl;

    struct epoll_event events[MAX_EVENTS];

    while (running) {
        int nfds = epoll_wait(epoll_fd, events, MAX_EVENTS, -1);
        for (int i = 0; i < nfds; ++i) {
            if (events[i].data.fd == server_fd) {
                // Handle incoming connection
                struct sockaddr_in client_addr;
                socklen_t client_len = sizeof(client_addr);
                int client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &client_len);
                if (client_fd >= 0) {
                    set_nonblocking(client_fd);
                    struct epoll_event ev_client;
                    ev_client.events = EPOLLIN | EPOLLET | EPOLLONESHOT; // Edge-triggered, one shot per event loop
                    ev_client.data.fd = client_fd;
                    epoll_ctl(epoll_fd, EPOLL_CTL_ADD, client_fd, &ev_client);
                }
            } else {
                // Pass read events off to the Thread Pool to keep the main event loop non-blocking
                int c_fd = events[i].data.fd;
                pool.enqueue([this, c_fd]() {
                    this->handle_client(c_fd);
                });
            }
        }
    }
}

void RedisServer::handle_client(int client_fd) {
    char raw_buffer[BUFFER_SIZE];
    std::string client_data = "";
    ssize_t bytes_read;

    // Read all incoming data via non-blocking call
    while ((bytes_read = read(client_fd, raw_buffer, sizeof(raw_buffer))) > 0) {
        client_data.append(raw_buffer, bytes_read);
    }

    if (bytes_read == 0 || (bytes_read < 0 && errno != EAGAIN && errno != EWOULDBLOCK)) {
        // Connection closed or errored out
        close(client_fd);
        return;
    }

    if (!client_data.empty()) {
        size_t bytes_processed = 0;
        std::vector<std::string> tokens = RespParser::parse(client_data, bytes_processed);
        std::string response = "";

        if (!tokens.empty()) {
            std::string cmd = tokens[0];
            // Normalize command to uppercase
            for (char &c : cmd) c = std::toupper(c);

            std::unique_lock<std::mutex> lock(store_mutex); // Lock store for transactional consistency

            if (cmd == "SET" && tokens.size() >= 3) {
                int ttl_sec = (tokens.size() == 5 && (tokens[3] == "EX" || tokens[3] == "ex")) ? std::stoi(tokens[4]) : -1;
                store.set(tokens[1], tokens[2], ttl_sec);
                response = RespParser::serialize_simple_string("OK");
            } else if (cmd == "GET" && tokens.size() >= 2) {
                std::string val = store.get(tokens[1]);
                response = RespParser::serialize_bulk_string(val);
            } else if (cmd == "DEL" && tokens.size() >= 2) {
                bool deleted = store.del(tokens[1]);
                response = RespParser::serialize_integer(deleted ? 1 : 0);
            } else if (cmd == "TTL" && tokens.size() >= 2) {
                int time_left = store.ttl(tokens[1]);
                response = RespParser::serialize_integer(time_left);
            } else if (cmd == "SAVE") {
                store.save_snapshot("dump.rdb");
                response = RespParser::serialize_simple_string("OK");
            } else {
                response = RespParser::serialize_error("ERR unknown command or wrong arguments number");
            }
        } else {
            response = RespParser::serialize_error("ERR failed to parse query protocol");
        }

        // Write response back to the client
        //write(client_fd, response.data(), response.size());
        // Write response back to the client (void cast silences the warning)
        //(void)write(client_fd, response.data(), response.size());
        // Explicitly capture the return value to satisfy strict compiler flags
        ssize_t bytes_written = write(client_fd, response.data(), response.size());
        (void)bytes_written; // Quiet any unused variable warnings
    }

    // Rearm epoll descriptor for the next operation because EPOLLONESHOT was used
    struct epoll_event ev;
    ev.events = EPOLLIN | EPOLLET | EPOLLONESHOT;
    ev.data.fd = client_fd;
    epoll_ctl(epoll_fd, EPOLL_CTL_MOD, client_fd, &ev);
}

void RedisServer::stop() {
    running = false;
}

RedisServer::~RedisServer() {
    if (server_fd >= 0) close(server_fd);
    if (epoll_fd >= 0) close(epoll_fd);
}