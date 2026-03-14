/*
** EPITECH PROJECT, 2026
** G-NWP-400-LIL-4-1-myftp-56
** File description:
** Server.hpp
*/

#pragma once

#include "Client.hpp"
#include <vector>
#include <map>
#include <string>
#include <poll.h>

#include "CommandHandler.hpp"

class Server {
    public:
        Server(int port, const std::string& root_dir);
        ~Server(void);

        void run(void);

    private:
        int _server_fd;
        int _port;
        std::string _root_dir;

        std::vector<struct pollfd> _fds;
        std::map<int, Client> _clients;
        std::map<int, int> _data_to_control;

        void setup_server_socket();
        void accept_client();
        void accept_data_connection(int i);
        void read_client_command(int i);
        void remove_client(int i);
        void add_fd(int fd, short events);
};
