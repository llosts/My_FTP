/*
** EPITECH PROJECT, 2026
** G-NWP-400-LIL-4-1-myftp-56
** File description:
** FileTransfer.hpp
*/

#pragma once

#include <string>

// All functions here run inside the CHILD process after fork()
// They communicate back to the client via the control_fd they inherit from the parent
class FileTransfer {
    public:
        static void handle_retr(int control_fd, int data_fd, const std::string& filepath);
        static void handle_stor(int control_fd, int data_fd, const std::string& filepath);
        static void handle_list(int control_fd, int data_fd, const std::string& dirpath);
};
