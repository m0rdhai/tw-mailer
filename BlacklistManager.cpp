#include "BlacklistManager.h"

BlacklistManager::BlacklistManager() = default;

BlacklistManager::~BlacklistManager() = default;

void BlacklistManager::pruneExpiredLocked(std::chrono::steady_clock::time_point now) {
    for (auto it = m_clients.begin(); it != m_clients.end();) {
        // Keep records with active in-flight attempts so finishAttempt() updates the same entry.
        if (it->second.blocked && now >= it->second.blockUntil && it->second.inFlightAttempts == 0) {
            it = m_clients.erase(it);
        } else {
            ++it;
        }
    }
}

void BlacklistManager::recordFailureLocked(ClientRecord& record, const std::chrono::steady_clock::time_point now) {
    if (record.blocked) {
        if (now < record.blockUntil) {
            return;
        }
        record.failedAttempts = 0;
        record.blocked = false;
        record.blockUntil = {};
    }

    record.failedAttempts++;
    if (record.failedAttempts >= MAX_FAILED_ATTEMPTS) {
        record.blocked = true;
        record.blockUntil = now + BLOCK_DURATION;
    }
}

bool BlacklistManager::isBlocked(const std::string& ip) {
    std::lock_guard<std::mutex> lock(m_mutex);
    const auto now = std::chrono::steady_clock::now();

    const auto it = m_clients.find(ip);
    if (it == m_clients.end()) {
        return false;
    }

    if (it->second.blocked) {
        if (now < it->second.blockUntil) {
            return true;
        }
        if (it->second.inFlightAttempts == 0) {
            m_clients.erase(it);
        } else {
            it->second.blocked = false;
            it->second.failedAttempts = 0;
            it->second.blockUntil = {};
        }
    }

    return false;
}

bool BlacklistManager::tryBeginAttempt(const std::string& ip) {
    std::lock_guard<std::mutex> lock(m_mutex);
    const auto now = std::chrono::steady_clock::now();
    pruneExpiredLocked(now);

    auto& record = m_clients[ip];
    if (record.blocked) {
        if (now < record.blockUntil) {
            return false;
        }
        record.failedAttempts = 0;
        record.blocked = false;
        record.blockUntil = {};
    }

    // Prevent concurrent brute-force requests from exceeding MAX_FAILED_ATTEMPTS in flight.
    if (record.failedAttempts + record.inFlightAttempts >= MAX_FAILED_ATTEMPTS) {
        return false;
    }

    record.inFlightAttempts++;
    return true;
}

void BlacklistManager::finishAttempt(const std::string& ip, const bool success) {
    std::lock_guard<std::mutex> lock(m_mutex);
    const auto now = std::chrono::steady_clock::now();

    auto it = m_clients.find(ip);
    if (it == m_clients.end()) {
        if (!success) {
            recordFailureLocked(m_clients[ip], now);
        }
        return;
    }

    if (it->second.inFlightAttempts > 0) {
        it->second.inFlightAttempts--;
    }

    if (success) {
        if (it->second.inFlightAttempts == 0) {
            m_clients.erase(it);
        } else {
            it->second.failedAttempts = 0;
            it->second.blocked = false;
            it->second.blockUntil = {};
        }
        return;
    }

    recordFailureLocked(it->second, now);
}

void BlacklistManager::recordFailedAttempt(const std::string& ip) {
    std::lock_guard<std::mutex> lock(m_mutex);
    const auto now = std::chrono::steady_clock::now();
    pruneExpiredLocked(now);
    recordFailureLocked(m_clients[ip], now);
}

void BlacklistManager::resetAttempts(const std::string& ip) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_clients.erase(ip);
}
