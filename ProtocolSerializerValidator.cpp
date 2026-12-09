#include "ProtocolSerializerValidator.h"
#include <limits>

namespace {

bool parseStrictDigits(const std::string& text, int minVal, int maxVal, int& outValue) {
    if (text.empty()) {
        return false;
    }
    long long acc = 0;
    for (unsigned char ch : text) {
        if (ch < '0' || ch > '9') {
            return false;
        }
        acc = acc * 10 + (ch - '0');
        if (acc > maxVal) {
            return false;
        }
    }
    if (acc < minVal) {
        return false;
    }
    outValue = static_cast<int>(acc);
    return true;
}

} // namespace

bool ProtocolSerializerValidator::validateUsername(const std::string& username) {
    if (username.empty() || username.length() > 8) {
        return false;
    }
    for (unsigned char ch : username) {
        bool isLowerAlpha = (ch >= 'a' && ch <= 'z');
        bool isDigit = (ch >= '0' && ch <= '9');
        if (!isLowerAlpha && !isDigit) {
            return false;
        }
    }
    return true;
}

bool ProtocolSerializerValidator::validateSubject(const std::string& subject) {
    if (subject.empty() || subject.length() > 80) {
        return false;
    }
    for (unsigned char ch : subject) {
        if (ch == '\n' || ch == '\r' || ch == '\0') {
            return false;
        }
    }
    return true;
}

bool ProtocolSerializerValidator::parsePositiveInt(const std::string& text, int& outValue) {
    return parseStrictDigits(text, 1, std::numeric_limits<int>::max(), outValue);
}

bool ProtocolSerializerValidator::parseNonNegativeInt(const std::string& text, int& outValue) {
    return parseStrictDigits(text, 0, std::numeric_limits<int>::max(), outValue);
}

bool ProtocolSerializerValidator::parsePort(const std::string& text, int& outPort) {
    return parseStrictDigits(text, 1, 65535, outPort);
}

std::string ProtocolSerializerValidator::serializeLogin(const std::string& username, const std::string& password) {
    return "LOGIN\n" + username + "\n" + password + "\n";
}

std::string ProtocolSerializerValidator::serializeQuit() {
    return "QUIT\n";
}

std::string ProtocolSerializerValidator::serializeList() {
    return "LIST\n";
}

std::string ProtocolSerializerValidator::serializeRead(const std::string& messageNumber) {
    return "READ\n" + messageNumber + "\n";
}

std::string ProtocolSerializerValidator::serializeDel(const std::string& messageNumber) {
    return "DEL\n" + messageNumber + "\n";
}

std::string ProtocolSerializerValidator::serializeSend(const std::string& receiver, const std::string& subject, const std::string& message) {
    std::string body = message;
    if (!body.empty() && body.back() != '\n') {
        body.push_back('\n');
    }
    return "SEND\n" + receiver + "\n" + subject + "\n" + body + ".\n";
}
