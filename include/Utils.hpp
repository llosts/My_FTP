/*
** EPITECH PROJECT, 2026
** G-NWP-400-LIL-4-1-myftp-56
** File description:
** Utils.hpp
*/

#pragma once

#include <string>
#include <sys/socket.h>

namespace Utils {
    void send_response(int fd, int code, const std::string& message);
    std::string to_upper(const std::string& str);
    bool file_exists(const std::string& path);
    bool is_directory(const std::string& path);
}
