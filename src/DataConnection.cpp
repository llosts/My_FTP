/*
** EPITECH PROJECT, 2026
** G-NWP-400-LIL-4-1-myftp-56
** File description:
** DataConnection.cpp
*/

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <sstream>
#include <cstring>
#include <iostream>

#include "DataConnection.hpp"
#include "Utils.hpp"

bool DataConnection::setup_pasv(Client& client)
{
    // Close any existing data socket
    if (client.data_listen_fd >= 0) {
        close(client.data_listen_fd);
        client.data_listen_fd = -1;
    }

    int data_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (data_fd < 0) {
        perror("data socket");
        Utils::send_response(client.control_fd, 425, "Can't open data connection.");
        return false;
    }

    int opt = 1;
    setsockopt(data_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in ctrl_addr;
    socklen_t addr_len = sizeof(ctrl_addr);
    getsockname(client.control_fd, (struct sockaddr*)&ctrl_addr, &addr_len);

    struct sockaddr_in data_addr;
    memset(&data_addr, 0, sizeof(data_addr));
    data_addr.sin_family = AF_INET;
    data_addr.sin_addr = ctrl_addr.sin_addr;
    data_addr.sin_port = 0;

    if (bind(data_fd, (struct sockaddr*)&data_addr, sizeof(data_addr)) < 0) {
        perror("data bind");
        close(data_fd);
        Utils::send_response(client.control_fd, 425, "Can't open data connection.");
        return false;
    }

    // Get the port the OS assigned
    getsockname(data_fd, (struct sockaddr*)&data_addr, &addr_len);
    int port = ntohs(data_addr.sin_port);

    if (listen(data_fd, 1) < 0) {
        perror("data listen");
        close(data_fd);
        Utils::send_response(client.control_fd, 425, "Can't open data connection.");
        return false;
    }

    client.data_listen_fd = data_fd;
    client.data_port = port;
    client.pasv_mode = true;

    // Build 227 response: (IP1,IP2,IP3,IP4,PORT1,PORT2)
    unsigned char* ip = (unsigned char*)&ctrl_addr.sin_addr.s_addr;
    int p1 = port / 256;
    int p2 = port % 256;

    std::ostringstream msg;
    msg << "Entering Passive Mode ("
        << (int)ip[0] << "," << (int)ip[1] << ","
        << (int)ip[2] << "," << (int)ip[3] << ","
        << p1 << "," << p2 << ").";

    Utils::send_response(client.control_fd, 227, msg.str());
    return true;
}

int DataConnection::accept_data_connection(Client& client)
{
    struct sockaddr_in data_client_addr;
    socklen_t len = sizeof(data_client_addr);

    int data_conn_fd = accept(client.data_listen_fd,
        (struct sockaddr*)&data_client_addr, &len);

    if (data_conn_fd < 0) {
        perror("data accept");
        Utils::send_response(client.control_fd, 425, "Can't open data connection.");
        return -1;
    }

    return data_conn_fd;
}

void DataConnection::close_data(Client& client)
{
    if (client.data_listen_fd >= 0) {
        close(client.data_listen_fd);
        client.data_listen_fd = -1;
    }
    client.data_port  = -1;
    client.pasv_mode  = false;
}
