#ifndef SERVER_H
#define SERVER_H

#include <string>
#include <mutex>
#include "storage.h"
#include "threadpool.h"

class RedisServer {
private:
    int server_fd;
    int epoll_fd;
    int port;
    bool running;
    
    KeyValueStore& store;
    ThreadPool pool;
    std::mutex store_mutex; // Protects data store access across worker threads

    void set_nonblocking(int fd);
    void handle_client(int client_fd);

public:
    RedisServer(int port, KeyValueStore& store, size_t thread_count = 4);
    void start();
    void stop();
    ~RedisServer();
};

#endif