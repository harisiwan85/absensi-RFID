#pragma once

#include <mutex>
#include <string>
#include <vector>

struct LogEntry {
    std::string ts;
    std::string level;
    std::string message;
};

class Logger {
public:
    void init(const std::string& file_path);
    void add(const std::string& level, const std::string& message);
    void info(const std::string& message) { add("INFO", message); }
    void ok(const std::string& message) { add("OK", message); }
    void warn(const std::string& message) { add("WARN", message); }
    void error(const std::string& message) { add("ERR", message); }
    std::vector<LogEntry> entries() const;
    void clear();

private:
    mutable std::mutex mtx_;
    std::vector<LogEntry> entries_;
    std::string file_path_;
    size_t max_entries_ = 600;
};
