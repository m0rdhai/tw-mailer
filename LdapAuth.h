#ifndef LDAP_AUTH_H
#define LDAP_AUTH_H

#include <string>

/**
 * Authenticates users against an LDAP directory via bind.
 */
class LdapAuth {
public:
    LdapAuth(const std::string& host = "ldap.technikum-wien.at", int port = 389, bool useStartTls = false);
    ~LdapAuth();
    bool authenticate(const std::string& username, const std::string& password, std::string* outError = nullptr) const;

private:
    static std::string escapeDnValue(const std::string& value);

    std::string m_host;
    int m_port;
    bool m_useStartTls;
};

#endif // LDAP_AUTH_H
