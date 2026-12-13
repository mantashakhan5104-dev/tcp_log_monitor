// Simple test client for the multi-threaded TCP server.
// Connects, sends a series of messages with small random delays, and
// prints the server's responses. Run several instances at once to
// exercise concurrent connections.
//
// Usage: ./client [host] [port] [numMessages]

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cstring>
#include <iostream>
#include <random>
#include <thread>

int main(int argc, char* argv[]) {
    std::string host = argc > 1 ? argv[1] : "127.0.0.1";
    int port = argc > 2 ? std::atoi(argv[2]) : 5555;
    int numMessages = argc > 3 ? std::atoi(argv[3]) : 10;

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        std::cerr << "Failed to create socket\n";
        return 1;
    }

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(port);
    inet_pton(AF_INET, host.c_str(), &serverAddr.sin_addr);

    if (connect(sock, reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr)) < 0) {
        std::cerr << "Connect failed\n";
        return 1;
    }

    std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> delay(50, 250);

    char buffer[1024];
    for (int i = 0; i < numMessages; ++i) {
        std::string msg = "PING";
        send(sock, msg.c_str(), msg.size(), 0);

        ssize_t n = recv(sock, buffer, sizeof(buffer) - 1, 0);
        if (n <= 0) break;
        buffer[n] = '\0';
        std::cout << "Reply " << i << ": " << buffer;

        std::this_thread::sleep_for(std::chrono::milliseconds(delay(rng)));
    }

    close(sock);
    return 0;
}
