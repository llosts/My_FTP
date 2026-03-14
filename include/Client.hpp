/*
** EPITECH PROJECT, 2026
** G-NWP-400-LIL-4-1-myftp-56
** File description:
** Client.hpp
*/

#pragma once

#include <string>

class Client {
    public:
        Client(int fd, const std::string& root_dir);

        int control_fd;

        // Authentication
        bool authenticated;
        std::string username;

        // Filesystem
        std::string root_dir;
        std::string current_dir;
        std::string buffer;

        // Data connection (PASV mode)
        int data_listen_fd;
        int  data_conn_fd;
        int data_port;
        bool pasv_mode;

        // Data connection (PORT mode)
        std::string active_ip;
        int active_port;
        bool active_mode;

        std::string resolve_path(const std::string& ftp_path) const;
};
