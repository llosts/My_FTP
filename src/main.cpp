/*
** EPITECH PROJECT, 2026
** G-NWP-400-LIL-4-1-myftp-56
** File description:
** main.cpp
*/

#include <iostream>
#include <cstdlib>
#include <string>
#include <climits>
#include <unistd.h>

#include "Server.hpp"

int main(int argc, char *argv[])
{
    if (argc == 2 && std::string(argv[1]) == "--help") {
        std::cout << "USAGE: ./myftp port path\n"
                  << "  port  is the port number on which the server socket listens\n"
                  << "  path  is the path to the home directory for the Anonymous user\n";
        return 0;
    }

    if (argc != 3) {
        std::cerr << "USAGE: ./myftp port path" << std::endl;
        return 84;
    }

    int port = std::atoi(argv[1]);
    if (port <= 0 || port > 65535) {
        std::cerr << "Invalid port: " << argv[1] << std::endl;
        return 84;
    }

    char resolved[PATH_MAX];
    if (realpath(argv[2], resolved) == nullptr) {
        std::cerr << "Invalid path: " << argv[2] << std::endl;
        return 84;
    }
    // maybe need to check right to read/execute the directory?
    if (access(resolved, R_OK | X_OK) != 0) {
        std::cerr << "Cannot access path: " << argv[2] << std::endl;
        return 84;
    }

    std::string root_dir = resolved;
    if (root_dir.size() > 1 && root_dir.back() == '/')
        root_dir.pop_back();

    Server server(port, root_dir);
    server.run();

    return 0;
}
