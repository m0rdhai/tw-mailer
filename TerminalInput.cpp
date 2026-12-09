#include "TerminalInput.h"
#include <iostream>
#include <termios.h>
#include <unistd.h>

namespace {

class TermiosEchoGuard {
public:
    TermiosEchoGuard() : active_(false) {
        if (isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &oldt_) == 0) {
            termios newt = oldt_;
            newt.c_lflag &= ~ECHO;
            if (tcsetattr(STDIN_FILENO, TCSANOW, &newt) == 0) {
                active_ = true;
            }
        }
    }

    ~TermiosEchoGuard() {
        if (active_) {
            tcsetattr(STDIN_FILENO, TCSANOW, &oldt_);
        }
    }

    TermiosEchoGuard(const TermiosEchoGuard&) = delete;
    TermiosEchoGuard& operator=(const TermiosEchoGuard&) = delete;

private:
    termios oldt_{};
    bool active_;
};

} // namespace

std::string TerminalInput::readHiddenPassword(const std::string& prompt) {
    std::cout << prompt << std::flush;
    std::string password;

    {
        TermiosEchoGuard guard;
        if (!std::getline(std::cin, password)) {
            password.clear();
        }
    }

    std::cout << std::endl;
    return password;
}
