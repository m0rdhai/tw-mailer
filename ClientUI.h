#ifndef CLIENT_UI_H
#define CLIENT_UI_H

#include "ClientSocket.h"

/**
 * Interactive terminal menu.
 */
class ClientUI {
public:
    explicit ClientUI(ClientSocket& socket);
    void run();
    void printMenu() const;
    bool handleLogin();
    bool handleSend() const;
    bool handleList() const;
    bool handleRead() const;
    bool handleDel() const;

private:
    ClientSocket& socket_;
    bool isLoggedIn_;
};

#endif // CLIENT_UI_H
