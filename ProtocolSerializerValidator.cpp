#include "ProtocolSerializerValidator.h"
#include <cctype>

bool ProtocolSerializerValidator::validateUsername(const std::string& username)
{
    if (username.empty() || username.length() > 8) return false;
    for (char character : username) 
    {
        if (!isalnum(character) || isupper(character)) return false;
    }
    return true;
}

bool ProtocolSerializerValidator::validateSubject(const std::string& subject)
{
    if (subject.empty() || subject.length() > 80) return false;
    return true;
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
    return "SEND\n" + receiver + "\n" + subject + "\n" + message + ".\n";
}