#pragma once
#include <string>
#include <mutex>
#include <fstream>
#include <chrono>
#include <iomanip>
#include <sstream>

// Thread-safe logger shared by all client-handling threads.
// This is the piece that maps directly to "observability / diagnostic
// tooling" in a production-support role: every connection event, request,
// error, and latency measurement flows through one mutex-protected sink.
class Logger {
public:
    explicit Logger(const std::string& path) : out_(path, std::ios::app) {}

    // event examples: CONNECT, DISCONNECT, REQUEST, RESPONSE, ERROR
    void log(const std::string& clientId, const std::string& event,
              const std::string& detail, long latencyMs = -1) {
        std::lock_guard<std::mutex> lock(mutex_);
        out_ << nowIso() << "," << clientId << "," << event << ","
             << detail << "," << (latencyMs >= 0 ? std::to_string(latencyMs) : "")
             << "\n";
        out_.flush();
    }

private:
    std::mutex mutex_;
    std::ofstream out_;

    static std::string nowIso() {
        using namespace std::chrono;
        auto now = system_clock::now();
        auto t = system_clock::to_time_t(now);
        auto ms = duration_cast<milliseconds>(now.time_since_epoch()) % 1000;
        std::ostringstream ss;
        ss << std::put_time(std::gmtime(&t), "%Y-%m-%dT%H:%M:%S");
        ss << "." << std::setfill('0') << std::setw(3) << ms.count() << "Z";
        return ss.str();
    }
};
