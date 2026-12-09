#include "LdapAuth.h"
#include "ProtocolSerializerValidator.h"
#include <ldap.h>
#include <sstream>
#include <sys/time.h>

LdapAuth::LdapAuth(const std::string& host, int port, bool useStartTls)
    : m_host(host), m_port(port), m_useStartTls(useStartTls) {}

LdapAuth::~LdapAuth() = default;

std::string LdapAuth::escapeDnValue(const std::string& value) {
    std::string escaped;
    escaped.reserve(value.size() * 2);
    for (size_t i = 0; i < value.size(); ++i) {
        auto ch = static_cast<unsigned char>(value[i]);
        bool isEdgeSpace = (ch == ' ' && (i == 0 || i + 1 == value.size()));
        bool isLeadingHash = (ch == '#' && i == 0);
        bool isSpecial = (ch == ',' || ch == '+' || ch == '"' || ch == '\\' ||
                          ch == '<' || ch == '>' || ch == ';' || ch == '=');
        if (isEdgeSpace || isLeadingHash || isSpecial) {
            escaped.push_back('\\');
        }
        escaped.push_back(static_cast<char>(ch));
    }
    return escaped;
}

bool LdapAuth::authenticate(const std::string& username, const std::string& password, std::string* outError) const {
    auto setError = [outError](const std::string& msg) {
        if (outError) {
            *outError = msg;
        }
    };

    if (!ProtocolSerializerValidator::validateUsername(username) ||
        password.empty() ||
        password.find('\0') != std::string::npos) {
        setError("Invalid username or empty/malformed password");
        return false;
    }

    LDAP* ld = nullptr;
    std::ostringstream uriStream;
    const char* scheme = (m_port == 636) ? "ldaps://" : "ldap://";
    uriStream << scheme << m_host << ":" << m_port;
    std::string uri = uriStream.str();

    int rc = ldap_initialize(&ld, uri.c_str());
    if (rc != LDAP_SUCCESS || ld == nullptr) {
        setError(std::string("LDAP initialization failed: ") + ldap_err2string(rc));
        return false;
    }

    int version = LDAP_VERSION3;
    rc = ldap_set_option(ld, LDAP_OPT_PROTOCOL_VERSION, &version);
    if (rc != LDAP_SUCCESS) {
        setError(std::string("Setting LDAP v3 failed: ") + ldap_err2string(rc));
        ldap_unbind_ext_s(ld, nullptr, nullptr);
        return false;
    }

    struct timeval timeout{5, 0};
    ldap_set_option(ld, LDAP_OPT_NETWORK_TIMEOUT, &timeout);
    ldap_set_option(ld, LDAP_OPT_TIMEOUT, &timeout);

    if (m_useStartTls && m_port != 636) {
        rc = ldap_start_tls_s(ld, nullptr, nullptr);
        if (rc != LDAP_SUCCESS) {
            setError(std::string("LDAP StartTLS failed: ") + ldap_err2string(rc));
            ldap_unbind_ext_s(ld, nullptr, nullptr);
            return false;
        }
    }

    std::string dn = "uid=" + escapeDnValue(username) + ",ou=People,dc=technikum-wien,dc=at";

    struct berval cred{};
    cred.bv_val = const_cast<char*>(password.c_str());
    cred.bv_len = password.length();

    rc = ldap_sasl_bind_s(ld, dn.c_str(), LDAP_SASL_SIMPLE, &cred, nullptr, nullptr, nullptr);
    if (rc != LDAP_SUCCESS) {
        setError(std::string("LDAP bind failed (") + dn + "): " + ldap_err2string(rc));
    }

    ldap_unbind_ext_s(ld, nullptr, nullptr);
    return rc == LDAP_SUCCESS;
}
