#ifndef LDAP_AUTH_H
#define LDAP_AUTH_H

#include <string>

class LdapAuth {
public:
    LdapAuth(const std::string& host = "ldap.technikum-wien.at", int port = 389);
    ~LdapAuth();
    bool authenticate(const std::string& username, const std::string& password) const;

private:
    std::string m_host;
    int m_port;
};

#endif // LDAP_AUTH_H