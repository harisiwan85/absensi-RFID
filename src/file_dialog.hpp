#pragma once

#include <string>

bool openFileDialog(const std::string& title, const std::string& filter, std::string& out_path);
bool saveFileDialog(const std::string& title, const std::string& default_name, const std::string& filter, std::string& out_path, int* filter_index = nullptr);
void openFolderInExplorer(const std::string& path);
std::wstring utf8ToWide(const std::string& s);
std::string wideToUtf8(const std::wstring& s);
