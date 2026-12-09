#ifndef CLIENT_UI_H
#define CLIENT_UI_H

#include "ClientSocket.h"
#include "ProtocolSerializerValidator.h"

class ClientUI {
public:
    ClientUI(ClientSocket& socket);
    void run();
    void printMenu() const;

    void handleLogin();
    void handleSend();
    void handleList();
    void handleRead();
    void handleDel();

private:
    ProtocolSerializerValidator m_validator;
    
    ClientSocket& socket_;    
    bool isLoggedIn_;
};

#endif // CLIENT_UI_H