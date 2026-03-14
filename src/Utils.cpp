/*
** EPITECH PROJECT, 2026
** G-NWP-400-LIL-4-1-myftp-56
** File description:
** Utils.cpp
*/

#include <string>
#include <algorithm>
#include <sys/stat.h>
#include <unistd.h>
#include <iostream>

#include "Utils.hpp"

void Utils::send_response(int fd, int code, const std::string& message)
{
    std::string response = std::to_string(code) + " " + message + "\r\n";
    write(fd, response.c_str(), response.length());
    std::cout << "[->] " << code << " " << message << std::endl;
}

std::string Utils::to_upper(const std::string& str)
{
    std::string result = str;
    std::transform(result.begin(), result.end(), result.begin(), ::toupper);
    return result;
}

bool Utils::file_exists(const std::string& path)
{
    struct stat st;
    return stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

bool Utils::is_directory(const std::string& path)
{
    struct stat st;
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}
