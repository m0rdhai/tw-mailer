#ifndef SERVER_H
#define SERVER_H

#include <string>
#include <atomic>
#include "MailSpooler.h"
#include "LdapAuth.h"
#include "BlacklistManager.h"

class Server {
private:
    int port_;
    std::string spoolDir_;
    MailSpooler spooler_;
    int serverSocket_;
    std::atomic<bool> running_;
    LdapAuth ldapAuth_;
    BlacklistManager blacklist_;

    bool readLine(int clientSocket, std::string& outLine);
    void sendResponse(int clientSocket, const std::string& response);
    void handleClient(int clientSocket, const std::string& clientIp);

public:
    Server(int port, const std::string& spoolDir);
    ~Server();
    void start();
};

#endif // SERVER_H