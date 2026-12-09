#ifndef MAIL_SPOOLER_H
#define MAIL_SPOOLER_H

#include <string>
#include <vector>
#include <filesystem>
#include <mutex>
#include <memory>
#include <unordered_map>

/**
 * Thread-safe, per-user file-based mailbox persistence under spoolDir_.
 */
class MailSpooler {
private:
    std::string spoolDir_;
    mutable std::mutex userMutexesLock_;
    mutable std::unordered_map<std::string, std::shared_ptr<std::mutex>> userMutexes_;

    std::shared_ptr<std::mutex> getUserMutex(const std::string& username) const;
    bool resolveUserDir(const std::string& username, std::filesystem::path& outPath) const;
    std::vector<std::filesystem::path> getSortedUserFiles(const std::string& username) const;

public:
    explicit MailSpooler(const std::string& spoolDir);
    const std::string& getSpoolDir() const;
    bool saveMessage(const std::string& sender, const std::string& receiver, const std::string& subject, const std::string& message) const;
    std::vector<std::string> listSubjects(const std::string& username) const;
    bool readMessage(const std::string& username, int messageNum, std::string& outSender, std::string& outReceiver, std::string& outSubject, std::string& outContent) const;
    bool deleteMessage(const std::string& username, int messageNum) const;
};

#endif // MAIL_SPOOLER_H
