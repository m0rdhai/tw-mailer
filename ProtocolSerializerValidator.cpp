#include "ProtocolSerializerValidator.h"
#include <algorithm>
#include <cctype>

bool ProtocolSerializerValidator::validateUsername(std::string username) 
{
    if (username.empty() || username.length() > 8) return false;
    for (char character : username) 
    {
        if (!isalnum(character) || isupper(character)) return false;
    }
    return true;
}

bool ProtocolSerializerValidator::validateSubject(std::string subject) 
{
    if (subject.empty() || subject.length() > 80) return false;
    return true;
}

std::string ProtocolSerializerValidator::serializeLogin(std::string username, std::string password) {
    return "LOGIN\n" + username + "\n" + password + "\n";
}

std::string ProtocolSerializerValidator::serializeQuit() {
    return "QUIT\n";
}

std::string ProtocolSerializerValidator::serializeList() {
    return "LIST\n";
}

std::string ProtocolSerializerValidator::serializeRead(std::string messageNumber) {
    return "READ\n" + messageNumber + "\n";
}

std::string ProtocolSerializerValidator::serializeDel(std::string messageNumber) {
    return "DEL\n" + messageNumber + "\n";
}

std::string ProtocolSerializerValidator::serializeSend(std::string receiver, std::string subject, std::string message) {
    return "SEND\n" + receiver + "\n" + subject + "\n" + message + ".\n";
}