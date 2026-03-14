/*
** EPITECH PROJECT, 2026
** G-NWP-400-LIL-4-1-myftp-56
** File description:
** CommadHandler.cpp
*/

#include <sstream>
#include <unistd.h>
#include <sys/wait.h>
#include <iostream>
#include <arpa/inet.h>
#include <cstdint>

#include "CommandHandler.hpp"
#include "DataConnection.hpp"
#include "FileTransfer.hpp"
#include "Utils.hpp"

CommandHandler::CommandHandler(std::map<int, Client>& clients,
    std::map<int, int>& data_to_control, std::vector<struct pollfd>& fds)
    : _clients(clients)
    , _data_to_control(data_to_control)
    , _fds(fds)
{
    register_commands();
}

void CommandHandler::register_commands()
{
    _dispatch["USER"] = [this](Client& c, const std::string& a) { cmd_user(c, a); };
    _dispatch["PASS"] = [this](Client& c, const std::string& a) { cmd_pass(c, a); };
    _dispatch["QUIT"] = [this](Client& c, const std::string& a) { cmd_quit(c, a); };
    _dispatch["PWD"] = [this](Client& c, const std::string& a) { cmd_pwd (c, a); };
    _dispatch["CWD"] = [this](Client& c, const std::string& a) { cmd_cwd (c, a); };
    _dispatch["CDUP"] = [this](Client& c, const std::string& a) { cmd_cdup(c, a); };
    _dispatch["PASV"] = [this](Client& c, const std::string& a) { cmd_pasv(c, a); };
    _dispatch["PORT"] = [this](Client& c, const std::string& a) { cmd_port(c, a); };
    _dispatch["RETR"] = [this](Client& c, const std::string& a) { cmd_retr(c, a); };
    _dispatch["STOR"] = [this](Client& c, const std::string& a) { cmd_stor(c, a); };
    _dispatch["LIST"] = [this](Client& c, const std::string& a) { cmd_list(c, a); };
    _dispatch["DELE"] = [this](Client& c, const std::string& a) { cmd_dele(c, a); };
    _dispatch["HELP"] = [this](Client& c, const std::string& a) { cmd_help(c, a); };
    _dispatch["NOOP"] = [this](Client& c, const std::string& a) { cmd_noop(c, a); };
}

void CommandHandler::handle(int client_fd, const std::string& command)
{
    std::istringstream iss(command);
    std::string cmd;
    iss >> cmd;
    cmd = Utils::to_upper(cmd);

    std::string arg;
    std::getline(iss, arg);
    if (!arg.empty() && arg[0] == ' ')
        arg = arg.substr(1);

    std::cout << "[<-] " << command << std::endl;

    Client& client = _clients.at(client_fd);

    try {
        auto it = _dispatch.find(cmd);
        if (it == _dispatch.end())
            throw FtpException(500, "Syntax error, command unrecognized.");
        it->second(client, arg);  // Call the handler
    } catch (const FtpException& e) {
        Utils::send_response(client.control_fd, e.code(), e.message());
    }
}

void CommandHandler::require_auth(const Client& client) const
{
    if (!client.authenticated)
        throw FtpException(530, "Please login with USER and PASS.");
}

void CommandHandler::require_data_ready(const Client& client) const
{
    if (client.pasv_mode && client.data_conn_fd >= 0)
        return; // PASV connection already accepted by poll loop
    if (client.pasv_mode && client.data_listen_fd >= 0)
        return; // PASV listen socket exists; will accept in open_data_connection
    if (client.active_mode && !client.active_ip.empty() && client.active_port > 0)
        return; // PORT parameters set
    throw FtpException(425, "Use PORT or PASV first.");
}

void CommandHandler::cmd_user(Client& client, const std::string& arg)
{
    client.username = arg;
    client.authenticated = false;

    if (arg.empty())
        throw FtpException(501, "Syntax error in parameters or arguments.");
    Utils::send_response(client.control_fd, 331, "User name okay, need password.");
}

void CommandHandler::cmd_pass(Client& client, const std::string& arg)
{
    if (client.username.empty())
        throw FtpException(503, "Bad sequence of commands.");
    // Only Anonymous with empty password is accepted
    if (client.username == "Anonymous" && arg.empty()) {
        client.authenticated = true;
        Utils::send_response(client.control_fd, 230, "User logged in, proceed.");
    } else
        throw FtpException(530, "Login incorrect.");
}

void CommandHandler::cmd_quit(Client& client, const std::string&)
{
    int fd = client.control_fd;

    Utils::send_response(fd, 221, "Service closing control connection.");

    // Clean up data listen socket if still open
    if (client.data_listen_fd >= 0) {
        _data_to_control.erase(client.data_listen_fd);
        for (size_t i = 0; i < _fds.size(); i++) {
            if (_fds[i].fd == client.data_listen_fd) {
                _fds.erase(_fds.begin() + i);
                break;
            }
        }
        close(client.data_listen_fd);
    }

    if (client.data_conn_fd >= 0)
        close(client.data_conn_fd);

    // Remove control fd from poll and client map ──
    for (size_t i = 0; i < _fds.size(); i++) {
        if (_fds[i].fd == fd) {
            _fds.erase(_fds.begin() + i);
            break;
        }
    }
    _clients.erase(fd);
    close(fd);
}

void CommandHandler::cmd_pwd(Client& client, const std::string&)
{
    require_auth(client);
    Utils::send_response(client.control_fd, 257,
        "\"" + client.current_dir + "\" is current directory.");
}

void CommandHandler::cmd_cwd(Client& client, const std::string& arg)
{
    require_auth(client);

    if (arg.empty())
        throw FtpException(501, "Syntax error in parameters or arguments.");
    std::string new_path = client.resolve_path(arg);
    if (!Utils::is_directory(new_path))
        throw FtpException(550, "No such directory.");

    client.current_dir = new_path.substr(client.root_dir.size());
    if (client.current_dir.empty())
        client.current_dir = "/";

    Utils::send_response(client.control_fd, 250, "Directory successfully changed.");
}

void CommandHandler::cmd_cdup(Client& client, const std::string&)
{
    require_auth(client);

    size_t pos = client.current_dir.rfind('/');
    if (pos == std::string::npos || pos == 0)
        client.current_dir = "/";
    else
        client.current_dir = client.current_dir.substr(0, pos);

    Utils::send_response(client.control_fd, 200, "Command okay.");
}

void CommandHandler::cmd_dele(Client& client, const std::string& arg)
{
    require_auth(client);

    std::string path = client.resolve_path(arg);
    if (remove(path.c_str()) != 0)
        throw FtpException(550, "Delete operation failed.");

    Utils::send_response(client.control_fd, 250, "File deleted.");
}

void CommandHandler::cmd_pasv(Client& client, const std::string&)
{
    require_auth(client);

    // Close any existing data sockets before setting up a new PASV session
    if (client.data_conn_fd >= 0) {
        close(client.data_conn_fd);
        client.data_conn_fd = -1;
    }
    client.active_mode = false;

    if (!DataConnection::setup_pasv(client))
        return;

    struct pollfd pfd;
    pfd.fd = client.data_listen_fd;
    pfd.events = POLLIN;
    pfd.revents = 0;
    _fds.push_back(pfd);
    _data_to_control[client.data_listen_fd] = client.control_fd;
}

void CommandHandler::cmd_port(Client& client, const std::string& arg)
{
    require_auth(client);
    
    unsigned int h1, h2, h3, h4, p1, p2;
    if (sscanf(arg.c_str(), "%u,%u,%u,%u,%u,%u", &h1, &h2, &h3, &h4, &p1, &p2) != 6)
        throw FtpException(501, "Syntax error in parameters.");

    // Reconstruct IP string and port
    char ip[INET_ADDRSTRLEN];
    snprintf(ip, sizeof(ip), "%u.%u.%u.%u", h1, h2, h3, h4);

    client.active_ip = ip;
    client.active_port = static_cast<int>(p1 * 256 + p2);
    client.active_mode = true;
    client.pasv_mode = false;

    // Close any leftover PASV listen socket
    if (client.data_listen_fd >= 0) {
        _data_to_control.erase(client.data_listen_fd);
        for (size_t i = 0; i < _fds.size(); i++) {
            if (_fds[i].fd == client.data_listen_fd) {
                _fds.erase(_fds.begin() + i);
                break;
            }
        }
        close(client.data_listen_fd);
        client.data_listen_fd = -1;
    }
    if (client.data_conn_fd >= 0) {
        close(client.data_conn_fd);
        client.data_conn_fd = -1;
    }

    Utils::send_response(client.control_fd, 200, "Command okay.");
}

void CommandHandler::cmd_retr(Client& client, const std::string& arg)
{
    require_auth(client);
    require_data_ready(client);


    if (arg.empty())
        throw FtpException(501, "Syntax error in parameters or arguments.");
    std::string filepath = client.resolve_path(arg);
    if (client.pasv_mode && access(filepath.c_str(), R_OK) != 0)
        throw FtpException(550, "Permission denied.");
    if (!Utils::file_exists(filepath))
        throw FtpException(550, "File not found.");

    do_transfer(client, "RETR", filepath);
}

void CommandHandler::cmd_stor(Client& client, const std::string& arg)
{
    require_auth(client);
    require_data_ready(client);

    do_transfer(client, "STOR", client.resolve_path(arg));
}

void CommandHandler::cmd_list(Client& client, const std::string& arg)
{
    require_auth(client);
    require_data_ready(client);

    std::string dirpath = (arg.empty())
        ? client.resolve_path(client.current_dir)
        : client.resolve_path(arg);

    do_transfer(client, "LIST", dirpath);
}

void CommandHandler::cmd_help(Client& client, const std::string&)
{
    Utils::send_response(client.control_fd, 214,
        "USER PASS QUIT PWD CWD CDUP PASV RETR STOR LIST DELE HELP NOOP");
}

void CommandHandler::cmd_noop(Client& client, const std::string&)
{
    Utils::send_response(client.control_fd, 200, "Command okay.");
}

int CommandHandler::open_data_connection(Client& client)
{
    if (client.pasv_mode) {
        // Case 1: poll loop already accepted the data connection
        if (client.data_conn_fd >= 0) {
            int fd = client.data_conn_fd;
            client.data_conn_fd = -1; // transfer takes ownership
            return fd;
        }

        // Case 2: client connected but poll hasn't fired yet (tight timing).
        // poll() on the listen socket with a 30-second timeout.
        if (client.data_listen_fd < 0) {
            Utils::send_response(client.control_fd, 425, "No data connection.");
            return -1;
        }

        struct pollfd pfd;
        pfd.fd      = client.data_listen_fd;
        pfd.events  = POLLIN;
        pfd.revents = 0;
        int ret = poll(&pfd, 1, 5000);
        if (ret <= 0) {
            Utils::send_response(client.control_fd, 425, "Data connection timeout.");
            return -1;
        }

        // Remove the listen fd from the main poll vector now that we're accepting here
        _data_to_control.erase(client.data_listen_fd);
        for (size_t i = 0; i < _fds.size(); i++) {
            if (_fds[i].fd == client.data_listen_fd) {
                _fds.erase(_fds.begin() + i);
                break;
            }
        }

        struct sockaddr_in addr;
        socklen_t len = sizeof(addr);
        int data_fd = accept(client.data_listen_fd,
            reinterpret_cast<struct sockaddr*>(&addr), &len);
        close(client.data_listen_fd);
        client.data_listen_fd = -1;
        client.pasv_mode      = false;

        if (data_fd < 0) {
            perror("data accept");
            Utils::send_response(client.control_fd, 425, "Can't open data connection.");
            return -1;
        }
        return data_fd;
    }

    if (client.active_mode) {
        // Actively connect to the client
        int data_fd = socket(AF_INET, SOCK_STREAM, 0);
        if (data_fd < 0) {
            Utils::send_response(client.control_fd, 425, "Can't open data connection.");
            return -1;
        }

        struct sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port   = htons(static_cast<uint16_t>(client.active_port));
        if (inet_pton(AF_INET, client.active_ip.c_str(), &addr.sin_addr) != 1) {
            close(data_fd);
            Utils::send_response(client.control_fd, 425, "Invalid PORT address.");
            return -1;
        }

        if (connect(data_fd, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0) {
            perror("active data connect");
            close(data_fd);
            Utils::send_response(client.control_fd, 425, "Can't open data connection.");
            return -1;
        }
        return data_fd;
    }

    Utils::send_response(client.control_fd, 425, "Use PORT or PASV first.");
    return -1;
}

void CommandHandler::do_transfer(Client& client,
    const std::string& transfer_type, const std::string& filepath)
{
    int data_fd = open_data_connection(client);
    if (data_fd < 0) {
        DataConnection::close_data(client);
        return;
    }

    Utils::send_response(client.control_fd, 150, "File status okay; about to open data connection.");

    // Remove data listen socket from poll
    if (client.data_listen_fd >= 0) {
        _data_to_control.erase(client.data_listen_fd);
        for (size_t i = 0; i < _fds.size(); i++) {
            if (_fds[i].fd == client.data_listen_fd) {
                _fds.erase(_fds.begin() + i);
                break;
            }
        }
        close(client.data_listen_fd);
        client.data_listen_fd = -1;
    }
    client.pasv_mode   = false;
    client.active_mode = false;

    pid_t pid = fork();
    if (pid < 0) {
        close(data_fd);
        throw FtpException(425, "Fork failed.");
    }

    if (pid == 0) {
        // Child doesn't need any of the server's poll fds
        for (auto& pfd : _fds) {
            if (pfd.fd != client.control_fd)
                close(pfd.fd);
        }

        if (transfer_type == "RETR")
            FileTransfer::handle_retr(client.control_fd, data_fd, filepath);
        else if (transfer_type == "STOR")
            FileTransfer::handle_stor(client.control_fd, data_fd, filepath);
        else if (transfer_type == "LIST")
            FileTransfer::handle_list(client.control_fd, data_fd, filepath);

        exit(0);
    }
    close(data_fd);
}
