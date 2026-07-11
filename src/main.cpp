#include "storage.h"
#include "server.h"
#include <iostream>
#include <csignal>

RedisServer* global_server_ptr = nullptr;
KeyValueStore* global_store_ptr = nullptr;

// Signal handler to ensure data is saved when you hit Ctrl+C
void handle_signal(int signal) {
    std::cout << "\nShutdown signal received (" << signal << ")." << std::endl;
    if (global_server_ptr) {
        global_server_ptr->stop();
    }
    if (global_store_ptr) {
        std::cout << "Saving snapshot to dump.rdb before exiting..." << std::endl;
        global_store_ptr->save_snapshot("dump.rdb");
    }
    std::cout << "Mini-Redis exited clean." << std::endl;
    exit(0);
}

int main() {
    // Register termination signals
    std::signal(SIGINT, handle_signal);
    std::signal(SIGTERM, handle_signal);

    KeyValueStore store(1009, 1000); // 1009 hash buckets, 1000 keys max capacity
    global_store_ptr = &store;

    // Load any existing database records from disk on startup
    std::cout << "Attempting to load data snapshot..." << std::endl;
    store.load_snapshot("dump.rdb");

    // Initialize network server on port 6379 with a 4-thread worker pool
    RedisServer server(6379, store, 4);
    global_server_ptr = &server;

    server.start();

    return 0;
}