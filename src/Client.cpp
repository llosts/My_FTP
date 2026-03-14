/*
** EPITECH PROJECT, 2026
** G-NWP-400-LIL-4-1-myftp-56
** File description:
** Client.cpp
*/

#include <climits>
#include <cstdlib>
#include <filesystem>

#include "Client.hpp"

static bool is_within_root(const std::string& candidate, const std::string& root)
{
    if (candidate == root)
        return true;
    if (candidate.size() <= root.size())
        return false;
    if (candidate.compare(0, root.size(), root) != 0)
        return false;
    return candidate[root.size()] == '/';
}

Client::Client(int fd, const std::string& root)
    : control_fd(fd)
    , authenticated(false)
    , username("")
    , root_dir(root)
    , current_dir("/")
    , buffer("")
    , data_listen_fd(-1)
    , data_conn_fd(-1)
    , data_port(-1)
    , pasv_mode(false)
    , active_ip("")
    , active_port(-1)
    , active_mode(false)
{
    char resolved[PATH_MAX];
    if (realpath(root.c_str(), resolved) != nullptr)
        root_dir = resolved;

    if (root_dir.size() > 1 && root_dir.back() == '/')
        root_dir.pop_back();
}

std::string Client::resolve_path(const std::string& ftp_path) const
{
    std::filesystem::path base(root_dir);
    std::filesystem::path combined;

    if (!ftp_path.empty() && ftp_path[0] == '/') {
        combined = base / ftp_path.substr(1);
    } else {
        std::string rel_current = current_dir;
        if (!rel_current.empty() && rel_current[0] == '/')
            rel_current.erase(0, 1);
        combined = base / rel_current / ftp_path;
    }

    std::string candidate = combined.lexically_normal().string();

    char resolved[PATH_MAX];
    if (realpath(candidate.c_str(), resolved) != nullptr)
        candidate = resolved;

    if (!is_within_root(candidate, root_dir))
        return root_dir;

    if (candidate.size() > root_dir.size() && candidate.back() == '/')
        candidate.pop_back();

    return candidate;
}
