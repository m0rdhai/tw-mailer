#ifndef SERVER_H
#define SERVER_H

#include <string>
#include <atomic>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "MailSpooler.h"
#include "LdapAuth.h"
#include "BlacklistManager.h"

struct ClientSession {
    int clientSocket = -1;
    std::string clientIp;
    bool isAuthenticated = false;
    std::string loggedInUser;
    std::string readBuffer;
};

/**
 * Multithreaded TCP mail server.
 */
class Server {
private:
    int port_;
    MailSpooler spooler_;
    int serverSocket_;
    std::atomic<bool> running_;
    std::atomic<bool> stopRequested_;
    LdapAuth ldapAuth_;
    BlacklistManager blacklist_;

    mutable std::mutex logMutex_;
    std::mutex stateMutex_;
    std::unordered_map<std::thread::id, std::thread> workers_;
    std::vector<std::thread::id> finishedWorkers_;
    std::unordered_set<int> activeSockets_;

    static constexpr size_t MAX_CONCURRENT_CLIENTS = 64;
    static constexpr size_t MAX_LINE_LENGTH = 4096;
    static constexpr size_t MAX_MESSAGE_BYTES = 1024 * 1024;
    static constexpr int CLIENT_RECV_TIMEOUT_SEC = 300;

    void logInfo(const std::string& message) const;
    void logError(const std::string& message) const;
    void reapFinishedWorkersLocked();
    bool readLine(ClientSession& session, std::string& outLine) const;
    static bool sendResponse(int clientSocket, const std::string& response);
    void handleClient(int clientSocket, const std::string& clientIp);

public:
    Server(int port, const std::string& spoolDir);
    ~Server();
    void start();
    void stop();
};

#endif // SERVER_H
