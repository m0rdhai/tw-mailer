#include "Server.h"
#include "ProtocolSerializerValidator.h"
#include <iostream>
#include <cstring>
#include <cerrno>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <arpa/inet.h>

Server::Server(int port, const std::string& spoolDir)
    : port_(port),
      spooler_(spoolDir),
      serverSocket_(-1),
      running_(false),
      stopRequested_(false),
      ldapAuth_(),
      blacklist_() {}

Server::~Server() {
    stop();
}

void Server::logInfo(const std::string& message) const {
    std::lock_guard<std::mutex> lock(logMutex_);
    std::cout << message << std::endl;
}

void Server::logError(const std::string& message) const {
    std::lock_guard<std::mutex> lock(logMutex_);
    std::cerr << message << std::endl;
}

void Server::reapFinishedWorkersLocked() {
    for (const auto& id : finishedWorkers_) {
        auto it = workers_.find(id);
        if (it != workers_.end()) {
            if (it->second.joinable()) {
                it->second.join();
            }
            workers_.erase(it);
        }
    }
    finishedWorkers_.clear();
}

void Server::stop() {
    stopRequested_ = true;
    running_ = false;

    std::unordered_map<std::thread::id, std::thread> workersToJoin;
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        if (serverSocket_ != -1) {
            shutdown(serverSocket_, SHUT_RDWR);
            serverSocket_ = -1;
        }
        for (int fd : activeSockets_) {
            shutdown(fd, SHUT_RDWR);
        }
        workersToJoin = std::move(workers_);
        workers_.clear();
        finishedWorkers_.clear();
    }

    for (auto& [id, worker] : workersToJoin) {
        if (worker.joinable()) {
            worker.join();
        }
    }
}

bool Server::readLine(ClientSession& session, std::string& outLine) const {
    outLine.clear();
    char chunk[4096];

    while (true) {
        size_t nlPos = session.readBuffer.find('\n');
        if (nlPos != std::string::npos) {
            if (nlPos > MAX_LINE_LENGTH) {
                return false;
            }
            outLine = session.readBuffer.substr(0, nlPos);
            if (!outLine.empty() && outLine.back() == '\r') {
                outLine.pop_back();
            }
            session.readBuffer.erase(0, nlPos + 1);
            return true;
        }

        if (session.readBuffer.size() > MAX_LINE_LENGTH) {
            return false;
        }

        ssize_t bytesRead = recv(session.clientSocket, chunk, sizeof(chunk), 0);
        if (bytesRead < 0) {
            if (errno == EINTR) {
                if (!running_) {
                    return false;
                }
                continue;
            }
            return false;
        }
        if (bytesRead == 0) {
            return false;
        }

        session.readBuffer.append(chunk, static_cast<size_t>(bytesRead));
    }
}

bool Server::sendResponse(int clientSocket, const std::string& response) {
    size_t totalSent = 0;
    while (totalSent < response.length()) {
        ssize_t sent = send(clientSocket,
                            response.c_str() + totalSent,
                            response.length() - totalSent,
                            MSG_NOSIGNAL);
        if (sent < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        if (sent == 0) {
            return false;
        }
        totalSent += static_cast<size_t>(sent);
    }
    return true;
}

void Server::handleClient(int clientSocket, const std::string& clientIp) {
    ClientSession session;
    session.clientSocket = clientSocket;
    session.clientIp = clientIp;
    session.isAuthenticated = false;
    session.loggedInUser.clear();

    while (running_) {
        std::string command;
        if (!readLine(session, command) || command.empty()) {
            break;
        }

        if (command == "LOGIN") {
            std::string username, password;
            if (!readLine(session, username) || !readLine(session, password)) {
                break;
            }

            if (!ProtocolSerializerValidator::validateUsername(username) ||
                password.empty() ||
                password.find('\0') != std::string::npos) {
                sendResponse(session.clientSocket, "ERR\n");
                continue;
            }

            if (!blacklist_.tryBeginAttempt(session.clientIp)) {
                logError("[BLACKLIST] Blocked login attempt from IP: " + session.clientIp);
                sendResponse(session.clientSocket, "ERR\n");
                continue;
            }

            std::string authError;
            bool authSuccess = ldapAuth_.authenticate(username, password, &authError);
            blacklist_.finishAttempt(session.clientIp, authSuccess);

            if (authSuccess) {
                session.isAuthenticated = true;
                session.loggedInUser = username;
                sendResponse(session.clientSocket, "OK\n");
            } else {
                logError("[AUTH] Failed login for user '" + username + "' from IP " +
                         session.clientIp + (authError.empty() ? "" : (": " + authError)));
                sendResponse(session.clientSocket, "ERR\n");
            }
        } else if (command == "SEND") {
            std::string receiver, subject;
            if (!readLine(session, receiver) || !readLine(session, subject)) {
                break;
            }

            std::string message;
            bool readOk = true;
            bool tooLarge = false;
            while (true) {
                std::string line;
                if (!readLine(session, line)) {
                    readOk = false;
                    break;
                }
                if (line == ".") {
                    break;
                }
                if (message.size() + line.size() + 1 > MAX_MESSAGE_BYTES) {
                    tooLarge = true;
                    break;
                }
                message += line + "\n";
            }

            if (!readOk) {
                break;
            }
            if (tooLarge) {
                sendResponse(session.clientSocket, "ERR\n");
                break;
            }

            // Drain full SEND body before checking auth so protocol framing stays aligned.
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
        } else if (command == "LIST") {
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
        } else if (command == "READ") {
            std::string msgNumStr;
            if (!readLine(session, msgNumStr)) {
                break;
            }

            if (!session.isAuthenticated) {
                sendResponse(session.clientSocket, "ERR\n");
                continue;
            }

            int msgNum = 0;
            std::string sender, receiver, subject, content;
            if (ProtocolSerializerValidator::parsePositiveInt(msgNumStr, msgNum) &&
                ProtocolSerializerValidator::validateUsername(session.loggedInUser) &&
                spooler_.readMessage(session.loggedInUser, msgNum, sender, receiver, subject, content)) {
                std::string res = "OK\n" + sender + "\n" + receiver + "\n" + subject + "\n" + content + ".\n";
                sendResponse(session.clientSocket, res);
            } else {
                sendResponse(session.clientSocket, "ERR\n");
            }
        } else if (command == "DEL") {
            std::string msgNumStr;
            if (!readLine(session, msgNumStr)) {
                break;
            }

            if (!session.isAuthenticated) {
                sendResponse(session.clientSocket, "ERR\n");
                continue;
            }

            int msgNum = 0;
            if (ProtocolSerializerValidator::parsePositiveInt(msgNumStr, msgNum) &&
                ProtocolSerializerValidator::validateUsername(session.loggedInUser) &&
                spooler_.deleteMessage(session.loggedInUser, msgNum)) {
                sendResponse(session.clientSocket, "OK\n");
            } else {
                sendResponse(session.clientSocket, "ERR\n");
            }
        } else if (command == "QUIT") {
            break;
        } else {
            sendResponse(session.clientSocket, "ERR\n");
        }
    }

    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        activeSockets_.erase(clientSocket);
        finishedWorkers_.push_back(std::this_thread::get_id());
    }
    close(clientSocket);
}

void Server::start() {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        logError(std::string("Error creating socket: ") + std::strerror(errno));
        return;
    }

    int opt = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(static_cast<uint16_t>(port_));

    if (bind(sock, reinterpret_cast<struct sockaddr*>(&serverAddr), sizeof(serverAddr)) < 0) {
        logError(std::string("Bind failed: ") + std::strerror(errno));
        close(sock);
        return;
    }

    if (listen(sock, 128) < 0) {
        logError(std::string("Listen failed: ") + std::strerror(errno));
        close(sock);
        return;
    }

    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        if (stopRequested_) {
            close(sock);
            return;
        }
        serverSocket_ = sock;
        running_ = true;
    }

    logInfo("Concurrent server listening on port " + std::to_string(port_) +
            " with spool directory: " + spooler_.getSpoolDir());

    while (running_) {
        sockaddr_in clientAddr{};
        socklen_t clientLen = sizeof(clientAddr);
        int clientSocket = accept(sock, reinterpret_cast<struct sockaddr*>(&clientAddr), &clientLen);
        if (clientSocket < 0) {
            if (!running_ || stopRequested_) {
                break;
            }
            if (errno == EINTR) {
                continue;
            }
            logError(std::string("Accept failed: ") + std::strerror(errno));
            continue;
        }

        struct timeval tv{CLIENT_RECV_TIMEOUT_SEC, 0};
        setsockopt(clientSocket, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

        char ipStr[INET_ADDRSTRLEN] = {0};
        if (inet_ntop(AF_INET, &clientAddr.sin_addr, ipStr, sizeof(ipStr)) == nullptr) {
            std::strncpy(ipStr, "0.0.0.0", sizeof(ipStr) - 1);
        }
        std::string clientIp(ipStr);

        std::lock_guard<std::mutex> lock(stateMutex_);
        reapFinishedWorkersLocked();

        if (!running_ || stopRequested_) {
            close(clientSocket);
            break;
        }

        if (workers_.size() >= MAX_CONCURRENT_CLIENTS) {
            logError("[SERVER] Max concurrent clients reached, rejecting " + clientIp);
            sendResponse(clientSocket, "ERR\n");
            close(clientSocket);
            continue;
        }

        activeSockets_.insert(clientSocket);
        std::thread worker(&Server::handleClient, this, clientSocket, clientIp);
        workers_.emplace(worker.get_id(), std::move(worker));
    }

    stop();
    close(sock);
}
