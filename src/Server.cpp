/*
** EPITECH PROJECT, 2026
** G-NWP-400-LIL-4-1-myftp-56
** File description:
** Server.cpp
*/

#include "Server.hpp"
#include "Utils.hpp"
#include "DataConnection.hpp"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <csignal>
#include <cstring>
#include <iostream>

Server::Server(int port, const std::string& root_dir)
    : _server_fd(-1), _port(port), _root_dir(root_dir)
{
    // Auto-reap child processes (fork()ed transfers)
    signal(SIGCHLD, SIG_IGN);

    setup_server_socket();
    add_fd(_server_fd, POLLIN);
}

Server::~Server()
{
    for (auto& pfd : _fds)
        close(pfd.fd);
}

void Server::setup_server_socket()
{
    _server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (_server_fd < 0) {
        perror("socket");
        exit(84);
    }

    int opt = 1;
    setsockopt(_server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(_port);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(_server_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("bind");
        exit(84);
    }

    if (listen(_server_fd, 10) < 0) {
        perror("listen");
        exit(84);
    }

    std::cout << "myftp listening on port " << _port
              << " (root: " << _root_dir << ")" << std::endl;
}

void Server::run()
{
    CommandHandler handler(_clients, _data_to_control, _fds);

    while (true) {
        int ret = poll(_fds.data(), _fds.size(), -1);
        if (ret < 0) {
            perror("poll");
            break;
        }

        for (size_t i = 0; i < _fds.size(); i++) {
            if (_fds[i].revents == 0)
                continue;

            if (_fds[i].revents & (POLLERR | POLLHUP | POLLNVAL)) {
                if (_fds[i].fd == _server_fd) {
                    std::cerr << "Error on server socket, shutting down." << std::endl;
                    return;
                }
                // Could be a data listen socket or a control socket
                if (_data_to_control.count(_fds[i].fd)) {
                    // Data listen socket error — clean up
                    int dfd = _fds[i].fd;
                    int cfd = _data_to_control[dfd];
                    _data_to_control.erase(dfd);
                    if (_clients.count(cfd)) {
                        _clients.at(cfd).data_listen_fd = -1;
                        _clients.at(cfd).pasv_mode      = false;
                    }
                    close(dfd);
                    _fds.erase(_fds.begin() + i);
                    i--;
                } else {
                    remove_client(i);
                    i--;
                }
                continue;
            }

            if (_fds[i].revents & POLLIN) {
                if (_fds[i].fd == _server_fd) {
                    accept_client();
                } else if (_data_to_control.count(_fds[i].fd)) {
                    accept_data_connection(i);
                    i--;
                } else {
                    int client_fd = _fds[i].fd;
                    read_client_command(i);

                    // QUIT erases the client from _clients; stop processing this fd
                    if (!_clients.count(client_fd))
                        i--;
                }
            }
        }
    }
}

void Server::accept_client()
{
    struct sockaddr_in client_addr;
    socklen_t len = sizeof(client_addr);

    int client_fd = accept(_server_fd,
        reinterpret_cast<struct sockaddr*>(&client_addr), &len);
    if (client_fd < 0) {
        perror("accept");
        return;
    }

    std::cout << "New connection from "
              << inet_ntoa(client_addr.sin_addr)
              << ":" << ntohs(client_addr.sin_port) << std::endl;

    _clients.emplace(client_fd, Client(client_fd, _root_dir));
    add_fd(client_fd, POLLIN);

    Utils::send_response(client_fd, 220, "Service ready for new user.");
}

void Server::accept_data_connection(int i)
{
    int data_listen_fd = _fds[i].fd;
    int control_fd = _data_to_control[data_listen_fd];

    _data_to_control.erase(data_listen_fd);
    _fds.erase(_fds.begin() + i);

    if (!_clients.count(control_fd)) {
        close(data_listen_fd);
        return;
    }
    Client& client = _clients.at(control_fd);

    struct sockaddr_in addr;
    socklen_t len = sizeof(addr);
    int data_conn_fd  = accept(data_listen_fd,
        reinterpret_cast<struct sockaddr*>(&addr), &len);
    
    close(data_listen_fd);
    client.data_listen_fd = -1;

    if (data_conn_fd < 0) {
        perror("data accept");
        client.pasv_mode = false;
        return;
    }

    client.data_conn_fd = data_conn_fd;
    std::cout << "Data connection accepted for client fd=" << control_fd << std::endl;
}

void Server::read_client_command(int i)
{
    int client_fd = _fds[i].fd;
    char buf[1024];
    ssize_t n = read(client_fd, buf, sizeof(buf) - 1);

    if (n <= 0) {
        std::cout << "Client " << client_fd << " disconnected." << std::endl;
        remove_client(i);
        return;
    }

    buf[n] = '\0';
    _clients.at(client_fd).buffer += buf;

    // Process all complete commands in the buffer
    std::string& cmd_buf = _clients.at(client_fd).buffer;
    size_t pos;
    while ((pos = cmd_buf.find("\r\n")) != std::string::npos ||
           (pos = cmd_buf.find("\n")) != std::string::npos) {

        std::string command = cmd_buf.substr(0, pos);
        cmd_buf = cmd_buf.substr(pos + (cmd_buf[pos] == '\r' ? 2 : 1));

        if (!command.empty()) {
            CommandHandler handler(_clients, _data_to_control, _fds);
            handler.handle(client_fd, command);

            // After QUIT the client fd is shut down, stop processing
            if (!_clients.count(client_fd))
                return;
        }
    }
}

void Server::remove_client(int i)
{
    int fd = _fds[i].fd;

    // Clean up data socket if client had one open
    if (_clients.count(fd)) {
        Client& client = _clients.at(fd);

        // Clean up PASV data listen socket
        if (client.data_listen_fd >= 0) {
            _data_to_control.erase(client.data_listen_fd);
            close(client.data_listen_fd);
            for (size_t j = 0; j < _fds.size(); j++) {
                if (_fds[j].fd == client.data_listen_fd) {
                    _fds.erase(_fds.begin() + j);
                    if (static_cast<int>(j) < i) i--;
                    break;
                }
            }
        }

        // Clean up pre-accepted data connection
        if (client.data_conn_fd >= 0)
            close(client.data_conn_fd);

        _clients.erase(fd);
    }

    close(fd);
    _fds.erase(_fds.begin() + i);
}

void Server::add_fd(int fd, short events)
{
    struct pollfd pfd;

    pfd.fd = fd;
    pfd.events = events;
    pfd.revents = 0;
    _fds.push_back(pfd);
}
