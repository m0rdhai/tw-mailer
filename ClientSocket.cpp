#include "ClientSocket.h"
#include <iostream>
#include <cstdio>
#include <cerrno>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

ClientSocket::ClientSocket() : m_socket(-1) {}

ClientSocket::~ClientSocket() {
    closeConnection();
}

bool ClientSocket::connectToServer(const std::string& ip, const int port) {
    if (port < 1 || port > 65535) {
        std::cerr << "Ungültiger Port: " << port << "\n";
        return false;
    }

    if (m_socket != -1) {
        closeConnection();
    }
    m_readBuffer.clear();

    m_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (m_socket == -1) {
        std::perror("Socket error");
        return false;
    }

    struct sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<uint16_t>(port));

    if (inet_pton(AF_INET, ip.c_str(), &address.sin_addr) <= 0) {
        std::cerr << "Ungültige IP-Adresse.\n";
        close(m_socket);
        m_socket = -1;
        return false;
    }

    std::cout << "Verbinde mit Server " << ip << ":" << port << "...\n";
    if (connect(m_socket, reinterpret_cast<struct sockaddr*>(&address), sizeof(address)) == -1) {
        std::perror("Connect error - no server available");
        close(m_socket);
        m_socket = -1;
        return false;
    }

    std::cout << "Connection with server (" << ip << ") established\n";
    return true;
}

bool ClientSocket::sendData(const std::string& data) const {
    if (m_socket == -1) {
        return false;
    }

    size_t totalSent = 0;
    while (totalSent < data.length()) {
        // Loop for partial TCP writes; MSG_NOSIGNAL prevents SIGPIPE on peer disconnect.
        ssize_t sent = ::send(m_socket,
                              data.c_str() + totalSent,
                              data.length() - totalSent,
                              MSG_NOSIGNAL);
        if (sent < 0) {
            if (errno == EINTR) {
                continue;
            }
            std::perror("send error");
            return false;
        }
        if (sent == 0) {
            return false;
        }
        totalSent += static_cast<size_t>(sent);
    }
    return true;
}

bool ClientSocket::readline(std::string& outLine) const {
    outLine.clear();
    if (m_socket == -1) {
        std::cerr << "Konnte nicht lesen: Kein Socket verbunden\n";
        return false;
    }

    char chunk[4096];
    while (true) {
        size_t nlPos = m_readBuffer.find('\n');
        if (nlPos != std::string::npos) {
            if (nlPos > MAX_LINE_LENGTH) {
                return false;
            }
            outLine = m_readBuffer.substr(0, nlPos);
            if (!outLine.empty() && outLine.back() == '\r') {
                outLine.pop_back();
            }
            m_readBuffer.erase(0, nlPos + 1);
            return true;
        }

        if (m_readBuffer.size() > MAX_LINE_LENGTH) {
            return false;
        }

        ssize_t bytesRead = recv(m_socket, chunk, sizeof(chunk), 0);
        if (bytesRead < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        if (bytesRead == 0) {
            return false;
        }

        m_readBuffer.append(chunk, static_cast<size_t>(bytesRead));
    }
}

void ClientSocket::closeConnection() {
    if (m_socket != -1) {
        shutdown(m_socket, SHUT_RDWR);
        close(m_socket);
        m_socket = -1;
    }
    m_readBuffer.clear();
}
