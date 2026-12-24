#pragma once

#include <string>
#include <vector>

struct XlsxSheet {
    std::string name;
    std::vector<std::vector<std::string>> rows;
};

std::string buildXlsxMemory(const std::vector<XlsxSheet>& sheets, std::string& err);
bool writeXlsxFile(const std::string& path, const std::vector<XlsxSheet>& sheets, std::string& err);
bool readXlsxMemory(const std::string& bytes, std::vector<XlsxSheet>& sheets, std::string& err);
bool readXlsxFile(const std::string& path, std::vector<XlsxSheet>& sheets, std::string& err);
