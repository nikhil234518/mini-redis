#include "parser.h"
#include <sstream>
#include <iostream>

std::vector<std::string> RespParser::parse(const std::string& buffer, size_t& out_bytes_read) {
    std::vector<std::string> commands;
    out_bytes_read = 0;

    if (buffer.empty() || buffer[0] != '*') {
        return commands; // Not a valid RESP Array
    }

    size_t pos = 0;
    // Find end of the array size line
    size_t next_crlf = buffer.find("\r\n", pos);
    if (next_crlf == std::string::npos) return commands;

    int num_elements = std::stoi(buffer.substr(pos + 1, next_crlf - (pos + 1)));
    pos = next_crlf + 2;

    for (int i = 0; i < num_elements; ++i) {
        if (pos >= buffer.size() || buffer[pos] != '$') return std::vector<std::string>();

        next_crlf = buffer.find("\r\n", pos);
        if (next_crlf == std::string::npos) return std::vector<std::string>();

        int string_len = std::stoi(buffer.substr(pos + 1, next_crlf - (pos + 1)));
        pos = next_crlf + 2;

        if (pos + string_len > buffer.size()) return std::vector<std::string>();

        std::string arg = buffer.substr(pos, string_len);
        commands.push_back(arg);
        
        pos += string_len + 2; // Jump past string + \r\n
    }

    out_bytes_read = pos;
    return commands;
}

std::string RespParser::serialize_simple_string(const std::string& str) {
    return "+" + str + "\r\n";
}

std::string RespParser::serialize_error(const std::string& err) {
    return "-" + err + "\r\n";
}

std::string RespParser::serialize_bulk_string(const std::string& str) {
    if (str == "(nil)") return "$-1\r\n";
    return "$" + std::to_string(str.size()) + "\r\n" + str + "\r\n";
}

std::string RespParser::serialize_integer(int val) {
    return ":" + std::to_string(val) + "\r\n";
}