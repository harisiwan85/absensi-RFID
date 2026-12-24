#pragma once

#include <windows.h>

#include <atomic>
#include <string>
#include <thread>
#include <vector>

std::vector<std::string> listSerialPorts();

class SerialReader {
public:
    ~SerialReader();
    bool start(const std::string& port, int baud, HWND notify, UINT msg, std::string& err);
    void stop();
    bool running() const { return running_.load(); }
    std::string portName() const { return port_; }

private:
    void loop();

    HANDLE h_ = INVALID_HANDLE_VALUE;
    std::thread th_;
    std::atomic<bool> running_{false};
    HWND notify_ = nullptr;
    UINT msg_ = 0;
    std::string port_;
};
