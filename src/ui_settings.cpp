#include "ui.hpp"

#include "file_dialog.hpp"
#include "util.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {
ImU32 withAlpha(ImU32 c, int a) { return (c & ~IM_COL32_A_MASK) | (static_cast<ImU32>(a) << IM_COL32_A_SHIFT); }
ImU32 mixColor(ImU32 a, ImU32 b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    int ar = (a >> IM_COL32_R_SHIFT) & 0xFF, ag = (a >> IM_COL32_G_SHIFT) & 0xFF, ab = (a >> IM_COL32_B_SHIFT) & 0xFF;
    int br = (b >> IM_COL32_R_SHIFT) & 0xFF, bg = (b >> IM_COL32_G_SHIFT) & 0xFF, bb = (b >> IM_COL32_B_SHIFT) & 0xFF;
    return IM_COL32(static_cast<int>(ar + (br - ar) * t), static_cast<int>(ag + (bg - ag) * t), static_cast<int>(ab + (bb - ab) * t), 255);
}
ImU32 lighten(ImU32 c, float t) { return mixColor(c, IM_COL32(255, 255, 255, 255), t); }
ImU32 darken(ImU32 c, float t) { return mixColor(c, IM_COL32(0, 0, 0, 255), t); }
}  // namespace

void UI::renderSettings(ImVec2 pos, ImVec2 size) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float W = size.x;
    // Tabs (judul sudah tampil di topbar)
    const char* tabs[] = {"Tampilan", "Database", "Absensi", "Sekolah", "Akun", "Data & Reset"};
    float tx = pos.x;
    float ty = pos.y + 2.0f;
    for (int i = 0; i < 6; ++i) {
        float w = textSize(font_semibold_sm_, tabs[i]).x + 30.0f;
        ImGui::SetCursorScreenPos(ImVec2(tx, ty));
        if (uiTab(tabs[i], st_.settings_tab == i, ImVec2(w, 36.0f))) {
            st_.settings_tab = i;
            if (i == 1) {
                // segarkan buffer database dari config tanpa menghapus hasil uji jika masih relevan
            }
        }
        tx += w + 8.0f;
    }

    float cardY = ty + 48.0f;
    float contentH = 560.0f;
    if (st_.settings_tab == 0) contentH = 580.0f;
    else if (st_.settings_tab == 1) contentH = 540.0f;
    else if (st_.settings_tab == 2) contentH = 450.0f;
    else if (st_.settings_tab == 3) contentH = 500.0f;
    else if (st_.settings_tab == 4) contentH = 540.0f;
    else contentH = 560.0f;
    drawCard(dl, ImVec2(pos.x, cardY), ImVec2(W, contentH), 14.0f);
    float cx = pos.x + 22.0f;
    float cw = W - 44.0f;
    float y = cardY + 20.0f;

    if (st_.settings_tab == 0) {
        drawText(dl, font_bold_, ImVec2(cx, y), th_.text, "Tampilan Aplikasi");
        drawText(dl, font_body_sm_, ImVec2(cx, y + 32.0f), th_.textMuted, "Pilih tema dan warna aksen. Perubahan langsung diterapkan dan disimpan.");
        y += 68.0f;
        drawText(dl, font_semibold_sm_, ImVec2(cx, y), th_.textMuted, "TEMA");
        y += 26.0f;
        const char* themeNames[] = {"Terang", "Gelap"};
        const char* themeVals[] = {"light", "dark"};
        for (int i = 0; i < 2; ++i) {
            ImVec2 p(cx + i * 242.0f, y), p2(p.x + 230.0f, y + 116.0f);
            bool active = app_.config().theme == themeVals[i];
            drawCard(dl, p, ImVec2(230.0f, 116.0f), 12.0f, false, th_.cardAlt, active ? th_.accent : th_.border);
            if (active) dl->AddRect(p, p2, th_.accent, 12.0f, 0, 2.0f);
            // preview mini
            ImVec2 mp(p.x + 14.0f, p.y + 14.0f), mp2(p.x + 104.0f, p.y + 78.0f);
            ImU32 mbg = i == 0 ? IM_COL32(241, 245, 249, 255) : IM_COL32(11, 18, 32, 255);
            ImU32 mcard = i == 0 ? IM_COL32(255, 255, 255, 255) : IM_COL32(17, 26, 46, 255);
            dl->AddRectFilled(mp, mp2, mbg, 7.0f);
            dl->AddRectFilled(mp, ImVec2(mp.x + 24.0f, mp2.y), IM_COL32(11, 18, 32, 255), 7.0f, ImDrawFlags_RoundCornersLeft);
            dl->AddRectFilled(ImVec2(mp.x + 30.0f, mp.y + 10.0f), ImVec2(mp2.x - 8.0f, mp.y + 28.0f), mcard, 4.0f);
            dl->AddRectFilled(ImVec2(mp.x + 30.0f, mp.y + 34.0f), ImVec2(mp2.x - 8.0f, mp2.y - 8.0f), mcard, 4.0f);
            dl->AddRectFilled(ImVec2(mp.x + 34.0f, mp.y + 14.0f), ImVec2(mp.x + 62.0f, mp.y + 18.0f), th_.accent, 2.0f);
            drawText(dl, font_semibold_, ImVec2(p.x + 118.0f, p.y + 20.0f), th_.text, themeNames[i]);
            drawText(dl, font_body_sm_, ImVec2(p.x + 118.0f, p.y + 50.0f), th_.textMuted, i == 0 ? "Cerah & bersih" : "Nyaman di malam");
            if (active) drawBadge(dl, ImVec2(p.x + 118.0f, p.y + 78.0f), "AKTIF", th_.accentSoft, th_.accentText, font_semibold_sm_, 20.0f);
            ImGui::SetCursorScreenPos(p);
            ImGui::PushID(i + 100);
            if (ImGui::InvisibleButton("##theme", ImVec2(230.0f, 116.0f))) {
                if (!active) {
                    app_.updateAppearance(themeVals[i], app_.config().accent, app_.config().sound_enabled, app_.config().show_log_panel, app_.config().kiosk_fullscreen);
                    applied_theme_.clear();
                    applyTheme();
                    toast("Tema diperbarui", 1);
                }
            }
            ImGui::PopID();
            if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        }
        y += 134.0f;
        drawText(dl, font_semibold_sm_, ImVec2(cx, y), th_.textMuted, "WARNA AKSEN");
        y += 26.0f;
        struct AccentDef { const char* name; const char* val; unsigned int hex; };
        AccentDef accents[] = {{"Biru", "blue", 0x2563EB}, {"Emerald", "emerald", 0x059669}, {"Violet", "violet", 0x7C3AED}, {"Amber", "amber", 0xD97706}, {"Rose", "rose", 0xE11D48}};
        for (int i = 0; i < 5; ++i) {
            ImVec2 p(cx + i * 116.0f, y);
            bool active = app_.config().accent == accents[i].val;
            ImU32 col = IM_COL32((accents[i].hex >> 16) & 255, (accents[i].hex >> 8) & 255, accents[i].hex & 255, 255);
            if (active) dl->AddCircle(p + ImVec2(18.0f, 18.0f), 21.0f, th_.accent, 0, 2.0f);
            dl->AddCircleFilled(p + ImVec2(18.0f, 18.0f), 15.0f, col);
            if (active) drawIcon(dl, Icon::Check, p + ImVec2(18.0f, 18.0f), 13.0f, IM_COL32(255, 255, 255, 255), 2.2f);
            drawText(dl, font_body_sm_, ImVec2(p.x + 42.0f, p.y + 9.0f), active ? th_.text : th_.textMuted, accents[i].name);
            ImGui::SetCursorScreenPos(p);
            ImGui::PushID(i + 200);
            if (ImGui::InvisibleButton("##accent", ImVec2(108.0f, 36.0f))) {
                if (!active) {
                    app_.updateAppearance(app_.config().theme, accents[i].val, app_.config().sound_enabled, app_.config().show_log_panel, app_.config().kiosk_fullscreen);
                    applied_accent_.clear();
                    applyTheme();
                    toast("Warna aksen diperbarui", 1);
                }
            }
            ImGui::PopID();
            if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        }
        y += 66.0f;
        bool sound = app_.config().sound_enabled;
        bool showLog = app_.config().show_log_panel;
        bool kiosk = app_.config().kiosk_fullscreen;
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        if (uiToggle("Suara saat scan RFID (beep berhasil / gagal)", &sound)) {
            app_.updateAppearance(app_.config().theme, app_.config().accent, sound, showLog, kiosk);
            toast("Pengaturan suara disimpan", 1);
        }
        y += 40.0f;
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        if (uiToggle("Tampilkan panel log di sisi kanan", &showLog)) {
            app_.updateAppearance(app_.config().theme, app_.config().accent, sound, showLog, kiosk);
            toast("Panel log diperbarui", 1);
        }
        y += 40.0f;
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        if (uiToggle("Mode layar penuh untuk halaman kiosk absensi", &kiosk)) {
            app_.updateAppearance(app_.config().theme, app_.config().accent, sound, showLog, kiosk);
            toast("Mode kiosk diperbarui", 1);
        }
        y += 40.0f;
        bool startKiosk = app_.config().start_in_kiosk;
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        if (uiToggle("Mulai aplikasi di mode kiosk (tanpa login admin)", &startKiosk)) {
            app_.setStartInKiosk(startKiosk);
            toast("Mode awal aplikasi diperbarui", 1);
        }
        y += 52.0f;
        ImVec2 ip(cx, y), ip2(cx + cw, y + 50.0f);
        dl->AddRectFilled(ip, ip2, th_.accentSoft, 10.0f);
        drawIcon(dl, Icon::Info, ImVec2(ip.x + 20.0f, ip.y + 25.0f), 16.0f, th_.accentText);
        drawText(dl, font_body_sm_, ImVec2(ip.x + 38.0f, ip.y + 13.0f), th_.accentText, "Tema dan aksen juga diterapkan pada halaman kiosk absensi.");
    } else if (st_.settings_tab == 1) {
        drawText(dl, font_bold_, ImVec2(cx, y), th_.text, "Database");
        drawText(dl, font_body_sm_, ImVec2(cx, y + 32.0f), th_.textMuted, "Pilih sumber data: Excel Workbook atau MySQL (Laragon).");
        y += 68.0f;
        bool isMysql = app_.storage().kind() == "mysql";
        float dbW = (cw - 14.0f) * 0.5f;
        // Excel card
        {
            ImVec2 p(cx, y), p2(cx + dbW, y + 124.0f);
            drawCard(dl, p, ImVec2(dbW, 124.0f), 12.0f, false, th_.cardAlt, !isMysql ? th_.accent : th_.border);
            if (!isMysql) dl->AddRect(p, p2, th_.accent, 12.0f, 0, 2.0f);
            dl->AddRectFilled(ImVec2(p.x + 14.0f, p.y + 14.0f), ImVec2(p.x + 50.0f, p.y + 50.0f), mixColor(th_.success, th_.cardAlt, 0.82f), 10.0f);
            drawIcon(dl, Icon::Excel, ImVec2(p.x + 32.0f, p.y + 32.0f), 20.0f, th_.success);
            drawText(dl, font_bold_, ImVec2(p.x + 62.0f, p.y + 12.0f), th_.text, "Excel Workbook");
            if (!isMysql) drawBadge(dl, ImVec2(p2.x - 14.0f - badgeWidth("AKTIF"), p.y + 14.0f), "AKTIF", th_.successSoft, th_.success);
            drawText(dl, font_body_sm_, ImVec2(p.x + 14.0f, p.y + 58.0f), th_.textMuted, "File lokal: data/absensi.xlsx");
            drawText(dl, font_body_sm_, ImVec2(p.x + 14.0f, p.y + 82.0f), th_.textMuted, "Untuk penggunaan tunggal.");
            if (!isMysql) {
                ImGui::SetCursorScreenPos(ImVec2(p.x + 14.0f, p.y + 100.0f));
            } else {
                ImGui::SetCursorScreenPos(ImVec2(p2.x - 14.0f - 130.0f, p.y + 80.0f));
                if (uiButton("Aktifkan Excel", ImVec2(130.0f, 34.0f), BtnStyle::Secondary, Icon::Check)) {
                    st_.pending_switch_type = "excel";
                    if (st_.migrate_db) openConfirm(1, "Beralih ke Excel Workbook?", "Data dari database aktif akan disalin ke data/absensi.xlsx dan menimpa isi file Excel tujuan.", "Ya, Salin & Aktifkan", 0);
                    else doSwitchDatabase("excel");
                }
            }
        }
        // MySQL card
        {
            float mx = cx + dbW + 14.0f;
            ImVec2 p(mx, y), p2(mx + dbW, y + 124.0f);
            drawCard(dl, p, ImVec2(dbW, 124.0f), 12.0f, false, th_.cardAlt, isMysql ? th_.accent : th_.border);
            if (isMysql) dl->AddRect(p, p2, th_.accent, 12.0f, 0, 2.0f);
            dl->AddRectFilled(ImVec2(p.x + 14.0f, p.y + 14.0f), ImVec2(p.x + 50.0f, p.y + 50.0f), mixColor(th_.info, th_.cardAlt, 0.82f), 10.0f);
            drawIcon(dl, Icon::Database, ImVec2(p.x + 32.0f, p.y + 32.0f), 20.0f, th_.info);
            drawText(dl, font_bold_, ImVec2(p.x + 62.0f, p.y + 12.0f), th_.text, "MySQL Server");
            if (isMysql) drawBadge(dl, ImVec2(p2.x - 14.0f - badgeWidth("AKTIF"), p.y + 14.0f), "AKTIF", th_.successSoft, th_.success);
            drawText(dl, font_body_sm_, ImVec2(p.x + 14.0f, p.y + 58.0f), th_.textMuted, "Koneksi ke MySQL / MariaDB (Laragon).");
            drawText(dl, font_body_sm_, ImVec2(p.x + 14.0f, p.y + 82.0f), th_.textMuted, "Multi-user & data besar.");
            if (!isMysql) {
                ImGui::SetCursorScreenPos(ImVec2(p2.x - 14.0f - 140.0f, p.y + 80.0f));
                if (uiButton("Aktifkan MySQL", ImVec2(140.0f, 34.0f), BtnStyle::Primary, Icon::Check)) {
                    st_.pending_switch_type = "mysql";
                    if (st_.migrate_db) openConfirm(1, "Beralih ke MySQL?", "Data dari database aktif akan disalin ke database MySQL tujuan dan menimpa data di sana.", "Ya, Salin & Aktifkan", 0);
                    else doSwitchDatabase("mysql");
                }
            }
        }
        y += 140.0f;
        drawText(dl, font_semibold_sm_, ImVec2(cx, y), th_.textMuted, "KONEKSI MYSQL");
        y += 26.0f;
        float x = cx;
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        uiInput("Host", "127.0.0.1", st_.set_db_host, sizeof(st_.set_db_host), 150.0f);
        x += 160.0f;
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        uiInput("Port", "3306", st_.set_db_port, sizeof(st_.set_db_port), 78.0f);
        x += 88.0f;
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        uiInput("Database", "absensi_rfid_cpp", st_.set_db_name, sizeof(st_.set_db_name), 172.0f);
        x += 182.0f;
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        uiInput("User", "root", st_.set_db_user, sizeof(st_.set_db_user), 124.0f);
        x += 134.0f;
        float pwW = std::max(120.0f, cx + cw - x);
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        uiInput("Password", "password MySQL", st_.set_db_pass, sizeof(st_.set_db_pass), pwW, st_.show_db_pass ? 0 : ImGuiInputTextFlags_Password);
        y += 72.0f;
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        uiCheckbox("Tampilkan password", &st_.show_db_pass);
        ImGui::SetCursorScreenPos(ImVec2(cx + 200.0f, y));
        uiCheckbox("Salin data dari database aktif ke database tujuan (menimpa data tujuan)", &st_.migrate_db);
        y += 40.0f;
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        if (uiButton("Uji Koneksi", ImVec2(140.0f, 38.0f), BtnStyle::Secondary, Icon::Bolt)) {
            MySqlTestResult res;
            std::string err;
            bool ok = app_.testDatabase(currentDbForm(), res, err);
            st_.db_tested = true;
            st_.db_test_ok = ok;
            if (ok) {
                st_.db_test_msg = "Terhubung ke MySQL " + res.server_version;
                if (res.database_exists) st_.db_test_msg += " • database ada (" + std::to_string(res.persons) + " pengguna, " + std::to_string(res.attendance) + " absensi)";
                else st_.db_test_msg += " • database belum ada (akan dibuat saat diaktifkan)";
                toast("Koneksi MySQL berhasil", 1);
            } else {
                st_.db_test_msg = err;
                toast("Koneksi MySQL gagal: " + err, 3);
            }
        }
        ImGui::SetCursorScreenPos(ImVec2(cx + 150.0f, y));
        if (uiButton(isMysql ? "Simpan & Uji Ulang MySQL" : "Aktifkan MySQL", ImVec2(isMysql ? 236.0f : 170.0f, 38.0f), BtnStyle::Primary, Icon::Save)) {
            st_.pending_switch_type = "mysql";
            if (isMysql && !st_.migrate_db) {
                doSwitchDatabase("mysql");
            } else if (st_.migrate_db) {
                openConfirm(1, "Aktifkan MySQL?", "Data dari database aktif akan disalin ke database MySQL tujuan dan menimpa data di sana.", "Ya, Salin & Aktifkan", 0);
            } else {
                doSwitchDatabase("mysql");
            }
        }
        y += 50.0f;
        if (st_.db_tested) {
            ImU32 col = st_.db_test_ok ? th_.success : th_.danger;
            ImU32 soft = st_.db_test_ok ? th_.successSoft : th_.dangerSoft;
            ImVec2 ip(cx, y), ip2(cx + cw, y + 48.0f);
            dl->AddRectFilled(ip, ip2, soft, 10.0f);
            drawIcon(dl, st_.db_test_ok ? Icon::CheckCircle : Icon::XCircle, ImVec2(ip.x + 20.0f, ip.y + 24.0f), 16.0f, col);
            drawText(dl, font_body_sm_, ImVec2(ip.x + 38.0f, ip.y + 13.0f), col, st_.db_test_msg);
            y += 58.0f;
        }
        ImVec2 ip(cx, y), ip2(cx + cw, y + 50.0f);
        dl->AddRectFilled(ip, ip2, th_.cardAlt, 10.0f);
        drawIcon(dl, Icon::Database, ImVec2(ip.x + 20.0f, ip.y + 25.0f), 16.0f, th_.textMuted);
        drawText(dl, font_body_sm_, ImVec2(ip.x + 38.0f, ip.y + 13.0f), th_.textMuted, "Database aktif: " + app_.storage().info());
        ImGui::SetCursorScreenPos(ImVec2(ip2.x - 150.0f, ip.y + 8.0f));
        if (uiButton("Buka Folder Data", ImVec2(140.0f, 34.0f), BtnStyle::Secondary, Icon::Folder)) openFolderInExplorer(app_.dataDir());
    } else if (st_.settings_tab == 2) {
        drawText(dl, font_bold_, ImVec2(cx, y), th_.text, "Pengaturan Absensi");
        drawText(dl, font_body_sm_, ImVec2(cx, y + 32.0f), th_.textMuted, "Atur jam masuk, batas terlambat, jeda pulang, dan perangkat reader RFID.");
        y += 68.0f;
        float x = cx;
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        uiInput("Jam Masuk", "07:00", st_.set_entry, sizeof(st_.set_entry), 120.0f);
        x += 132.0f;
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        uiInput("Batas Terlambat", "07:15", st_.set_late, sizeof(st_.set_late), 120.0f);
        x += 132.0f;
        // InputInt delay
        ImGui::PushID("delay");
        ImGui::PushFont(font_semibold_sm_);
        ImGui::PushStyleColor(ImGuiCol_Text, th_.textMuted);
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        ImGui::TextUnformatted("Jeda Scan Pulang (menit)");
        ImGui::PopStyleColor();
        ImGui::PopFont();
        ImGui::SetCursorScreenPos(ImVec2(x, y + 24.0f));
        ImGui::SetNextItemWidth(140.0f);
        ImGui::PushStyleColor(ImGuiCol_FrameBg, th_.cardAlt);
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, th_.cardAlt);
        ImGui::PushStyleColor(ImGuiCol_FrameBgActive, th_.cardBg);
        ImGui::PushStyleColor(ImGuiCol_Border, th_.border);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 10.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12, 9));
        ImGui::InputInt("##delay", &st_.set_delay, 1, 5);
        ImGui::PopStyleVar(3);
        ImGui::PopStyleColor(4);
        ImGui::PopID();
        x += 152.0f;
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        uiInput("Tahun Ajaran", "2026/2027", st_.set_year, sizeof(st_.set_year), 150.0f);
        x += 162.0f;
        std::vector<std::string> semItems = {"Ganjil", "Genap"};
        int semIdx = st_.set_semester[0] == 'G' ? 0 : 1;
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        if (uiCombo("Semester", semItems, semIdx, 130.0f)) std::snprintf(st_.set_semester, sizeof(st_.set_semester), "%s", semItems[semIdx].c_str());
        y += 76.0f;
        dl->AddLine(ImVec2(cx, y), ImVec2(cx + cw, y), th_.border, 1.0f);
        y += 18.0f;
        drawText(dl, font_bold_, ImVec2(cx, y), th_.text, "Perangkat Reader RFID");
        drawText(dl, font_body_sm_, ImVec2(cx, y + 32.0f), th_.textMuted, "Reader USB keyboard wedge langsung bekerja tanpa konfigurasi. Pilih Serial COM untuk reader serial.");
        y += 68.0f;
        x = cx;
        std::vector<std::string> modeItems = {"Keyboard Wedge (USB)", "Serial COM"};
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        if (uiCombo("Mode Reader", modeItems, st_.set_reader_mode, 210.0f)) {}
        x += 224.0f;
        std::vector<std::string> ports = listSerialPorts();
        if (st_.set_reader_port[0] && std::find(ports.begin(), ports.end(), std::string(st_.set_reader_port)) == ports.end()) ports.insert(ports.begin(), st_.set_reader_port);
        int portIdx = 0;
        for (int i = 0; i < static_cast<int>(ports.size()); ++i) if (ports[i] == st_.set_reader_port) portIdx = i;
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        if (uiCombo("Port Serial", ports, portIdx, 130.0f)) std::snprintf(st_.set_reader_port, sizeof(st_.set_reader_port), "%s", ports[portIdx].c_str());
        x += 142.0f;
        std::vector<std::string> baudItems = {"9600", "19200", "38400", "57600", "115200"};
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        uiCombo("Baud Rate", baudItems, st_.set_reader_baud_idx, 120.0f);
        y += 76.0f;
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        if (uiButton("Simpan Pengaturan Absensi", ImVec2(232.0f, 38.0f), BtnStyle::Primary, Icon::Save)) {
            const int bauds[] = {9600, 19200, 38400, 57600, 115200};
            std::string err;
            if (app_.updateAttendanceSettings(st_.set_entry, st_.set_late, st_.set_delay, st_.set_year, st_.set_semester,
                                              st_.set_reader_mode == 1 ? "serial" : "keyboard", st_.set_reader_port, bauds[std::clamp(st_.set_reader_baud_idx, 0, 4)], err)) {
                toast("Pengaturan absensi disimpan", 1);
            } else toast(err, 3);
        }
        y += 52.0f;
        ImVec2 ip(cx, y), ip2(cx + cw, y + 62.0f);
        dl->AddRectFilled(ip, ip2, th_.accentSoft, 10.0f);
        drawIcon(dl, Icon::Info, ImVec2(ip.x + 20.0f, ip.y + 31.0f), 16.0f, th_.accentText);
        drawText(dl, font_body_sm_, ImVec2(ip.x + 38.0f, ip.y + 10.0f), th_.accentText, "Scan setelah batas terlambat otomatis berstatus Terlambat.");
        drawText(dl, font_body_sm_, ImVec2(ip.x + 38.0f, ip.y + 34.0f), th_.accentText, "Scan kedua setelah jeda pulang akan dicatat sebagai jam pulang.");
    } else if (st_.settings_tab == 3) {
        drawText(dl, font_bold_, ImVec2(cx, y), th_.text, "Identitas Sekolah");
        drawText(dl, font_body_sm_, ImVec2(cx, y + 32.0f), th_.textMuted, "Digunakan pada footer, laporan, dan file export.");
        y += 68.0f;
        {
            ImVec2 logoP(cx, y), logoP2(cx + 96.0f, y + 96.0f);
            drawCard(dl, logoP, ImVec2(96.0f, 96.0f), 14.0f, false, th_.cardAlt, th_.border);
            ImTextureID logoTex = texture(app_.config().school_logo);
            if (logoTex) {
                dl->AddImageRounded(logoTex, ImVec2(logoP.x + 4.0f, logoP.y + 4.0f), ImVec2(logoP.x + 92.0f, logoP.y + 92.0f), ImVec2(0, 0), ImVec2(1, 1),
                                    IM_COL32_WHITE, 11.0f);
            } else {
                drawIcon(dl, Icon::School, ImVec2(logoP.x + 48.0f, logoP.y + 48.0f), 42.0f, th_.textFaint, 2.0f);
            }
            float lx = cx + 116.0f;
            drawText(dl, font_semibold_, ImVec2(lx, y + 4.0f), th_.text, "Logo Sekolah");
            drawText(dl, font_body_sm_, ImVec2(lx, y + 32.0f), th_.textMuted, "Tampil di header kiosk. Format JPG, PNG, atau BMP (maks. 5 MB).");
            ImGui::SetCursorScreenPos(ImVec2(lx, y + 58.0f));
            if (uiButton("Upload Logo", ImVec2(140.0f, 36.0f), BtnStyle::Primary, Icon::Upload)) {
                std::string path;
                if (openFileDialog("Pilih logo sekolah", "Gambar (*.jpg;*.jpeg;*.png;*.bmp)|*.jpg;*.jpeg;*.png;*.bmp|", path)) {
                    std::string err;
                    std::string rel = app_.importSchoolLogo(path, err);
                    if (!rel.empty()) {
                        std::string old = app_.config().school_logo;
                        app_.setSchoolLogo(rel);
                        if (!old.empty()) app_.deleteSchoolLogo(old);
                        toast("Logo sekolah diperbarui", 1);
                    } else toast(err, 3);
                }
            }
            ImGui::SetCursorScreenPos(ImVec2(lx + 150.0f, y + 58.0f));
            if (uiButton("Hapus Logo", ImVec2(130.0f, 36.0f), BtnStyle::Secondary, Icon::Trash, app_.config().school_logo.empty())) {
                std::string old = app_.config().school_logo;
                app_.setSchoolLogo("");
                app_.deleteSchoolLogo(old);
                toast("Logo sekolah dihapus", 1);
            }
            y += 116.0f;
        }
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        uiInput("Nama Sekolah", "Nama sekolah", st_.set_school_name, sizeof(st_.set_school_name), 430.0f);
        ImGui::SetCursorScreenPos(ImVec2(cx + 444.0f, y));
        uiInput("NPSN", "NPSN", st_.set_school_npsn, sizeof(st_.set_school_npsn), 170.0f);
        y += 72.0f;
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        uiInput("Alamat Sekolah", "Alamat lengkap", st_.set_school_address, sizeof(st_.set_school_address), cw);
        y += 72.0f;
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        uiInput("Kepala Sekolah", "Nama kepala sekolah", st_.set_headmaster, sizeof(st_.set_headmaster), 430.0f);
        y += 72.0f;
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        if (uiButton("Simpan Identitas Sekolah", ImVec2(214.0f, 38.0f), BtnStyle::Primary, Icon::Save)) {
            std::string err;
            if (app_.updateSchoolSettings(st_.set_school_name, st_.set_school_npsn, st_.set_school_address, st_.set_headmaster, err)) toast("Identitas sekolah disimpan", 1);
            else toast(err, 3);
        }
    } else if (st_.settings_tab == 4) {
        drawText(dl, font_bold_, ImVec2(cx, y), th_.text, "Akun Admin");
        drawText(dl, font_body_sm_, ImVec2(cx, y + 32.0f), th_.textMuted, "Ubah username dan password untuk masuk ke panel admin.");
        y += 68.0f;
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        uiInput("Username", "Username admin", st_.acc_user, sizeof(st_.acc_user), 300.0f);
        y += 72.0f;
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        uiInput("Password Saat Ini", "Wajib diisi untuk konfirmasi", st_.acc_current, sizeof(st_.acc_current), 300.0f, st_.show_acc ? 0 : ImGuiInputTextFlags_Password);
        y += 72.0f;
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        uiInput("Password Baru", "Kosongkan jika tidak diubah", st_.acc_new, sizeof(st_.acc_new), 300.0f, st_.show_acc ? 0 : ImGuiInputTextFlags_Password);
        y += 72.0f;
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        uiInput("Konfirmasi Password Baru", "Ulangi password baru", st_.acc_confirm, sizeof(st_.acc_confirm), 300.0f, st_.show_acc ? 0 : ImGuiInputTextFlags_Password);
        y += 72.0f;
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        uiCheckbox("Tampilkan password", &st_.show_acc);
        y += 40.0f;
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        if (uiButton("Simpan Akun", ImVec2(150.0f, 38.0f), BtnStyle::Primary, Icon::Save)) {
            if (std::string(st_.acc_new) != std::string(st_.acc_confirm)) {
                toast("Konfirmasi password baru tidak cocok", 3);
            } else {
                std::string err;
                if (app_.updateAccount(st_.acc_current, st_.acc_user, st_.acc_new, err)) {
                    toast("Akun admin berhasil diperbarui", 1);
                    st_.acc_current[0] = 0;
                    st_.acc_new[0] = 0;
                    st_.acc_confirm[0] = 0;
                } else toast(err, 3);
            }
        }
        y += 56.0f;
        ImVec2 ip(cx, y), ip2(cx + cw, y + 50.0f);
        dl->AddRectFilled(ip, ip2, th_.cardAlt, 10.0f);
        drawIcon(dl, Icon::Shield, ImVec2(ip.x + 20.0f, ip.y + 25.0f), 16.0f, th_.textMuted);
        drawText(dl, font_body_sm_, ImVec2(ip.x + 38.0f, ip.y + 13.0f), th_.textMuted, "Akun default: admin / admin123. Segera ubah password setelah aplikasi digunakan.");
    } else {
        drawText(dl, font_bold_, ImVec2(cx, y), th_.text, "Backup & Restore");
        drawText(dl, font_body_sm_, ImVec2(cx, y + 32.0f), th_.textMuted, "Simpan seluruh data (siswa, guru, absensi) ke file Excel, atau pulihkan dari backup.");
        y += 68.0f;
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        if (uiButton("Unduh Backup Excel", ImVec2(180.0f, 38.0f), BtnStyle::Primary, Icon::Download)) {
            std::string path;
            if (saveFileDialog("Simpan Backup AbsenRFID", "backup-absensirfid.xlsx", "Excel Workbook (*.xlsx)|*.xlsx|", path)) {
                if (util::lowerExt(path).empty()) path += ".xlsx";
                std::string err;
                if (app_.exportBackup(path, err)) toast("Backup disimpan: " + util::baseName(path), 1);
                else toast("Backup gagal: " + err, 3);
            }
        }
        ImGui::SetCursorScreenPos(ImVec2(cx + 190.0f, y));
        if (uiButton("Pulihkan dari Backup", ImVec2(186.0f, 38.0f), BtnStyle::Secondary, Icon::Upload)) {
            std::string path;
            if (openFileDialog("Pilih file backup AbsenRFID", "Excel Workbook (*.xlsx)|*.xlsx|", path)) {
                st_.pending_restore_path = path;
                openConfirm(4, "Pulihkan Backup?", "Seluruh data siswa, guru, dan absensi pada database aktif akan diganti dengan isi file backup: " + util::baseName(path) + ". Tindakan ini tidak dapat dibatalkan.", "Ya, Pulihkan", 1);
            }
        }
        ImGui::SetCursorScreenPos(ImVec2(cx + 386.0f, y));
        if (uiButton("Buka Folder Data", ImVec2(150.0f, 38.0f), BtnStyle::Secondary, Icon::Folder)) openFolderInExplorer(app_.dataDir());
        y += 58.0f;
        dl->AddLine(ImVec2(cx, y), ImVec2(cx + cw, y), th_.border, 1.0f);
        y += 18.0f;
        drawText(dl, font_bold_, ImVec2(cx, y), th_.text, "Zona Berbahaya");
        drawText(dl, font_body_sm_, ImVec2(cx, y + 32.0f), th_.textMuted, "Tindakan berikut dapat menghapus data secara permanen.");
        y += 68.0f;
        struct DangerRow { const char* title; const char* desc; const char* btn; int action; };
        DangerRow rows[] = {
            {"Hapus Semua Data Absensi", "Menghapus seluruh riwayat absensi. Data siswa dan guru tetap aman.", "Hapus Absensi", 2},
            {"Reset ke Data Demo", "Menghapus semua data lalu membuat ulang 12 siswa, 4 guru, dan riwayat absensi demo.", "Reset Demo", 3},
            {"Bersihkan Log Aktivitas", "Menghapus riwayat log pada panel kanan.", "Bersihkan Log", 5},
        };
        for (const auto& r : rows) {
            ImVec2 rp(cx, y), rp2(cx + cw, y + 68.0f);
            dl->AddRectFilled(rp, rp2, withAlpha(th_.dangerSoft, 110), 10.0f);
            dl->AddRect(rp, rp2, withAlpha(th_.danger, 60), 10.0f, 0, 1.0f);
            drawText(dl, font_semibold_, ImVec2(rp.x + 16.0f, rp.y + 8.0f), th_.text, r.title);
            drawText(dl, font_body_sm_, ImVec2(rp.x + 16.0f, rp.y + 36.0f), th_.textMuted, r.desc);
            ImGui::SetCursorScreenPos(ImVec2(rp2.x - 16.0f - 150.0f, rp.y + 15.0f));
            if (uiButton(r.btn, ImVec2(150.0f, 38.0f), r.action == 5 ? BtnStyle::Secondary : BtnStyle::DangerSoft)) {
                if (r.action == 2) openConfirm(2, "Hapus Semua Data Absensi?", "Seluruh riwayat absensi akan dihapus permanen. Data siswa dan guru tidak terpengaruh.", "Ya, Hapus Absensi", 1);
                else if (r.action == 3) openConfirm(3, "Reset ke Data Demo?", "Semua data siswa, guru, dan absensi akan dihapus lalu diganti dengan data demo awal.", "Ya, Reset Demo", 1);
                else openConfirm(5, "Bersihkan Log?", "Seluruh riwayat log aktivitas akan dihapus.", "Ya, Bersihkan", 0);
            }
            y += 76.0f;
        }
        y += 4.0f;
        ImVec2 ip(cx, y), ip2(cx + cw, y + 72.0f);
        dl->AddRectFilled(ip, ip2, th_.cardAlt, 10.0f);
        drawIcon(dl, Icon::Info, ImVec2(ip.x + 20.0f, ip.y + 36.0f), 16.0f, th_.textMuted);
        drawText(dl, font_body_sm_, ImVec2(ip.x + 38.0f, ip.y + 12.0f), th_.textMuted, "AbsenRFID v" + app_.version() + " • Build " + app_.buildDate() + " • Database aktif: " + app_.storage().info());
        drawText(dl, font_body_sm_, ImVec2(ip.x + 38.0f, ip.y + 38.0f), th_.textMuted, "Folder data: " + app_.dataDir());
    }

    ImGui::SetCursorScreenPos(ImVec2(pos.x, cardY + contentH + 10.0f));
    ImGui::Dummy(ImVec2(1.0f, 1.0f));
}

// ---------------- MODALS ----------------

void UI::renderPersonModal() {
    if (!beginModal("##modal_person", st_.person_edit ? "Edit Data" : "Tambah Data", ImVec2(580, 620))) return;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 wp = ImGui::GetWindowPos();
    float cx = wp.x + 24.0f, cy = wp.y + 72.0f;
    std::string type = (st_.page == Page::Guru) ? "guru" : "siswa";
    Person existing;
    bool hasExisting = false;
    if (st_.person_edit) {
        if (auto p = app_.findPerson(st_.person_edit_id)) { existing = *p; hasExisting = true; type = p->type; }
    }
    bool isSiswa = type == "siswa";
    std::string title = std::string(st_.person_edit ? "Edit " : "Tambah ") + (isSiswa ? "Siswa" : "Guru");
    // Judul ulang agar sesuai tipe
    dl->AddRectFilled(ImVec2(wp.x + 1.0f, wp.y + 1.0f), ImVec2(wp.x + 580.0f - 1.0f, wp.y + 56.0f), th_.cardBg, 16.0f, ImDrawFlags_RoundCornersTop);
    drawText(dl, font_bold_, ImVec2(wp.x + 24.0f, wp.y + 18.0f), th_.text, title);

    // Foto
    drawAvatar(dl, ImVec2(cx, cy), 118.0f, st_.pf_name[0] ? st_.pf_name : "Foto", st_.pf_photo, 16.0f);
    ImGui::SetCursorScreenPos(ImVec2(cx, cy + 130.0f));
    if (uiButton("Pilih Foto", ImVec2(118.0f, 34.0f), BtnStyle::Secondary, Icon::Upload)) {
        std::string path;
        if (openFileDialog("Pilih foto profil", "Gambar (*.jpg;*.jpeg;*.png;*.bmp)|*.jpg;*.jpeg;*.png;*.bmp|", path)) {
            std::string err;
            std::string rel = app_.importPhoto(path, err);
            if (!rel.empty()) {
                std::snprintf(st_.pf_photo, sizeof(st_.pf_photo), "%s", rel.c_str());
                toast("Foto dipilih", 1);
            } else toast(err, 3);
        }
    }
    ImGui::SetCursorScreenPos(ImVec2(cx, cy + 170.0f));
    if (uiButton("Hapus Foto", ImVec2(118.0f, 32.0f), BtnStyle::Ghost, Icon::Trash)) st_.pf_photo[0] = 0;
    drawText(dl, font_body_sm_, ImVec2(cx, cy + 212.0f), th_.textFaint, "JPG / PNG / BMP");
    drawText(dl, font_body_sm_, ImVec2(cx, cy + 228.0f), th_.textFaint, "Maks. 5 MB");

    // Form kanan
    float fx = cx + 140.0f;
    float fw = 580.0f - 48.0f - 140.0f;
    float y = cy;
    ImGui::SetCursorScreenPos(ImVec2(fx, y));
    uiInput("Nama Lengkap", "Nama lengkap", st_.pf_name, sizeof(st_.pf_name), fw);
    y += 64.0f;
    ImGui::SetCursorScreenPos(ImVec2(fx, y));
    uiInput(isSiswa ? "NIS" : "NIP", isSiswa ? "Nomor induk siswa" : "Nomor induk pegawai", st_.pf_code, sizeof(st_.pf_code), fw);
    y += 64.0f;
    ImGui::SetCursorScreenPos(ImVec2(fx, y));
    uiInput(isSiswa ? "Kelas" : "Mata Pelajaran", isSiswa ? "Contoh: X IPA 1" : "Contoh: Matematika", isSiswa ? st_.pf_kelas : st_.pf_mapel,
            isSiswa ? sizeof(st_.pf_kelas) : sizeof(st_.pf_mapel), fw);
    y += 64.0f;
    std::vector<std::string> genders = {"Laki-laki (L)", "Perempuan (P)"};
    ImGui::SetCursorScreenPos(ImVec2(fx, y));
    uiCombo("Jenis Kelamin", genders, st_.pf_gender, 160.0f);
    ImGui::SetCursorScreenPos(ImVec2(fx + 172.0f, y));
    uiInput("No HP", "08xxxxxxxxxx", st_.pf_phone, sizeof(st_.pf_phone), fw - 172.0f);
    y += 64.0f;
    ImGui::SetCursorScreenPos(ImVec2(fx, y));
    uiInput("UID RFID", "Tempel / scan kartu RFID di sini", st_.pf_uid, sizeof(st_.pf_uid), fw);
    y += 64.0f;
    std::vector<std::string> statuses = {"Aktif", "Nonaktif"};
    ImGui::SetCursorScreenPos(ImVec2(fx, y));
    uiCombo("Status", statuses, st_.pf_status, 160.0f);

    if (!st_.pf_error.empty()) {
        ImVec2 ep(cx, wp.y + 500.0f), ep2(cx + 580.0f - 48.0f, wp.y + 542.0f);
        dl->AddRectFilled(ep, ep2, th_.dangerSoft, 10.0f);
        drawIcon(dl, Icon::Warning, ImVec2(ep.x + 18.0f, ep.y + 21.0f), 15.0f, th_.danger);
        drawText(dl, font_body_sm_, ImVec2(ep.x + 36.0f, ep.y + 11.0f), th_.danger, st_.pf_error);
    }

    // Footer buttons
    float by = wp.y + 620.0f - 58.0f;
    ImGui::SetCursorScreenPos(ImVec2(wp.x + 580.0f - 24.0f - 112.0f, by));
    bool save = uiButton("Simpan", ImVec2(112.0f, 38.0f), BtnStyle::Primary, Icon::Save);
    ImGui::SetCursorScreenPos(ImVec2(wp.x + 580.0f - 24.0f - 112.0f - 10.0f - 92.0f, by));
    if (uiButton("Batal", ImVec2(92.0f, 38.0f), BtnStyle::Secondary)) ImGui::CloseCurrentPopup();
    if (save) {
        std::string err;
        if (!st_.pf_name[0] || !util::trim(st_.pf_name).size()) { st_.pf_error = "Nama lengkap wajib diisi"; }
        else if (!st_.pf_code[0] || !util::trim(st_.pf_code).size()) { st_.pf_error = std::string(isSiswa ? "NIS" : "NIP") + " wajib diisi"; }
        else if (!st_.pf_uid[0] || !util::trim(st_.pf_uid).size()) { st_.pf_error = "UID RFID wajib diisi"; }
        else {
            Person p;
            if (hasExisting) { p = existing; }
            p.type = type;
            p.name = util::trim(st_.pf_name);
            p.code = util::trim(st_.pf_code);
            p.uid = util::normalizeUid(st_.pf_uid);
            p.gender = st_.pf_gender == 1 ? "P" : "L";
            p.status = st_.pf_status == 1 ? "Nonaktif" : "Aktif";
            if (isSiswa) { p.kelas = util::trim(st_.pf_kelas); p.mapel.clear(); }
            else { p.mapel = util::trim(st_.pf_mapel); p.kelas.clear(); }
            p.phone = util::trim(st_.pf_phone);
            p.photo = st_.pf_photo;
            bool ok = false;
            if (st_.person_edit) {
                p.id = st_.person_edit_id;
                ok = app_.updatePerson(p, err);
            } else {
                ok = app_.addPerson(p, err);
            }
            if (ok) {
                if (st_.person_edit && !st_.pf_old_photo.empty() && st_.pf_old_photo != p.photo) app_.deletePhoto(st_.pf_old_photo);
                toast(st_.person_edit ? "Data berhasil diperbarui" : "Data berhasil ditambahkan", 1);
                st_.pf_error.clear();
                ImGui::CloseCurrentPopup();
                refreshPersons(true);
                refreshDashboard(true);
            } else {
                st_.pf_error = err;
            }
        }
    }
    endModal();
}

void UI::renderPersonDeleteModal() {
    if (!beginModal("##modal_person_delete", "Hapus Data", ImVec2(460, 244))) return;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 wp = ImGui::GetWindowPos();
    dl->AddCircleFilled(ImVec2(wp.x + 48.0f, wp.y + 98.0f), 22.0f, th_.dangerSoft);
    drawIcon(dl, Icon::Trash, ImVec2(wp.x + 48.0f, wp.y + 98.0f), 20.0f, th_.danger);
    drawText(dl, font_semibold_, ImVec2(wp.x + 82.0f, wp.y + 72.0f), th_.text, "Hapus " + st_.delete_person_name + "?");
    drawText(dl, font_body_sm_, ImVec2(wp.x + 82.0f, wp.y + 102.0f), th_.textMuted, "Riwayat absensi yang sudah tercatat tetap tersimpan.");
    drawText(dl, font_body_sm_, ImVec2(wp.x + 82.0f, wp.y + 126.0f), th_.textMuted, "Kartu RFID tidak akan dikenali lagi setelah dihapus.");
    ImGui::SetCursorScreenPos(ImVec2(wp.x + 460.0f - 24.0f - 100.0f, wp.y + 244.0f - 58.0f));
    bool del = uiButton("Hapus", ImVec2(100.0f, 38.0f), BtnStyle::Danger, Icon::Trash);
    ImGui::SetCursorScreenPos(ImVec2(wp.x + 460.0f - 24.0f - 100.0f - 10.0f - 88.0f, wp.y + 244.0f - 58.0f));
    if (uiButton("Batal", ImVec2(88.0f, 38.0f), BtnStyle::Secondary)) ImGui::CloseCurrentPopup();
    if (del) {
        std::string err;
        if (app_.deletePerson(st_.delete_person_id, err)) {
            toast("Data berhasil dihapus", 1);
            ImGui::CloseCurrentPopup();
            refreshPersons(true);
            refreshDashboard(true);
        } else toast("Gagal menghapus: " + err, 3);
    }
    endModal();
}

void UI::renderAttendanceModal() {
    if (!beginModal("##modal_attendance", st_.att_edit ? "Edit Absensi" : "Absensi Manual", ImVec2(560, 600))) return;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 wp = ImGui::GetWindowPos();
    float cx = wp.x + 24.0f, cy = wp.y + 72.0f, fw = 560.0f - 48.0f;
    float y = cy;

    if (!st_.att_edit) {
        std::vector<std::string> types = {"Siswa", "Guru"};
        int oldType = st_.af_type;
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        if (uiCombo("Tipe Pengguna", types, st_.af_type, 170.0f) && st_.af_type != oldType) {
            st_.af_persons.clear();
            for (const auto& p : app_.personsCache()) if (p.type == (st_.af_type == 1 ? "guru" : "siswa")) st_.af_persons.push_back(p);
            st_.af_person_idx = 0;
        }
        y += 70.0f;
        std::vector<std::string> names;
        for (const auto& p : st_.af_persons) {
            std::string g = p.type == "siswa" ? p.kelas : p.mapel;
            names.push_back(p.name + " — " + p.code + (g.empty() ? "" : " • " + g));
        }
        if (names.empty()) names.push_back("(Belum ada data pengguna)");
        if (st_.af_person_idx >= static_cast<int>(names.size())) st_.af_person_idx = 0;
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        uiCombo("Pengguna", names, st_.af_person_idx, fw);
        y += 70.0f;
    } else {
        ImGui::PushFont(font_semibold_sm_);
        ImGui::PushStyleColor(ImGuiCol_Text, th_.textMuted);
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        ImGui::TextUnformatted("Pengguna");
        ImGui::PopStyleColor();
        ImGui::PopFont();
        ImVec2 bp(cx, y + 26.0f), bp2(cx + fw, y + 66.0f);
        dl->AddRectFilled(bp, bp2, th_.cardAlt, 10.0f);
        drawText(dl, font_semibold_, ImVec2(bp.x + 12.0f, bp.y + 10.0f), th_.text, st_.af_edit_person_name);
        y += 78.0f;
    }

    ImGui::SetCursorScreenPos(ImVec2(cx, y));
    uiInput("Tanggal", "YYYY-MM-DD", st_.af_date, sizeof(st_.af_date), 160.0f);
    ImGui::SetCursorScreenPos(ImVec2(cx + 172.0f, y));
    uiInput("Jam Masuk", "HH:MM:SS", st_.af_in, sizeof(st_.af_in), 140.0f);
    ImGui::SetCursorScreenPos(ImVec2(cx + 324.0f, y));
    uiInput("Jam Pulang", "HH:MM:SS", st_.af_out, sizeof(st_.af_out), 140.0f);
    y += 72.0f;
    std::vector<std::string> statuses = {"Hadir", "Terlambat", "Izin", "Sakit", "Alpa"};
    ImGui::SetCursorScreenPos(ImVec2(cx, y));
    uiCombo("Status", statuses, st_.af_status, 170.0f);
    y += 72.0f;
    ImGui::SetCursorScreenPos(ImVec2(cx, y));
    uiInput("Keterangan (opsional)", "Contoh: izin keluarga, surat dokter, dll.", st_.af_note, sizeof(st_.af_note), fw);
    y += 72.0f;

    if (!st_.af_error.empty()) {
        ImVec2 ep(cx, wp.y + 480.0f), ep2(cx + fw, wp.y + 522.0f);
        dl->AddRectFilled(ep, ep2, th_.dangerSoft, 10.0f);
        drawIcon(dl, Icon::Warning, ImVec2(ep.x + 18.0f, ep.y + 21.0f), 15.0f, th_.danger);
        drawText(dl, font_body_sm_, ImVec2(ep.x + 36.0f, ep.y + 11.0f), th_.danger, st_.af_error);
    }

    float by = wp.y + 600.0f - 58.0f;
    ImGui::SetCursorScreenPos(ImVec2(wp.x + 560.0f - 24.0f - 112.0f, by));
    bool save = uiButton("Simpan", ImVec2(112.0f, 38.0f), BtnStyle::Primary, Icon::Save);
    ImGui::SetCursorScreenPos(ImVec2(wp.x + 560.0f - 24.0f - 112.0f - 10.0f - 92.0f, by));
    if (uiButton("Batal", ImVec2(92.0f, 38.0f), BtnStyle::Secondary)) ImGui::CloseCurrentPopup();
    if (save) {
        std::string err;
        std::string date = util::trim(st_.af_date);
        std::string status = statuses[std::clamp(st_.af_status, 0, 4)];
        if (!util::validDate(date)) { st_.af_error = "Tanggal tidak valid (format YYYY-MM-DD)"; }
        else if ((status == "Hadir" || status == "Terlambat") && util::trim(st_.af_in).empty()) { st_.af_error = "Jam masuk wajib diisi untuk status " + status; }
        else {
            Attendance a;
            if (st_.att_edit) {
                auto old = app_.storage().getAttendance(st_.att_edit_id);
                if (!old) { st_.af_error = "Data absensi tidak ditemukan"; endModal(); return; }
                a = *old;
            } else {
                if (st_.af_persons.empty()) { st_.af_error = "Belum ada pengguna yang dapat dipilih"; endModal(); return; }
                const Person& p = st_.af_persons[std::clamp(st_.af_person_idx, 0, static_cast<int>(st_.af_persons.size()) - 1)];
                a.person_id = p.id;
                a.person_type = p.type;
                a.uid = p.uid;
                a.person_name = p.name;
                a.person_group = p.type == "siswa" ? p.kelas : p.mapel;
            }
            a.date = date;
            a.check_in = util::trim(st_.af_in);
            a.check_out = util::trim(st_.af_out);
            a.status = status;
            a.note = util::trim(st_.af_note);
            bool ok = st_.att_edit ? app_.updateAttendance(a, err) : app_.addAttendanceManual(a, err);
            if (ok) {
                toast(st_.att_edit ? "Absensi berhasil diperbarui" : "Absensi manual berhasil disimpan", 1);
                st_.af_error.clear();
                ImGui::CloseCurrentPopup();
                refreshAttendance(true);
                refreshDashboard(true);
            } else st_.af_error = err;
        }
    }
    endModal();
}

void UI::renderAttendanceDeleteModal() {
    if (!beginModal("##modal_attendance_delete", "Hapus Absensi", ImVec2(460, 236))) return;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 wp = ImGui::GetWindowPos();
    dl->AddCircleFilled(ImVec2(wp.x + 48.0f, wp.y + 96.0f), 22.0f, th_.dangerSoft);
    drawIcon(dl, Icon::Trash, ImVec2(wp.x + 48.0f, wp.y + 96.0f), 20.0f, th_.danger);
    drawText(dl, font_semibold_, ImVec2(wp.x + 82.0f, wp.y + 70.0f), th_.text, "Hapus absensi ini?");
    drawText(dl, font_body_sm_, ImVec2(wp.x + 82.0f, wp.y + 100.0f), th_.textMuted, st_.delete_att_name);
    drawText(dl, font_body_sm_, ImVec2(wp.x + 82.0f, wp.y + 124.0f), th_.textMuted, "Data yang dihapus tidak dapat dikembalikan.");
    ImGui::SetCursorScreenPos(ImVec2(wp.x + 460.0f - 24.0f - 100.0f, wp.y + 236.0f - 58.0f));
    bool del = uiButton("Hapus", ImVec2(100.0f, 38.0f), BtnStyle::Danger, Icon::Trash);
    ImGui::SetCursorScreenPos(ImVec2(wp.x + 460.0f - 24.0f - 100.0f - 10.0f - 88.0f, wp.y + 236.0f - 58.0f));
    if (uiButton("Batal", ImVec2(88.0f, 38.0f), BtnStyle::Secondary)) ImGui::CloseCurrentPopup();
    if (del) {
        std::string err;
        if (app_.deleteAttendance(st_.delete_att_id, err)) {
            toast("Absensi berhasil dihapus", 1);
            ImGui::CloseCurrentPopup();
            refreshAttendance(true);
            refreshDashboard(true);
        } else toast("Gagal menghapus: " + err, 3);
    }
    endModal();
}

void UI::renderImportResultModal() {
    if (!beginModal("##modal_import_result", st_.import_title.c_str(), ImVec2(540, 430))) return;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 wp = ImGui::GetWindowPos();
    float cx = wp.x + 24.0f, cy = wp.y + 72.0f, fw = 540.0f - 48.0f;
    ImU32 col = st_.import_result_ok ? th_.success : th_.danger;
    ImU32 soft = st_.import_result_ok ? th_.successSoft : th_.dangerSoft;
    ImVec2 bp(cx, cy), bp2(cx + fw, cy + 78.0f);
    dl->AddRectFilled(bp, bp2, soft, 12.0f);
    drawIcon(dl, st_.import_result_ok ? Icon::CheckCircle : Icon::Warning, ImVec2(bp.x + 28.0f, bp.y + 39.0f), 24.0f, col);
    drawText(dl, font_bold_, ImVec2(bp.x + 54.0f, bp.y + 12.0f), col, std::to_string(st_.import_result.imported) + " data berhasil ditambahkan");
    drawText(dl, font_body_sm_, ImVec2(bp.x + 54.0f, bp.y + 44.0f), th_.textMuted, std::to_string(st_.import_result.skipped) + " data dilewati / gagal");
    float y = cy + 94.0f;
    if (!st_.import_result.errors.empty()) {
        drawText(dl, font_semibold_sm_, ImVec2(cx, y), th_.textMuted, "CATATAN");
        y += 26.0f;
        ImGui::SetCursorScreenPos(ImVec2(cx, y));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, th_.cardAlt);
        ImGui::BeginChild("##imperr", ImVec2(fw, 430.0f - 72.0f - 94.0f - 62.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
        ImGui::PushStyleColor(ImGuiCol_Text, th_.textMuted);
        for (const auto& e : st_.import_result.errors) {
            ImGui::PushTextWrapPos(fw - 16.0f);
            ImGui::BulletText("%s", e.c_str());
            ImGui::PopTextWrapPos();
        }
        ImGui::PopStyleColor();
        ImGui::EndChild();
        ImGui::PopStyleColor();
    } else {
        drawText(dl, font_body_sm_, ImVec2(cx, y), th_.textMuted, "Semua baris berhasil diproses tanpa kesalahan.");
    }
    ImGui::SetCursorScreenPos(ImVec2(wp.x + 540.0f - 24.0f - 100.0f, wp.y + 430.0f - 58.0f));
    if (uiButton("Tutup", ImVec2(100.0f, 38.0f), BtnStyle::Primary)) ImGui::CloseCurrentPopup();
    endModal();
}

void UI::renderConfirmModal() {
    if (!beginModal("##modal_confirm", st_.confirm_title.c_str(), ImVec2(480, 268))) return;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 wp = ImGui::GetWindowPos();
    ImU32 col = st_.confirm_style == 1 ? th_.danger : th_.accent;
    ImU32 soft = st_.confirm_style == 1 ? th_.dangerSoft : th_.accentSoft;
    dl->AddCircleFilled(ImVec2(wp.x + 50.0f, wp.y + 102.0f), 23.0f, soft);
    drawIcon(dl, st_.confirm_style == 1 ? Icon::Warning : Icon::Info, ImVec2(wp.x + 50.0f, wp.y + 102.0f), 21.0f, col);
    ImGui::SetCursorScreenPos(ImVec2(wp.x + 86.0f, wp.y + 78.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, th_.text);
    ImGui::PushTextWrapPos(480.0f - 24.0f);
    ImGui::TextWrapped("%s", st_.confirm_message.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    ImGui::SetCursorScreenPos(ImVec2(wp.x + 480.0f - 24.0f - 150.0f, wp.y + 268.0f - 58.0f));
    bool ok = uiButton(st_.confirm_button.c_str(), ImVec2(150.0f, 38.0f), st_.confirm_style == 1 ? BtnStyle::Danger : BtnStyle::Primary);
    ImGui::SetCursorScreenPos(ImVec2(wp.x + 480.0f - 24.0f - 150.0f - 10.0f - 88.0f, wp.y + 268.0f - 58.0f));
    if (uiButton("Batal", ImVec2(88.0f, 38.0f), BtnStyle::Secondary)) ImGui::CloseCurrentPopup();
    if (ok) {
        ImGui::CloseCurrentPopup();
        executeConfirm();
    }
    endModal();
}
