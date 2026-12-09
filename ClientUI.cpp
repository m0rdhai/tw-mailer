#include "ClientUI.h"
#include "ProtocolSerializerValidator.h"
#include "TerminalInput.h"
#include <iostream>
#include <string>

ClientUI::ClientUI(ClientSocket& socket) : socket_(socket), isLoggedIn_(false) {}

void ClientUI::printMenu() const {
    std::cout << "\n=== TW-Mailer Pro Client ===" << std::endl;
    if (!isLoggedIn_) {
        std::cout << "(1) LOGIN\n";
        std::cout << "(5) QUIT\n";
    } else {
        std::cout << "(1) SEND\n";
        std::cout << "(2) LIST\n";
        std::cout << "(3) READ\n";
        std::cout << "(4) DEL\n";
        std::cout << "(5) QUIT\n";
    }
    std::cout << "Wähle eine Option: " << std::flush;
}

void ClientUI::run() {
    while (true) {
        printMenu();
        std::string choiceLine;
        if (!std::getline(std::cin, choiceLine)) {
            break;
        }

        int choice = 0;
        if (!ProtocolSerializerValidator::parsePositiveInt(choiceLine, choice)) {
            if (!isLoggedIn_) {
                std::cout << "Ungültige Auswahl. Bitte zuerst einloggen (Option 1) oder beenden (Option 5)!\n";
            } else {
                std::cout << "Ungültige Auswahl. Bitte wähle 1-5.\n";
            }
            continue;
        }

        if (!isLoggedIn_) {
            if (choice == 1) {
                if (!handleLogin()) {
                    break;
                }
            } else if (choice == 5) {
                socket_.sendData(ProtocolSerializerValidator::serializeQuit());
                std::cout << "Auf Wiedersehen!\n";
                break;
            } else {
                std::cout << "Ungültige Auswahl. Bitte zuerst einloggen (Option 1)!\n";
            }
            continue;
        }

        bool keepRunning = true;
        switch (choice) {
            case 1:
                keepRunning = handleSend();
                break;
            case 2:
                keepRunning = handleList();
                break;
            case 3:
                keepRunning = handleRead();
                break;
            case 4:
                keepRunning = handleDel();
                break;
            case 5:
                socket_.sendData(ProtocolSerializerValidator::serializeQuit());
                std::cout << "Auf Wiedersehen!\n";
                keepRunning = false;
                break;
            default:
                std::cout << "Ungültige Auswahl. Bitte wähle 1-5.\n";
                break;
        }

        if (!keepRunning) {
            break;
        }
    }
}

bool ClientUI::handleLogin() {
    std::string username;
    std::cout << "LDAP Username: " << std::flush;
    if (!std::getline(std::cin, username)) {
        return false;
    }

    if (!ProtocolSerializerValidator::validateUsername(username)) {
        std::cout << "Ungültiger Benutzername (nur Kleinbuchstaben/Ziffern, max. 8 Zeichen).\n";
        return true;
    }

    std::string password = TerminalInput::readHiddenPassword("Passwort: ");
    if (password.empty()) {
        std::cout << "Passwort darf nicht leer sein.\n";
        return true;
    }

    std::string message = ProtocolSerializerValidator::serializeLogin(username, password);
    if (!socket_.sendData(message)) {
        std::cout << "Verbindung zum Server verloren.\n";
        return false;
    }

    std::string response;
    if (!socket_.readline(response)) {
        std::cout << "Verbindung zum Server verloren.\n";
        return false;
    }

    if (response == "OK") {
        isLoggedIn_ = true;
        std::cout << "Login erfolgreich!" << std::endl;
    } else {
        std::cout << "Login fehlgeschlagen (ERR)." << std::endl;
    }
    return true;
}

bool ClientUI::handleSend() const {
    std::string receiver, subject, message, line;

    std::cout << "Empfänger (max. 8 Zeichen): " << std::flush;
    if (!std::getline(std::cin, receiver)) {
        return false;
    }
    if (!ProtocolSerializerValidator::validateUsername(receiver)) {
        std::cout << "Ungültiger Empfänger (nur Kleinbuchstaben/Ziffern, max. 8 Zeichen).\n";
        return true;
    }

    std::cout << "Betreff (max. 80 Zeichen): " << std::flush;
    if (!std::getline(std::cin, subject)) {
        return false;
    }
    if (!ProtocolSerializerValidator::validateSubject(subject)) {
        std::cout << "Ungültiger Betreff (1-80 Zeichen, keine Zeilenumbrüche).\n";
        return true;
    }

    std::cout << "Nachrichtentext (Beenden mit einem einzelnen '.' in einer Zeile):\n";
    while (true) {
        if (!std::getline(std::cin, line)) {
            std::cout << "\nEingabe abgebrochen (EOF).\n";
            return false;
        }
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line == ".") {
            break;
        }
        message += line + "\n";
    }

    std::string payload = ProtocolSerializerValidator::serializeSend(receiver, subject, message);
    if (!socket_.sendData(payload)) {
        std::cout << "Verbindung zum Server verloren.\n";
        return false;
    }

    std::string response;
    if (!socket_.readline(response)) {
        std::cout << "Verbindung zum Server verloren.\n";
        return false;
    }
    std::cout << "<< " << response << "\n";
    return true;
}

bool ClientUI::handleList() const {
    if (!socket_.sendData(ProtocolSerializerValidator::serializeList())) {
        std::cout << "Verbindung zum Server verloren.\n";
        return false;
    }

    std::string countStr;
    if (!socket_.readline(countStr)) {
        std::cout << "Verbindung zum Server verloren.\n";
        return false;
    }
    std::cout << "<< " << countStr << "\n";

    int count = 0;
    if (!ProtocolSerializerValidator::parseNonNegativeInt(countStr, count)) {
        return true;
    }

    for (int i = 0; i < count; ++i) {
        std::string subject;
        if (!socket_.readline(subject)) {
            std::cout << "Verbindung zum Server verloren.\n";
            return false;
        }
        std::cout << "<< " << subject << "\n";
    }
    return true;
}

bool ClientUI::handleRead() const {
    std::string msgNumStr;
    std::cout << "Nachrichtennummer: " << std::flush;
    if (!std::getline(std::cin, msgNumStr)) {
        return false;
    }

    int msgNum = 0;
    if (!ProtocolSerializerValidator::parsePositiveInt(msgNumStr, msgNum)) {
        std::cout << "Ungültige Nachrichtennummer.\n";
        return true;
    }

    if (!socket_.sendData(ProtocolSerializerValidator::serializeRead(msgNumStr))) {
        std::cout << "Verbindung zum Server verloren.\n";
        return false;
    }

    std::string response;
    if (!socket_.readline(response)) {
        std::cout << "Verbindung zum Server verloren.\n";
        return false;
    }
    std::cout << "<< " << response << "\n";

    if (response == "OK") {
        while (true) {
            std::string line;
            if (!socket_.readline(line)) {
                std::cout << "Verbindung zum Server verloren.\n";
                return false;
            }
            if (line == ".") {
                break;
            }
            std::cout << "<< " << line << "\n";
        }
    }
    return true;
}

bool ClientUI::handleDel() const {
    std::string msgNumStr;
    std::cout << "Nachrichtennummer zum Löschen: " << std::flush;
    if (!std::getline(std::cin, msgNumStr)) {
        return false;
    }

    int msgNum = 0;
    if (!ProtocolSerializerValidator::parsePositiveInt(msgNumStr, msgNum)) {
        std::cout << "Ungültige Nachrichtennummer.\n";
        return true;
    }

    if (!socket_.sendData(ProtocolSerializerValidator::serializeDel(msgNumStr))) {
        std::cout << "Verbindung zum Server verloren.\n";
        return false;
    }

    std::string response;
    if (!socket_.readline(response)) {
        std::cout << "Verbindung zum Server verloren.\n";
        return false;
    }
    std::cout << "<< " << response << "\n";
    return true;
}
