#include "TerminalInput.h"
#include <iostream>
#include <termios.h>
#include <unistd.h>

std::string TerminalInput::readHiddenPassword(const std::string& prompt) {
    std::cout << prompt;
    std::string password;
    
    termios oldt{};
    tcgetattr(STDIN_FILENO, &oldt);
    
    termios newt = oldt;
    newt.c_lflag &= ~ECHO;
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);

    std::getline(std::cin, password);

    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    std::cout << std::endl;
    
    return password;
}