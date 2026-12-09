#include "BlacklistManager.h"

BlacklistManager::BlacklistManager() = default;

BlacklistManager::~BlacklistManager() = default;

bool BlacklistManager::isBlocked(const std::string& ip) {
    std::lock_guard<std::mutex> lock(m_mutex);

    const auto it = m_clients.find(ip);
    if (it == m_clients.end()) 
    {
        return false;
    }

    if (std::chrono::steady_clock::now() < it->second.blockUntil) {
        return true;
    }

    m_clients.erase(it);
    return false;
}

void BlacklistManager::recordFailedAttempt(const std::string& ip) {
    std::lock_guard<std::mutex> lock(m_mutex);

    auto& record = m_clients[ip];

    if (std::chrono::steady_clock::now() < record.blockUntil) {
        return;
    }

    record.failedAttempts++;

    if (record.failedAttempts >= MAX_FAILED_ATTEMPTS) {
        record.blockUntil = std::chrono::steady_clock::now() + BLOCK_DURATION;
    }
}

void BlacklistManager::resetAttempts(const std::string& ip) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_clients.erase(ip);
}