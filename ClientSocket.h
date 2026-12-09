#ifndef CLIENT_SOCKET_H
#define CLIENT_SOCKET_H

#include <string>

/**
 * Blocking TCP client socket wrapper with buffered line reading.
 */
class ClientSocket {
public:
    ClientSocket();
    ~ClientSocket();
    void closeConnection();
    bool connectToServer(const std::string& ip, int port);
    bool sendData(const std::string& data) const;
    bool readline(std::string& outLine) const;

private:
    static constexpr size_t MAX_LINE_LENGTH = 65536;

    int m_socket;
    mutable std::string m_readBuffer;
};

#endif
