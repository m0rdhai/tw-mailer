#ifndef BLACKLIST_MANAGER_H
#define BLACKLIST_MANAGER_H

#include <string>
#include <unordered_map>
#include <chrono>
#include <mutex>

/**
 * Thread-safe per-IP rate limiter that temporarily blocks clients after
 * MAX_FAILED_ATTEMPTS unsuccessful login attempts.
 */
class BlacklistManager {
public:
    BlacklistManager();
    ~BlacklistManager();

    bool isBlocked(const std::string& ip);
    // Reserves an in-flight login slot to prevent parallel bruteforce.
    bool tryBeginAttempt(const std::string& ip);
    void finishAttempt(const std::string& ip, bool success);
    void recordFailedAttempt(const std::string& ip);
    void resetAttempts(const std::string& ip);

private:
    struct ClientRecord {
        int failedAttempts = 0;
        int inFlightAttempts = 0;
        bool blocked = false;
        std::chrono::steady_clock::time_point blockUntil{};
    };

    void pruneExpiredLocked(std::chrono::steady_clock::time_point now);

    static void recordFailureLocked(ClientRecord& record, std::chrono::steady_clock::time_point now);

    std::unordered_map<std::string, ClientRecord> m_clients;
    std::mutex m_mutex;

    static constexpr int MAX_FAILED_ATTEMPTS = 3;
    static constexpr std::chrono::seconds BLOCK_DURATION{60};
};

#endif // BLACKLIST_MANAGER_H
