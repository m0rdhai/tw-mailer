#ifndef SERVER_H
#define SERVER_H

#include <string>
#include <atomic>
#include "MailSpooler.h"
#include "LdapAuth.h"
#include "BlacklistManager.h"

struct ClientSession {
    int clientSocket = -1;
    std::string clientIp;
    bool isAuthenticated = false;
    std::string loggedInUser;
};

class Server {
private:
    int port_;
    std::string spoolDir_;
    MailSpooler spooler_;
    int serverSocket_;
    std::atomic<bool> running_;
    LdapAuth ldapAuth_;
    BlacklistManager blacklist_;

    static bool readLine(int clientSocket, std::string& outLine);
    static void sendResponse(int clientSocket, const std::string& response);
    void handleClient(int clientSocket, const std::string& clientIp);

public:
    Server(int port, const std::string& spoolDir);
    ~Server();
    void start();
    void stop();
};

#endif // SERVER_H