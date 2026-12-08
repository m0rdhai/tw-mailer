#ifndef TERMINALINPUT_H
#define TERMINALINPUT_H

#include <string>

class TerminalInput {
public:
    static std::string readHiddenPassword(const std::string& prompt);
};

#endif // TERMINALINPUT_H