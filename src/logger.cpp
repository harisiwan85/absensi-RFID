#include "logger.hpp"

#include "util.hpp"

#include <fstream>
#include <sstream>

void Logger::init(const std::string& file_path) {
    std::lock_guard<std::mutex> lk(mtx_);
    file_path_ = file_path;
    entries_.clear();
    std::ifstream f(file_path_);
    if (f) {
        std::string line;
        std::vector<LogEntry> loaded;
        while (std::getline(f, line)) {
            if (line.empty()) continue;
            LogEntry e;
            if (line.size() > 22 && line[0] == '[') {
                size_t close = line.find(']');
                if (close != std::string::npos) {
                    e.ts = line.substr(1, close - 1);
                    size_t l1 = line.find('[', close);
                    size_t l2 = l1 == std::string::npos ? std::string::npos : line.find(']', l1);
                    if (l1 != std::string::npos && l2 != std::string::npos) {
                        e.level = line.substr(l1 + 1, l2 - l1 - 1);
                        size_t msgStart = l2 + 1;
                        while (msgStart < line.size() && line[msgStart] == ' ') ++msgStart;
                        e.message = line.substr(msgStart);
                        loaded.push_back(e);
                    }
                }
            }
        }
        if (loaded.size() > max_entries_) loaded.erase(loaded.begin(), loaded.end() - max_entries_);
        entries_ = std::move(loaded);
    }
}

void Logger::add(const std::string& level, const std::string& message) {
    std::lock_guard<std::mutex> lk(mtx_);
    LogEntry e;
    e.ts = util::nowDateTime();
    e.level = level;
    e.message = message;
    entries_.push_back(e);
    if (entries_.size() > max_entries_) entries_.erase(entries_.begin(), entries_.begin() + (entries_.size() - max_entries_));
    if (!file_path_.empty()) {
        std::ofstream f(file_path_, std::ios::app);
        if (f) f << "[" << e.ts << "] [" << e.level << "] " << e.message << "\n";
    }
}

std::vector<LogEntry> Logger::entries() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return entries_;
}

void Logger::clear() {
    std::lock_guard<std::mutex> lk(mtx_);
    entries_.clear();
    if (!file_path_.empty()) {
        std::ofstream f(file_path_, std::ios::trunc);
    }
}
