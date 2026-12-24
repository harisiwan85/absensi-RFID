#include "ui.hpp"

#include "util.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {
double nowSec() { return ImGui::GetTime(); }

ImU32 withAlpha(ImU32 c, int a) { return (c & ~IM_COL32_A_MASK) | (static_cast<ImU32>(a) << IM_COL32_A_SHIFT); }
ImU32 mixColor(ImU32 a, ImU32 b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    int ar = (a >> IM_COL32_R_SHIFT) & 0xFF, ag = (a >> IM_COL32_G_SHIFT) & 0xFF, ab = (a >> IM_COL32_B_SHIFT) & 0xFF;
    int br = (b >> IM_COL32_R_SHIFT) & 0xFF, bg = (b >> IM_COL32_G_SHIFT) & 0xFF, bb = (b >> IM_COL32_B_SHIFT) & 0xFF;
    return IM_COL32(static_cast<int>(ar + (br - ar) * t), static_cast<int>(ag + (bg - ag) * t), static_cast<int>(ab + (bb - ab) * t), 255);
}
ImU32 lighten(ImU32 c, float t) { return mixColor(c, IM_COL32(255, 255, 255, 255), t); }
}  // namespace

void UI::render() {
    if (st_.view == View::Login) renderLogin();
    else if (st_.view == View::Main) renderMain();
    else renderCapture();
}

void UI::setView(View v) {
    if (st_.view == View::Capture && v != View::Capture) stopSerial();
    st_.view = v;
    if (v == View::Login) {
        st_.logged_in = false;
        st_.login_pass[0] = 0;
        st_.login_error.clear();
        st_.show_login_pass = false;
        st_.settings_initialized = false;
    } else if (v == View::Main) {
        refreshDashboard(true);
        refreshPersons(true);
        refreshAttendance(true);
        refreshReport(true);
        if (!st_.settings_initialized) {
            applySettingsToBuffers();
            st_.settings_initialized = true;
        }
    } else if (v == View::Capture) {
        st_.cap_uid[0] = 0;
        st_.cap_focus = true;
        st_.cap_has_result = false;
        st_.cap_tab = 0;
        st_.capture_loaded = false;
        st_.capture_serial_started = false;
        st_.serial_attempted = false;
        st_.serial_ok = false;
        st_.serial_status.clear();
        refreshCapture(true);
    }
}

void UI::setPage(Page p) {
    st_.page = p;
    if (p == Page::Dashboard) refreshDashboard(true);
    else if (p == Page::Siswa || p == Page::Guru) {
        st_.person_filter.type = (p == Page::Siswa) ? "siswa" : "guru";
        st_.person_filter.kelas.clear();
        st_.person_search[0] = 0;
        st_.person_filter.search.clear();
        st_.person_filter.status.clear();
        st_.person_page = 1;
        refreshPersons(true);
    } else if (p == Page::Rekap) refreshAttendance(true);
    else if (p == Page::Laporan) refreshReport(true);
    else if (p == Page::Settings) {
        if (!st_.settings_initialized) {
            applySettingsToBuffers();
            st_.settings_initialized = true;
        }
    }
}

void UI::autoLogin() {
    st_.logged_in = true;
    st_.page = Page::Dashboard;
    setView(View::Main);
}

void UI::openCapture() {
    setView(View::Capture);
}

void UI::closeCapture() {
    if (st_.logged_in) setView(View::Main);
    else setView(View::Login);
}

void UI::refreshDashboard(bool force) {
    if (!force && st_.dash_loaded && st_.dash_version == app_.dataVersion() && nowSec() - st_.dash_time < 10.0) return;
    st_.dash = app_.dashboard(util::todayDate());
    st_.dash_version = app_.dataVersion();
    st_.dash_time = nowSec();
    st_.dash_loaded = true;
}

void UI::refreshPersons(bool force) {
    if (!force && st_.person_loaded && st_.person_data_version == app_.dataVersion() && nowSec() - st_.person_data_time < 15.0) return;
    st_.person_filter.page = st_.person_page;
    st_.person_filter.limit = st_.person_limit;
    st_.person_filter.search = st_.person_search;
    st_.person_data = app_.listPersons(st_.person_filter);
    st_.person_data_version = app_.dataVersion();
    st_.person_data_time = nowSec();
    st_.person_loaded = true;
}

void UI::refreshAttendance(bool force) {
    if (!force && st_.att_loaded && st_.att_data_version == app_.dataVersion() && nowSec() - st_.att_data_time < 15.0) return;
    st_.att_filter.page = st_.att_page;
    st_.att_filter.limit = st_.att_limit;
    st_.att_filter.date_from = util::trim(st_.att_date_from);
    st_.att_filter.date_to = util::trim(st_.att_date_to);
    st_.att_filter.search = st_.att_search;
    st_.att_data = app_.listAttendance(st_.att_filter);
    st_.att_summary = app_.attendanceSummary(st_.att_filter);
    st_.att_data_version = app_.dataVersion();
    st_.att_data_time = nowSec();
    st_.att_loaded = true;
}

void UI::refreshReport(bool force) {
    if (!force && st_.report_loaded && st_.report_version == app_.dataVersion() && nowSec() - st_.report_time < 15.0) return;
    st_.report_data = app_.report(st_.report_from, st_.report_to);
    st_.report_version = app_.dataVersion();
    st_.report_time = nowSec();
    st_.report_loaded = true;
}

void UI::refreshCapture(bool force) {
    if (!force && st_.capture_loaded && st_.capture_version == app_.dataVersion() && nowSec() - st_.capture_time < 2.5) return;
    st_.capture = app_.captureOverview();
    st_.capture_version = app_.dataVersion();
    st_.capture_time = nowSec();
    st_.capture_loaded = true;
}

void UI::applySettingsToBuffers() {
    const Config& c = app_.config();
    std::snprintf(st_.set_entry, sizeof(st_.set_entry), "%s", c.entry_time.c_str());
    std::snprintf(st_.set_late, sizeof(st_.set_late), "%s", c.late_time.c_str());
    st_.set_delay = c.checkout_delay_minutes;
    std::snprintf(st_.set_year, sizeof(st_.set_year), "%s", c.academic_year.c_str());
    std::snprintf(st_.set_semester, sizeof(st_.set_semester), "%s", c.semester.c_str());
    st_.set_reader_mode = c.reader_mode == "serial" ? 1 : 0;
    std::snprintf(st_.set_reader_port, sizeof(st_.set_reader_port), "%s", c.serial_port.c_str());
    st_.set_reader_baud_idx = 0;
    const int bauds[] = {9600, 19200, 38400, 57600, 115200};
    for (int i = 0; i < 5; ++i) if (bauds[i] == c.serial_baud) st_.set_reader_baud_idx = i;
    std::snprintf(st_.set_school_name, sizeof(st_.set_school_name), "%s", c.school_name.c_str());
    std::snprintf(st_.set_school_npsn, sizeof(st_.set_school_npsn), "%s", c.school_npsn.c_str());
    std::snprintf(st_.set_school_address, sizeof(st_.set_school_address), "%s", c.school_address.c_str());
    std::snprintf(st_.set_headmaster, sizeof(st_.set_headmaster), "%s", c.headmaster.c_str());
    std::snprintf(st_.set_db_host, sizeof(st_.set_db_host), "%s", c.mysql.host.c_str());
    std::snprintf(st_.set_db_port, sizeof(st_.set_db_port), "%d", c.mysql.port);
    std::snprintf(st_.set_db_name, sizeof(st_.set_db_name), "%s", c.mysql.database.c_str());
    std::snprintf(st_.set_db_user, sizeof(st_.set_db_user), "%s", c.mysql.user.c_str());
    std::snprintf(st_.set_db_pass, sizeof(st_.set_db_pass), "%s", c.mysql.password.c_str());
    st_.show_db_pass = false;
    st_.db_tested = false;
    st_.db_test_ok = false;
    st_.db_test_msg.clear();
    st_.acc_current[0] = 0;
    std::snprintf(st_.acc_user, sizeof(st_.acc_user), "%s", c.admin_user.c_str());
    st_.acc_new[0] = 0;
    st_.acc_confirm[0] = 0;
    st_.show_acc = false;
}

void UI::syncSettingsBuffers() {
    applySettingsToBuffers();
}

MySqlConfig UI::currentDbForm() const {
    MySqlConfig c;
    c.host = util::trim(st_.set_db_host);
    c.port = util::parseInt(st_.set_db_port, 3306);
    c.database = util::trim(st_.set_db_name);
    c.user = util::trim(st_.set_db_user);
    c.password = st_.set_db_pass;
    return c;
}

void UI::openConfirm(int action, const std::string& title, const std::string& message, const std::string& button, int style) {
    st_.confirm_open = true;
    st_.confirm_action = action;
    st_.confirm_title = title;
    st_.confirm_message = message;
    st_.confirm_button = button;
    st_.confirm_style = style;
}

void UI::executeConfirm() {
    int action = st_.confirm_action;
    st_.confirm_open = false;
    std::string err;
    if (action == 1) {
        doSwitchDatabase(st_.pending_switch_type);
    } else if (action == 2) {
        if (app_.resetAttendance(err)) {
            toast("Semua data absensi berhasil dihapus", 1);
            st_.dash_loaded = st_.person_loaded = st_.att_loaded = st_.report_loaded = st_.capture_loaded = false;
            refreshDashboard(true); refreshAttendance(true); refreshReport(true);
        } else toast("Gagal menghapus absensi: " + err, 3);
    } else if (action == 3) {
        if (app_.resetDemo(err)) {
            toast("Data berhasil direset ke data demo", 1);
            st_.dash_loaded = st_.person_loaded = st_.att_loaded = st_.report_loaded = st_.capture_loaded = false;
            refreshDashboard(true); refreshPersons(true); refreshAttendance(true); refreshReport(true);
        } else toast("Gagal reset data: " + err, 3);
    } else if (action == 4) {
        if (app_.restoreBackup(st_.pending_restore_path, err)) {
            toast("Backup berhasil dipulihkan", 1);
            st_.dash_loaded = st_.person_loaded = st_.att_loaded = st_.report_loaded = st_.capture_loaded = false;
            refreshDashboard(true); refreshPersons(true); refreshAttendance(true); refreshReport(true);
        } else toast("Restore gagal: " + err, 3);
    } else if (action == 5) {
        app_.clearLogs();
        toast("Log dibersihkan", 1);
    }
}

void UI::doSwitchDatabase(const std::string& type) {
    MySqlConfig cfg = currentDbForm();
    std::string err;
    bool ok = app_.switchDatabase(type, cfg, st_.migrate_db, err);
    if (ok) {
        toast(std::string("Database aktif: ") + (type == "mysql" ? "MySQL" : "Excel Workbook"), 1);
        applySettingsToBuffers();
        st_.dash_loaded = st_.person_loaded = st_.att_loaded = st_.report_loaded = st_.capture_loaded = false;
        refreshDashboard(true);
        refreshPersons(true);
        refreshAttendance(true);
        refreshReport(true);
    } else {
        toast("Gagal beralih database: " + err, 3);
        st_.db_tested = true;
        st_.db_test_ok = false;
        st_.db_test_msg = err;
    }
}

// ---------------- LOGIN ----------------

void UI::renderLogin() {
    applyTheme();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    float W = ds.x, H = ds.y;
    float leftW = std::max(360.0f, W * 0.44f);

    dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), th_.contentBg);
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(leftW, H), th_.sidebarBg);
    dl->AddCircle(ImVec2(leftW * 0.86f, H * 0.20f), 190.0f, withAlpha(th_.accent, 28), 0, 2.0f);
    dl->AddCircle(ImVec2(leftW * 0.86f, H * 0.20f), 250.0f, withAlpha(th_.accent, 16), 0, 2.0f);
    dl->AddCircleFilled(ImVec2(leftW * 0.10f, H * 0.92f), 150.0f, withAlpha(th_.accent, 18));

    // Brand
    ImVec2 bp(52.0f, 40.0f);
    drawText(dl, font_huge_, bp, IM_COL32(255, 255, 255, 255), "AbsenRFID");
    ImVec2 bw = textSize(font_huge_, "AbsenRFID");
    dl->AddCircleFilled(ImVec2(bp.x + bw.x + 10.0f, bp.y + 46.0f), 6.0f, th_.accent);
    drawText(dl, font_body_, ImVec2(bp.x + 2.0f, bp.y + 66.0f), th_.sidebarMuted, "Sistem Absensi Siswa & Guru Berbasis RFID");
    drawText(dl, font_h2_, ImVec2(bp.x + 2.0f, bp.y + 120.0f), IM_COL32(241, 245, 249, 255), "Tap kartu, absensi tercatat.");
    drawText(dl, font_h2_, ImVec2(bp.x + 2.0f, bp.y + 156.0f), th_.accent, "Data langsung tampil.");

    struct Feature { Icon icon; const char* title; const char* desc; };
    Feature feats[] = {
        {Icon::Scan, "Tap Kartu RFID", "Reader USB keyboard wedge atau serial COM"},
        {Icon::Camera, "Foto & Data Otomatis", "Profil siswa/guru muncul saat kartu dibaca"},
        {Icon::Database, "Excel & MySQL", "Pilih database, migrasi data sekali klik"},
    };
    float fy = bp.y + 200.0f;
    for (const auto& f : feats) {
        ImVec2 ip(bp.x + 2.0f, fy);
        dl->AddRectFilled(ip, ImVec2(ip.x + 40.0f, ip.y + 40.0f), withAlpha(th_.accent, 45), 11.0f);
        drawIcon(dl, f.icon, ImVec2(ip.x + 20.0f, ip.y + 20.0f), 20.0f, lighten(th_.accent, 0.35f));
        drawText(dl, font_semibold_, ImVec2(ip.x + 54.0f, ip.y - 2.0f), IM_COL32(241, 245, 249, 255), f.title);
        drawText(dl, font_body_sm_, ImVec2(ip.x + 54.0f, ip.y + 24.0f), th_.sidebarMuted, f.desc);
        fy += 58.0f;
    }

    // Kartu RFID dekoratif (diletakkan di bawah daftar fitur agar tidak tumpang tindih)
    float cardY = std::max(fy + 10.0f, H - 34.0f - 14.0f - 140.0f);
    ImVec2 cp(52.0f, cardY), cp2(52.0f + 280.0f, cardY + 140.0f);
    dl->AddRectFilled(ImVec2(cp.x, cp.y + 6.0f), ImVec2(cp2.x, cp2.y + 6.0f), IM_COL32(0, 0, 0, 70), 18.0f);
    dl->AddRectFilled(cp, cp2, withAlpha(th_.accent, 180), 18.0f);
    dl->AddRectFilled(ImVec2(cp.x + 140.0f, cp.y), cp2, withAlpha(IM_COL32(255, 255, 255, 255), 18), 18.0f, ImDrawFlags_RoundCornersRight);
    dl->AddRectFilled(ImVec2(cp.x + 20.0f, cp.y + 16.0f), ImVec2(cp.x + 60.0f, cp.y + 44.0f), IM_COL32(255, 255, 255, 220), 6.0f);
    dl->AddLine(ImVec2(cp.x + 40.0f, cp.y + 16.0f), ImVec2(cp.x + 40.0f, cp.y + 44.0f), withAlpha(th_.accent, 180), 1.5f);
    dl->AddLine(ImVec2(cp.x + 20.0f, cp.y + 30.0f), ImVec2(cp.x + 60.0f, cp.y + 30.0f), withAlpha(th_.accent, 180), 1.5f);
    drawText(dl, font_semibold_sm_, ImVec2(cp.x + 20.0f, cp.y + 48.0f), IM_COL32(255, 255, 255, 235), "KARTU ABSENSI");
    drawText(dl, font_mono_, ImVec2(cp.x + 20.0f, cp.y + 70.0f), IM_COL32(255, 255, 255, 200), "RFID  •  13.56 MHz");
    drawText(dl, font_mono_lg_, ImVec2(cp.x + 20.0f, cp.y + 90.0f), IM_COL32(255, 255, 255, 255), "1001 0000 01");
    drawIcon(dl, Icon::Wifi, ImVec2(cp.x + 234.0f, cp.y + 36.0f), 32.0f, IM_COL32(255, 255, 255, 230), 2.0f);
    drawText(dl, font_body_sm_, ImVec2(52.0f, H - 34.0f), th_.sidebarMuted, "AbsenRFID v" + app_.version() + " • Build " + app_.buildDate());

    // Panel kanan
    ImGui::SetCursorScreenPos(ImVec2(W - 56.0f, 24.0f));
    if (uiIconButton(Icon::Palette, "Ganti tema terang/gelap", 36.0f, BtnStyle::Secondary)) {
        std::string nt = app_.config().theme == "dark" ? "light" : "dark";
        app_.updateAppearance(nt, app_.config().accent, app_.config().sound_enabled, app_.config().show_log_panel, app_.config().kiosk_fullscreen);
        applied_theme_.clear();
        applyTheme();
    }

    float cardW = 430.0f, cardH = 630.0f;
    float cx = leftW + (W - leftW - cardW) * 0.5f;
    float cy = (H - cardH) * 0.5f;
    drawCard(dl, ImVec2(cx, cy), ImVec2(cardW, cardH), 18.0f);
    float ix = cx + 34.0f, iw = cardW - 68.0f;
    float y = cy + 34.0f;
    drawBadge(dl, ImVec2(ix, y), "PANEL ADMIN", th_.accentSoft, th_.accentText, font_semibold_sm_, 24.0f);
    y += 36.0f;
    drawText(dl, font_h1_, ImVec2(ix, y), th_.text, "Masuk ke Panel Admin");
    y += 38.0f;
    drawText(dl, font_body_sm_, ImVec2(ix, y), th_.textMuted, "Kelola data absensi siswa dan guru dengan mudah.");
    y += 34.0f;

    ImGui::SetCursorScreenPos(ImVec2(ix, y));
    uiInput("Username", "Masukkan username", st_.login_user, sizeof(st_.login_user), iw);
    y = ImGui::GetCursorScreenPos().y + 6.0f;
    ImGui::SetCursorScreenPos(ImVec2(ix, y));
    uiInput("Password", "Masukkan password", st_.login_pass, sizeof(st_.login_pass), iw, st_.show_login_pass ? 0 : ImGuiInputTextFlags_Password);
    y = ImGui::GetCursorScreenPos().y + 2.0f;
    ImGui::SetCursorScreenPos(ImVec2(ix, y));
    uiCheckbox("Tampilkan password", &st_.show_login_pass);
    ImGui::SetCursorScreenPos(ImVec2(ix + 220.0f, y));
    uiCheckbox("Ingat saya", &st_.remember_login);
    y += 34.0f;

    if (!st_.login_error.empty()) {
        ImVec2 ep(ix, y), ep2(ix + iw, y + 46.0f);
        dl->AddRectFilled(ep, ep2, th_.dangerSoft, 10.0f);
        drawIcon(dl, Icon::Warning, ImVec2(ix + 20.0f, y + 23.0f), 16.0f, th_.danger);
        drawText(dl, font_body_sm_, ImVec2(ix + 38.0f, y + 11.0f), th_.danger, st_.login_error);
        y += 56.0f;
    }

    bool enter = ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter);
    auto attempt = [&]() {
        std::string err;
        if (app_.login(st_.login_user, st_.login_pass, err)) {
            st_.logged_in = true;
            st_.login_error.clear();
            st_.login_pass[0] = 0;
            app_.config().remember_login = st_.remember_login;
            app_.saveConfig();
            setView(View::Main);
        } else {
            st_.login_error = err;
        }
    };
    ImGui::SetCursorScreenPos(ImVec2(ix, y));
    if (uiButton("Masuk ke Panel", ImVec2(iw, 44.0f), BtnStyle::Primary, Icon::ArrowRight)) attempt();
    if (enter && st_.view == View::Login) attempt();
    if (st_.view != View::Login) return;
    y += 54.0f;
    ImGui::SetCursorScreenPos(ImVec2(ix, y));
    if (uiButton("Buka Kiosk Absensi", ImVec2(iw, 40.0f), BtnStyle::Secondary, Icon::Scan)) openCapture();
    y += 54.0f;

    ImVec2 hp(ix, y), hp2(ix + iw, y + 78.0f);
    dl->AddRectFilled(hp, hp2, th_.cardAlt, 12.0f);
    dl->AddRect(hp, hp2, th_.border, 12.0f, 0, 1.0f);
    drawText(dl, font_semibold_sm_, ImVec2(ix + 14.0f, y + 8.0f), th_.text, "Akun demo");
    drawText(dl, font_mono_, ImVec2(ix + 14.0f, y + 30.0f), th_.textMuted, "admin  /  admin123");
    drawText(dl, font_body_sm_, ImVec2(ix + 14.0f, y + 52.0f), th_.textFaint, "Ubah password di Pengaturan setelah masuk.");
    drawText(dl, font_body_sm_, ImVec2(cx + 34.0f, cy + cardH - 26.0f), th_.textFaint, "Data tersimpan lokal di komputer Anda.");
}

// ---------------- MAIN SHELL ----------------

void UI::renderSidebar(float width, float height) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(width, height), th_.sidebarBg);
    drawText(dl, font_h2_, ImVec2(22.0f, 20.0f), IM_COL32(255, 255, 255, 255), "AbsenRFID");
    ImVec2 bw = textSize(font_h2_, "AbsenRFID");
    dl->AddCircleFilled(ImVec2(22.0f + bw.x + 7.0f, 36.0f), 4.0f, th_.accent);
    drawText(dl, font_body_sm_, ImVec2(23.0f, 56.0f), th_.sidebarMuted, "Attendance System");

    float y = 94.0f;
    auto section = [&](const char* label) {
        drawText(dl, font_semibold_sm_, ImVec2(24.0f, y), withAlpha(th_.sidebarMuted, 190), label);
        y += 24.0f;
    };
    auto nav = [&](const char* label, Icon icon, bool active, bool live, bool captureItem) {
        ImVec2 pos(12.0f, y), size(width - 24.0f, 42.0f);
        ImGui::SetCursorScreenPos(pos);
        ImGui::PushID(label);
        ImGui::PushID(static_cast<int>(y));
        bool clicked = ImGui::InvisibleButton("##nav", size);
        bool hovered = ImGui::IsItemHovered();
        ImGui::PopID();
        ImGui::PopID();
        if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImVec2 p2(pos.x + size.x, pos.y + size.y);
        if (active) dl->AddRectFilled(pos, p2, th_.accent, 11.0f);
        else if (hovered) dl->AddRectFilled(pos, p2, th_.sidebarHover, 11.0f);
        ImU32 fg = active ? IM_COL32(255, 255, 255, 255) : (hovered ? IM_COL32(241, 245, 249, 255) : th_.sidebarMuted);
        drawIcon(dl, icon, ImVec2(pos.x + 24.0f, pos.y + 21.0f), 18.0f, fg);
        drawText(dl, active ? font_semibold_ : font_body_, ImVec2(pos.x + 46.0f, pos.y + 10.0f), fg, label);
        if (live) {
            ImVec2 lp(pos.x + size.x - 54.0f, pos.y + 12.0f);
            dl->AddRectFilled(lp, ImVec2(lp.x + 40.0f, lp.y + 18.0f), withAlpha(th_.success, 45), 9.0f);
            dl->AddCircleFilled(ImVec2(lp.x + 10.0f, lp.y + 9.0f), 3.0f, th_.success);
            drawText(dl, font_semibold_sm_, ImVec2(lp.x + 17.0f, lp.y + 1.0f), th_.success, "LIVE");
        }
        y += 46.0f;
        if (clicked) {
            if (captureItem) openCapture();
            else if (std::string(label) == "Dashboard") setPage(Page::Dashboard);
            else if (std::string(label) == "Data Siswa") setPage(Page::Siswa);
            else if (std::string(label) == "Data Guru") setPage(Page::Guru);
            else if (std::string(label) == "Rekap Absensi") setPage(Page::Rekap);
            else if (std::string(label) == "Laporan") setPage(Page::Laporan);
            else if (std::string(label) == "Pengaturan") setPage(Page::Settings);
        }
    };

    section("MENU UTAMA");
    nav("Dashboard", Icon::Dashboard, st_.page == Page::Dashboard, false, false);
    nav("Tap Absensi", Icon::Scan, false, true, true);
    y += 8.0f;
    section("MANAJEMEN");
    nav("Data Siswa", Icon::Person, st_.page == Page::Siswa, false, false);
    nav("Data Guru", Icon::People, st_.page == Page::Guru, false, false);
    nav("Rekap Absensi", Icon::List, st_.page == Page::Rekap, false, false);
    nav("Laporan", Icon::Chart, st_.page == Page::Laporan, false, false);
    y += 8.0f;
    section("SISTEM");
    nav("Pengaturan", Icon::Sliders, st_.page == Page::Settings, false, false);

    // Kartu admin bawah
    float cardH = 58.0f;
    float cardY = height - cardH - 14.0f;
    ImVec2 cp(12.0f, cardY), cp2(width - 12.0f, cardY + cardH);
    dl->AddRectFilled(cp, cp2, th_.sidebarHover, 12.0f);
    drawAvatar(dl, ImVec2(cp.x + 10.0f, cp.y + 11.0f), 36.0f, app_.config().admin_user, "");
    drawText(dl, font_semibold_sm_, ImVec2(cp.x + 54.0f, cp.y + 6.0f), IM_COL32(241, 245, 249, 255), app_.config().admin_user);
    drawText(dl, font_body_sm_, ImVec2(cp.x + 54.0f, cp.y + 28.0f), th_.sidebarMuted, "Administrator");
    ImGui::SetCursorScreenPos(ImVec2(cp2.x - 42.0f, cp.y + 12.0f));
    if (uiIconButton(Icon::Logout, "Keluar dari panel admin", 34.0f, BtnStyle::Ghost)) {
        app_.logger().ok("Logout admin: " + app_.config().admin_user);
        if (app_.config().remember_login) {
            app_.config().remember_login = false;
            app_.saveConfig();
        }
        setView(View::Login);
    }
}

void UI::renderLogPanel(float x, float y, float width, float height) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(ImVec2(x, y), ImVec2(x + width, y + height), th_.logBg);
    dl->AddLine(ImVec2(x, y), ImVec2(x, y + height), withAlpha(IM_COL32(255, 255, 255, 255), 18), 1.0f);
    drawText(dl, font_bold_, ImVec2(x + 18.0f, y + 14.0f), IM_COL32(255, 255, 255, 255), "Log");
    drawText(dl, font_body_sm_, ImVec2(x + 18.0f, y + 44.0f), th_.logMuted, "aktivitas capture & sistem");
    ImGui::SetCursorScreenPos(ImVec2(x + width - 18.0f - 96.0f, y + 16.0f));
    if (uiButton("Clear Log", ImVec2(96.0f, 32.0f), BtnStyle::Secondary)) {
        app_.clearLogs();
        toast("Log dibersihkan", 1);
    }
    dl->AddLine(ImVec2(x + 16.0f, y + 76.0f), ImVec2(x + width - 16.0f, y + 76.0f), withAlpha(IM_COL32(255, 255, 255, 255), 22), 1.0f);

    ImGui::SetCursorScreenPos(ImVec2(x + 14.0f, y + 86.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(4, 2));
    ImGui::BeginChild("##logscroll", ImVec2(width - 22.0f, height - 98.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
    auto entries = app_.logger().entries();
    static size_t lastLogCount = 0;
    if (entries.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, th_.logMuted);
        ImGui::TextWrapped("Belum ada aktivitas. Log akan muncul di sini.");
        ImGui::PopStyleColor();
    }
    for (const auto& e : entries) {
        std::string tm = e.ts.size() >= 19 ? e.ts.substr(11, 8) : e.ts;
        ImU32 lc = th_.info;
        if (e.level == "OK") lc = th_.success;
        else if (e.level == "WARN") lc = th_.warning;
        else if (e.level == "ERR") lc = th_.danger;
        if (th_.dark) {
            if (e.level == "OK") lc = IM_COL32(74, 222, 128, 255);
            else if (e.level == "WARN") lc = IM_COL32(251, 191, 36, 255);
            else if (e.level == "ERR") lc = IM_COL32(248, 113, 113, 255);
            else lc = IM_COL32(96, 165, 250, 255);
        } else {
            if (e.level == "OK") lc = IM_COL32(74, 222, 128, 255);
            else if (e.level == "WARN") lc = IM_COL32(251, 191, 36, 255);
            else if (e.level == "ERR") lc = IM_COL32(248, 113, 113, 255);
            else lc = IM_COL32(125, 211, 252, 255);
        }
        ImGui::PushFont(font_mono_);
        ImGui::PushStyleColor(ImGuiCol_Text, th_.logMuted);
        ImGui::Text("[%s]", tm.c_str());
        ImGui::PopStyleColor();
        ImGui::SameLine(0.0f, 6.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, lc);
        ImGui::Text("%s", e.level.c_str());
        ImGui::PopStyleColor();
        ImGui::PopFont();
        ImGui::PushStyleColor(ImGuiCol_Text, th_.logText);
        ImGui::PushTextWrapPos(width - 38.0f);
        ImGui::TextWrapped("%s", e.message.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        ImGui::Dummy(ImVec2(0.0f, 3.0f));
    }
    if (entries.size() != lastLogCount) {
        ImGui::SetScrollHereY(1.0f);
        lastLogCount = entries.size();
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
}

void UI::renderFooter(float width, float y, float height) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(ImVec2(0, y), ImVec2(width, y + height), th_.footerBg);
    drawText(dl, font_body_sm_, ImVec2(22.0f, y + 5.0f), th_.footerText, "Dibuat oleh Tim AbsenRFID  •  " + app_.config().school_name);
    std::string right = "AbsenRFID v" + app_.version() + "  •  Build " + app_.buildDate();
    ImVec2 ts = textSize(font_body_sm_, right);
    drawText(dl, font_body_sm_, ImVec2(width - ts.x - 22.0f, y + 5.0f), th_.footerText, right);
}

void UI::renderMain() {
    applyTheme();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    float W = ds.x, H = ds.y;
    float footerH = 32.0f;
    float sidebarW = 232.0f;
    bool showLog = app_.config().show_log_panel && W >= 1120.0f;
    float logW = showLog ? 300.0f : 0.0f;
    float contentX = sidebarW, contentW = W - sidebarW - logW;
    float bodyTop = 84.0f;
    float bodyH = H - footerH;

    dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), th_.contentBg);
    renderSidebar(sidebarW, bodyH);
    if (showLog) renderLogPanel(W - logW, 0.0f, logW, bodyH);
    renderFooter(W, H - footerH, footerH);

    // Topbar
    const char* title = "Dashboard";
    const char* subtitle = "Ringkasan kehadiran siswa dan guru hari ini";
    if (st_.page == Page::Siswa) { title = "Data Siswa"; subtitle = "Kelola data siswa, kartu RFID, dan foto profil"; }
    else if (st_.page == Page::Guru) { title = "Data Guru"; subtitle = "Kelola data guru, kartu RFID, dan foto profil"; }
    else if (st_.page == Page::Rekap) { title = "Rekap Absensi"; subtitle = "Pantau, filter, dan kelola riwayat absensi"; }
    else if (st_.page == Page::Laporan) { title = "Laporan"; subtitle = "Analisis kehadiran per periode, kelas, dan tipe pengguna"; }
    else if (st_.page == Page::Settings) { title = "Pengaturan"; subtitle = "Tampilan, database, absensi, sekolah, akun, dan data"; }
    drawText(dl, font_h1_, ImVec2(contentX + 24.0f, 14.0f), th_.text, title);
    drawText(dl, font_body_sm_, ImVec2(contentX + 24.0f, 54.0f), th_.textMuted, subtitle);

    // Status pill + DB badge + log toggle
    std::string dbLabel = app_.storage().kind() == "mysql" ? "MySQL" : "Excel";
    float rightX = contentX + contentW - 22.0f;
    ImGui::SetCursorScreenPos(ImVec2(rightX - 34.0f, 24.0f));
    if (uiIconButton(Icon::List, "Tampilkan / sembunyikan panel log", 34.0f, BtnStyle::Secondary)) {
        app_.config().show_log_panel = !app_.config().show_log_panel;
        app_.saveConfig();
    }
    rightX -= 46.0f;
    ImVec2 dbTs = textSize(font_semibold_sm_, dbLabel);
    float dbW = dbTs.x + 46.0f;
    ImVec2 dbp(rightX - dbW, 24.0f), dbp2(rightX, 58.0f);
    dl->AddRectFilled(dbp, dbp2, th_.cardBg, 17.0f);
    dl->AddRect(dbp, dbp2, th_.border, 17.0f, 0, 1.0f);
    drawIcon(dl, app_.storage().kind() == "mysql" ? Icon::Database : Icon::Excel, ImVec2(dbp.x + 18.0f, dbp.y + 17.0f), 15.0f, th_.accent);
    drawText(dl, font_semibold_sm_, ImVec2(dbp.x + 32.0f, dbp.y + 9.0f), th_.text, dbLabel);
    rightX -= dbW + 10.0f;
    std::string pill = "Ready • Connected";
    ImVec2 pillTs = textSize(font_semibold_sm_, pill);
    float pillW = pillTs.x + 38.0f;
    ImVec2 pp(rightX - pillW, 24.0f), pp2(rightX, 58.0f);
    dl->AddRectFilled(pp, pp2, th_.successSoft, 17.0f);
    dl->AddCircleFilled(ImVec2(pp.x + 16.0f, pp.y + 17.0f), 4.0f, th_.success);
    drawText(dl, font_semibold_sm_, ImVec2(pp.x + 27.0f, pp.y + 9.0f), th_.success, pill);

    // Content
    ImGui::SetCursorScreenPos(ImVec2(contentX, bodyTop));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::BeginChild("##content", ImVec2(contentW, bodyH - bodyTop), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
    ImGui::SetCursorPos(ImVec2(24.0f, 10.0f));
    ImVec2 cpos = ImGui::GetCursorScreenPos();
    ImVec2 csize(contentW - 48.0f, bodyH - bodyTop - 20.0f);
    if (st_.page == Page::Dashboard) renderDashboard(cpos, csize);
    else if (st_.page == Page::Siswa) renderPersons(cpos, csize, "siswa");
    else if (st_.page == Page::Guru) renderPersons(cpos, csize, "guru");
    else if (st_.page == Page::Rekap) renderAttendance(cpos, csize);
    else if (st_.page == Page::Laporan) renderReport(cpos, csize);
    else if (st_.page == Page::Settings) renderSettings(cpos, csize);
    ImGui::EndChild();
    ImGui::PopStyleVar();

    // Modals
    if (st_.person_modal_open && !ImGui::IsPopupOpen("##modal_person")) ImGui::OpenPopup("##modal_person");
    renderPersonModal();
    if (!ImGui::IsPopupOpen("##modal_person")) st_.person_modal_open = false;

    if (st_.person_delete_open && !ImGui::IsPopupOpen("##modal_person_delete")) ImGui::OpenPopup("##modal_person_delete");
    renderPersonDeleteModal();
    if (!ImGui::IsPopupOpen("##modal_person_delete")) st_.person_delete_open = false;

    if (st_.att_modal_open && !ImGui::IsPopupOpen("##modal_attendance")) ImGui::OpenPopup("##modal_attendance");
    renderAttendanceModal();
    if (!ImGui::IsPopupOpen("##modal_attendance")) st_.att_modal_open = false;

    if (st_.att_delete_open && !ImGui::IsPopupOpen("##modal_attendance_delete")) ImGui::OpenPopup("##modal_attendance_delete");
    renderAttendanceDeleteModal();
    if (!ImGui::IsPopupOpen("##modal_attendance_delete")) st_.att_delete_open = false;

    if (st_.import_result_open && !ImGui::IsPopupOpen("##modal_import_result")) ImGui::OpenPopup("##modal_import_result");
    renderImportResultModal();
    if (!ImGui::IsPopupOpen("##modal_import_result")) st_.import_result_open = false;

    if (st_.confirm_open && !ImGui::IsPopupOpen("##modal_confirm")) ImGui::OpenPopup("##modal_confirm");
    renderConfirmModal();
    if (!ImGui::IsPopupOpen("##modal_confirm")) st_.confirm_open = false;

    drawToasts();
}

// ---------------- DASHBOARD ----------------

void UI::renderDashboard(ImVec2 pos, ImVec2 size) {
    refreshDashboard();
    const DashboardData& d = st_.dash;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float W = size.x;
    float gap = 14.0f;
    bool compactStats = W < 1000.0f;
    float cardW = compactStats ? (W - gap) / 2.0f : (W - gap * 3.0f) / 4.0f;
    float statH = 124.0f;
    float y = pos.y;
    auto statPos = [&](int i) {
        if (compactStats) return ImVec2(pos.x + (i % 2) * (cardW + gap), y + (i / 2) * (statH + gap));
        return ImVec2(pos.x + (cardW + gap) * i, y);
    };

    drawStatCard(statPos(0), ImVec2(cardW, statH), "Total Siswa", std::to_string(d.total_siswa),
                 std::to_string(d.by_type[0].total) + " siswa aktif", Icon::People, th_.info);
    drawStatCard(statPos(1), ImVec2(cardW, statH), "Total Guru", std::to_string(d.total_guru),
                 std::to_string(d.by_type[1].total) + " guru aktif", Icon::Person, th_.violet);
    {
        char sub[96];
        std::snprintf(sub, sizeof(sub), "%.1f%% • Hadir %d, Terlambat %d", d.attendance_rate, d.hadir, d.terlambat);
        drawStatCard(statPos(2), ImVec2(cardW, statH), "Kehadiran Hari Ini", std::to_string(d.hadir + d.terlambat),
                     sub, Icon::CheckCircle, th_.success);
    }
    {
        char sub[96];
        std::snprintf(sub, sizeof(sub), "Izin %d • Sakit %d • Alpa %d", d.izin, d.sakit, d.alpa);
        drawStatCard(statPos(3), ImVec2(cardW, statH), "Belum Absen", std::to_string(d.belum),
                     sub, Icon::Clock, th_.warning);
    }
    y += (compactStats ? 2.0f : 1.0f) * (statH + gap);

    // Baris 2: tren + komposisi
    float leftW = std::floor((W - gap) * 0.62f);
    float rightW = W - gap - leftW;
    float row2H = 280.0f;
    ImVec2 lp(pos.x, y), rp(pos.x + leftW + gap, y);
    drawCard(dl, lp, ImVec2(leftW, row2H));
    drawText(dl, font_bold_, ImVec2(lp.x + 18.0f, lp.y + 14.0f), th_.text, "Tren Kehadiran 7 Hari");
    drawText(dl, font_body_sm_, ImVec2(lp.x + 18.0f, lp.y + 42.0f), th_.textMuted, "Jumlah hadir dan terlambat per hari");
    // Legend
    {
        float wH = textSize(font_body_sm_, "Hadir").x;
        float wT = textSize(font_body_sm_, "Terlambat").x;
        float txT = lp.x + leftW - 18.0f - wT;
        float dotT = txT - 12.0f;
        float txH = dotT - 18.0f - wH;
        float dotH = txH - 12.0f;
        dl->AddCircleFilled(ImVec2(dotH, lp.y + 30.0f), 4.0f, th_.accent);
        drawText(dl, font_body_sm_, ImVec2(txH, lp.y + 20.0f), th_.textMuted, "Hadir");
        dl->AddCircleFilled(ImVec2(dotT, lp.y + 30.0f), 4.0f, th_.warning);
        drawText(dl, font_body_sm_, ImVec2(txT, lp.y + 20.0f), th_.textMuted, "Terlambat");
    }

    float chartX = lp.x + 48.0f, chartY = lp.y + 82.0f, chartW = leftW - 68.0f, chartH = row2H - 82.0f - 40.0f;
    int maxVal = std::max(1, d.total_active);
    for (const auto& t : d.trend) maxVal = std::max(maxVal, t.hadir + t.terlambat);
    for (int i = 0; i <= 4; ++i) {
        float gy = chartY + chartH - chartH * i / 4.0f;
        dl->AddLine(ImVec2(chartX, gy), ImVec2(chartX + chartW, gy), withAlpha(th_.border, 160), 1.0f);
        std::string lbl = std::to_string(maxVal * i / 4);
        ImVec2 ts = textSize(font_body_sm_, lbl);
        drawText(dl, font_body_sm_, ImVec2(chartX - ts.x - 8.0f, gy - ts.y * 0.5f), th_.textFaint, lbl);
    }
    float groupW = chartW / 7.0f;
    for (int i = 0; i < static_cast<int>(d.trend.size()); ++i) {
        const auto& t = d.trend[i];
        float gx = chartX + groupW * i;
        float bw = std::min(14.0f, groupW * 0.22f);
        float cx = gx + groupW * 0.5f;
        auto bar = [&](float x, int val, ImU32 col) {
            float bh = chartH * static_cast<float>(val) / static_cast<float>(maxVal);
            if (bh > 0.5f) dl->AddRectFilled(ImVec2(x, chartY + chartH - bh), ImVec2(x + bw, chartY + chartH), col, 3.0f, ImDrawFlags_RoundCornersTop);
        };
        bar(cx - bw - 2.0f, t.hadir, th_.accent);
        bar(cx + 2.0f, t.terlambat, th_.warning);
        ImVec2 ts = textSize(font_body_sm_, t.label);
        drawText(dl, font_body_sm_, ImVec2(cx - ts.x * 0.5f, chartY + chartH + 8.0f), th_.textMuted, t.label);
        if (ImGui::IsMouseHoveringRect(ImVec2(gx, chartY), ImVec2(gx + groupW, chartY + chartH))) {
            ImGui::SetTooltip("%s\nHadir: %d\nTerlambat: %d\nIzin: %d • Sakit: %d • Alpa: %d", t.date.c_str(), t.hadir, t.terlambat, t.izin, t.sakit, t.alpa);
        }
    }

    // Donut
    drawCard(dl, rp, ImVec2(rightW, row2H));
    drawText(dl, font_bold_, ImVec2(rp.x + 18.0f, rp.y + 14.0f), th_.text, "Komposisi Hari Ini");
    drawText(dl, font_body_sm_, ImVec2(rp.x + 18.0f, rp.y + 42.0f), th_.textMuted, "Status absensi hari ini");
    int totalAll = d.hadir + d.terlambat + d.izin + d.sakit + d.alpa + d.belum;
    ImVec2 dc(rp.x + 84.0f, rp.y + 164.0f);
    float radius = 56.0f, thick = 16.0f;
    dl->AddCircle(dc, radius, withAlpha(th_.textFaint, 45), 64, thick);
    struct Seg { int val; ImU32 col; };
    Seg segs[] = {{d.hadir, th_.success}, {d.terlambat, th_.warning}, {d.izin, th_.info}, {d.sakit, th_.violet}, {d.alpa, th_.danger}, {d.belum, withAlpha(th_.textFaint, 150)}};
    float a0 = -1.5707963f;
    if (totalAll > 0) {
        for (const auto& s : segs) {
            if (s.val <= 0) continue;
            float a1 = a0 + 6.2831853f * static_cast<float>(s.val) / static_cast<float>(totalAll);
            dl->PathArcTo(dc, radius, a0 + 0.02f, a1 - 0.02f, 48);
            dl->PathStroke(s.col, 0, thick);
            a0 = a1;
        }
    }
    {
        char pct[32];
        std::snprintf(pct, sizeof(pct), "%.0f%%", d.attendance_rate);
        ImVec2 ts = textSize(font_big_, pct);
        drawText(dl, font_big_, ImVec2(dc.x - ts.x * 0.5f, dc.y - ts.y * 0.5f - 4.0f), th_.text, pct);
        ImVec2 ts2 = textSize(font_body_sm_, "Kehadiran");
        drawText(dl, font_body_sm_, ImVec2(dc.x - ts2.x * 0.5f, dc.y + 24.0f), th_.textMuted, "Kehadiran");
    }
    const char* labels[] = {"Hadir", "Terlambat", "Izin", "Sakit", "Alpa", "Belum"};
    int vals[] = {d.hadir, d.terlambat, d.izin, d.sakit, d.alpa, d.belum};
    ImU32 cols[] = {th_.success, th_.warning, th_.info, th_.violet, th_.danger, withAlpha(th_.textFaint, 180)};
    float lx = rp.x + 158.0f, ly = rp.y + 86.0f;
    for (int i = 0; i < 6; ++i) {
        dl->AddCircleFilled(ImVec2(lx + 4.0f, ly + 10.0f), 4.0f, cols[i]);
        drawText(dl, font_body_sm_, ImVec2(lx + 16.0f, ly), th_.textMuted, labels[i]);
        std::string v = std::to_string(vals[i]);
        ImVec2 ts = textSize(font_semibold_sm_, v);
        drawText(dl, font_semibold_sm_, ImVec2(rp.x + rightW - 20.0f - ts.x, ly), th_.text, v);
        ly += 30.0f;
    }
    y += row2H + gap;

    // Baris 3: aktivitas terbaru + pending + akses cepat
    float recentW = leftW;
    float recentH = 420.0f;
    ImVec2 rec(pos.x, y);
    drawCard(dl, rec, ImVec2(recentW, recentH));
    drawText(dl, font_bold_, ImVec2(rec.x + 18.0f, rec.y + 14.0f), th_.text, "Aktivitas Absensi Terbaru");
    drawText(dl, font_body_sm_, ImVec2(rec.x + 18.0f, rec.y + 42.0f), th_.textMuted, "Data absensi yang tercatat hari ini");
    ImGui::SetCursorScreenPos(ImVec2(rec.x + recentW - 126.0f, rec.y + 12.0f));
    if (uiButton("Lihat semua", ImVec2(110.0f, 32.0f), BtnStyle::Ghost, Icon::ArrowRight)) setPage(Page::Rekap);

    float statusX = rec.x + recentW - 16.0f - 78.0f;
    float outX = statusX - 62.0f;
    float inX = outX - 62.0f;
    float nameX = rec.x + 18.0f;
    float hy = rec.y + 76.0f;
    drawText(dl, font_semibold_sm_, ImVec2(nameX, hy), th_.textFaint, "NAMA");
    drawText(dl, font_semibold_sm_, ImVec2(inX, hy), th_.textFaint, "MASUK");
    drawText(dl, font_semibold_sm_, ImVec2(outX, hy), th_.textFaint, "PULANG");
    drawText(dl, font_semibold_sm_, ImVec2(statusX, hy), th_.textFaint, "STATUS");
    dl->AddLine(ImVec2(rec.x + 18.0f, hy + 28.0f), ImVec2(rec.x + recentW - 18.0f, hy + 28.0f), th_.border, 1.0f);
    float ry = hy + 36.0f;
    if (d.recent.empty()) {
        drawText(dl, font_body_, ImVec2(rec.x + 18.0f, ry + 20.0f), th_.textMuted, "Belum ada absensi hari ini. Buka menu Tap Absensi untuk mulai.");
    }
    for (const auto& a : d.recent) {
        if (ry + 50.0f > rec.y + recentH - 8.0f) break;
        drawAvatar(dl, ImVec2(nameX, ry + 6.0f), 34.0f, a.person_name, "", 9.0f);
        drawText(dl, font_semibold_sm_, ImVec2(nameX + 44.0f, ry + 2.0f), th_.text, a.person_name);
        std::string sub = (a.person_type == "siswa" ? "Siswa" : "Guru") + std::string(" • ") + (a.person_group.empty() ? "-" : a.person_group);
        drawText(dl, font_body_sm_, ImVec2(nameX + 44.0f, ry + 24.0f), th_.textMuted, sub);
        drawText(dl, font_mono_, ImVec2(inX, ry + 14.0f), th_.text, a.check_in.empty() ? "-" : a.check_in.substr(0, 5));
        drawText(dl, font_mono_, ImVec2(outX, ry + 14.0f), th_.text, a.check_out.empty() ? "-" : a.check_out.substr(0, 5));
        ImU32 bg, fg;
        statusColors(a.status, bg, fg);
        drawBadge(dl, ImVec2(statusX, ry + 8.0f), a.status, bg, fg);
        dl->AddLine(ImVec2(rec.x + 18.0f, ry + 48.0f), ImVec2(rec.x + recentW - 18.0f, ry + 48.0f), withAlpha(th_.border, 150), 1.0f);
        ry += 50.0f;
    }

    // Kolom kanan
    float rx = pos.x + leftW + gap;
    float pendH = 190.0f;
    ImVec2 pend(rx, y);
    drawCard(dl, pend, ImVec2(rightW, pendH));
    drawText(dl, font_bold_, ImVec2(pend.x + 18.0f, pend.y + 14.0f), th_.text, "Belum Absen Hari Ini");
    drawBadge(dl, ImVec2(pend.x + rightW - 18.0f - badgeWidth(std::to_string(d.belum)), pend.y + 12.0f), std::to_string(d.belum), th_.warningSoft, th_.warning);
    float py = pend.y + 56.0f;
    if (d.pending.empty()) {
        drawText(dl, font_body_sm_, ImVec2(pend.x + 18.0f, py + 10.0f), th_.textMuted, "Semua pengguna aktif sudah absen hari ini.");
    }
    for (const auto& p : d.pending) {
        if (py + 38.0f > pend.y + pendH - 6.0f) break;
        drawAvatar(dl, ImVec2(pend.x + 18.0f, py), 28.0f, p.name, p.photo, 8.0f);
        drawText(dl, font_semibold_sm_, ImVec2(pend.x + 54.0f, py - 1.0f), th_.text, p.name);
        std::string sub = (p.type == "siswa" ? "Siswa" : "Guru") + std::string(" • ") + (p.type == "siswa" ? (p.kelas.empty() ? "-" : p.kelas) : (p.mapel.empty() ? "-" : p.mapel));
        drawText(dl, font_body_sm_, ImVec2(pend.x + 54.0f, py + 18.0f), th_.textMuted, sub);
        py += 42.0f;
    }

    float quickY = y + pendH + gap;
    bool compactRight = rightW < 340.0f;
    float quickH = compactRight ? 214.0f : 140.0f;
    ImVec2 qp(rx, quickY);
    drawCard(dl, qp, ImVec2(rightW, quickH));
    drawText(dl, font_bold_, ImVec2(qp.x + 18.0f, qp.y + 14.0f), th_.text, "Akses Cepat");
    if (compactRight) {
        float fw = rightW - 36.0f;
        ImGui::SetCursorScreenPos(ImVec2(qp.x + 18.0f, qp.y + 48.0f));
        if (uiButton("Tap Absensi", ImVec2(fw, 34.0f), BtnStyle::Primary, Icon::Scan)) openCapture();
        ImGui::SetCursorScreenPos(ImVec2(qp.x + 18.0f, qp.y + 88.0f));
        if (uiButton("Tambah Siswa", ImVec2(fw, 34.0f), BtnStyle::Secondary, Icon::Plus)) {
            setPage(Page::Siswa);
            openPersonModal(false);
        }
        ImGui::SetCursorScreenPos(ImVec2(qp.x + 18.0f, qp.y + 128.0f));
        if (uiButton("Rekap Absensi", ImVec2(fw, 34.0f), BtnStyle::Secondary, Icon::List)) setPage(Page::Rekap);
        ImGui::SetCursorScreenPos(ImVec2(qp.x + 18.0f, qp.y + 168.0f));
        if (uiButton("Laporan", ImVec2(fw, 34.0f), BtnStyle::Secondary, Icon::Chart)) setPage(Page::Laporan);
    } else {
        float bw2 = (rightW - 36.0f - 10.0f) * 0.5f;
        ImGui::SetCursorScreenPos(ImVec2(qp.x + 18.0f, qp.y + 48.0f));
        if (uiButton("Tap Absensi", ImVec2(bw2, 34.0f), BtnStyle::Primary, Icon::Scan)) openCapture();
        ImGui::SetCursorScreenPos(ImVec2(qp.x + 18.0f + bw2 + 10.0f, qp.y + 48.0f));
        if (uiButton("Tambah Siswa", ImVec2(bw2, 34.0f), BtnStyle::Secondary, Icon::Plus)) {
            setPage(Page::Siswa);
            openPersonModal(false);
        }
        ImGui::SetCursorScreenPos(ImVec2(qp.x + 18.0f, qp.y + 90.0f));
        if (uiButton("Rekap Absensi", ImVec2(bw2, 34.0f), BtnStyle::Secondary, Icon::List)) setPage(Page::Rekap);
        ImGui::SetCursorScreenPos(ImVec2(qp.x + 18.0f + bw2 + 10.0f, qp.y + 90.0f));
        if (uiButton("Laporan", ImVec2(bw2, 34.0f), BtnStyle::Secondary, Icon::Chart)) setPage(Page::Laporan);
    }

    float rightColH = pendH + gap + quickH;
    float totalH = (compactStats ? 2.0f : 1.0f) * (statH + gap) + row2H + gap + std::max(recentH, rightColH) + 8.0f;
    ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + totalH));
    ImGui::Dummy(ImVec2(1.0f, 1.0f));
}
