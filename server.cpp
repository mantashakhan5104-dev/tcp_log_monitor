// Multi-threaded TCP Server + Log Monitor
//
// Accepts multiple concurrent client connections, handles each on its own
// thread, protects shared state (active-connection count, log file) with a
// mutex, measures per-request latency, and occasionally simulates a
// malformed-request error so the log monitor has real anomalies to catch.
//
// Build: see ../Makefile ("make server")
// Run:   ./server [port]         (default port 5555)

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstring>
#include <iostream>
#include <mutex>
#include <thread>
#include <random>

#include "logger.hpp"

namespace {

std::atomic<int> g_activeConnections{0};
std::mutex g_consoleMutex;

void logConsole(const std::string& msg) {
    std::lock_guard<std::mutex> lock(g_consoleMutex);
    std::cout << msg << std::endl;
}

// Handles a single client connection on its own thread.
void handleClient(int clientFd, std::string clientAddr, Logger& logger) {
    std::string clientId = clientAddr;
    g_activeConnections++;
    logger.log(clientId, "CONNECT", "active=" + std::to_string(g_activeConnections.load()));
    logConsole("[+] Client connected: " + clientAddr +
               " (active=" + std::to_string(g_activeConnections.load()) + ")");

    std::mt19937 rng(std::hash<std::string>{}(clientAddr) ^
                      std::chrono::steady_clock::now().time_since_epoch().count());
    std::uniform_int_distribution<int> errorRoll(1, 100);

    char buffer[1024];
    while (true) {
        auto start = std::chrono::steady_clock::now();

        ssize_t bytesRead = recv(clientFd, buffer, sizeof(buffer) - 1, 0);
        if (bytesRead <= 0) {
            break;  // client closed connection or error
        }
        buffer[bytesRead] = '\0';
        std::string request(buffer);
        // strip trailing newline if present
        while (!request.empty() && (request.back() == '\n' || request.back() == '\r'))
            request.pop_back();

        // Simulate an occasional malformed/oversized request (~7% of the
        // time) so the log monitor has real ERROR events and latency
        // spikes to detect, the way flaky upstream feeds behave in
        // production.
        bool simulateError = errorRoll(rng) <= 7;
        std::string response;

        if (simulateError) {
            std::this_thread::sleep_for(std::chrono::milliseconds(150 + errorRoll(rng) * 3));
            response = "ERROR malformed_request";
        } else if (request == "PING") {
            response = "PONG";
        } else {
            response = "ACK " + request;
        }

        auto end = std::chrono::steady_clock::now();
        long latencyMs = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

        if (simulateError) {
            logger.log(clientId, "ERROR", "request=" + request, latencyMs);
        } else {
            logger.log(clientId, "REQUEST", "request=" + request + " response=" + response, latencyMs);
        }

        response += "\n";
        send(clientFd, response.c_str(), response.size(), 0);
    }

    close(clientFd);
    g_activeConnections--;
    logger.log(clientId, "DISCONNECT", "active=" + std::to_string(g_activeConnections.load()));
    logConsole("[-] Client disconnected: " + clientAddr +
               " (active=" + std::to_string(g_activeConnections.load()) + ")");
}

}  // namespace

int main(int argc, char* argv[]) {
    int port = 5555;
    if (argc > 1) port = std::atoi(argv[1]);

    Logger logger("logs/server.log");

    int serverFd = socket(AF_INET, SOCK_STREAM, 0);
    if (serverFd < 0) {
        std::cerr << "Failed to create socket\n";
        return 1;
    }

    int opt = 1;
    setsockopt(serverFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(port);

    if (bind(serverFd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0) {
        std::cerr << "Bind failed on port " << port << "\n";
        return 1;
    }

    if (listen(serverFd, 16) < 0) {
        std::cerr << "Listen failed\n";
        return 1;
    }

    std::cout << "TCP log-monitored server listening on port " << port << "...\n";
    std::cout << "Logs -> logs/server.log\n";

    while (true) {
        sockaddr_in clientAddress{};
        socklen_t clientLen = sizeof(clientAddress);
        int clientFd = accept(serverFd, reinterpret_cast<sockaddr*>(&clientAddress), &clientLen);
        if (clientFd < 0) continue;

        char ipStr[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &clientAddress.sin_addr, ipStr, INET_ADDRSTRLEN);
        std::string clientAddr = std::string(ipStr) + ":" + std::to_string(ntohs(clientAddress.sin_port));

        std::thread(handleClient, clientFd, clientAddr, std::ref(logger)).detach();
    }

    close(serverFd);
    return 0;
}
