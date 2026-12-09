#include "Server.h"
#include "ProtocolSerializerValidator.h"
#include <iostream>
#include <cstring>
#include <thread>
#include <vector>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

Server::Server(int port, const std::string& spoolDir)
    : port_(port), spoolDir_(spoolDir), spooler_(spoolDir), serverSocket_(-1), running_(false), ldapAuth_(), blacklist_() {}

Server::~Server() {
    stop();
}

void Server::stop() {
    running_ = false;
    if (serverSocket_ != -1) {
        shutdown(serverSocket_, SHUT_RDWR);
        close(serverSocket_);
        serverSocket_ = -1;
    }
}

bool Server::readLine(int clientSocket, std::string& outLine) {
    outLine.clear();
    char ch;
    while (true) {
        ssize_t bytesRead = recv(clientSocket, &ch, 1, 0);
        if (bytesRead <= 0) {
            return false;
        }
        if (ch == '\n') break;
        if (ch != '\r') {
            outLine += ch;
        }
    }
    return true;
}

void Server::sendResponse(int clientSocket, const std::string& response) {
    size_t totalSent = 0;
    while (totalSent < response.length()) {
        ssize_t sent = send(clientSocket, response.c_str() + totalSent, response.length() - totalSent, MSG_NOSIGNAL);
        if (sent <= 0) {
            break;
        }
        totalSent += static_cast<size_t>(sent);
    }
}

void Server::handleClient(int clientSocket, const std::string& clientIp) {
    ClientSession session;
    session.clientSocket = clientSocket;
    session.clientIp = clientIp;
    session.isAuthenticated = false;
    session.loggedInUser = "";

    while (running_) {
        std::string command;
        if (!readLine(session.clientSocket, command) || command.empty()) {
            break;
        }

        if (command == "LOGIN") {
            std::string username, password;
            if (!readLine(session.clientSocket, username) ||
                !readLine(session.clientSocket, password)) {
                break;
            }

            if (!ProtocolSerializerValidator::validateUsername(username) || password.empty()) {
                sendResponse(session.clientSocket, "ERR\n");
                continue;
            }

            if (blacklist_.isBlocked(session.clientIp)) {
                std::cerr << "[BLACKLIST] Blocked login attempt from IP: " << session.clientIp << std::endl;
                sendResponse(session.clientSocket, "ERR\n");
                continue;
            }

            if (ldapAuth_.authenticate(username, password)) {
                blacklist_.resetAttempts(session.clientIp);
                session.isAuthenticated = true;
                session.loggedInUser = username;
                sendResponse(session.clientSocket, "OK\n");
            } else {
                blacklist_.recordFailedAttempt(session.clientIp);
                std::cerr << "[AUTH] Failed login for user '" << username
                          << "' from IP " << session.clientIp << std::endl;
                sendResponse(session.clientSocket, "ERR\n");
            }
        }
        else if (command == "SEND") {
            std::string receiver, subject;
            if (!readLine(session.clientSocket, receiver) ||
                !readLine(session.clientSocket, subject)) {
                break;
            }

            std::string message;
            bool success = true;
            while (true) {
                std::string line;
                if (!readLine(session.clientSocket, line)) {
                    success = false;
                    break;
                }
                if (line == ".") break;
                message += line + "\n";
            }

            if (!success) break;

            if (!session.isAuthenticated) {
                sendResponse(session.clientSocket, "ERR\n");
                continue;
            }

            if (ProtocolSerializerValidator::validateUsername(session.loggedInUser) &&
                ProtocolSerializerValidator::validateUsername(receiver) &&
                ProtocolSerializerValidator::validateSubject(subject)) {
                if (spooler_.saveMessage(session.loggedInUser, receiver, subject, message)) {
                    sendResponse(session.clientSocket, "OK\n");
                } else {
                    sendResponse(session.clientSocket, "ERR\n");
                }
            } else {
                sendResponse(session.clientSocket, "ERR\n");
            }
        }
        else if (command == "LIST") {
            if (!session.isAuthenticated) {
                sendResponse(session.clientSocket, "ERR\n");
                continue;
            }

            if (ProtocolSerializerValidator::validateUsername(session.loggedInUser)) {
                std::vector<std::string> subjects = spooler_.listSubjects(session.loggedInUser);
                std::string res = std::to_string(subjects.size()) + "\n";
                for (const auto& subj : subjects) {
                    res += subj + "\n";
                }
                sendResponse(session.clientSocket, res);
            } else {
                sendResponse(session.clientSocket, "0\n");
            }
        }
        else if (command == "READ") {
            std::string msgNumStr;
            if (!readLine(session.clientSocket, msgNumStr)) break;

            if (!session.isAuthenticated) {
                sendResponse(session.clientSocket, "ERR\n");
                continue;
            }

            try {
                int msgNum = std::stoi(msgNumStr);
                std::string sender, receiver, subject, content;
                if (ProtocolSerializerValidator::validateUsername(session.loggedInUser) &&
                    spooler_.readMessage(session.loggedInUser, msgNum, sender, receiver, subject, content)) {
                    std::string res = "OK\n" + sender + "\n" + receiver + "\n" + subject + "\n" + content + ".\n";
                    sendResponse(session.clientSocket, res);
                } else {
                    sendResponse(session.clientSocket, "ERR\n");
                }
            } catch (...) {
                sendResponse(session.clientSocket, "ERR\n");
            }
        }
        else if (command == "DEL") {
            std::string msgNumStr;
            if (!readLine(session.clientSocket, msgNumStr)) break;

            if (!session.isAuthenticated) {
                sendResponse(session.clientSocket, "ERR\n");
                continue;
            }

            try {
                int msgNum = std::stoi(msgNumStr);
                if (ProtocolSerializerValidator::validateUsername(session.loggedInUser) &&
                    spooler_.deleteMessage(session.loggedInUser, msgNum)) {
                    sendResponse(session.clientSocket, "OK\n");
                } else {
                    sendResponse(session.clientSocket, "ERR\n");
                }
            } catch (...) {
                sendResponse(session.clientSocket, "ERR\n");
            }
        }
        else if (command == "QUIT") {
            break;
        }
        else {
            sendResponse(session.clientSocket, "ERR\n");
        }
    }

    close(session.clientSocket);
}

void Server::start() {
    serverSocket_ = socket(AF_INET, SOCK_STREAM, 0);
    if (serverSocket_ < 0) {
        std::cerr << "Error creating socket" << std::endl;
        return;
    }

    int opt = 1;
    setsockopt(serverSocket_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(port_);

    if (bind(serverSocket_, reinterpret_cast<struct sockaddr *>(&serverAddr), sizeof(serverAddr)) < 0) {
        std::cerr << "Bind failed" << std::endl;
        return;
    }

    if (listen(serverSocket_, 128) < 0) {
        std::cerr << "Listen failed" << std::endl;
        return;
    }

    std::cout << "Concurrent server listening on port " << port_ << " with spool directory: " << spoolDir_ << std::endl;
    running_ = true;

    while (running_) {
        sockaddr_in clientAddr{};
        socklen_t clientLen = sizeof(clientAddr);
        int clientSocket = accept(serverSocket_, reinterpret_cast<struct sockaddr *>(&clientAddr), &clientLen);
        if (clientSocket < 0) {
            if (!running_) break;
            continue;
        }

        char ipStr[INET_ADDRSTRLEN] = {0};
        if (inet_ntop(AF_INET, &clientAddr.sin_addr, ipStr, sizeof(ipStr)) == nullptr) {
            std::strncpy(ipStr, "0.0.0.0", sizeof(ipStr) - 1);
        }
        std::string clientIp(ipStr);

        std::thread([this, clientSocket, clientIp]() {
            this->handleClient(clientSocket, clientIp);
        }).detach();
    }
}