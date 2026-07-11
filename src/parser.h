#ifndef PARSER_H
#define PARSER_H

#include <string>
#include <vector>

class RespParser {
public:
    // Parses a raw RESP bulk string array into a vector of tokens
    // Example: *3\r\n$3\r\nSET\r\n$5\r\nmykey\r\n$7\r\nmyvalue\r\n -> ["SET", "mykey", "myvalue"]
    static std::vector<std::string> parse(const std::string& buffer, size_t& out_bytes_read);
    
    // Helper helpers to format responses back to the client
    static std::string serialize_simple_string(const std::string& str);
    static std::string serialize_error(const std::string& err);
    static std::string serialize_bulk_string(const std::string& str);
    static std::string serialize_integer(int val);
};

#endif