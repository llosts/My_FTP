/*
** EPITECH PROJECT, 2026
** G-NWP-400-LIL-4-1-myftp-56
** File description:
** CommandHandler.hpp
*/

#pragma once

#include <map>
#include <unordered_map>
#include <vector>
#include <functional>
#include <stdexcept>
#include <string>
#include <poll.h>

#include "Client.hpp"

class FtpException : public std::exception {
    public:
        FtpException(int code, const std::string& message)
            : _code(code), _message(message) {}

        int code() const { return _code; }
        const std::string& message() const { return _message; }
        const char* what() const noexcept override { return _message.c_str(); }

    private:
        int _code;
        std::string _message;
};

class CommandHandler {
    public:
        CommandHandler(std::map<int, Client>& clients,
            std::map<int, int>& data_to_control, std::vector<struct pollfd>& fds);

        void handle(int client_fd, const std::string& command);

    private:
        using Handler = std::function<void(Client&, const std::string&)>;

        std::map<int, Client>& _clients;
        std::map<int, int>& _data_to_control;
        std::vector<struct pollfd>& _fds;
        std::unordered_map<std::string, Handler> _dispatch;

        // Build the dispatch table in the constructor
        void register_commands();

        // throw FtpException if condition not met
        void require_auth(const Client& client) const;
        void require_data_ready(const Client& client) const;

        void cmd_user(Client& client, const std::string& arg);
        void cmd_pass(Client& client, const std::string& arg);
        void cmd_quit(Client& client, const std::string& arg);
        void cmd_pwd(Client& client, const std::string& arg);
        void cmd_cwd(Client& client, const std::string& arg);
        void cmd_cdup(Client& client, const std::string& arg);
        void cmd_pasv(Client& client, const std::string& arg);
        void cmd_port(Client& client, const std::string& arg);
        void cmd_retr(Client& client, const std::string& arg);
        void cmd_stor(Client& client, const std::string& arg);
        void cmd_list(Client& client, const std::string& arg);
        void cmd_dele(Client& client, const std::string& arg);
        void cmd_help(Client& client, const std::string& arg);
        void cmd_noop(Client& client, const std::string& arg);

        // Open data connection (PASV: use pre-accepted fd; PORT: connect to client)
        int open_data_connection(Client& client);

        // Fork and perform a data transfer (RETR / STOR / LIST)
        void do_transfer(Client& client, const std::string& type,
            const std::string& path);
};