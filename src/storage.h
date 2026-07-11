#ifndef STORAGE_H
#define STORAGE_H

#include <string>
#include <vector>
#include <list>
#include <ctime>

struct Node {
    std::string key;
    std::string value;
    time_t expires_at; 
    std::list<std::string>::iterator lru_iter; 
};

class KeyValueStore {
private:
    size_t bucket_count;
    size_t capacity;
    size_t current_size;

    std::vector<std::list<Node>> table;
    std::list<std::string> lru_list;

    size_t hash_func(const std::string& key);
    void evict_lru();
    bool is_expired(const Node& node);
    void update_lru(Node& node);

public:
    KeyValueStore(size_t bucket_count = 1009, size_t capacity = 1000);

    bool set(const std::string& key, const std::string& value, int ttl_seconds = -1);
    std::string get(const std::string& key);
    bool del(const std::string& key);
    int ttl(const std::string& key);

    void save_snapshot(const std::string& filename);
    void load_snapshot(const std::string& filename);
};

#endif