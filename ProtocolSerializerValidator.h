#ifndef PROTOCOL_SERIALIZER_VALIDATOR_H
#define PROTOCOL_SERIALIZER_VALIDATOR_H

#include <string>

class ProtocolSerializerValidator {
public:
    static bool validateUsername(const std::string& username);
    static bool validateSubject(const std::string &subject);

    static std::string serializeLogin(const std::string &username, const std::string &password);
    static std::string serializeQuit();
    static std::string serializeList();
    static std::string serializeRead(const std::string& messageNumber);
    static std::string serializeDel(const std::string& messageNumber);
    static std::string serializeSend(const std::string& receiver, const std::string& subject, const std::string& message);
};

#endif // PROTOCOL_SERIALIZER_VALIDATOR_H