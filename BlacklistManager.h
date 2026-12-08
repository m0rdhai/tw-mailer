#ifndef BLACKLIST_MANAGER_H
#define BLACKLIST_MANAGER_H

#include <string>
#include <unordered_map>
#include <chrono>
#include <mutex>

class BlacklistManager {
public:
    BlacklistManager();
    ~BlacklistManager();

    bool isBlocked(const std::string& ip);
    void recordFailedAttempt(const std::string& ip);
    void resetAttempts(const std::string& ip);

private:
    struct ClientRecord {
        int failedAttempts = 0;
        std::chrono::steady_clock::time_point blockUntil;
    };

    std::unordered_map<std::string, ClientRecord> m_clients;
    std::mutex m_mutex;

    const int MAX_FAILED_ATTEMPTS = 3;
    const std::chrono::seconds BLOCK_DURATION{60};
};

#endif // BLACKLIST_MANAGER_H