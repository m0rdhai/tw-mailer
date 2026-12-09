#include <iostream>
#include <string>
#include "ClientSocket.h"
#include "ClientUI.h"
#include "ProtocolSerializerValidator.h"

int main(int argc, char* argv[]) {
    if (argc > 3) {
        std::cerr << "Usage: " << argv[0] << " [<ip> [<port>]]\n";
        return 1;
    }

    std::string ip = "127.0.0.1";
    int port = 6543;

    if (argc >= 2) {
        ip = argv[1];
    }
    if (argc >= 3) {
        if (!ProtocolSerializerValidator::parsePort(argv[2], port)) {
            std::cerr << "Ungültiger Port (erwartet 1-65535).\n";
            return 1;
        }
    }

    ClientSocket client;
    if (!client.connectToServer(ip, port)) {
        return 1;
    }

    ClientUI ui(client);
    ui.run();

    std::cout << "Programm beendet.\n";
    return 0;
}
