# Mini-Redis: High-Performance In-Memory Key-Value Store

A lightweight, high-performance, in-memory key-value store built from scratch in C++17. Inspired by Redis, this system utilizes a custom data structure architecture, an event-driven networking loop, and a concurrent execution pool to deliver $O(1)$ operations under multi-client workloads.

##  Features

* **Core Commands:** Full native support for `SET`, `GET`, `DEL`, and `TTL` operations.
* **Custom Storage Engine:** Built from scratch using a custom chained hash table ensuring $O(1)$ average-case lookups without relying on standard associative STL containers.
* **LRU Cache Eviction:** Automatically tracks key access sequences and evicts the least recently used keys when the configurable capacity limit is hit.
* **TTL & Key Expiration:** Supports active and passive key expiration using unix timestamps (`SET key value EX seconds`).
* **Snapshot Persistence:** Dump and restore in-memory state to/from a binary snapshot file (`dump.rdb`) to ensure data durability across server restarts.
* **High-Performance Networking:** Leverages Linux `epoll` (Edge-Triggered, One-Shot mode) for an asynchronous, event-driven I/O loop capable of handling high-concurrency client connections.
* **Thread-Pool Concurrency:** Decouples the main network event loop from command execution using a fixed-size worker thread pool to eliminate blocking operations.

---

##  System Architecture

The project is structured modularly to isolate responsibilities:

* **`src/storage`**: Manages the custom hash table array, collision chaining, LRU tracking linked lists, and binary I/O snapshots.
* **`src/parser`**: Parses the REdis Serialization Protocol (RESP) bulk string arrays sent by standard clients.
* **`src/threadpool`**: Manages worker threads, a synchronized task queue, mutex locks, and conditional variables.
* **`src/server`**: Manages the `epoll` instance, socket descriptors, and distributes parsed events asynchronously.

---

##  Compilation & Installation

This project is optimized for Linux environments (WSL, Ubuntu, etc.) and requires a compiler supporting C++17.
