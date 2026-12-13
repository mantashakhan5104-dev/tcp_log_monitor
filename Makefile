CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2 -pthread

all: server client

server: src/server.cpp src/logger.hpp
	mkdir -p logs
	$(CXX) $(CXXFLAGS) src/server.cpp -o server

client: src/client.cpp
	$(CXX) $(CXXFLAGS) src/client.cpp -o client

clean:
	rm -f server client
	rm -rf logs/*.log

.PHONY: all clean
