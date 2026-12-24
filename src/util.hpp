#pragma once

#include <cstdint>
#include <ctime>
#include <optional>
#include <string>
#include <vector>

namespace util {

std::string trim(const std::string& s);
std::string toLower(std::string s);
std::string toUpper(std::string s);
bool startsWith(const std::string& s, const std::string& p);
bool endsWith(const std::string& s, const std::string& p);
std::string replaceAll(std::string s, const std::string& from, const std::string& to);
std::vector<std::string> split(const std::string& s, char delim);
std::string join(const std::vector<std::string>& v, const std::string& sep);
std::string normalizeUid(const std::string& s);
std::string normalizeCode(const std::string& s);

std::string xmlEscape(const std::string& s);
std::string xmlUnescape(const std::string& s);
std::string csvEscape(const std::string& s);
std::vector<std::vector<std::string>> csvParse(const std::string& text, char delim = ',');
std::string safeSpreadsheetText(const std::string& s);

std::string base64Encode(const unsigned char* data, size_t len);
std::string base64Encode(const std::string& data);
std::optional<std::string> base64Decode(const std::string& input);

std::string toHex(const std::string& raw);
std::string sha256Hex(const std::string& data);
std::string hmacSha256(const std::string& key, const std::string& msg);
std::string pbkdf2Sha256(const std::string& password, const std::string& salt, int iterations, int dkLen = 32);
std::string randomHex(size_t bytes);
bool constantTimeEquals(const std::string& a, const std::string& b);

std::string nowDateTime();
std::string todayDate();
std::string nowTime();
std::string formatTime(std::time_t t, const char* fmt);
std::string addDays(const std::string& date, int days);
int daysBetween(const std::string& from, const std::string& to);
std::string dayNameIndo(const std::string& date);
std::string monthNameIndo(int month);
std::string dateToIndo(const std::string& date);
int elapsedSeconds(const std::string& fromTime, const std::string& toTime);
bool validDate(const std::string& s);
bool validTime(const std::string& s);
std::string normalizeTime(const std::string& s);
std::string pad2(int n);

bool readFile(const std::string& path, std::string& out);
bool writeFile(const std::string& path, const std::string& data);
bool ensureDir(const std::string& path);
std::string baseName(const std::string& path);
std::string lowerExt(const std::string& path);
std::string urlEncode(const std::string& s);
std::string urlDecode(const std::string& s);
std::string intToStr(long long v);
int parseInt(const std::string& s, int def = 0);
std::string utf8FromCodepoint(unsigned int cp);

}  // namespace util
