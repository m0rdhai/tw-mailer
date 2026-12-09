#ifndef CLIENT_SOCKET_H
#define CLIENT_SOCKET_H

#include <string>
#include <sys/types.h>

class ClientSocket {

public:
    ClientSocket();
    ~ClientSocket();
    void closeConnection();
    bool connectToServer(const std::string &ip, int port);
    bool sendData(const std::string &data) const;
    std::string readline() const;

private:
    int m_socket;
};

#endif