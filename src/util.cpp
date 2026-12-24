#include "util.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <random>
#include <sstream>

#ifdef _WIN32
#include <windows.h>
#include <wincrypt.h>
#endif

namespace util {

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string toUpper(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return s;
}

bool startsWith(const std::string& s, const std::string& p) {
    return s.size() >= p.size() && s.compare(0, p.size(), p) == 0;
}

bool endsWith(const std::string& s, const std::string& p) {
    return s.size() >= p.size() && s.compare(s.size() - p.size(), p.size(), p) == 0;
}

std::string replaceAll(std::string s, const std::string& from, const std::string& to) {
    if (from.empty()) return s;
    size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::string::npos) {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
    return s;
}

std::vector<std::string> split(const std::string& s, char delim) {
    std::vector<std::string> out;
    std::string cur;
    std::istringstream iss(s);
    while (std::getline(iss, cur, delim)) out.push_back(cur);
    if (!s.empty() && s.back() == delim) out.push_back("");
    return out;
}

std::string join(const std::vector<std::string>& v, const std::string& sep) {
    std::string out;
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) out += sep;
        out += v[i];
    }
    return out;
}

std::string normalizeUid(const std::string& s) {
    std::string out;
    for (unsigned char c : s) {
        if (std::isspace(c) || c == '-' || c == ':') continue;
        out.push_back(static_cast<char>(std::toupper(c)));
    }
    return out;
}

std::string normalizeCode(const std::string& s) {
    return toUpper(trim(s));
}

std::string xmlEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 16);
    for (unsigned char c : s) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            case '\'': out += "&apos;"; break;
            default:
                if (c < 0x20 && c != '\t' && c != '\n' && c != '\r') {
                    // skip control characters that are invalid in XML 1.0
                } else {
                    out.push_back(static_cast<char>(c));
                }
        }
    }
    return out;
}

std::string utf8FromCodepoint(unsigned int cp) {
    std::string out;
    if (cp <= 0x7F) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0x10FFFF) {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
    return out;
}

std::string xmlUnescape(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '&') {
            out.push_back(s[i]);
            continue;
        }
        size_t semi = s.find(';', i);
        if (semi == std::string::npos || semi - i > 12) {
            out.push_back(s[i]);
            continue;
        }
        std::string ent = s.substr(i + 1, semi - i - 1);
        bool handled = true;
        if (ent == "amp") out.push_back('&');
        else if (ent == "lt") out.push_back('<');
        else if (ent == "gt") out.push_back('>');
        else if (ent == "quot") out.push_back('"');
        else if (ent == "apos") out.push_back('\'');
        else if (!ent.empty() && ent[0] == '#') {
            try {
                unsigned int cp = 0;
                if (ent.size() > 2 && (ent[1] == 'x' || ent[1] == 'X')) cp = static_cast<unsigned int>(std::stoul(ent.substr(2), nullptr, 16));
                else cp = static_cast<unsigned int>(std::stoul(ent.substr(1), nullptr, 10));
                out += utf8FromCodepoint(cp);
            } catch (...) {
                handled = false;
            }
        } else {
            handled = false;
        }
        if (handled) i = semi;
        else out.push_back(s[i]);
    }
    return out;
}

std::string safeSpreadsheetText(const std::string& s) {
    if (s.empty()) return s;
    char c = s[0];
    if (c == '=' || c == '+' || c == '-' || c == '@' || c == '\t' || c == '\r') return "'" + s;
    return s;
}

std::string csvEscape(const std::string& s) {
    std::string v = safeSpreadsheetText(s);
    bool need = false;
    for (char c : v) {
        if (c == ',' || c == '"' || c == '\n' || c == '\r') { need = true; break; }
    }
    if (!need) return v;
    std::string out = "\"";
    for (char c : v) {
        if (c == '"') out += "\"\"";
        else out.push_back(c);
    }
    out += "\"";
    return out;
}

std::vector<std::vector<std::string>> csvParse(const std::string& text, char delim) {
    std::vector<std::vector<std::string>> rows;
    std::vector<std::string> row;
    std::string field;
    bool inQuotes = false;
    size_t i = 0;
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF && static_cast<unsigned char>(text[1]) == 0xBB && static_cast<unsigned char>(text[2]) == 0xBF) i = 3;
    bool any = false;
    for (; i < text.size(); ++i) {
        char c = text[i];
        if (inQuotes) {
            if (c == '"') {
                if (i + 1 < text.size() && text[i + 1] == '"') { field.push_back('"'); ++i; }
                else inQuotes = false;
            } else {
                field.push_back(c);
            }
        } else {
            if (c == '"') {
                inQuotes = true;
                any = true;
            } else if (c == delim) {
                row.push_back(field);
                field.clear();
                any = true;
            } else if (c == '\r') {
                if (i + 1 < text.size() && text[i + 1] == '\n') ++i;
                row.push_back(field);
                field.clear();
                rows.push_back(row);
                row.clear();
                any = false;
            } else if (c == '\n') {
                row.push_back(field);
                field.clear();
                rows.push_back(row);
                row.clear();
                any = false;
            } else {
                field.push_back(c);
                any = true;
            }
        }
    }
    if (any || !field.empty() || !row.empty()) {
        row.push_back(field);
        rows.push_back(row);
    }
    // drop fully empty rows
    rows.erase(std::remove_if(rows.begin(), rows.end(), [](const std::vector<std::string>& r) {
        for (const auto& c : r) if (!trim(c).empty()) return false;
        return true;
    }), rows.end());
    return rows;
}

// ---------------- Base64 ----------------

static const char* B64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string base64Encode(const unsigned char* data, size_t len) {
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    for (size_t i = 0; i < len; i += 3) {
        unsigned int v = static_cast<unsigned int>(data[i]) << 16;
        if (i + 1 < len) v |= static_cast<unsigned int>(data[i + 1]) << 8;
        if (i + 2 < len) v |= static_cast<unsigned int>(data[i + 2]);
        out.push_back(B64[(v >> 18) & 63]);
        out.push_back(B64[(v >> 12) & 63]);
        out.push_back(i + 1 < len ? B64[(v >> 6) & 63] : '=');
        out.push_back(i + 2 < len ? B64[v & 63] : '=');
    }
    return out;
}

std::string base64Encode(const std::string& data) {
    return base64Encode(reinterpret_cast<const unsigned char*>(data.data()), data.size());
}

std::optional<std::string> base64Decode(const std::string& input) {
    static int table[256];
    static bool init = false;
    if (!init) {
        std::fill(std::begin(table), std::end(table), -1);
        for (int i = 0; i < 64; ++i) table[static_cast<unsigned char>(B64[i])] = i;
        table[static_cast<unsigned char>('-')] = 62;
        table[static_cast<unsigned char>('_')] = 63;
        init = true;
    }
    std::string out;
    out.reserve(input.size() * 3 / 4);
    int val = 0, valb = -8;
    for (unsigned char c : input) {
        if (std::isspace(c)) continue;
        if (c == '=') break;
        int d = table[c];
        if (d == -1) return std::nullopt;
        val = (val << 6) + d;
        valb += 6;
        if (valb >= 0) {
            out.push_back(static_cast<char>((val >> valb) & 0xFF));
            valb -= 8;
        }
    }
    return out;
}

// ---------------- SHA-256 / HMAC / PBKDF2 ----------------

namespace {
inline uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

const uint32_t K256[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
};

std::string sha256Raw(const std::string& data) {
    uint32_t h[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    std::string msg = data;
    uint64_t bitLen = static_cast<uint64_t>(data.size()) * 8;
    msg.push_back(static_cast<char>(0x80));
    while (msg.size() % 64 != 56) msg.push_back('\0');
    for (int i = 7; i >= 0; --i) msg.push_back(static_cast<char>((bitLen >> (i * 8)) & 0xFF));
    for (size_t off = 0; off < msg.size(); off += 64) {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            w[i] = (static_cast<uint32_t>(static_cast<unsigned char>(msg[off + i * 4])) << 24) |
                   (static_cast<uint32_t>(static_cast<unsigned char>(msg[off + i * 4 + 1])) << 16) |
                   (static_cast<uint32_t>(static_cast<unsigned char>(msg[off + i * 4 + 2])) << 8) |
                   (static_cast<uint32_t>(static_cast<unsigned char>(msg[off + i * 4 + 3])));
        }
        for (int i = 16; i < 64; ++i) {
            uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            uint32_t ch = (e & f) ^ ((~e) & g);
            uint32_t temp1 = hh + S1 + ch + K256[i] + w[i];
            uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t temp2 = S0 + maj;
            hh = g; g = f; f = e; e = d + temp1;
            d = c; c = b; b = a; a = temp1 + temp2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }
    std::string out(32, '\0');
    for (int i = 0; i < 8; ++i) {
        out[i * 4] = static_cast<char>((h[i] >> 24) & 0xFF);
        out[i * 4 + 1] = static_cast<char>((h[i] >> 16) & 0xFF);
        out[i * 4 + 2] = static_cast<char>((h[i] >> 8) & 0xFF);
        out[i * 4 + 3] = static_cast<char>(h[i] & 0xFF);
    }
    return out;
}

}  // namespace

std::string toHex(const std::string& raw) {
    static const char* hex = "0123456789abcdef";
    std::string out;
    out.reserve(raw.size() * 2);
    for (unsigned char c : raw) {
        out.push_back(hex[c >> 4]);
        out.push_back(hex[c & 15]);
    }
    return out;
}

std::string sha256Hex(const std::string& data) {
    return toHex(sha256Raw(data));
}

std::string hmacSha256(const std::string& key, const std::string& msg) {
    std::string k = key;
    if (k.size() > 64) k = sha256Raw(k);
    k.resize(64, '\0');
    std::string ipad(64, '\0'), opad(64, '\0');
    for (int i = 0; i < 64; ++i) {
        ipad[i] = static_cast<char>(static_cast<unsigned char>(k[i]) ^ 0x36);
        opad[i] = static_cast<char>(static_cast<unsigned char>(k[i]) ^ 0x5c);
    }
    return sha256Raw(opad + sha256Raw(ipad + msg));
}

std::string pbkdf2Sha256(const std::string& password, const std::string& salt, int iterations, int dkLen) {
    if (iterations < 1) iterations = 1;
    std::string out;
    int blocks = (dkLen + 31) / 32;
    for (int block = 1; block <= blocks; ++block) {
        std::string saltBlock = salt;
        saltBlock.push_back(static_cast<char>((block >> 24) & 0xFF));
        saltBlock.push_back(static_cast<char>((block >> 16) & 0xFF));
        saltBlock.push_back(static_cast<char>((block >> 8) & 0xFF));
        saltBlock.push_back(static_cast<char>(block & 0xFF));
        std::string u = hmacSha256(password, saltBlock);
        std::string t = u;
        for (int i = 1; i < iterations; ++i) {
            u = hmacSha256(password, u);
            for (size_t j = 0; j < t.size(); ++j) t[j] = static_cast<char>(static_cast<unsigned char>(t[j]) ^ static_cast<unsigned char>(u[j]));
        }
        out += t;
    }
    out.resize(dkLen);
    return toHex(out);
}

std::string randomHex(size_t bytes) {
    std::string raw(bytes, '\0');
#ifdef _WIN32
    // BCryptGenRandom is linked via bcrypt; fall back to random_device if unavailable.
    HCRYPTPROV prov = 0;
    if (CryptAcquireContextA(&prov, nullptr, nullptr, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT)) {
        CryptGenRandom(prov, static_cast<DWORD>(bytes), reinterpret_cast<BYTE*>(raw.data()));
        CryptReleaseContext(prov, 0);
        return toHex(raw);
    }
#endif
    std::random_device rd;
    for (size_t i = 0; i < bytes; ++i) raw[i] = static_cast<char>(rd() & 0xFF);
    return toHex(raw);
}

bool constantTimeEquals(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    unsigned char diff = 0;
    for (size_t i = 0; i < a.size(); ++i) diff |= static_cast<unsigned char>(a[i] ^ b[i]);
    return diff == 0;
}

// ---------------- Time ----------------

namespace {
std::tm localTM(std::time_t t) {
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    return tm;
}

bool parseDateTM(const std::string& date, std::tm& tm) {
    if (date.size() != 10 || date[4] != '-' || date[7] != '-') return false;
    for (int i : {0, 1, 2, 3, 5, 6, 8, 9}) if (!std::isdigit(static_cast<unsigned char>(date[i]))) return false;
    int y = std::stoi(date.substr(0, 4));
    int m = std::stoi(date.substr(5, 2));
    int d = std::stoi(date.substr(8, 2));
    if (y < 1970 || y > 2200 || m < 1 || m > 12 || d < 1 || d > 31) return false;
    tm = std::tm{};
    tm.tm_year = y - 1900;
    tm.tm_mon = m - 1;
    tm.tm_mday = d;
    tm.tm_hour = 12;
    tm.tm_isdst = -1;
    std::time_t t = std::mktime(&tm);
    if (t == static_cast<std::time_t>(-1)) return false;
    std::tm check = localTM(t);
    return check.tm_year == y - 1900 && check.tm_mon == m - 1 && check.tm_mday == d;
}
}  // namespace

std::string formatTime(std::time_t t, const char* fmt) {
    std::tm tm = localTM(t);
    char buf[128];
    std::strftime(buf, sizeof(buf), fmt, &tm);
    return std::string(buf);
}

std::string nowDateTime() {
    return formatTime(std::time(nullptr), "%Y-%m-%d %H:%M:%S");
}

std::string todayDate() {
    return formatTime(std::time(nullptr), "%Y-%m-%d");
}

std::string nowTime() {
    return formatTime(std::time(nullptr), "%H:%M:%S");
}

std::string addDays(const std::string& date, int days) {
    std::tm tm{};
    if (!parseDateTM(date, tm)) return date;
    tm.tm_mday += days;
    tm.tm_isdst = -1;
    std::time_t t = std::mktime(&tm);
    return formatTime(t, "%Y-%m-%d");
}

int daysBetween(const std::string& from, const std::string& to) {
    std::tm a{}, b{};
    if (!parseDateTM(from, a) || !parseDateTM(to, b)) return 0;
    std::time_t ta = std::mktime(&a);
    std::time_t tb = std::mktime(&b);
    return static_cast<int>(std::llround(std::difftime(tb, ta) / 86400.0));
}

std::string dayNameIndo(const std::string& date) {
    std::tm tm{};
    if (!parseDateTM(date, tm)) return "";
    static const char* names[] = {"Min", "Sen", "Sel", "Rab", "Kam", "Jum", "Sab"};
    return names[tm.tm_wday % 7];
}

std::string monthNameIndo(int month) {
    static const char* names[] = {"", "Jan", "Feb", "Mar", "Apr", "Mei", "Jun", "Jul", "Agu", "Sep", "Okt", "Nov", "Des"};
    if (month < 1 || month > 12) return "";
    return names[month];
}

std::string dateToIndo(const std::string& date) {
    if (date.size() != 10) return date;
    int y = parseInt(date.substr(0, 4));
    int m = parseInt(date.substr(5, 2));
    int d = parseInt(date.substr(8, 2));
    return std::to_string(d) + " " + monthNameIndo(m) + " " + std::to_string(y);
}

int elapsedSeconds(const std::string& fromTime, const std::string& toTime) {
    auto parse = [](const std::string& t) -> int {
        if (t.size() < 5) return 0;
        int h = parseInt(t.substr(0, 2));
        int m = parseInt(t.substr(3, 2));
        int s = t.size() >= 8 ? parseInt(t.substr(6, 2)) : 0;
        return h * 3600 + m * 60 + s;
    };
    return parse(toTime) - parse(fromTime);
}

bool validDate(const std::string& s) {
    std::tm tm{};
    return parseDateTM(s, tm);
}

bool validTime(const std::string& s) {
    if (s.size() != 5 && s.size() != 8) return false;
    if (s[2] != ':' || (s.size() == 8 && s[5] != ':')) return false;
    for (size_t i = 0; i < s.size(); ++i) {
        if (i == 2 || i == 5) continue;
        if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
    }
    int h = parseInt(s.substr(0, 2));
    int m = parseInt(s.substr(3, 2));
    int sec = s.size() == 8 ? parseInt(s.substr(6, 2)) : 0;
    return h >= 0 && h <= 23 && m >= 0 && m <= 59 && sec >= 0 && sec <= 59;
}

std::string normalizeTime(const std::string& s) {
    std::string t = trim(s);
    if (t.size() == 5) return t + ":00";
    return t;
}

std::string pad2(int n) {
    return (n < 10 ? "0" : "") + std::to_string(n);
}

// ---------------- Files ----------------

bool readFile(const std::string& path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

bool writeFile(const std::string& path, const std::string& data) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write(data.data(), static_cast<std::streamsize>(data.size()));
    return f.good();
}

bool ensureDir(const std::string& path) {
    std::error_code ec;
    std::filesystem::create_directories(path, ec);
    return !ec || std::filesystem::is_directory(path);
}

std::string baseName(const std::string& path) {
    return std::filesystem::path(path).filename().string();
}

std::string lowerExt(const std::string& path) {
    return toLower(std::filesystem::path(path).extension().string());
}

std::string urlEncode(const std::string& s) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : s) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out.push_back(static_cast<char>(c));
        else {
            out.push_back('%');
            out.push_back(hex[c >> 4]);
            out.push_back(hex[c & 15]);
        }
    }
    return out;
}

std::string urlDecode(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size()) {
            auto hexVal = [](char c) -> int {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                return -1;
            };
            int a = hexVal(s[i + 1]), b = hexVal(s[i + 2]);
            if (a >= 0 && b >= 0) {
                out.push_back(static_cast<char>((a << 4) | b));
                i += 2;
                continue;
            }
        }
        if (s[i] == '+') out.push_back(' ');
        else out.push_back(s[i]);
    }
    return out;
}

std::string intToStr(long long v) {
    return std::to_string(v);
}

int parseInt(const std::string& s, int def) {
    try {
        std::string t = trim(s);
        if (t.empty()) return def;
        size_t pos = 0;
        int v = std::stoi(t, &pos);
        if (pos != t.size()) return def;
        return v;
    } catch (...) {
        return def;
    }
}

}  // namespace util
