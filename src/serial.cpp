#include "serial.hpp"

#include "util.hpp"

#include <algorithm>
#include <set>

std::vector<std::string> listSerialPorts() {
    std::vector<std::string> ports;
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KEY_READ, &key) == ERROR_SUCCESS) {
        for (DWORD i = 0;; ++i) {
            wchar_t valueName[256];
            DWORD nameLen = 256;
            BYTE data[256];
            DWORD dataLen = sizeof(data);
            DWORD type = 0;
            LONG rc = RegEnumValueW(key, i, valueName, &nameLen, nullptr, &type, data, &dataLen);
            if (rc == ERROR_NO_MORE_ITEMS) break;
            if (rc != ERROR_SUCCESS) continue;
            if (type == REG_SZ || type == REG_EXPAND_SZ) {
                std::wstring w(reinterpret_cast<wchar_t*>(data), dataLen / sizeof(wchar_t));
                while (!w.empty() && w.back() == L'\0') w.pop_back();
                std::string s;
                for (wchar_t c : w) s.push_back(static_cast<char>(c));
                if (!s.empty()) ports.push_back(s);
            }
        }
        RegCloseKey(key);
    }
    std::set<std::string> seen(ports.begin(), ports.end());
    for (int i = 1; i <= 12; ++i) {
        std::string p = "COM" + std::to_string(i);
        if (!seen.count(p)) ports.push_back(p);
    }
    return ports;
}

SerialReader::~SerialReader() {
    stop();
}

bool SerialReader::start(const std::string& port, int baud, HWND notify, UINT msg, std::string& err) {
    stop();
    err.clear();
    port_ = util::trim(port);
    if (port_.empty()) {
        err = "Port serial belum dipilih";
        return false;
    }
    std::wstring path = L"\\\\.\\" + std::wstring(port_.begin(), port_.end());
    h_ = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h_ == INVALID_HANDLE_VALUE) {
        err = "Tidak dapat membuka " + port_ + " (kode " + std::to_string(GetLastError()) + ")";
        return false;
    }
    SetupComm(h_, 4096, 4096);
    DCB dcb{};
    dcb.DCBlength = sizeof(DCB);
    if (!GetCommState(h_, &dcb)) {
        err = "Gagal membaca konfigurasi " + port_;
        CloseHandle(h_);
        h_ = INVALID_HANDLE_VALUE;
        return false;
    }
    dcb.BaudRate = static_cast<DWORD>(baud > 0 ? baud : 9600);
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary = TRUE;
    dcb.fParity = FALSE;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;
    if (!SetCommState(h_, &dcb)) {
        err = "Gagal mengatur " + port_ + " pada " + std::to_string(baud) + " baud";
        CloseHandle(h_);
        h_ = INVALID_HANDLE_VALUE;
        return false;
    }
    COMMTIMEOUTS to{};
    to.ReadIntervalTimeout = 50;
    to.ReadTotalTimeoutConstant = 100;
    to.ReadTotalTimeoutMultiplier = 0;
    to.WriteTotalTimeoutConstant = 100;
    to.WriteTotalTimeoutMultiplier = 0;
    SetCommTimeouts(h_, &to);
    PurgeComm(h_, PURGE_RXCLEAR | PURGE_TXCLEAR);
    notify_ = notify;
    msg_ = msg;
    running_ = true;
    th_ = std::thread(&SerialReader::loop, this);
    return true;
}

void SerialReader::stop() {
    running_ = false;
    if (h_ != INVALID_HANDLE_VALUE) {
        CancelIoEx(h_, nullptr);
    }
    if (th_.joinable()) th_.join();
    if (h_ != INVALID_HANDLE_VALUE) {
        CloseHandle(h_);
        h_ = INVALID_HANDLE_VALUE;
    }
}

void SerialReader::loop() {
    std::string line;
    char buf[256];
    while (running_.load()) {
        DWORD got = 0;
        BOOL ok = ReadFile(h_, buf, sizeof(buf), &got, nullptr);
        if (!ok) {
            DWORD e = GetLastError();
            if (e == ERROR_OPERATION_ABORTED) break;
            Sleep(30);
            continue;
        }
        if (got == 0) continue;
        for (DWORD i = 0; i < got; ++i) {
            char c = buf[i];
            if (c == '\r' || c == '\n') {
                std::string uid = util::trim(line);
                line.clear();
                if (!uid.empty() && notify_ && msg_) {
                    auto* payload = new std::string(uid);
                    if (!PostMessageW(notify_, msg_, 0, reinterpret_cast<LPARAM>(payload))) delete payload;
                }
            } else if (c >= 32 && c < 127) {
                line.push_back(c);
                if (line.size() > 128) line.clear();
            }
        }
    }
}
