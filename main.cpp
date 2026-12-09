#include <iostream>
#include <string>
#include "ClientSocket.h"
#include "ClientUI.h"

int main(int argc, char* argv[])
{

    std::string ip = "127.0.0.1";
    int port = 6543; // Standard-Port aus der moodle ServerSample

    if (argc >= 2) 
    {
        ip = argv[1];
    }
    if (argc >= 3) 
    {
        port = std::stoi(argv[2]);
    }

    ClientSocket client;
    if (!client.connectToServer(ip, port))
    {
        return 1;
    }

    ClientUI ui(client);
    ui.run();

    std::cout << "Programm beendet.\n";
    return 0;
}
