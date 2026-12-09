#include <iostream>
#include <string>
#include <thread>
#include <csignal>
#include <unistd.h>
#include "Server.h"
#include "ProtocolSerializerValidator.h"

namespace {

int g_signalPipe[2] = {-1, -1};

// Async-signal-safe wakeup via self-pipe; signalWatcher invokes Server::stop().
void handleShutdownSignal(int /*signum*/) {
    if (g_signalPipe[1] != -1) {
        const char byte = 1;
        ssize_t ignored = write(g_signalPipe[1], &byte, sizeof(byte));
        (void)ignored;
    }
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <port> <mail-spool-directoryname>" << std::endl;
        return 1;
    }

    int port = 0;
    if (!ProtocolSerializerValidator::parsePort(argv[1], port)) {
        std::cerr << "Invalid port number (expected 1-65535)" << std::endl;
        return 1;
    }

    std::string spoolDir = argv[2];

    try {
        Server server(port, spoolDir);

        bool pipeReady = (pipe(g_signalPipe) == 0);
        std::thread signalWatcher;
        if (pipeReady) {
            struct sigaction sa{};
            sa.sa_handler = handleShutdownSignal;
            sigemptyset(&sa.sa_mask);
            sigaction(SIGINT, &sa, nullptr);
            sigaction(SIGTERM, &sa, nullptr);

            signalWatcher = std::thread([&server]() {
                char buf = 0;
                ssize_t n = read(g_signalPipe[0], &buf, sizeof(buf));
                (void)n;
                server.stop();
            });
        }

        server.start();

        if (pipeReady) {
            const char byte = 0;
            ssize_t ignored = write(g_signalPipe[1], &byte, sizeof(byte));
            (void)ignored;
            if (signalWatcher.joinable()) {
                signalWatcher.join();
            }
            close(g_signalPipe[0]);
            close(g_signalPipe[1]);
            g_signalPipe[0] = -1;
            g_signalPipe[1] = -1;
        }
    } catch (const std::exception& ex) {
        std::cerr << "Server error: " << ex.what() << std::endl;
        return 1;
    }

    return 0;
}
