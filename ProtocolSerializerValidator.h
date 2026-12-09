#ifndef PROTOCOL_SERIALIZER_VALIDATOR_H
#define PROTOCOL_SERIALIZER_VALIDATOR_H

#include <string>

class ProtocolSerializerValidator {
public:
    static bool validateUsername(std::string username);
    static bool validateSubject(std::string subject);

    std::string serializeLogin(std::string username, std::string password);
    std::string serializeQuit();
    std::string serializeList();
    std::string serializeRead(std::string messageNumber);
    std::string serializeDel(std::string messageNumber);
    std::string serializeSend(std::string receiver, std::string subject, std::string message);
};

#endif // PROTOCOL_SERIALIZER_VALIDATOR_H