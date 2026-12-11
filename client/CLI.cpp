#include "CLI.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <readline/history.h>
#include <readline/readline.h>

static bool lineReady = false;
static std::string latestInput = "";

// readline callback: called when a full line is ready (or on Ctrl+D)
static void handleLine(char* line) {
    if (!line) {
        latestInput = "exit";  // treat Ctrl+D as exit
        lineReady = true;
        return;
    }
    latestInput = std::string(line);
    if (!latestInput.empty()) {
        add_history(latestInput.c_str());  // Up/Down navigation
    }
    free(line);
    lineReady = true;
}

// Trim whitespace from both ends
static std::string trim(const std::string& s) {
    size_t start = s.find_first_not_of(" \t\n\r\f\v");
    if (start == std::string::npos) return "";
    size_t end = s.find_last_not_of(" \t\n\r\f\v");
    return s.substr(start, end - start + 1);
}

void printHelp() {
    std::cout << "my_redis_cli 1.0.0\n"
              << "Usage: \n"
              << "      With arguments:            ./my_redis_cli -h <host> -p <port>\n"
              << "      Default Host (127.0.0.1):  ./my_redis_cli -p <port>\n"
              << "      Default Port (6379):       ./my_redis_cli -h <host>\n"
              << "      One-shot execution:        ./my_redis_cli <command> [arguments]\n"
              << "\n"
              << "Interactive Mode (REPL):\n"
              << "      ./my_redis_cli\n"
              << "      Type Redis commands directly.\n"
              << "\n"
              << "To get help about Redis commands type:\n"
              << "      \"help\" to display this help message\n"
              << "      \"quit\" to exit\n"
              << "\n"
              << "Examples:\n"
              << "      ./my_redis_cli PING\n"
              << "      ./my_redis_cli SET mykey \"Hello World\"\n"
              << "      ./my_redis_cli GET mykey\n"
              << "\n"
              << "To set my_redis_cli preferences:\n"
              << "      \":set hints\" enable online hints\n"
              << "      \":set nohints\" disable online hints\n"
              << "Set your preferences in ~/.myredisclirc\n"
              << std::endl;
}

CLI::CLI(const std::string& host, int port)
    : host(host), port(port), redisClient(host, port) {}

void CLI::run(const std::vector<std::string>& commandArgs) {
    bool readlineActive = false;

    if (!redisClient.connectToServer()) {
        return;
    }

    // One-shot mode: run the command, print the response, and exit
    if (!commandArgs.empty()) {
        executeCommand(commandArgs);
        redisClient.disconnect();
        return;
    }

    std::cout << "Connected to Redis at " << host << ":" << port << "\n";

    const std::string prompt = host + ":" + std::to_string(port) + "> ";
    int sockfd = redisClient.getSocketFD();

    // Poll both the terminal and the Redis socket
    struct pollfd fds[2];
    fds[0].fd = STDIN_FILENO;
    fds[0].events = POLLIN;
    fds[1].fd = sockfd;
    fds[1].events = POLLIN;

    while (true) {
        // Install the readline handler only when it is not already active.
        // (Installing it on every loop iteration reprints the prompt on every keystroke.)
        if (!readlineActive) {
            rl_callback_handler_install(prompt.c_str(), handleLine);
            readlineActive = true;
        }

        int ret = poll(fds, 2, -1);  // block until input or socket activity
        if (ret < 0) {
            perror("(Error) Poll failed");
            break;
        }

        // Connection lost
        if (fds[1].revents & (POLLHUP | POLLERR)) {
            std::cout << "\nRedis connection lost. Exiting...\n";
            break;
        }

        // Socket readable while idle: either the server closed, or unsolicited data arrived
        if (fds[1].revents & POLLIN) {
            char buffer[4096];
            ssize_t bytes = recv(sockfd, buffer, sizeof(buffer), MSG_DONTWAIT);
            if (bytes == 0) {
                std::cout << "\nRedis server closed the connection. Exiting...\n" << std::endl;
                break;
            }
            // bytes > 0: stray data (e.g. leftover reply after leaving subscribe mode).
            // It is discarded so poll() does not spin on a readable socket.
        }

        // Terminal input
        if (fds[0].revents & POLLIN) {
            rl_callback_read_char();
        }

        if (lineReady) {
            // readline removes its handler itself once a line is accepted
            readlineActive = false;
            lineReady = false;

            std::string line = trim(latestInput);

            if (line.empty()) continue;

            if (line == "quit" || line == "exit") {
                std::cout << "Goodbye.\n";
                break;
            }

            if (line == "help") {
                printHelp();
                continue;
            }

            // Split command into tokens
            std::vector<std::string> args = CommandHandler::splitArgs(line);
            if (args.empty()) continue;

            std::string firstCmd = args[0];
            std::transform(firstCmd.begin(), firstCmd.end(), firstCmd.begin(),
                           [](unsigned char c) { return std::toupper(c); });

            // Subscription mode
            if (firstCmd == "SUBSCRIBE") {
                handleSubscription(args);  // installs and removes its own handler
                readlineActive = false;    // top of the loop reinstalls the normal prompt
                continue;
            }

            std::string command = CommandHandler::buildRESPcommand(args);
            if (!redisClient.sendCommand(command)) {
                std::cerr << "(Error) Failed to send command.\n";
                break;
            }

            // Parse and print response
            try {
                std::string response = ResponseParser::parseResponse(redisClient.getSocketFD());
                std::cout << response << "\n";
            } catch (const std::exception& e) {
                std::cerr << "(Error) Failed to parse response: " << e.what() << "\n";
                std::cerr << "Redis server might have disconnected.\n";
                break;
            } catch (...) {
                std::cerr << "(Error) Unknown error during response parsing.\n";
                break;
            }
        }
    }

    rl_callback_handler_remove();
    redisClient.disconnect();
}

void CLI::executeCommand(const std::vector<std::string>& args) {
    if (args.empty()) return;

    std::string command = CommandHandler::buildRESPcommand(args);
    if (!redisClient.sendCommand(command)) {
        std::cerr << "(Error) Failed to send command.\n";
        return;
    }

    // Parse and print response
    try {
        std::string response = ResponseParser::parseResponse(redisClient.getSocketFD());
        std::cout << response << "\n";
    } catch (const std::exception& e) {
        std::cerr << "(Error) Failed to parse response: " << e.what() << "\n";
        std::cerr << "Redis server might have disconnected.\n";
    } catch (...) {
        std::cerr << "(Error) Unknown error during response parsing.\n";
    }
}

// Handles subscription mode
void CLI::handleSubscription(const std::vector<std::string>& args) {
    std::string command = CommandHandler::buildRESPcommand(args);
    if (!redisClient.sendCommand(command)) {
        std::cerr << "(Error) Failed to send SUBSCRIBE command.\n";
        return;
    }

    std::cout << "(Subscribed) Type 'exit'/'quit' to quit subscription mode.\n";

    int sockfd = redisClient.getSocketFD();

    struct pollfd fds[2];
    fds[0].fd = STDIN_FILENO;  // user input
    fds[0].events = POLLIN;
    fds[1].fd = sockfd;        // Redis socket
    fds[1].events = POLLIN;

    // Install the readline handler ONCE (empty prompt in subscription mode)
    rl_callback_handler_install("", handleLine);
    bool handlerActive = true;

    bool inSubscription = true;
    while (inSubscription) {
        if (!handlerActive) {
            rl_callback_handler_install("", handleLine);
            handlerActive = true;
        }

        int ret = poll(fds, 2, 100);  // 100 ms timeout

        if (ret < 0) {
            perror("(Error) Poll failed");
            break;
        }

        // Redis connection lost
        if (fds[1].revents & (POLLHUP | POLLERR)) {
            std::cout << "\nRedis connection lost. Exiting...\n";
            rl_callback_handler_remove();
            exit(1);
        }

        if (fds[1].revents & POLLIN) {
            // Check if the server closed the socket
            char buffer[1];
            ssize_t bytes = recv(sockfd, buffer, sizeof(buffer), MSG_PEEK);
            if (bytes == 0) {
                std::cout << "\nRedis server closed the connection. Exiting...\n";
                rl_callback_handler_remove();
                exit(1);
            }

            try {
                std::string message = ResponseParser::parseResponse(sockfd);
                std::cout << message << std::endl;
            } catch (const std::exception& e) {
                std::cerr << "(Error) Failed to parse pub/sub message: " << e.what() << "\n";
                rl_callback_handler_remove();
                exit(1);
            }
        }

        // Terminal input
        if (fds[0].revents & POLLIN) {
            rl_callback_read_char();
        }

        // A full line is available
        if (lineReady) {
            handlerActive = false;  // readline removed its handler for this line
            lineReady = false;

            std::string input = trim(latestInput);

            if (input == "exit" || input == "quit") {
                std::vector<std::string> unsubCmd = {"UNSUBSCRIBE"};
                std::string unsubCommand = CommandHandler::buildRESPcommand(unsubCmd);
                redisClient.sendCommand(unsubCommand);
                inSubscription = false;
            } else if (!input.empty()) {
                std::cout << "(Info) Type 'exit'/'quit' to leave subscription mode.\n";
            }
        }
    }

    if (handlerActive) {
        rl_callback_handler_remove();
    }
    std::cout << "(Exited subscription mode)\n";
}