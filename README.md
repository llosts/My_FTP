# MyFTP — RFC959-Compliant FTP Server

> **Epitech project** · G-NWP-400 · C++20

A single-process, event-driven FTP server built around `poll()` for command multiplexing and `fork()` exclusively for data transfers.

---

## Table of Contents

- [Usage](#usage)
- [Build](#build)
- [Architecture](#architecture)
- [Supported Commands](#supported-commands)
- [Authentication](#authentication)
- [Data Transfer Modes](#data-transfer-modes)
- [File Structure](#file-structure)
- [Design Decisions](#design-decisions)

---

## Usage

```bash
./myftp port path
```

| Argument | Description |
|----------|-------------|
| `port`   | TCP port the server listens on (1–65535) |
| `path`   | Root home directory for the Anonymous user |

**Example:**
```bash
./myftp 2121 /srv/ftp
```

**Help:**
```bash
./myftp --help
```

---

## Build

```bash
# Build
make

# Clean object files
make clean

# Full clean (binary + objects)
make fclean

# Rebuild from scratch
make re
```

**Requirements:** g++ with C++20 support (`-std=c++20`)

---

## Architecture

The server runs as a **single process**. All I/O multiplexing is handled by `poll()`. The only time `fork()` is called is during a data transfer (RETR, STOR, LIST), keeping the main event loop unblocked.

```
┌──────────────────────────────────────────┐
│               poll() loop                │
│                                          │
│  ┌──────────┐  ┌──────────┐  ┌────────┐ │
│  │ Server   │  │ Client   │  │  Data  │ │
│  │ socket   │  │ control  │  │ listen │ │
│  │ (accept) │  │ sockets  │  │ sockets│ │
│  └──────────┘  └──────────┘  └────────┘ │
└──────────────────────────────────────────┘
         │               │
         │    RETR/STOR/LIST command
         │               │
         │           fork()
         │          ┌────┴───────────────────┐
         │          │  Child process         │
         │          │  - reads/writes data   │
         │          │  - sends 226 reply     │
         │          │  - exits               │
         │          └────────────────────────┘
```

### Key components

| File | Responsibility |
|------|---------------|
| `Server.cpp` | `poll()` event loop, accepting clients and data connections |
| `Client.cpp` | Per-client state: auth, current directory, data connection info |
| `CommandHandler.cpp` | Command dispatch table, all FTP command implementations |
| `DataConnection.cpp` | PASV socket setup and teardown |
| `FileTransfer.cpp` | Child-process transfer logic (RETR, STOR, LIST) |
| `Utils.cpp` | `send_response()`, path utilities |

---

## Supported Commands

| Command | Description | RFC reply |
|---------|-------------|-----------|
| `USER <name>` | Specify username | 331 |
| `PASS <password>` | Authenticate | 230 / 530 |
| `QUIT` | Close connection | 221 |
| `PWD` | Print working directory | 257 |
| `CWD <path>` | Change working directory | 250 |
| `CDUP` | Change to parent directory | 200 |
| `PASV` | Enter passive mode | 227 |
| `PORT <h1,h2,h3,h4,p1,p2>` | Enter active mode | 200 |
| `LIST [path]` | List directory contents | 150 → 226 |
| `RETR <path>` | Download file | 150 → 226 |
| `STOR <path>` | Upload file | 150 → 226 |
| `DELE <path>` | Delete file | 250 |
| `HELP` | List available commands | 214 |
| `NOOP` | No operation | 200 |

---

## Authentication

Only **anonymous** login is accepted:

```
USER Anonymous
PASS 
```

Any other username or non-empty password is rejected with `530 Login incorrect.`

---

## Data Transfer Modes

### Passive (PASV) — recommended

1. Client sends `PASV`
2. Server opens a listening socket on a free port, responds with `227 Entering Passive Mode (h1,h2,h3,h4,p1,p2)`
3. Server registers the listening socket in the `poll()` loop
4. Client connects → `poll()` detects it and pre-accepts the connection
5. Client sends `RETR` / `STOR` / `LIST` → server forks, child performs the transfer

### Active (PORT)

1. Client sends `PORT h1,h2,h3,h4,p1,p2`
2. Server stores the client's IP and port, responds `200 Command okay.`
3. Client sends `RETR` / `STOR` / `LIST` → server forks, child connects back to the client and performs the transfer

---

## File Structure

```
.
├── include/
│   ├── Client.hpp
│   ├── CommandHandler.hpp
│   ├── DataConnection.hpp
│   ├── FileTransfer.hpp
│   ├── Server.hpp
│   └── Utils.hpp
├── src/
│   ├── main.cpp
│   ├── Server.cpp
│   ├── Client.cpp
│   ├── CommandHandler.cpp
│   ├── DataConnection.cpp
│   ├── FileTransfer.cpp
│   └── Utils.cpp
└── Makefile
```

---

## Design Decisions

**Single process, `poll()` for everything except data transfers.**
The project spec forbids multi-threading. Using `poll()` on all file descriptors (server socket, client control sockets, PASV listen sockets) lets the server handle many clients without any blocking.

**`fork()` only for data transfers.**
File I/O can be slow. Forking for RETR/STOR/LIST lets the parent return immediately to the `poll()` loop and continue serving other clients. `SIGCHLD` is set to `SIG_IGN` so zombie processes are reaped automatically.

**Pre-accepting PASV connections in `poll()`.**
When the FTP client connects to the data port after receiving the `227` response, `poll()` detects it immediately and accepts the connection, storing the fd in `client.data_conn_fd`. This avoids any blocking `accept()` call in `do_transfer()`.

**Path traversal protection.**
`Client::resolve_path()` uses `realpath()` for canonicalization and then verifies the result is rooted inside the server's configured root directory. If the resolved path escapes the root, it is clamped back to the root.

**RFC-compliant reply timing.**
The `150` reply is sent by the parent *before* `fork()`, ensuring the client receives it before any data arrives on the data connection — matching the protocol sequence defined in RFC 959.

---

## Testing

```bash
# Basic command test with telnet
telnet localhost 2121

# PASV + LIST with netcat
(echo -e "USER Anonymous\r\nPASS \r\nPASV\r\n" && sleep 1) | nc localhost 2121

# Real FTP client (passive mode)
ftp -p localhost 2121
```

> **Note:** Passing a real FTP client does not guarantee full RFC 959 compliance. Automated tests may exercise edge cases that FTP clients silently paper over.
