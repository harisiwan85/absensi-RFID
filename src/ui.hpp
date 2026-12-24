#pragma once

#include "app.hpp"
#include "serial.hpp"

#include <d3d11.h>
#define IMGUI_DEFINE_MATH_OPERATORS
#include <imgui.h>

#include <map>
#include <mutex>
#include <string>
#include <vector>

enum class View { Login, Main, Capture };
enum class Page { Dashboard, Siswa, Guru, Rekap, Laporan, Settings };

enum class Icon {
    None, Dashboard, Scan, Person, People, List, Chart, Sliders, Logout, Search, Plus, Edit, Trash, Close,
    Check, Warning, Info, Clock, Calendar, Download, Upload, Refresh, ChevronLeft, ChevronRight, ChevronDown,
    Database, Excel, Mysql, Palette, Shield, User, Camera, Wifi, Card, Play, Pause, Fullscreen, Volume, VolumeOff,
    Eye, EyeOff, ArrowRight, Menu, School, Lock, Print, Filter, More, CheckCircle, XCircle, External, Save, Folder, Bolt
};

enum class BtnStyle { Primary, Secondary, Ghost, Danger, DangerSoft, Warning, Dark, Success, AccentSoft };

struct Theme {
    bool dark = false;
    ImU32 sidebarBg, sidebarHover, sidebarText, sidebarMuted;
    ImU32 contentBg, cardBg, cardAlt, border, text, textMuted, textFaint;
    ImU32 logBg, logText, logMuted, footerBg, footerText;
    ImU32 accent, accentHover, accentActive, accentSoft, accentText;
    ImU32 success, successSoft, warning, warningSoft, danger, dangerSoft, info, infoSoft, violet, violetSoft;
};

struct TextureEntry {
    ID3D11ShaderResourceView* srv = nullptr;
    int w = 0, h = 0;
    bool failed = false;
};

struct ToastMsg {
    std::string msg;
    int type = 0;  // 0 info, 1 success, 2 warning, 3 error
    double until = 0.0;
};

struct UIState {
    View view = View::Login;
    Page page = Page::Dashboard;
    bool logged_in = false;
    bool wants_quit = false;

    // login
    char login_user[64] = "admin";
    char login_pass[64] = "";
    bool show_login_pass = false;
    bool remember_login = false;
    std::string login_error;

    // dashboard
    DashboardData dash;
    int dash_version = -1;
    double dash_time = 0.0;
    bool dash_loaded = false;

    // persons
    PersonFilter person_filter;
    char person_search[128] = "";
    int person_page = 1;
    Paged<Person> person_data;
    int person_data_version = -1;
    double person_data_time = 0.0;
    bool person_loaded = false;
    int person_limit = 8;

    // attendance
    AttendanceFilter att_filter;
    char att_date_from[16] = "";
    char att_date_to[16] = "";
    char att_search[128] = "";
    int att_page = 1;
    Paged<Attendance> att_data;
    AttendanceSummary att_summary;
    int att_data_version = -1;
    double att_data_time = 0.0;
    bool att_loaded = false;
    int att_limit = 8;

    // report
    ReportData report_data;
    int report_version = -1;
    double report_time = 0.0;
    bool report_loaded = false;
    char report_from[16] = "";
    char report_to[16] = "";

    // settings
    int settings_tab = 0;
    char set_entry[8] = "";
    char set_late[8] = "";
    int set_delay = 1;
    char set_year[32] = "";
    char set_semester[16] = "";
    int set_reader_mode = 0;
    char set_reader_port[16] = "";
    int set_reader_baud_idx = 0;
    char set_school_name[128] = "";
    char set_school_npsn[32] = "";
    char set_school_address[256] = "";
    char set_headmaster[128] = "";
    char set_db_host[64] = "";
    char set_db_port[8] = "";
    char set_db_name[64] = "";
    char set_db_user[64] = "";
    char set_db_pass[128] = "";
    bool show_db_pass = false;
    bool migrate_db = true;
    bool db_tested = false;
    bool db_test_ok = false;
    std::string db_test_msg;
    char acc_current[64] = "";
    char acc_user[64] = "";
    char acc_new[64] = "";
    char acc_confirm[64] = "";
    bool show_acc = false;
    bool settings_initialized = false;

    // person modal
    bool person_modal_open = false;
    bool person_edit = false;
    int person_edit_id = 0;
    char pf_name[128] = "";
    char pf_code[64] = "";
    char pf_uid[64] = "";
    char pf_kelas[64] = "";
    char pf_mapel[128] = "";
    char pf_phone[32] = "";
    char pf_photo[256] = "";
    int pf_gender = 0;
    int pf_status = 0;
    std::string pf_error;
    std::string pf_old_photo;

    // delete person confirm
    bool person_delete_open = false;
    int delete_person_id = 0;
    std::string delete_person_name;

    // attendance modal
    bool att_modal_open = false;
    bool att_edit = false;
    int att_edit_id = 0;
    int af_type = 0;
    int af_person_idx = 0;
    char af_date[16] = "";
    char af_in[12] = "";
    char af_out[12] = "";
    char af_note[256] = "";
    int af_status = 0;
    std::string af_error;
    std::vector<Person> af_persons;
    std::string af_edit_person_name;

    // delete attendance confirm
    bool att_delete_open = false;
    int delete_att_id = 0;
    std::string delete_att_name;

    // import result
    bool import_result_open = false;
    ImportResult import_result;
    std::string import_title;
    bool import_result_ok = false;

    // generic confirm
    bool confirm_open = false;
    int confirm_action = 0;  // 1 switch db, 2 reset attendance, 3 reset demo, 4 restore backup, 5 clear logs
    std::string confirm_title;
    std::string confirm_message;
    std::string confirm_button;
    int confirm_style = 0;  // 0 primary, 1 danger
    std::string pending_restore_path;
    std::string pending_switch_type;

    // capture
    CaptureData capture;
    int capture_version = -1;
    double capture_time = 0.0;
    bool capture_loaded = false;
    char cap_uid[64] = "";
    bool cap_focus = true;
    std::string cap_wedge;
    double cap_wedge_time = 0.0;
    bool cap_has_result = false;
    ScanResult cap_result;
    double cap_result_time = 0.0;
    double cap_result_until = 0.0;
    int cap_tab = 0;
    SerialReader serial;
    bool serial_attempted = false;
    bool serial_ok = false;
    std::string serial_status;
    std::mutex pending_mtx;
    std::string pending_serial_uid;
    bool capture_serial_started = false;

    // toast
    std::vector<ToastMsg> toasts;

    // screenshot / automation
    bool screenshot_mode = false;
    std::string auto_scan_uid;
    bool auto_scan_done = false;
};

class UI {
public:
    UI(App& app, HWND hwnd, ID3D11Device* device);
    ~UI();

    void loadFonts();
    void render();
    View view() const { return st_.view; }
    Page page() const { return st_.page; }
    bool wantsQuit() const { return st_.wants_quit; }
    bool loggedIn() const { return st_.logged_in; }
    void setView(View v);
    void setPage(Page p);
    void autoLogin();
    void setSettingsTab(int tab) { st_.settings_tab = tab; st_.settings_initialized = false; }
    void triggerScan(const std::string& uid, const std::string& mode = "", const std::string& source = "simulasi");
    void handleSerialMessage(const std::string& uid);
    void handleWedgeChar(wchar_t ch);
    void setScreenshotMode(bool v) { st_.screenshot_mode = v; }
    void setAutoScanUid(const std::string& uid) { st_.auto_scan_uid = uid; }
    void openCapture();
    void closeCapture();
    void stopSerial();
    void shutdown();
    void toast(const std::string& msg, int type = 0);

private:
    // core
    void applyTheme();
    void drawIcon(ImDrawList* dl, Icon icon, ImVec2 center, float size, ImU32 color, float thickness = 1.8f);
    void drawCard(ImDrawList* dl, ImVec2 p, ImVec2 size, float rounding = 14.0f, bool shadow = true, ImU32 bg = 0, ImU32 border = 0);
    void drawBadge(ImDrawList* dl, ImVec2 pos, const std::string& text, ImU32 bg, ImU32 fg, ImFont* font = nullptr, float height = 22.0f);
    float badgeWidth(const std::string& text, ImFont* font = nullptr, float height = 22.0f);
    void drawAvatar(ImDrawList* dl, ImVec2 pos, float size, const std::string& name, const std::string& photo_rel, float rounding = -1.0f);
    void drawText(ImDrawList* dl, ImFont* font, ImVec2 pos, ImU32 color, const std::string& text);
    ImVec2 textSize(ImFont* font, const std::string& text);
    void drawCentered(ImDrawList* dl, ImFont* font, ImVec2 p, ImVec2 size, ImU32 color, const std::string& text);
    void drawProgress(ImDrawList* dl, ImVec2 pos, float width, float height, double pct, ImU32 color);
    void statusColors(const std::string& status, ImU32& bg, ImU32& fg);
    ImTextureID texture(const std::string& rel_path);
    void clearTextures();
    bool uiButton(const char* label, ImVec2 size, BtnStyle style = BtnStyle::Primary, Icon icon = Icon::None, bool disabled = false);
    bool uiIconButton(Icon icon, const char* tooltip, float size = 34.0f, BtnStyle style = BtnStyle::Ghost, bool disabled = false);
    bool uiInput(const char* label, const char* hint, char* buf, size_t buf_size, float width, ImGuiInputTextFlags flags = 0);
    bool uiCombo(const char* label, const std::vector<std::string>& items, int& index, float width);
    bool uiToggle(const char* label, bool* value);
    bool uiCheckbox(const char* label, bool* value);
    bool uiTab(const char* label, bool active, ImVec2 size);
    bool beginModal(const char* id, const char* title, ImVec2 size);
    void endModal();
    void drawToasts();
    void drawPageHeader(const char* title, const char* subtitle);
    void drawStatCard(ImVec2 pos, ImVec2 size, const char* title, const std::string& value, const std::string& sub, Icon icon, ImU32 color);
    void refreshDashboard(bool force = false);
    void refreshPersons(bool force = false);
    void refreshAttendance(bool force = false);
    void refreshReport(bool force = false);
    void refreshCapture(bool force = false);
    void syncSettingsBuffers();
    void applySettingsToBuffers();
    void openPersonModal(bool edit, const Person* p = nullptr);
    void openAttendanceModal(bool edit, const Attendance* a = nullptr);
    void openConfirm(int action, const std::string& title, const std::string& message, const std::string& button, int style);
    void executeConfirm();
    void doSwitchDatabase(const std::string& type);
    MySqlConfig currentDbForm() const;
    void handleScanResult(const ScanResult& r);
    void startSerialIfNeeded();

    // pages
    void renderLogin();
    void renderMain();
    void renderSidebar(float width, float height);
    void renderLogPanel(float x, float y, float width, float height);
    void renderFooter(float width, float y, float height);
    void renderDashboard(ImVec2 pos, ImVec2 size);
    void renderPersons(ImVec2 pos, ImVec2 size, const std::string& type);
    void renderAttendance(ImVec2 pos, ImVec2 size);
    void renderReport(ImVec2 pos, ImVec2 size);
    void renderSettings(ImVec2 pos, ImVec2 size);
    void renderPersonModal();
    void renderPersonDeleteModal();
    void renderAttendanceModal();
    void renderAttendanceDeleteModal();
    void renderImportResultModal();
    void renderConfirmModal();
    void renderCapture();

    App& app_;
    HWND hwnd_ = nullptr;
    ID3D11Device* device_ = nullptr;
    UIState st_;
    Theme th_;
    std::string applied_theme_;
    std::string applied_accent_;
    std::map<std::string, TextureEntry> textures_;

    ImFont* font_body_ = nullptr;
    ImFont* font_body_sm_ = nullptr;
    ImFont* font_semibold_ = nullptr;
    ImFont* font_semibold_sm_ = nullptr;
    ImFont* font_bold_sm_ = nullptr;
    ImFont* font_bold_ = nullptr;
    ImFont* font_h2_ = nullptr;
    ImFont* font_h1_ = nullptr;
    ImFont* font_big_ = nullptr;
    ImFont* font_huge_ = nullptr;
    ImFont* font_mono_ = nullptr;
    ImFont* font_mono_lg_ = nullptr;
    ImFont* font_clock_ = nullptr;
};
