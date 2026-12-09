#include "LdapAuth.h"
#include <ldap.h>
#include <iostream>
#include <sstream>

LdapAuth::LdapAuth(const std::string& host, int port)
    : m_host(host), m_port(port) {}

LdapAuth::~LdapAuth() = default;

bool LdapAuth::authenticate(const std::string& username, const std::string& password) const {
    if (username.empty() || password.empty()) {
        return false;
    }

    LDAP* ld = nullptr;
    std::stringstream uriStream;
    uriStream << "ldap://" << m_host << ":" << m_port;
    std::string uri = uriStream.str();

    int rc = ldap_initialize(&ld, uri.c_str());
    if (rc != LDAP_SUCCESS) {
        std::cerr << "LDAP Initialization failed: " << ldap_err2string(rc) << std::endl;
        return false;
    }

    int version = LDAP_VERSION3;
    rc = ldap_set_option(ld, LDAP_OPT_PROTOCOL_VERSION, &version);
    if (rc != LDAP_SUCCESS) {
        std::cerr << "Setting LDAP Protocol Version 3 failed: " << ldap_err2string(rc) << std::endl;
        ldap_unbind_ext_s(ld, nullptr, nullptr);
        return false;
    }

   
   std::string dn = "uid=" + username + ",ou=People,dc=technikum-wien,dc=at";

    struct berval cred{};
    cred.bv_val = const_cast<char *>(password.c_str());
    cred.bv_len = password.length();

    rc = ldap_sasl_bind_s(ld, dn.c_str(), LDAP_SASL_SIMPLE, &cred, nullptr, nullptr, nullptr);

    if (rc != LDAP_SUCCESS) 
    {
        std::cerr << "LDAP bind failed (" << dn << "): " << ldap_err2string(rc) << std::endl;
    }

    bool success = (rc == LDAP_SUCCESS);

    ldap_unbind_ext_s(ld, nullptr, nullptr);

    return success;
}
