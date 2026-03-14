/*
** EPITECH PROJECT, 2026
** G-NWP-400-LIL-4-1-myftp-56
** File description:
** DataConnection.hpp
*/

#pragma once

#include "Client.hpp"

// Handles creation and management of the FTP data connection
class DataConnection {
    public:
        static bool setup_pasv(Client& client);
        static int accept_data_connection(Client& client);
        static void close_data(Client& client);
};
