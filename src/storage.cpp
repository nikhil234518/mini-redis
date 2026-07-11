#include "storage.h"
#include <fstream>
#include <iostream>

KeyValueStore::KeyValueStore(size_t bucket_count, size_t capacity)
    : bucket_count(bucket_count), capacity(capacity), current_size(0) {
    table.resize(bucket_count);
}

size_t KeyValueStore::hash_func(const std::string& key) {
    size_t hash = 5381;
    for (char c : key) {
        hash = ((hash << 5) + hash) + c;
    }
    return hash % bucket_count;
}

bool KeyValueStore::is_expired(const Node& node) {
    if (node.expires_at == 0) return false;
    return std::time(nullptr) >= node.expires_at;
}

void KeyValueStore::update_lru(Node& node) {
    lru_list.erase(node.lru_iter);
    lru_list.push_front(node.key);
    node.lru_iter = lru_list.begin();
}

void KeyValueStore::evict_lru() {
    if (lru_list.empty()) return;
    std::string oldest_key = lru_list.back();
    del(oldest_key);
}

bool KeyValueStore::set(const std::string& key, const std::string& value, int ttl_seconds) {
    size_t index = hash_func(key);
    time_t expiry = (ttl_seconds > 0) ? (std::time(nullptr) + ttl_seconds) : 0;

    for (auto& node : table[index]) {
        if (node.key == key) {
            node.value = value;
            node.expires_at = expiry;
            update_lru(node);
            return true;
        }
    }

    if (current_size >= capacity) {
        evict_lru();
    }

    lru_list.push_front(key);
    Node new_node = {key, value, expiry, lru_list.begin()};
    table[index].push_back(new_node);
    current_size++;
    return true;
}

std::string KeyValueStore::get(const std::string& key) {
    size_t index = hash_func(key);
    auto& bucket = table[index];

    for (auto it = bucket.begin(); it != bucket.end(); ++it) {
        if (it->key == key) {
            if (is_expired(*it)) {
                lru_list.erase(it->lru_iter);
                bucket.erase(it);
                current_size--;
                return "(nil)";
            }
            update_lru(*it);
            return it->value;
        }
    }
    return "(nil)";
}

bool KeyValueStore::del(const std::string& key) {
    size_t index = hash_func(key);
    auto& bucket = table[index];

    for (auto it = bucket.begin(); it != bucket.end(); ++it) {
        if (it->key == key) {
            lru_list.erase(it->lru_iter);
            bucket.erase(it);
            current_size--;
            return true;
        }
    }
    return false;
}

int KeyValueStore::ttl(const std::string& key) {
    size_t index = hash_func(key);
    for (auto& node : table[index]) {
        if (node.key == key) {
            if (is_expired(node)) {
                del(key);
                return -2;
            }
            if (node.expires_at == 0) return -1;
            return static_cast<int>(node.expires_at - std::time(nullptr));
        }
    }
    return -2;
}

void KeyValueStore::save_snapshot(const std::string& filename) {
    std::ofstream out(filename, std::ios::binary);
    if (!out) return;

    for (const auto& bucket : table) {
        for (const auto& node : bucket) {
            if (node.expires_at == 0 || std::time(nullptr) < node.expires_at) {
                size_t k_len = node.key.size();
                size_t v_len = node.value.size();
                
                out.write(reinterpret_cast<const char*>(&k_len), sizeof(k_len));
                out.write(node.key.data(), k_len);
                out.write(reinterpret_cast<const char*>(&v_len), sizeof(v_len));
                out.write(node.value.data(), v_len);
                out.write(reinterpret_cast<const char*>(&node.expires_at), sizeof(node.expires_at));
            }
        }
    }
}

void KeyValueStore::load_snapshot(const std::string& filename) {
    std::ifstream in(filename, std::ios::binary);
    if (!in) return;

    while (in.peek() != EOF) {
        size_t k_len, v_len;
        time_t expiry;

        in.read(reinterpret_cast<char*>(&k_len), sizeof(k_len));
        std::string key(k_len, '\0');
        in.read(&key[0], k_len);

        in.read(reinterpret_cast<char*>(&v_len), sizeof(v_len));
        std::string value(v_len, '\0');
        in.read(&value[0], v_len);

        in.read(reinterpret_cast<char*>(&expiry), sizeof(expiry));

        int ttl_remaining = (expiry == 0) ? -1 : static_cast<int>(expiry - std::time(nullptr));
        if (expiry == 0 || ttl_remaining > 0) {
            set(key, value, ttl_remaining);
        }
    }
}