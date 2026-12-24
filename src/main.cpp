#include "app.hpp"
#include "file_dialog.hpp"
#include "ui.hpp"
#include "util.hpp"

#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

#include <d3d11.h>
#include <dwmapi.h>
#include <mysql.h>
#include <shellapi.h>
#include <windows.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

int runSelfTest();

namespace {

ID3D11Device* g_pd3dDevice = nullptr;
ID3D11DeviceContext* g_pd3dDeviceContext = nullptr;
IDXGISwapChain* g_pSwapChain = nullptr;
ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;
UINT g_ResizeWidth = 0, g_ResizeHeight = 0;

App* g_app = nullptr;
UI* g_ui = nullptr;
View g_lastView = View::Login;
bool g_lastDark = false;
bool g_screenshotMode = false;
std::string g_screenshotPath;
int g_screenshotFrames = 16;
int g_forceW = 0, g_forceH = 0;
int g_frameCount = 0;
bool g_forceQuit = false;

void CreateRenderTarget() {
    ID3D11Texture2D* pBackBuffer = nullptr;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    if (pBackBuffer) {
        g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
        pBackBuffer->Release();
    }
}

void CleanupRenderTarget() {
    if (g_mainRenderTargetView) {
        g_mainRenderTargetView->Release();
        g_mainRenderTargetView = nullptr;
    }
}

bool CreateDeviceD3D(HWND hWnd) {
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0;
    sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
    HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, featureLevelArray, 2, D3D11_SDK_VERSION,
                                                &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res == DXGI_ERROR_UNSUPPORTED) {
        res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, featureLevelArray, 2, D3D11_SDK_VERSION,
                                            &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    }
    if (res != S_OK) return false;
    CreateRenderTarget();
    return true;
}

void CleanupDeviceD3D() {
    CleanupRenderTarget();
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

void applyWindowView(HWND hwnd, View v) {
    HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(mon, &mi);
    RECT work = mi.rcWork;
    RECT full = mi.rcMonitor;
    if (g_screenshotMode && g_forceW > 0 && g_forceH > 0) {
        LONG_PTR style = WS_OVERLAPPEDWINDOW;
        SetWindowLongPtrW(hwnd, GWL_STYLE, style);
        int x = work.left + ((work.right - work.left) - g_forceW) / 2;
        int y = work.top + ((work.bottom - work.top) - g_forceH) / 2;
        SetWindowPos(hwnd, HWND_TOP, x, y, g_forceW, g_forceH, SWP_FRAMECHANGED | SWP_NOZORDER | SWP_SHOWWINDOW);
        ShowWindow(hwnd, SW_SHOWNORMAL);
        SetWindowTextW(hwnd, L"AbsenRFID");
        SetForegroundWindow(hwnd);
        return;
    }
    if (v == View::Login) {
        LONG_PTR style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        SetWindowLongPtrW(hwnd, GWL_STYLE, style);
        ShowWindow(hwnd, SW_SHOWNORMAL);
        int w = 980, h = 700;
        int x = work.left + ((work.right - work.left) - w) / 2;
        int y = work.top + ((work.bottom - work.top) - h) / 2;
        SetWindowPos(hwnd, HWND_TOP, x, y, w, h, SWP_FRAMECHANGED | SWP_NOZORDER);
        SetWindowTextW(hwnd, L"AbsenRFID — Login Admin");
    } else if (v == View::Main) {
        LONG_PTR style = WS_OVERLAPPEDWINDOW;
        SetWindowLongPtrW(hwnd, GWL_STYLE, style);
        SetWindowPos(hwnd, HWND_TOP, work.left, work.top, work.right - work.left, work.bottom - work.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        ShowWindow(hwnd, SW_SHOWMAXIMIZED);
        SetWindowTextW(hwnd, L"AbsenRFID — Sistem Absensi RFID");
    } else {
        bool fullscreen = g_app ? g_app->config().kiosk_fullscreen : true;
        if (fullscreen) {
            LONG_PTR style = WS_POPUP | WS_VISIBLE;
            SetWindowLongPtrW(hwnd, GWL_STYLE, style);
            SetWindowPos(hwnd, HWND_TOP, full.left, full.top, full.right - full.left, full.bottom - full.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        } else {
            LONG_PTR style = WS_OVERLAPPEDWINDOW;
            SetWindowLongPtrW(hwnd, GWL_STYLE, style);
            SetWindowPos(hwnd, HWND_TOP, work.left, work.top, work.right - work.left, work.bottom - work.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
            ShowWindow(hwnd, SW_SHOWMAXIMIZED);
        }
        SetWindowTextW(hwnd, L"AbsenRFID — Kiosk Absensi");
    }
    SetForegroundWindow(hwnd);
}

bool saveBackbufferScreenshot(const std::string& path) {
    if (!g_pSwapChain || !g_pd3dDevice || !g_pd3dDeviceContext) return false;
    ID3D11Texture2D* backBuffer = nullptr;
    if (FAILED(g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer))) || !backBuffer) return false;
    D3D11_TEXTURE2D_DESC desc{};
    backBuffer->GetDesc(&desc);
    D3D11_TEXTURE2D_DESC sdesc = desc;
    sdesc.Usage = D3D11_USAGE_STAGING;
    sdesc.BindFlags = 0;
    sdesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    sdesc.MiscFlags = 0;
    ID3D11Texture2D* staging = nullptr;
    HRESULT hr = g_pd3dDevice->CreateTexture2D(&sdesc, nullptr, &staging);
    if (FAILED(hr) || !staging) {
        backBuffer->Release();
        return false;
    }
    g_pd3dDeviceContext->CopyResource(staging, backBuffer);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    hr = g_pd3dDeviceContext->Map(staging, 0, D3D11_MAP_READ, 0, &mapped);
    if (FAILED(hr)) {
        staging->Release();
        backBuffer->Release();
        return false;
    }
    std::vector<unsigned char> pixels(static_cast<size_t>(desc.Width) * desc.Height * 4);
    for (UINT y = 0; y < desc.Height; ++y) {
        std::memcpy(&pixels[static_cast<size_t>(y) * desc.Width * 4], static_cast<const unsigned char*>(mapped.pData) + static_cast<size_t>(y) * mapped.RowPitch, static_cast<size_t>(desc.Width) * 4);
    }
    g_pd3dDeviceContext->Unmap(staging, 0);
    staging->Release();
    backBuffer->Release();
    std::error_code ec;
    std::filesystem::path p(path);
    if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path(), ec);
    int ok = stbi_write_png(path.c_str(), static_cast<int>(desc.Width), static_cast<int>(desc.Height), 4, pixels.data(), static_cast<int>(desc.Width * 4));
    return ok != 0;
}

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_APP + 77) {
        auto* s = reinterpret_cast<std::string*>(lParam);
        if (s) {
            if (g_ui) g_ui->handleSerialMessage(*s);
            delete s;
        }
        return 0;
    }
    if (msg == WM_CHAR && g_ui && g_ui->view() == View::Capture && !g_screenshotMode) {
        g_ui->handleWedgeChar(static_cast<wchar_t>(wParam));
        return 0;
    }
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) return true;
    switch (msg) {
        case WM_SIZE:
            if (wParam == SIZE_MINIMIZED) return 0;
            g_ResizeWidth = static_cast<UINT>(LOWORD(lParam));
            g_ResizeHeight = static_cast<UINT>(HIWORD(lParam));
            return 0;
        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
            mmi->ptMinTrackSize.x = 1000;
            mmi->ptMinTrackSize.y = 660;
            return 0;
        }
        case WM_CLOSE:
            if (g_ui && g_ui->view() == View::Capture) {
                g_ui->closeCapture();
                return 0;
            }
            DestroyWindow(hWnd);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

std::string exeDir() {
    wchar_t buf[MAX_PATH * 4];
    DWORD n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
    std::wstring w(buf, n);
    std::filesystem::path p(w);
    return wideToUtf8(p.parent_path().wstring());
}

void printHelp() {
    std::cout << "AbsenRFID v1.0.0 - Sistem Absensi Siswa & Guru RFID (Native C++ / Win32 + DirectX 11)\n"
              << "Pemakaian: absensi_rfid.exe [opsi]\n"
              << "  --selftest                 Jalankan uji internal backend (tanpa GUI)\n"
              << "  --reset-demo               Reset seluruh data ke data demo awal (tanpa GUI)\n"
              << "  --export-examples          Buat contoh & template file Excel/CSV di data/contoh\n"
              << "  --kiosk                    Langsung buka mode kiosk tanpa login admin\n"
              << "  --admin                    Langsung buka login/admin (abaikan mode kiosk)\n"
              << "  --screenshot <file.png>    Render satu tampilan lalu simpan screenshot\n"
              << "  --view login|main|capture  Tampilan untuk mode screenshot\n"
              << "  --page dashboard|siswa|guru|rekap|laporan|settings\n"
              << "  --settings-tab <0-5>       Tab halaman pengaturan\n"
              << "  --simulate-scan <uid>      Simulasikan tap kartu (mode capture)\n"
              << "  --theme light|dark         Paksa tema untuk screenshot\n"
              << "  --size <W>x<H>             Ukuran jendela screenshot (mis. 1366x768)\n"
              << "  --frames <n>               Jumlah frame sebelum screenshot (default 16)\n";
}

}  // namespace

int main(int argc, char** argv) {
    SetProcessDPIAware();
    {
        HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        if (hOut == nullptr || hOut == INVALID_HANDLE_VALUE) {
            if (AttachConsole(ATTACH_PARENT_PROCESS)) {
                freopen("CONOUT$", "w", stdout);
                freopen("CONOUT$", "w", stderr);
                std::cout.clear();
                std::cerr.clear();
            }
        }
    }
    std::string viewArg = "login";
    std::string pageArg = "dashboard";
    std::string themeArg;
    std::string simulateUid;
    int settingsTab = -1;
    bool selftest = false;
    bool resetDemoArg = false;
    bool exportExamplesArg = false;
    bool forceKioskArg = false;
    bool forceAdminArg = false;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--selftest") selftest = true;
        else if (a == "--reset-demo") resetDemoArg = true;
        else if (a == "--export-examples") exportExamplesArg = true;
        else if (a == "--kiosk") forceKioskArg = true;
        else if (a == "--admin") forceAdminArg = true;
        else if (a == "--help" || a == "-h") { printHelp(); return 0; }
        else if (a == "--screenshot" && i + 1 < argc) { g_screenshotMode = true; g_screenshotPath = argv[++i]; }
        else if (a == "--view" && i + 1 < argc) viewArg = argv[++i];
        else if (a == "--page" && i + 1 < argc) pageArg = argv[++i];
        else if (a == "--settings-tab" && i + 1 < argc) settingsTab = std::atoi(argv[++i]);
        else if (a == "--simulate-scan" && i + 1 < argc) simulateUid = argv[++i];
        else if (a == "--theme" && i + 1 < argc) themeArg = argv[++i];
        else if (a == "--size" && i + 1 < argc) {
            std::string s = argv[++i];
            size_t xp = s.find_first_of("xX");
            if (xp != std::string::npos) {
                g_forceW = std::clamp(std::atoi(s.substr(0, xp).c_str()), 800, 3840);
                g_forceH = std::clamp(std::atoi(s.substr(xp + 1).c_str()), 600, 2160);
            }
        }
        else if (a == "--frames" && i + 1 < argc) g_screenshotFrames = std::max(2, std::atoi(argv[++i]));
    }
    if (selftest) return runSelfTest();

    mysql_library_init(0, nullptr, nullptr);
    std::string base = exeDir();
    App app(base);
    std::string err;
    if (!app.init(err)) {
        MessageBoxW(nullptr, (L"Gagal memulai aplikasi:\n" + utf8ToWide(err)).c_str(), L"AbsenRFID", MB_ICONERROR | MB_OK);
        return 1;
    }
    if (!themeArg.empty() && (themeArg == "light" || themeArg == "dark")) {
        app.config().theme = themeArg;
        if (!g_screenshotMode) app.saveConfig();
    }
    if (resetDemoArg) {
        std::string e;
        if (app.resetDemo(e)) {
            std::cout << "Data demo berhasil direset.\n";
            return 0;
        }
        std::cerr << "Gagal reset data demo: " << e << "\n";
        return 1;
    }
    if (exportExamplesArg) {
        std::string dir = base + "/data/contoh";
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        int okCount = 0, failCount = 0;
        auto report = [&](const std::string& name, bool ok, const std::string& e) {
            if (ok) {
                ++okCount;
                std::cout << "  OK   " << (name == "data/absensi.xlsx" ? name : "data/contoh/" + name) << "\n";
            } else {
                ++failCount;
                std::cerr << "  GAGAL " << name << ": " << e << "\n";
            }
        };
        std::string e;
        report("template-import-siswa.xlsx", app.exportTemplate("siswa", dir + "/template-import-siswa.xlsx", e), e);
        report("template-import-guru.xlsx", app.exportTemplate("guru", dir + "/template-import-guru.xlsx", e), e);
        report("contoh-data-siswa.xlsx", app.exportPersons("siswa", dir + "/contoh-data-siswa.xlsx", e), e);
        report("contoh-data-guru.xlsx", app.exportPersons("guru", dir + "/contoh-data-guru.xlsx", e), e);
        report("contoh-data-siswa.csv", app.exportPersons("siswa", dir + "/contoh-data-siswa.csv", e), e);
        report("contoh-data-guru.csv", app.exportPersons("guru", dir + "/contoh-data-guru.csv", e), e);
        AttendanceFilter allFilter;
        report("contoh-rekap-absensi.xlsx", app.exportAttendance(allFilter, dir + "/contoh-rekap-absensi.xlsx", e), e);
        report("contoh-rekap-absensi.csv", app.exportAttendance(allFilter, dir + "/contoh-rekap-absensi.csv", e), e);
        report("contoh-backup-absensirfid.xlsx", app.exportBackup(dir + "/contoh-backup-absensirfid.xlsx", e), e);
        report("data/absensi.xlsx", app.exportBackup(base + "/data/absensi.xlsx", e), e);
        std::cout << "Contoh file selesai: " << okCount << " berhasil, " << failCount << " gagal.\n";
        return failCount == 0 ? 0 : 1;
    }
    g_app = &app;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    HICON hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1));
    if (!hIcon) {
        std::string iconPath = base + "/assets/app.ico";
        hIcon = static_cast<HICON>(LoadImageW(nullptr, utf8ToWide(iconPath).c_str(), IMAGE_ICON, 32, 32, LR_LOADFROMFILE));
    }
    if (!hIcon) hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    wc.hIcon = hIcon;
    wc.hIconSm = hIcon;
    wc.lpszClassName = L"AbsenRFIDWindowClass";
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"AbsenRFID", WS_OVERLAPPEDWINDOW, 100, 100, 1280, 800, nullptr, nullptr, wc.hInstance, nullptr);
    if (!hwnd) {
        MessageBoxW(nullptr, L"Gagal membuat jendela aplikasi.", L"AbsenRFID", MB_ICONERROR | MB_OK);
        return 1;
    }
    if (!CreateDeviceD3D(hwnd)) {
        CleanupDeviceD3D();
        UnregisterClassW(wc.lpszClassName, wc.hInstance);
        MessageBoxW(nullptr, L"Gagal menginisialisasi DirectX 11.", L"AbsenRFID", MB_ICONERROR | MB_OK);
        return 1;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    UI ui(app, hwnd, g_pd3dDevice);
    g_ui = &ui;
    ui.loadFonts();
    ui.setScreenshotMode(g_screenshotMode);

    if (!g_screenshotMode) {
        if (forceKioskArg || (app.config().start_in_kiosk && !forceAdminArg)) {
            ui.setView(View::Capture);
            app.logger().info("Aplikasi dimulai di mode kiosk (tanpa login admin)");
        } else if (app.config().remember_login) {
            ui.autoLogin();
            app.logger().info("Login otomatis (ingat saya): " + app.config().admin_user);
        }
    }

    if (g_screenshotMode) {
        if (viewArg == "main" || pageArg != "dashboard" || settingsTab >= 0) {
            ui.autoLogin();
            if (pageArg == "siswa") ui.setPage(Page::Siswa);
            else if (pageArg == "guru") ui.setPage(Page::Guru);
            else if (pageArg == "rekap") ui.setPage(Page::Rekap);
            else if (pageArg == "laporan") ui.setPage(Page::Laporan);
            else if (pageArg == "settings") ui.setPage(Page::Settings);
            else ui.setPage(Page::Dashboard);
            if (settingsTab >= 0) ui.setSettingsTab(settingsTab);
        }
        if (viewArg == "capture") {
            if (!ui.loggedIn()) ui.autoLogin();
            ui.setView(View::Capture);
            if (!simulateUid.empty()) ui.setAutoScanUid(simulateUid);
        } else if (viewArg == "login") {
            ui.setView(View::Login);
        }
    }

    applyWindowView(hwnd, ui.view());
    g_lastView = ui.view();
    BOOL darkInit = app.config().theme == "dark" ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd, 20, &darkInit, sizeof(darkInit));
    g_lastDark = app.config().theme == "dark";

    bool done = false;
    while (!done) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) done = true;
        }
        if (done) break;

        if (g_ResizeWidth != 0 && g_ResizeHeight != 0) {
            CleanupRenderTarget();
            g_pSwapChain->ResizeBuffers(0, g_ResizeWidth, g_ResizeHeight, DXGI_FORMAT_UNKNOWN, 0);
            g_ResizeWidth = g_ResizeHeight = 0;
            CreateRenderTarget();
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        if (g_screenshotMode) ImGui::GetIO().MousePos = ImVec2(-1e9f, -1e9f);

        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::Begin("##root", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                             ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
                                             ImGuiWindowFlags_NoBackground);
        ImGui::PopStyleVar(2);
        ui.render();
        ImGui::End();

        View curView = ui.view();
        if (curView != g_lastView) {
            applyWindowView(hwnd, curView);
            g_lastView = curView;
        }
        bool dark = app.config().theme == "dark";
        if (dark != g_lastDark) {
            BOOL d = dark ? TRUE : FALSE;
            DwmSetWindowAttribute(hwnd, 20, &d, sizeof(d));
            g_lastDark = dark;
        }

        ImGui::Render();
        const float clearColor[4] = {0.06f, 0.09f, 0.16f, 1.0f};
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clearColor);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        bool takeShot = false;
        if (g_screenshotMode) {
            ++g_frameCount;
            if (g_frameCount >= g_screenshotFrames) takeShot = true;
        }
        if (takeShot) {
            bool ok = saveBackbufferScreenshot(g_screenshotPath);
            std::cout << (ok ? "Screenshot disimpan: " : "Gagal menyimpan screenshot: ") << g_screenshotPath << "\n";
            done = true;
        }
        g_pSwapChain->Present(1, 0);
        if (ui.wantsQuit()) done = true;
    }

    ui.shutdown();
    g_ui = nullptr;
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    CleanupDeviceD3D();
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    mysql_library_end();
    return 0;
}
