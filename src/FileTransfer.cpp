/*
** EPITECH PROJECT, 2026
** G-NWP-400-LIL-4-1-myftp-56
** File description:
** FileTransfer.cpp
*/

#include <fstream>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <cstring>
#include <iostream>
#include <sstream>
#include <iomanip>

#include "Utils.hpp"
#include "FileTransfer.hpp"

void FileTransfer::handle_retr(int control_fd, int data_fd, const std::string& filepath)
{
    std::ifstream file(filepath, std::ios::binary);
    if (!file.is_open()) {
        Utils::send_response(control_fd, 550, "File not found or access denied.");
        close(data_fd);
        return;
    }

    char buf[4096];
    while (file.read(buf, sizeof(buf)) || file.gcount() > 0) {
        write(data_fd, buf, file.gcount());
    }

    file.close();
    close(data_fd);
    Utils::send_response(control_fd, 226, "Closing data connection. Transfer complete.");
}

void FileTransfer::handle_stor(int control_fd, int data_fd, const std::string& filepath)
{
    std::ofstream file(filepath, std::ios::binary | std::ios::trunc);
    if (!file.is_open()) {
        Utils::send_response(control_fd, 550, "Cannot create file.");
        close(data_fd);
        return;
    }

    char buf[4096];
    ssize_t bytes;
    while ((bytes = read(data_fd, buf, sizeof(buf))) > 0) {
        file.write(buf, bytes);
    }

    file.close();
    close(data_fd);
    Utils::send_response(control_fd, 226, "Closing data connection. Transfer complete.");
}

static std::string mode_str(mode_t mode)
{
    char buf[11];
    buf[0]  = S_ISDIR(mode) ? 'd' : (S_ISLNK(mode) ? 'l' : '-');
    buf[1]  = (mode & S_IRUSR) ? 'r' : '-';
    buf[2]  = (mode & S_IWUSR) ? 'w' : '-';
    buf[3]  = (mode & S_IXUSR) ? 'x' : '-';
    buf[4]  = (mode & S_IRGRP) ? 'r' : '-';
    buf[5]  = (mode & S_IWGRP) ? 'w' : '-';
    buf[6]  = (mode & S_IXGRP) ? 'x' : '-';
    buf[7]  = (mode & S_IROTH) ? 'r' : '-';
    buf[8]  = (mode & S_IWOTH) ? 'w' : '-';
    buf[9]  = (mode & S_IXOTH) ? 'x' : '-';
    buf[10] = '\0';
    return std::string(buf);
}

void FileTransfer::handle_list(int control_fd, int data_fd, const std::string& dirpath)
{
    DIR* dir = opendir(dirpath.c_str());
    if (!dir) {
        Utils::send_response(control_fd, 550, "Directory not found or access denied.");
        close(data_fd);
        return;
    }

    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        std::string name = entry->d_name;
        if (name == "." || name == "..")
            continue;

        std::string full_path = dirpath + "/" + name;
        struct stat st;
        if (stat(full_path.c_str(), &st) != 0)
            continue;

        // Format the modification time: "Mon DD HH:MM" or "Mon DD  YYYY"
        // RFC 959 / typical ls -l style
        char timebuf[14];
        struct tm* tm_info = localtime(&st.st_mtime);
        time_t now = time(nullptr);
        // Show year if the file is more than ~6 months old
        if (now - st.st_mtime > 15552000) // ~180 days
            strftime(timebuf, sizeof(timebuf), "%b %e  %Y", tm_info);
        else
            strftime(timebuf, sizeof(timebuf), "%b %e %H:%M", tm_info);

        std::ostringstream line;
        line << mode_str(st.st_mode)
             << " "  << st.st_nlink
             << " ftp ftp "
             << std::setw(9) << st.st_size
             << " " << timebuf
             << " " << name
             << "\r\n";

        std::string s = line.str();
        write(data_fd, s.c_str(), s.size());
    }

    closedir(dir);
    close(data_fd);
    Utils::send_response(control_fd, 226, "Closing data connection. Transfer complete.");
}
