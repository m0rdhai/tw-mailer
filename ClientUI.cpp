#include "ClientUI.h"
#include <iostream>
#include <string>
#include "TerminalInput.h"

ClientUI::ClientUI(ClientSocket& socket) : socket_(socket), isLoggedIn_(false) {}

void ClientUI::printMenu() const
{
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
    std::cout << "Wähle eine Option: ";
}

void ClientUI::run() 
{
    int choice = 0;

    do {
        printMenu();
        if (!(std::cin >> choice)) 
        {
            break;
        }
        std::cin.ignore();

        if (!isLoggedIn_) {
            if (choice == 1) {
                handleLogin();
            } else if (choice == 5) {
                socket_.sendData("QUIT\n");
                std::cout << "Auf Wiedersehen!\n";
                break;
            } else {
                std::cout << "Ungültige Auswahl. Bitte zuerst einloggen (Option 1)!\n";
            }
            continue;
        }

        std::string payload;
        bool validChoice = true;

        switch (choice) 
        {
            case 1: { 
                std::string receiver, subject, message, line;
                
                std::cout << "Empfänger (max. 8 Zeichen): ";
                std::getline(std::cin, receiver);
                
                std::cout << "Betreff (max. 80 Zeichen): ";
                std::getline(std::cin, subject);
                
                std::cout << "Nachrichtentext (Beenden mit einem einzelnen '.' in einer Zeile):\n";
                while (true) 
                {
                    std::getline(std::cin, line);
                    if (!line.empty() && line.back() == '\r') 
                    {
                        line.pop_back();
                    }
                    if (line == ".") 
                    {
                        break;
                    }
                    message += line + "\n";
                }

                payload = ProtocolSerializerValidator::serializeSend(receiver, subject, message);
                break;
            }
            case 2: 
            {
                payload = ProtocolSerializerValidator::serializeList();
                break;
            }
            case 3:
            { 
                std::string msgNum;
                std::cout << "Nachrichtennummer: ";
                std::getline(std::cin, msgNum);
                payload = ProtocolSerializerValidator::serializeRead(msgNum);
                break;
            }
            case 4:
            { 
                std::string msgNum;
                std::cout << "Nachrichtennummer zum Löschen: ";
                std::getline(std::cin, msgNum);
                payload = ProtocolSerializerValidator::serializeDel(msgNum);
                break;
            }
            case 5: 
            { 
                payload = ProtocolSerializerValidator::serializeQuit();
                break;
            }
            default:
                std::cout << "Ungültige Auswahl. Bitte wähle 1-5.\n";
                validChoice = false;
                continue;
        }

        if (!validChoice) continue;

        if (!socket_.sendData(payload)) 
        {
            std::cout << "Konnte Daten nicht senden.\n";
            break;
        }

        if (choice == 2) 
        {
            std::string countStr = socket_.readline();
            std::cout << "<< " << countStr << "\n";
            
            int count = 0;
            try {
                count = std::stoi(countStr);
            } catch (...) {
                count = 0;
            }

            for (int i = 0; i < count; ++i) 
            {
                std::string subject = socket_.readline();
                std::cout << "<< " << subject << "\n";
            }
        }
        else if (choice == 3) 
        {
            std::string response = socket_.readline();
            std::cout << "<< " << response << "\n";
    
            if (response.rfind("OK", 0) == 0) 
            {
                while (true) 
                {
                    std::string line = socket_.readline();
                    if (line.empty() || line == "." || line == ".\n") 
                    {
                        break;
                    }
                    std::cout << "<< " << line << "\n";
                }
            }
        }
        else 
        {
            std::string response;
            while (true) 
            {
                response = socket_.readline();
                if (response.empty() || response == ".\n" || response == ".") 
                {
                    break;
                }
                std::cout << "<< " << response << "\n";
                if (response.rfind("OK", 0) == 0 || response.rfind("ERR", 0) == 0) 
                {
                    break;
                }
            }
        }

        if (choice == 5) {
            break;
        }

    } 
    while (true);
}

void ClientUI::handleLogin() {
    std::string username;
    std::cout << "LDAP Username: ";
    std::getline(std::cin, username);

    std::string password = TerminalInput::readHiddenPassword("Passwort: ");

    std::string message = "LOGIN\n" + username + "\n" + password + "\n";
    socket_.sendData(message); 

    std::string response = socket_.readline();
    if (response.find("OK") != std::string::npos) {
        isLoggedIn_ = true;
        std::cout << "Login erfolgreich!" << std::endl;
    } else {
        std::cout << "Login fehlgeschlagen (ERR)." << std::endl;
    }
}