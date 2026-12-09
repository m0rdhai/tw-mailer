#ifndef MAIL_SPOOLER_H
#define MAIL_SPOOLER_H

#include <string>
#include <vector>
#include <filesystem>
#include <mutex>

class MailSpooler {
private:
    std::string spoolDir_;
    mutable std::mutex spoolMutex_;

    std::filesystem::path getUserDir(const std::string& username) const;
    std::vector<std::filesystem::path> getSortedUserFiles(const std::string& username) const;

public:
    explicit MailSpooler(const std::string& spoolDir);
    bool saveMessage(const std::string& sender, const std::string& receiver, const std::string& subject, const std::string& message) const;
    std::vector<std::string> listSubjects(const std::string& username) const;
    bool readMessage(const std::string& username, int messageNum, std::string& outSender, std::string& outReceiver, std::string& outSubject, std::string& outContent) const;
    bool deleteMessage(const std::string& username, int messageNum) const;
};

#endif // MAIL_SPOOLER_H