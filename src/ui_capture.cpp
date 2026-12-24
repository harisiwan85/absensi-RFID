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

std::string ellipsize(ImFont* font, const std::string& text, float maxW) {
    if (!font) return text;
    if (font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, text.c_str()).x <= maxW) return text;
    std::string out = text;
    while (!out.empty()) {
        out.pop_back();
        std::string cand = out + "…";
        if (font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, cand.c_str()).x <= maxW) return cand;
    }
    return "…";
}

float drawWrapped(ImDrawList* dl, ImFont* font, ImVec2 pos, float maxW, ImU32 col, const std::string& text, float lineH) {
    if (!font) return 0.0f;
    std::string line;
    float y = pos.y;
    auto flush = [&]() {
        if (!line.empty()) {
            dl->AddText(font, font->FontSize, ImVec2(pos.x, y), col, line.c_str());
            y += lineH;
            line.clear();
        }
    };
    std::string word;
    for (size_t i = 0; i <= text.size(); ++i) {
        char c = i < text.size() ? text[i] : ' ';
        if (c == ' ' || c == '\n') {
            if (!word.empty()) {
                std::string cand = line.empty() ? word : line + " " + word;
                if (font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, cand.c_str()).x > maxW && !line.empty()) {
                    flush();
                    line = word;
                } else {
                    line = cand;
                }
                word.clear();
            }
            if (c == '\n') flush();
        } else {
            word.push_back(c);
        }
    }
    flush();
    return y - pos.y;
}

}  // namespace

void UI::startSerialIfNeeded() {
    if (st_.capture_serial_started) return;
    st_.capture_serial_started = true;
    st_.serial_attempted = true;
    const Config& c = app_.config();
    if (c.reader_mode == "serial") {
        std::string err;
        if (st_.serial.start(c.serial_port, c.serial_baud, hwnd_, WM_APP + 77, err)) {
            st_.serial_ok = true;
            st_.serial_status = "Reader Serial " + c.serial_port + " • " + std::to_string(c.serial_baud) + " baud";
            app_.logger().ok("Reader serial terhubung: " + c.serial_port + " @ " + std::to_string(c.serial_baud) + " baud");
        } else {
            st_.serial_ok = false;
            st_.serial_status = "Serial gagal • fallback Keyboard Wedge";
            app_.logger().warn("Reader serial gagal (" + err + "), beralih ke keyboard wedge");
        }
    } else {
        st_.serial_ok = false;
        st_.serial_status = "Reader Siap • Keyboard Wedge";
    }
}

void UI::stopSerial() {
    if (st_.serial.running()) st_.serial.stop();
    st_.capture_serial_started = false;
    st_.serial_ok = false;
}

void UI::handleSerialMessage(const std::string& uid) {
    std::lock_guard<std::mutex> lk(st_.pending_mtx);
    st_.pending_serial_uid = uid;
}

void UI::handleScanResult(const ScanResult& r) {
    st_.cap_result = r;
    st_.cap_has_result = true;
    st_.cap_result_time = nowSec();
    bool success = r.ok && (r.action == "masuk" || r.action == "pulang");
    st_.cap_result_until = st_.cap_result_time + (success ? 10.0 : 6.0);
    st_.cap_uid[0] = 0;
    st_.cap_focus = true;
    if (app_.config().sound_enabled) {
        if (success) {
            Beep(1100, 70);
            Beep(1450, 90);
        } else if (r.ok) {
            Beep(700, 130);
        } else {
            Beep(300, 240);
        }
    }
    if (success) refreshCapture(true);
}

void UI::triggerScan(const std::string& uid, const std::string& mode, const std::string& source) {
    if (util::trim(uid).empty()) return;
    ScanResult r = app_.scan(uid, mode, source);
    handleScanResult(r);
}

void UI::renderCaptureResult(ImDrawList* dl, ImVec2 p, ImVec2 size) {
    const ScanResult& r = st_.cap_result;
    float cx = p.x + 30.0f, cy = p.y + 30.0f;
    if (!r.has_person) {
        ImVec2 center(p.x + size.x * 0.5f, p.y + 118.0f);
        dl->AddCircleFilled(center, 46.0f, th_.dangerSoft);
        drawIcon(dl, Icon::XCircle, center, 48.0f, th_.danger);
        std::string title = r.action == "invalid" ? "UID RFID Kosong" : "Kartu Tidak Terdaftar";
        ImVec2 ts = textSize(font_h1_, title);
        drawText(dl, font_h1_, ImVec2(center.x - ts.x * 0.5f, p.y + 180.0f), th_.text, title);
        float mh = drawWrapped(dl, font_body_, ImVec2(p.x + 70.0f, p.y + 222.0f), size.x - 140.0f, th_.textMuted, r.message, 22.0f);
        (void)mh;
        ImGui::SetCursorScreenPos(ImVec2(p.x + size.x * 0.5f - 90.0f, p.y + size.y - 62.0f));
        if (uiButton("Tap Berikutnya", ImVec2(180.0f, 40.0f), BtnStyle::Primary, Icon::ArrowRight)) {
            st_.cap_has_result = false;
            st_.cap_focus = true;
        }
        return;
    }

    const Person& person = r.person;
    bool hasAtt = r.has_attendance;
    const Attendance& a = r.attendance;
    bool success = r.ok && (r.action == "masuk" || r.action == "pulang");
    ImU32 mainCol = success ? (r.action == "pulang" ? th_.info : th_.success) : (r.ok ? th_.warning : th_.danger);
    ImU32 mainSoft = success ? (r.action == "pulang" ? th_.infoSoft : th_.successSoft) : (r.ok ? th_.warningSoft : th_.dangerSoft);

    // Foto besar
    ImVec2 phPos(p.x + 30.0f, p.y + 42.0f);
    float phSize = 172.0f;
    drawAvatar(dl, phPos, phSize, person.name, person.photo, 20.0f);
    // Badge aksi di atas foto
    std::string actionLabel = "ABSEN MASUK";
    Icon actionIcon = Icon::CheckCircle;
    if (r.action == "pulang") { actionLabel = "ABSEN PULANG"; actionIcon = Icon::Logout; }
    else if (r.action == "duplikat") { actionLabel = "SUDAH ABSEN MASUK"; actionIcon = Icon::Info; }
    else if (r.action == "sudah_pulang") { actionLabel = "ABSENSI LENGKAP"; actionIcon = Icon::CheckCircle; }
    else if (r.action == "inactive") { actionLabel = "KARTU NONAKTIF"; actionIcon = Icon::Warning; }
    else if (r.action == "error") { actionLabel = "TIDAK DIPROSES"; actionIcon = Icon::Warning; }
    {
        float bw = badgeWidth(actionLabel, font_semibold_sm_, 24.0f);
        drawBadge(dl, ImVec2(phPos.x, phPos.y + phSize + 12.0f), actionLabel, mainSoft, mainCol, font_semibold_sm_, 24.0f);
        (void)bw;
        drawText(dl, font_mono_, ImVec2(phPos.x, phPos.y + phSize + 44.0f), th_.textMuted, "UID " + person.uid);
    }

    // Detail kanan
    float rx = p.x + 228.0f;
    float rw = size.x - 228.0f - 28.0f;
    float y = p.y + 34.0f;
    std::string role = (person.type == "siswa" ? "SISWA" : "GURU");
    std::string group = person.type == "siswa" ? person.kelas : person.mapel;
    if (!group.empty()) role += " • " + group;
    drawBadge(dl, ImVec2(rx, y), role, th_.accentSoft, th_.accentText, font_semibold_sm_, 24.0f);
    y += 34.0f;
    drawText(dl, font_h1_, ImVec2(rx, y), th_.text, ellipsize(font_h1_, person.name, rw));
    y += 38.0f;
    drawText(dl, font_body_sm_, ImVec2(rx, y), th_.textMuted, (person.type == "siswa" ? "NIS " : "NIP ") + person.code);
    y += 26.0f;
    if (hasAtt) {
        ImU32 sbg, sfg;
        statusColors(a.status, sbg, sfg);
        drawBadge(dl, ImVec2(rx, y), a.status, sbg, sfg, font_bold_sm_, 28.0f);
    }
    y += 40.0f;
    // Kotak jam masuk / pulang
    auto timeBox = [&](float bx, const char* label, const std::string& val, ImU32 col) {
        ImVec2 bp(bx, y), bp2(bx + 112.0f, y + 66.0f);
        dl->AddRectFilled(bp, bp2, th_.cardAlt, 10.0f);
        dl->AddRect(bp, bp2, th_.border, 10.0f, 0, 1.0f);
        drawText(dl, font_semibold_sm_, ImVec2(bp.x + 12.0f, bp.y + 7.0f), th_.textMuted, label);
        drawText(dl, font_mono_lg_, ImVec2(bp.x + 12.0f, bp.y + 30.0f), val.empty() ? th_.textFaint : col, val.empty() ? "--:--" : val.substr(0, 5));
    };
    timeBox(rx, "MASUK", hasAtt ? a.check_in : "", th_.success);
    timeBox(rx + 122.0f, "PULANG", hasAtt ? a.check_out : "", th_.info);
    y += 78.0f;
    drawWrapped(dl, font_body_sm_, ImVec2(rx, y), rw, th_.textMuted, r.message, 20.0f);

    // Info strip kiri bawah
    float infoY = p.y + size.y - 62.0f;
    float infoW = std::min(390.0f, size.x - 30.0f - 330.0f);
    if (infoW > 160.0f) {
        ImVec2 ip(p.x + 30.0f, infoY), ip2(p.x + 30.0f + infoW, infoY + 40.0f);
        dl->AddRectFilled(ip, ip2, mainSoft, 10.0f);
        drawIcon(dl, success ? Icon::CheckCircle : Icon::Info, ImVec2(ip.x + 20.0f, infoY + 20.0f), 16.0f, mainCol);
        std::string info;
        if (success) info = r.action == "pulang" ? "Absensi pulang berhasil disimpan" : "Absensi masuk berhasil disimpan";
        else if (r.action == "duplikat") info = "Absensi hari ini sudah tercatat";
        else if (r.action == "sudah_pulang") info = "Absensi masuk & pulang sudah lengkap";
        else if (r.action == "inactive") info = "Kartu nonaktif — hubungi admin";
        else info = r.message;
        drawText(dl, font_semibold_sm_, ImVec2(ip.x + 38.0f, infoY + 11.0f), mainCol, ellipsize(font_semibold_sm_, info, infoW - 50.0f));
    }

    // Tombol
    float by = p.y + size.y - 62.0f;
    bool canCheckout = hasAtt && !a.check_in.empty() && a.check_out.empty();
    ImGui::SetCursorScreenPos(ImVec2(p.x + size.x - 28.0f - 150.0f, by));
    if (uiButton("Tap Berikutnya", ImVec2(150.0f, 40.0f), BtnStyle::Primary, Icon::ArrowRight)) {
        st_.cap_has_result = false;
        st_.cap_focus = true;
    }
    if (canCheckout) {
        ImGui::SetCursorScreenPos(ImVec2(p.x + size.x - 28.0f - 150.0f - 10.0f - 140.0f, by));
        if (uiButton("Catat Pulang", ImVec2(140.0f, 40.0f), BtnStyle::Warning, Icon::Clock)) {
            triggerScan(person.uid, "pulang", "kiosk");
        }
    }
    // progress auto-dismiss
    double total = std::max(0.1, st_.cap_result_until - st_.cap_result_time);
    double remain = std::clamp(st_.cap_result_until - nowSec(), 0.0, total);
    float pw = static_cast<float>(size.x * remain / total);
    dl->AddRectFilled(ImVec2(p.x + 1.0f, p.y + size.y - 4.0f), ImVec2(p.x + 1.0f + pw, p.y + size.y - 1.0f), withAlpha(mainCol, 160), 2.0f);
}

void UI::renderCapture() {
    applyTheme();
    startSerialIfNeeded();
    refreshCapture();
    if (!st_.auto_scan_uid.empty() && !st_.auto_scan_done) {
        st_.auto_scan_done = true;
        triggerScan(st_.auto_scan_uid, "", "simulasi");
    }
    {
        std::string pending;
        {
            std::lock_guard<std::mutex> lk(st_.pending_mtx);
            pending.swap(st_.pending_serial_uid);
        }
        if (!pending.empty()) triggerScan(pending, "", "serial");
    }
    if (st_.cap_has_result && nowSec() > st_.cap_result_until) {
        st_.cap_has_result = false;
        st_.cap_focus = true;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        if (st_.cap_has_result) {
            st_.cap_has_result = false;
            st_.cap_focus = true;
        } else {
            closeCapture();
            return;
        }
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    float W = ds.x, H = ds.y;
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), th_.contentBg);

    // Topbar
    float topH = 84.0f;
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, topH), th_.cardBg);
    dl->AddLine(ImVec2(0, topH), ImVec2(W, topH), th_.border, 1.0f);
    drawText(dl, font_h2_, ImVec2(26.0f, 12.0f), th_.text, "AbsenRFID");
    ImVec2 bw = textSize(font_h2_, "AbsenRFID");
    dl->AddCircleFilled(ImVec2(26.0f + bw.x + 7.0f, 28.0f), 4.0f, th_.accent);
    drawText(dl, font_body_sm_, ImVec2(27.0f, 50.0f), th_.textMuted, "Kiosk Absensi  •  " + app_.config().school_name);

    // Jam tengah
    std::string nowT = util::nowTime();
    std::string today = util::todayDate();
    ImVec2 cts = textSize(font_clock_, nowT);
    drawText(dl, font_clock_, ImVec2(W * 0.5f - cts.x * 0.5f, 2.0f), th_.text, nowT);
    std::string dateStr = util::dayNameIndo(today) + ", " + util::dateToIndo(today);
    ImVec2 dts = textSize(font_body_sm_, dateStr);
    drawText(dl, font_body_sm_, ImVec2(W * 0.5f - dts.x * 0.5f, 54.0f), th_.textMuted, dateStr);

    // Status & tombol kanan
    float rx = W - 24.0f;
    ImGui::SetCursorScreenPos(ImVec2(rx - 92.0f, 22.0f));
    if (uiButton("Keluar", ImVec2(92.0f, 38.0f), BtnStyle::Secondary, Icon::Close)) {
        closeCapture();
        return;
    }
    rx -= 100.0f;
    ImGui::SetCursorScreenPos(ImVec2(rx - 132.0f, 22.0f));
    if (uiButton("Panel Admin", ImVec2(132.0f, 38.0f), BtnStyle::Primary, Icon::ArrowRight)) {
        if (!st_.logged_in && app_.config().remember_login) autoLogin();
        else closeCapture();
        return;
    }
    rx -= 140.0f;
    ImGui::SetCursorScreenPos(ImVec2(rx - 36.0f, 23.0f));
    if (uiIconButton(Icon::Palette, "Ganti tema terang/gelap", 36.0f, BtnStyle::Secondary)) {
        std::string nt = app_.config().theme == "dark" ? "light" : "dark";
        app_.updateAppearance(nt, app_.config().accent, app_.config().sound_enabled, app_.config().show_log_panel, app_.config().kiosk_fullscreen);
        applied_theme_.clear();
        applyTheme();
    }
    rx -= 44.0f;
    {
        std::string statusText = st_.serial_status.empty() ? "Reader Siap • Keyboard Wedge" : st_.serial_status;
        ImVec2 ts = textSize(font_semibold_sm_, statusText);
        float pw = ts.x + 34.0f;
        ImU32 col = st_.serial_attempted && app_.config().reader_mode == "serial" && !st_.serial_ok ? th_.warning : th_.success;
        ImU32 soft = st_.serial_attempted && app_.config().reader_mode == "serial" && !st_.serial_ok ? th_.warningSoft : th_.successSoft;
        ImVec2 pp(rx - pw, 24.0f), pp2(rx, 58.0f);
        dl->AddRectFilled(pp, pp2, soft, 17.0f);
        dl->AddCircleFilled(ImVec2(pp.x + 15.0f, pp.y + 17.0f), 4.0f, col);
        drawText(dl, font_semibold_sm_, ImVec2(pp.x + 25.0f, pp.y + 8.0f), col, statusText);
    }

    // Layout utama
    float footerH = 32.0f;
    float pad = 22.0f;
    float top = topH + 16.0f;
    float availH = H - footerH - top - 16.0f;
    float gap = 18.0f;
    float leftW = std::floor((W - pad * 2.0f - gap) * 0.585f);
    float rightW = W - pad * 2.0f - gap - leftW;
    float rightX = pad + leftW + gap;

    // Kartu scan
    float scanH = std::min(430.0f, availH * 0.72f);
    ImVec2 sp(pad, top), ss(leftW, scanH);
    drawCard(dl, sp, ss, 18.0f);
    if (st_.cap_has_result) {
        renderCaptureResult(dl, sp, ss);
    } else {
        drawBadge(dl, ImVec2(sp.x + 24.0f, sp.y + 22.0f), "MODE PENANGKAPAN ABSENSI", th_.accentSoft, th_.accentText, font_semibold_sm_, 24.0f);
        // pulse RFID
        ImVec2 center(sp.x + leftW * 0.5f, sp.y + 148.0f);
        double t = nowSec();
        for (int i = 0; i < 3; ++i) {
            float phase = static_cast<float>(std::fmod(t * 0.55 + i * 0.33, 1.0));
            float rad = 52.0f + phase * 74.0f;
            int alpha = static_cast<int>((1.0f - phase) * 70.0f);
            dl->AddCircle(center, rad, withAlpha(th_.accent, alpha), 64, 2.0f);
        }
        dl->AddCircleFilled(center, 46.0f, th_.accentSoft);
        drawIcon(dl, Icon::Scan, center, 42.0f, th_.accent, 2.0f);
        std::string h1 = "Tempelkan Kartu RFID";
        ImVec2 hts = textSize(font_h1_, h1);
        drawText(dl, font_h1_, ImVec2(sp.x + leftW * 0.5f - hts.x * 0.5f, sp.y + 222.0f), th_.text, h1);
        std::string sub = "Kartu siswa maupun guru akan terbaca otomatis.";
        ImVec2 sts = textSize(font_body_, sub);
        drawText(dl, font_body_, ImVec2(sp.x + leftW * 0.5f - sts.x * 0.5f, sp.y + 266.0f), th_.textMuted, sub);

        // Input UID + tombol
        float inputW = 430.0f, btnW = 112.0f, totalW = inputW + 10.0f + btnW;
        float ix = sp.x + (leftW - totalW) * 0.5f;
        float iy = sp.y + 308.0f;
        ImGui::SetCursorScreenPos(ImVec2(ix, iy));
        if (st_.cap_focus) {
            ImGui::SetKeyboardFocusHere();
            st_.cap_focus = false;
        }
        ImGui::PushFont(font_mono_lg_);
        bool enter = uiInput("", "Scan atau ketik UID lalu Enter", st_.cap_uid, sizeof(st_.cap_uid), inputW, ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::PopFont();
        ImGui::SetCursorScreenPos(ImVec2(ix + inputW + 10.0f, iy));
        bool click = uiButton("Catat", ImVec2(btnW, 40.0f), BtnStyle::Primary, Icon::Check);
        if (enter || click) {
            std::string uid = st_.cap_uid;
            if (!util::trim(uid).empty()) triggerScan(uid, "", "kiosk");
            st_.cap_focus = true;
        }
        std::string hint = app_.config().reader_mode == "serial" ? "Reader serial aktif • ketik manual atau gunakan simulasi di bawah" : "Reader USB keyboard wedge aktif • atau gunakan simulasi di bawah";
        ImVec2 hts2 = textSize(font_body_sm_, hint);
        drawText(dl, font_body_sm_, ImVec2(sp.x + leftW * 0.5f - hts2.x * 0.5f, sp.y + 366.0f), th_.textFaint, hint);
        std::string escHint = "ESC untuk keluar dari mode kiosk";
        ImVec2 ets = textSize(font_body_sm_, escHint);
        drawText(dl, font_body_sm_, ImVec2(sp.x + leftW * 0.5f - ets.x * 0.5f, sp.y + 390.0f), th_.textFaint, escHint);
    }

    // Kartu simulasi
    float simY = top + scanH + 14.0f;
    float simH = std::max(110.0f, H - footerH - simY - 16.0f);
    ImVec2 smp(pad, simY), sms(leftW, simH);
    drawCard(dl, smp, sms, 16.0f);
    drawText(dl, font_bold_, ImVec2(smp.x + 20.0f, smp.y + 12.0f), th_.text, "Simulasi Tap Kartu");
    drawText(dl, font_body_sm_, ImVec2(smp.x + 20.0f, smp.y + 44.0f), th_.textMuted, "Klik kartu di bawah untuk menguji absensi tanpa reader RFID");
    ImGui::SetCursorScreenPos(ImVec2(smp.x + 14.0f, smp.y + 72.0f));
    ImGui::BeginChild("##simscroll", ImVec2(leftW - 28.0f, simH - 80.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
    ImVec2 simOrigin = ImGui::GetCursorScreenPos();
    float simAvailW = ImGui::GetContentRegionAvail().x;
    float chipH = 60.0f, chipGap = 8.0f;
    int cols = std::max(1, static_cast<int>(std::floor((simAvailW + chipGap) / (196.0f + chipGap))));
    float chipW = std::min(220.0f, (simAvailW - chipGap * (cols - 1)) / cols);
    if (st_.capture.roster.empty()) {
        ImGui::SetCursorScreenPos(ImVec2(simOrigin.x + 6.0f, simOrigin.y + 6.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, th_.textMuted);
        ImGui::TextUnformatted("Belum ada data siswa/guru.");
        ImGui::PopStyleColor();
    }
    int idx = 0;
    for (const auto& ri : st_.capture.roster) {
        int col = idx % cols;
        int row = idx / cols;
        ImVec2 sp2(simOrigin.x + col * (chipW + chipGap), simOrigin.y + row * (chipH + chipGap));
        ImGui::SetCursorScreenPos(sp2);
        ImGui::PushID(ri.person.id);
        bool clicked = ImGui::InvisibleButton("##chip", ImVec2(chipW, chipH));
        bool hovered = ImGui::IsItemHovered();
        ImGui::PopID();
        if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImVec2 sp3(sp2.x + chipW, sp2.y + chipH);
        dl->AddRectFilled(sp2, sp3, hovered ? th_.accentSoft : th_.cardAlt, 11.0f);
        dl->AddRect(sp2, sp3, hovered ? th_.accent : th_.border, 11.0f, 0, 1.0f);
        drawAvatar(dl, ImVec2(sp2.x + 10.0f, sp2.y + 14.0f), 32.0f, ri.person.name, ri.person.photo, 9.0f);
        drawText(dl, font_semibold_sm_, ImVec2(sp2.x + 50.0f, sp2.y + 5.0f), th_.text, ellipsize(font_semibold_sm_, ri.person.name, chipW - 60.0f));
        std::string sub = (ri.person.type == "siswa" ? "Siswa" : "Guru") + std::string(" • ") + (ri.person.type == "siswa" ? ri.person.kelas : ri.person.mapel);
        drawText(dl, font_body_sm_, ImVec2(sp2.x + 50.0f, sp2.y + 23.0f), th_.textMuted, ellipsize(font_body_sm_, sub, chipW - 60.0f));
        if (ri.has_attendance) {
            ImU32 bg, fg;
            statusColors(ri.today.status, bg, fg);
            drawBadge(dl, ImVec2(sp2.x + 50.0f, sp2.y + 42.0f), ri.today.status, bg, fg, font_semibold_sm_, 16.0f);
        } else {
            drawText(dl, font_body_sm_, ImVec2(sp2.x + 50.0f, sp2.y + 40.0f), th_.textFaint, "Belum absen");
        }
        if (clicked) triggerScan(ri.person.uid, "", "simulasi");
        ++idx;
    }
    int rows = (static_cast<int>(st_.capture.roster.size()) + cols - 1) / cols;
    float gridBottom = simOrigin.y + rows * (chipH + chipGap);
    if (!st_.capture.roster.empty()) {
        float tipsY = gridBottom + 4.0f;
        dl->AddLine(ImVec2(simOrigin.x, tipsY), ImVec2(simOrigin.x + simAvailW, tipsY), th_.border, 1.0f);
        drawText(dl, font_semibold_, ImVec2(simOrigin.x + 4.0f, tipsY + 8.0f), th_.text, "Panduan Singkat");
        std::string readerInfo = app_.config().reader_mode == "serial"
            ? ("Reader serial " + app_.config().serial_port + " • " + std::to_string(app_.config().serial_baud) + " baud")
            : std::string("Reader USB keyboard wedge");
        ImVec2 ris = textSize(font_body_sm_, readerInfo);
        drawText(dl, font_body_sm_, ImVec2(simOrigin.x + simAvailW - ris.x - 4.0f, tipsY + 14.0f), th_.textMuted, readerInfo);
        const char* tips[] = {
            "Tempelkan kartu RFID ke reader, atau ketik UID lalu tekan Enter.",
            "Scan kedua setelah jeda pulang akan dicatat sebagai jam pulang.",
            "Tekan ESC untuk keluar dari mode kiosk.",
        };
        float ty = tipsY + 32.0f;
        for (const char* tip : tips) {
            dl->AddCircleFilled(ImVec2(simOrigin.x + 8.0f, ty + 8.0f), 3.0f, th_.accent);
            drawText(dl, font_body_sm_, ImVec2(simOrigin.x + 20.0f, ty), th_.textMuted, tip);
            ty += 20.0f;
        }
        ImGui::SetCursorScreenPos(ImVec2(simOrigin.x, ty + 4.0f));
        ImGui::Dummy(ImVec2(1.0f, 1.0f));
    } else {
        ImGui::SetCursorScreenPos(ImVec2(simOrigin.x, simOrigin.y + 30.0f));
        ImGui::Dummy(ImVec2(1.0f, 1.0f));
    }
    ImGui::EndChild();

    // Kolom kanan: statistik
    float sg = 10.0f;
    float sw = (rightW - sg * 3.0f) / 4.0f;
    struct CapStat { const char* label; int val; Icon icon; ImU32 col; };
    CapStat stats[] = {
        {"Hadir", st_.capture.hadir, Icon::CheckCircle, th_.success},
        {"Terlambat", st_.capture.terlambat, Icon::Clock, th_.warning},
        {"Izin/Sakit", st_.capture.izin + st_.capture.sakit, Icon::Info, th_.info},
        {"Belum", st_.capture.belum, Icon::User, th_.danger},
    };
    for (int i = 0; i < 4; ++i) {
        ImVec2 p(rightX + (sw + sg) * i, top), p2(p.x + sw, top + 82.0f);
        drawCard(dl, p, ImVec2(sw, 82.0f), 13.0f);
        dl->AddCircleFilled(ImVec2(p.x + 20.0f, p.y + 22.0f), 12.0f, mixColor(stats[i].col, th_.cardBg, th_.dark ? 0.78f : 0.84f));
        drawIcon(dl, stats[i].icon, ImVec2(p.x + 20.0f, p.y + 22.0f), 13.0f, stats[i].col);
        drawText(dl, font_body_sm_, ImVec2(p.x + 38.0f, p.y + 12.0f), th_.textMuted, stats[i].label);
        drawText(dl, font_h2_, ImVec2(p.x + 14.0f, p.y + 40.0f), th_.text, std::to_string(stats[i].val));
    }

    // Daftar absensi
    float listY = top + 82.0f + 14.0f;
    float listH = H - footerH - listY - 16.0f;
    ImVec2 lp(rightX, listY), ls(rightW, listH);
    drawCard(dl, lp, ls, 16.0f);
    drawText(dl, font_bold_, ImVec2(lp.x + 20.0f, lp.y + 12.0f), th_.text, "Absensi Hari Ini");
    drawText(dl, font_body_sm_, ImVec2(lp.x + 20.0f, lp.y + 44.0f), th_.textMuted, util::dateToIndo(today) + " • " + std::to_string(st_.capture.total_records) + " tercatat");
    int belumCount = 0;
    for (const auto& ri : st_.capture.roster) if (!ri.has_attendance) ++belumCount;
    std::string tab0 = "Terbaru (" + std::to_string(st_.capture.recent.size()) + ")";
    std::string tab1 = "Belum Absen (" + std::to_string(belumCount) + ")";
    ImGui::SetCursorScreenPos(ImVec2(lp.x + 20.0f, lp.y + 68.0f));
    if (uiTab(tab0.c_str(), st_.cap_tab == 0, ImVec2(140.0f, 34.0f))) st_.cap_tab = 0;
    ImGui::SetCursorScreenPos(ImVec2(lp.x + 168.0f, lp.y + 68.0f));
    if (uiTab(tab1.c_str(), st_.cap_tab == 1, ImVec2(166.0f, 34.0f))) st_.cap_tab = 1;
    dl->AddLine(ImVec2(lp.x + 16.0f, lp.y + 110.0f), ImVec2(lp.x + rightW - 16.0f, lp.y + 110.0f), th_.border, 1.0f);

    ImGui::SetCursorScreenPos(ImVec2(lp.x + 10.0f, lp.y + 116.0f));
    ImGui::BeginChild("##caplist", ImVec2(rightW - 20.0f, listH - 124.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
    ImVec2 childOrigin(ImGui::GetWindowPos().x - ImGui::GetScrollX(), ImGui::GetWindowPos().y - ImGui::GetScrollY());
    float ry = 4.0f;
    float rowW = rightW - 28.0f;
    if (st_.cap_tab == 0) {
        if (st_.capture.recent.empty()) {
            ImGui::SetCursorPos(ImVec2(8.0f, 16.0f));
            ImGui::PushStyleColor(ImGuiCol_Text, th_.textMuted);
            ImGui::TextWrapped("Belum ada absensi hari ini. Tap kartu atau klik simulasi untuk memulai.");
            ImGui::PopStyleColor();
        }
        for (const auto& a : st_.capture.recent) {
            ImVec2 rp(childOrigin.x + 4.0f, childOrigin.y + ry), rp2(rp.x + rowW, rp.y + 52.0f);
            std::string photo;
            if (auto p = app_.findPerson(a.person_id)) photo = p->photo;
            drawAvatar(dl, ImVec2(rp.x + 4.0f, rp.y + 8.0f), 36.0f, a.person_name, photo, 10.0f);
            drawText(dl, font_semibold_sm_, ImVec2(rp.x + 50.0f, rp.y + 7.0f), th_.text, ellipsize(font_semibold_sm_, a.person_name, rowW - 150.0f));
            std::string sub = (a.person_type == "siswa" ? "Siswa" : "Guru") + std::string(" • ") + (a.person_group.empty() ? "-" : a.person_group);
            drawText(dl, font_body_sm_, ImVec2(rp.x + 50.0f, rp.y + 25.0f), th_.textMuted, ellipsize(font_body_sm_, sub, rowW - 150.0f));
            ImU32 bg, fg;
            statusColors(a.status, bg, fg);
            float bw = badgeWidth(a.status, font_semibold_sm_, 20.0f);
            drawBadge(dl, ImVec2(rp2.x - bw - 4.0f, rp.y + 6.0f), a.status, bg, fg, font_semibold_sm_, 20.0f);
            std::string tm = a.check_out.empty() ? ("Masuk " + (a.check_in.empty() ? "-" : a.check_in.substr(0, 5))) : ("Pulang " + a.check_out.substr(0, 5));
            ImVec2 tms = textSize(font_body_sm_, tm);
            drawText(dl, font_body_sm_, ImVec2(rp2.x - tms.x - 4.0f, rp.y + 28.0f), th_.textMuted, tm);
            dl->AddLine(ImVec2(rp.x + 4.0f, rp.y + 52.0f), ImVec2(rp2.x - 4.0f, rp.y + 52.0f), withAlpha(th_.border, 150), 1.0f);
            ry += 54.0f;
        }
    } else {
        int count = 0;
        for (const auto& ri : st_.capture.roster) {
            if (ri.has_attendance) continue;
            ImVec2 rp(childOrigin.x + 4.0f, childOrigin.y + ry), rp2(rp.x + rowW, rp.y + 52.0f);
            drawAvatar(dl, ImVec2(rp.x + 4.0f, rp.y + 8.0f), 36.0f, ri.person.name, ri.person.photo, 10.0f);
            drawText(dl, font_semibold_sm_, ImVec2(rp.x + 50.0f, rp.y + 7.0f), th_.text, ellipsize(font_semibold_sm_, ri.person.name, rowW - 130.0f));
            std::string sub = (ri.person.type == "siswa" ? "Siswa" : "Guru") + std::string(" • ") + (ri.person.type == "siswa" ? ri.person.kelas : ri.person.mapel);
            drawText(dl, font_body_sm_, ImVec2(rp.x + 50.0f, rp.y + 25.0f), th_.textMuted, ellipsize(font_body_sm_, sub, rowW - 130.0f));
            drawBadge(dl, ImVec2(rp2.x - badgeWidth("Belum Absen", font_semibold_sm_, 20.0f) - 4.0f, rp.y + 15.0f), "Belum Absen", th_.warningSoft, th_.warning, font_semibold_sm_, 20.0f);
            dl->AddLine(ImVec2(rp.x + 4.0f, rp.y + 52.0f), ImVec2(rp2.x - 4.0f, rp.y + 52.0f), withAlpha(th_.border, 150), 1.0f);
            ry += 54.0f;
            ++count;
        }
        if (count == 0) {
            ImGui::SetCursorPos(ImVec2(8.0f, 16.0f));
            ImGui::PushStyleColor(ImGuiCol_Text, th_.textMuted);
            ImGui::TextWrapped("Semua pengguna aktif sudah absen hari ini.");
            ImGui::PopStyleColor();
        }
    }
    ImGui::SetCursorPos(ImVec2(0.0f, ry + 4.0f));
    ImGui::Dummy(ImVec2(1.0f, 1.0f));
    ImGui::EndChild();

    // Footer
    dl->AddRectFilled(ImVec2(0, H - footerH), ImVec2(W, H), th_.footerBg);
    drawText(dl, font_body_sm_, ImVec2(22.0f, H - footerH + 8.0f), th_.footerText, app_.config().school_name + "  •  " + app_.config().academic_year + " • Semester " + app_.config().semester);
    std::string fr = "AbsenRFID v" + app_.version() + "  •  Kiosk Mode";
    ImVec2 fts = textSize(font_body_sm_, fr);
    drawText(dl, font_body_sm_, ImVec2(W - fts.x - 22.0f, H - footerH + 8.0f), th_.footerText, fr);
}
