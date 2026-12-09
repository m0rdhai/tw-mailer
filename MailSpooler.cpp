#include "MailSpooler.h"
#include "ProtocolSerializerValidator.h"
#include <fstream>
#include <algorithm>
#include <utility>

MailSpooler::MailSpooler(const std::string& spoolDir) : spoolDir_(spoolDir) {
    if (!std::filesystem::exists(spoolDir_)) {
        std::filesystem::create_directories(spoolDir_);
    } else if (!std::filesystem::is_directory(spoolDir_)) {
        throw std::runtime_error("Spool path exists and is not a directory: " + spoolDir_);
    }
}

const std::string& MailSpooler::getSpoolDir() const {
    return spoolDir_;
}

std::shared_ptr<std::mutex> MailSpooler::getUserMutex(const std::string& username) const {
    std::lock_guard<std::mutex> lock(userMutexesLock_);
    auto& mtx = userMutexes_[username];
    if (!mtx) {
        mtx = std::make_shared<std::mutex>();
    }
    return mtx;
}

bool MailSpooler::resolveUserDir(const std::string& username, std::filesystem::path& outPath) const {
    if (!ProtocolSerializerValidator::validateUsername(username)) {
        return false;
    }
    std::filesystem::path base = std::filesystem::path(spoolDir_).lexically_normal();
    std::filesystem::path candidate = (base / username).lexically_normal();
    if (candidate.parent_path() != base || candidate.filename() != username) {
        return false;
    }
    outPath = std::move(candidate);
    return true;
}

std::vector<std::filesystem::path> MailSpooler::getSortedUserFiles(const std::string& username) const {
    std::vector<std::pair<int, std::filesystem::path>> indexedFiles;
    std::filesystem::path userPath;
    if (!resolveUserDir(username, userPath)) {
        return {};
    }

    if (!std::filesystem::exists(userPath) || !std::filesystem::is_directory(userPath)) {
        return {};
    }

    for (const auto& entry : std::filesystem::directory_iterator(userPath)) {
        if (!entry.is_regular_file()) {
            continue;
        }
        const std::filesystem::path& path = entry.path();
        if (path.extension() != ".txt") {
            continue;
        }
        int id = 0;
        if (ProtocolSerializerValidator::parsePositiveInt(path.stem().string(), id)) {
            indexedFiles.emplace_back(id, path);
        }
    }

    std::sort(indexedFiles.begin(), indexedFiles.end(),
              [](const auto& a, const auto& b) {
                  return a.first < b.first;
              });

    std::vector<std::filesystem::path> files;
    files.reserve(indexedFiles.size());
    for (auto& item : indexedFiles) {
        files.push_back(std::move(item.second));
    }
    return files;
}

bool MailSpooler::saveMessage(const std::string& sender, const std::string& receiver,
                              const std::string& subject, const std::string& message) const {
    if (!ProtocolSerializerValidator::validateUsername(sender) ||
        !ProtocolSerializerValidator::validateUsername(receiver) ||
        !ProtocolSerializerValidator::validateSubject(subject)) {
        return false;
    }

    auto userMtx = getUserMutex(receiver);
    std::lock_guard<std::mutex> lock(*userMtx);

    try {
        std::filesystem::path userPath;
        if (!resolveUserDir(receiver, userPath)) {
            return false;
        }
        if (!std::filesystem::exists(userPath)) {
            std::filesystem::create_directories(userPath);
        }

        int maxId = 0;
        for (const auto& entry : std::filesystem::directory_iterator(userPath)) {
            if (!entry.is_regular_file() || entry.path().extension() != ".txt") {
                continue;
            }
            int id = 0;
            if (ProtocolSerializerValidator::parsePositiveInt(entry.path().stem().string(), id)) {
                if (id > maxId) {
                    maxId = id;
                }
            }
        }

        const int nextId = maxId + 1;
        const std::filesystem::path tempPath = userPath / (".tmp_" + std::to_string(nextId) + ".txt");
        const std::filesystem::path filePath = userPath / (std::to_string(nextId) + ".txt");

        // Write to a dot-prefixed temp file and rename so readers never see partial files.
        {
            std::ofstream outFile(tempPath, std::ios::binary | std::ios::trunc);
            if (!outFile.is_open()) {
                return false;
            }
            outFile << sender << "\n" << receiver << "\n" << subject << "\n" << message;
            outFile.flush();
            if (!outFile.good()) {
                outFile.close();
                std::error_code ec;
                std::filesystem::remove(tempPath, ec);
                return false;
            }
            outFile.close();
            if (outFile.fail()) {
                std::error_code ec;
                std::filesystem::remove(tempPath, ec);
                return false;
            }
        }

        std::filesystem::rename(tempPath, filePath);
        return true;
    } catch (...) {
        return false;
    }
}

std::vector<std::string> MailSpooler::listSubjects(const std::string& username) const {
    if (!ProtocolSerializerValidator::validateUsername(username)) {
        return {};
    }

    auto userMtx = getUserMutex(username);
    std::lock_guard<std::mutex> lock(*userMtx);

    std::vector<std::string> subjects;
    try {
        std::vector<std::filesystem::path> files = getSortedUserFiles(username);
        subjects.reserve(files.size());

        for (const auto& file : files) {
            std::ifstream inFile(file);
            if (!inFile.is_open()) {
                continue;
            }
            std::string sender, receiver, subject;
            if (std::getline(inFile, sender) &&
                std::getline(inFile, receiver) &&
                std::getline(inFile, subject)) {
                subjects.push_back(subject);
            }
        }
    } catch (...) {
        return {};
    }
    return subjects;
}

bool MailSpooler::readMessage(const std::string& username, int messageNum,
                              std::string& outSender, std::string& outReceiver,
                              std::string& outSubject, std::string& outContent) const {
    if (!ProtocolSerializerValidator::validateUsername(username) || messageNum <= 0) {
        return false;
    }

    auto userMtx = getUserMutex(username);
    std::lock_guard<std::mutex> lock(*userMtx);

    try {
        std::vector<std::filesystem::path> files = getSortedUserFiles(username);
        if (messageNum > static_cast<int>(files.size())) {
            return false;
        }

        std::ifstream inFile(files[static_cast<size_t>(messageNum - 1)]);
        if (!inFile.is_open()) {
            return false;
        }

        if (!std::getline(inFile, outSender) ||
            !std::getline(inFile, outReceiver) ||
            !std::getline(inFile, outSubject)) {
            return false;
        }

        std::string line;
        outContent.clear();
        while (std::getline(inFile, line)) {
            outContent += line + "\n";
        }
        return !inFile.bad();
    } catch (...) {
        return false;
    }
}

bool MailSpooler::deleteMessage(const std::string& username, int messageNum) const {
    if (!ProtocolSerializerValidator::validateUsername(username) || messageNum <= 0) {
        return false;
    }

    auto userMtx = getUserMutex(username);
    std::lock_guard<std::mutex> lock(*userMtx);

    try {
        std::vector<std::filesystem::path> files = getSortedUserFiles(username);
        if (messageNum > static_cast<int>(files.size())) {
            return false;
        }

        return std::filesystem::remove(files[static_cast<size_t>(messageNum - 1)]);
    } catch (...) {
        return false;
    }
}
