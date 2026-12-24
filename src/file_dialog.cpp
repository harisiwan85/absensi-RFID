#include "file_dialog.hpp"

#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>

#include <vector>

std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring out(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

std::string wideToUtf8(const std::wstring& s) {
    if (s.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0, nullptr, nullptr);
    std::string out(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), n, nullptr, nullptr);
    return out;
}

bool openFileDialog(const std::string& title, const std::string& filter, std::string& out_path) {
    wchar_t fileBuf[MAX_PATH * 4] = {0};
    std::wstring wtitle = utf8ToWide(title);
    std::wstring wfilter = utf8ToWide(filter);
    for (auto& c : wfilter) if (c == L'|') c = L'\0';
    wfilter.push_back(L'\0');
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = GetActiveWindow();
    ofn.lpstrFilter = wfilter.c_str();
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = static_cast<DWORD>(std::size(fileBuf));
    ofn.lpstrTitle = wtitle.c_str();
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
    if (!GetOpenFileNameW(&ofn)) return false;
    out_path = wideToUtf8(fileBuf);
    return true;
}

bool saveFileDialog(const std::string& title, const std::string& default_name, const std::string& filter, std::string& out_path, int* filter_index) {
    wchar_t fileBuf[MAX_PATH * 4] = {0};
    std::wstring wdef = utf8ToWide(default_name);
    wcsncpy(fileBuf, wdef.c_str(), std::size(fileBuf) - 1);
    std::wstring wtitle = utf8ToWide(title);
    std::wstring wfilter = utf8ToWide(filter);
    for (auto& c : wfilter) if (c == L'|') c = L'\0';
    wfilter.push_back(L'\0');
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = GetActiveWindow();
    ofn.lpstrFilter = wfilter.c_str();
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = static_cast<DWORD>(std::size(fileBuf));
    ofn.lpstrTitle = wtitle.c_str();
    ofn.lpstrDefExt = L"xlsx";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
    if (!GetSaveFileNameW(&ofn)) return false;
    if (filter_index) *filter_index = static_cast<int>(ofn.nFilterIndex);
    out_path = wideToUtf8(fileBuf);
    return true;
}

void openFolderInExplorer(const std::string& path) {
    std::wstring w = utf8ToWide(path);
    ShellExecuteW(nullptr, L"open", w.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
