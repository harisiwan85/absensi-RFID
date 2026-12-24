#pragma once

#include "storage.hpp"
#include "xlsx.hpp"

#include <string>
#include <utility>
#include <vector>

namespace workbook {

std::vector<std::vector<std::string>> personRows(const std::vector<Person>& persons, const std::string& type);
std::vector<std::vector<std::string>> attendanceRows(const std::vector<Attendance>& attendance);
std::vector<XlsxSheet> buildDataSheets(const std::vector<Person>& persons, const std::vector<Attendance>& attendance);
std::vector<XlsxSheet> buildBackupSheets(const std::vector<Person>& persons, const std::vector<Attendance>& attendance,
                                         const std::vector<std::pair<std::string, std::string>>& info);

bool parsePersonsSheet(const XlsxSheet& sheet, const std::string& type, std::vector<Person>& out, std::vector<std::string>& errors);
bool parseAttendanceSheet(const XlsxSheet& sheet, std::vector<Attendance>& out, std::vector<std::string>& errors);
bool parseDataSheets(const std::vector<XlsxSheet>& sheets, std::vector<Person>& persons, std::vector<Attendance>& attendance,
                     std::vector<std::string>& errors, bool strict);

// Generic import of a single sheet/CSV rows (first row header if recognizable).
bool parseImportRows(const std::vector<std::vector<std::string>>& rows, const std::string& type, std::vector<Person>& out,
                     std::vector<std::string>& errors);

std::string normalizeHeader(const std::string& s);

}  // namespace workbook
