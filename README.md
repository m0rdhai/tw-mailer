# TW-Mailer

A socket-based client-server email application implemented in C++ for Linux systems as part of the class "Grundlagen verteilter Systeme".

The project consists of a client application (`twmailer-client`) and a concurrent server application (`twmailer-server`) that communicate over TCP stream sockets using a custom plain-text protocol.

## Features

- **Concurrent Server:** Multi-threaded TCP client handling with bounded concurrency, timeouts, and graceful shutdown (`SIGINT`/`SIGTERM`).
- **LDAP Authentication:** User authentication via `LOGIN` against LDAP (`LdapAuth`).
- **IP Blacklisting:** Tracks failed login attempts per IP address (`BlacklistManager`) and temporarily blocks clients after repeated failures.
- **Mail Spooler:** Thread-safe, atomic file-based persistence per user mailbox.
- **Custom Text Protocol:** Line-delimited commands and multi-line message passing ending with `.\n`.

## Building the Project

The project includes a `Makefile` supporting standard build targets.

```bash
# Build both client and server executables
make

# Clean build artifacts
make clean
```

This generates two executable binaries: `twmailer-client` and `twmailer-server`.

## Usage

### 1. Starting the Server

Run the server by providing a listening port (1–65535) and a path to the mail spool directory:

```bash
./twmailer-server <port> <mail-spool-directoryname>
```

*Example:*
```bash
./twmailer-server 8080 ./mail_spool
```

### 2. Running the Client

Connect to the server by providing its IP address and port (defaults to `127.0.0.1:6543` if omitted):

```bash
./twmailer-client [<ip> [<port>]]
```

*Example:*
```bash
./twmailer-client 127.0.0.1 8080
```

---

## Protocol Specification

Communication uses plain text delimited by `\n`. Multi-line content ends with a dot on a single line (`.\n`). All commands other than `LOGIN` and `QUIT` require an authenticated session.

### Supported Commands

| Command | Request Format | Server Response | Description |
| :--- | :--- | :--- | :--- |
| **LOGIN** | `LOGIN\n<Username>\n<Password>\n` | `OK\n` or `ERR\n` | Authenticates the session against LDAP. Username max 8 lowercase alphanumeric chars. |
| **SEND** | `SEND\n<Receiver>\n<Subject>\n<Message>\n.\n` | `OK\n` or `ERR\n` | Sends a message as the logged-in user. Subject max 80 chars; receiver max 8 chars. |
| **LIST** | `LIST\n` | `<count>\n<subject 1>\n...` or `ERR\n` | Lists the number of inbox messages and their subjects for the logged-in user. |
| **READ** | `READ\n<Message-Number>\n` | `OK\n<Sender>\n<Receiver>\n<Subject>\n<Message>\n.\n` or `ERR\n` | Fetches and displays a specific message by 1-based index. |
| **DEL**  | `DEL\n<Message-Number>\n` | `OK\n` or `ERR\n` | Deletes a specific message by 1-based index. |
| **QUIT** | `QUIT\n` | *(No response)* | Closes the connection. |

## Authors

Developed as part of a two-person group project at **FH Technikum Wien**.
