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

std::string fullDayIndo(const std::string& date) {
    std::string d = util::dayNameIndo(date);
    if (d == "Min") return "Minggu";
    if (d == "Sen") return "Senin";
    if (d == "Sel") return "Selasa";
    if (d == "Rab") return "Rabu";
    if (d == "Kam") return "Kamis";
    if (d == "Jum") return "Jumat";
    if (d == "Sab") return "Sabtu";
    return d;
}

std::string fullDateIndo(const std::string& date) {
    if (date.size() != 10) return date;
    int y = util::parseInt(date.substr(0, 4));
    int m = util::parseInt(date.substr(5, 2));
    int d = util::parseInt(date.substr(8, 2));
    static const char* months[] = {"", "Januari", "Februari", "Maret", "April", "Mei", "Juni", "Juli", "Agustus", "September", "Oktober", "November", "Desember"};
    if (m < 1 || m > 12) return date;
    return std::to_string(d) + " " + months[m] + " " + std::to_string(y);
}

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
    st_.cap_wedge.clear();
    st_.cap_wedge_time = 0.0;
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

void UI::handleWedgeChar(wchar_t ch) {
    if (st_.view != View::Capture) return;
    if (ch == L'\r' || ch == L'\n' || ch == L'\t') {
        std::string uid = st_.cap_wedge;
        st_.cap_wedge.clear();
        st_.cap_wedge_time = 0.0;
        if (uid.size() >= 4) triggerScan(uid, "", "keyboard");
        return;
    }
    if (ch == L'\b') {
        if (!st_.cap_wedge.empty()) st_.cap_wedge.pop_back();
        return;
    }
    if (ch >= 32 && ch < 127) {
        if (st_.cap_wedge.size() < 64) st_.cap_wedge.push_back(static_cast<char>(ch));
        st_.cap_wedge_time = nowSec();
    }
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
    if (!st_.cap_wedge.empty() && nowSec() - st_.cap_wedge_time > 0.30) {
        std::string uid = st_.cap_wedge;
        st_.cap_wedge.clear();
        st_.cap_wedge_time = 0.0;
        if (uid.size() >= 4) triggerScan(uid, "", "keyboard");
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        closeCapture();
        return;
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    float W = ds.x, H = ds.y;
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), th_.contentBg);

    const Config& cfg = app_.config();
    std::string today = util::todayDate();
    const ImU32 white = IM_COL32(255, 255, 255, 255);

    // Header sekolah
    float headerH = std::clamp(H * 0.13f, 104.0f, 140.0f);
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, headerH), th_.sidebarBg);
    dl->AddCircleFilled(ImVec2(W - 80.0f, -20.0f), 120.0f, withAlpha(th_.accent, 55));
    dl->AddCircleFilled(ImVec2(W - 230.0f, headerH + 36.0f), 96.0f, withAlpha(th_.warning, 32));
    dl->AddCircleFilled(ImVec2(W - 390.0f, -46.0f), 76.0f, withAlpha(th_.violet, 28));
    {
        ImVec2 dc(W - 300.0f, headerH * 0.5f);
        dl->AddQuad(ImVec2(dc.x, dc.y - 42.0f), ImVec2(dc.x + 42.0f, dc.y), ImVec2(dc.x, dc.y + 42.0f), ImVec2(dc.x - 42.0f, dc.y),
                    withAlpha(th_.warning, 90), 4.0f);
    }
    float logoSize = std::min(76.0f, headerH - 32.0f);
    ImVec2 logoPos(28.0f, (headerH - logoSize) * 0.5f);
    ImVec2 logoEnd(logoPos.x + logoSize, logoPos.y + logoSize);
    ImTextureID logoTex = texture(cfg.school_logo);
    if (logoTex) {
        dl->AddRectFilled(logoPos, logoEnd, white, 16.0f);
        dl->AddImageRounded(logoTex, ImVec2(logoPos.x + 4.0f, logoPos.y + 4.0f), ImVec2(logoEnd.x - 4.0f, logoEnd.y - 4.0f), ImVec2(0, 0), ImVec2(1, 1),
                            IM_COL32_WHITE, 12.0f);
        dl->AddRect(logoPos, logoEnd, withAlpha(white, 70), 16.0f, 0, 1.5f);
    } else {
        dl->AddRectFilled(logoPos, logoEnd, th_.accent, 16.0f);
        dl->AddRect(logoPos, logoEnd, withAlpha(white, 70), 16.0f, 0, 1.5f);
        drawIcon(dl, Icon::School, ImVec2(logoPos.x + logoSize * 0.5f, logoPos.y + logoSize * 0.5f), logoSize * 0.52f, white, 2.0f);
    }

    float tx = logoPos.x + logoSize + 18.0f;
    float rightReserve = 330.0f;
    float maxTextW = std::max(200.0f, W - tx - rightReserve - 24.0f);
    float titleY = headerH * 0.5f - 46.0f;
    drawText(dl, font_h1_, ImVec2(tx, titleY), white, ellipsize(font_h1_, cfg.school_name, maxTextW));
    drawText(dl, font_body_sm_, ImVec2(tx, titleY + 40.0f), IM_COL32(203, 213, 225, 255), ellipsize(font_body_sm_, cfg.school_address, maxTextW));
    std::string meta = "NPSN " + cfg.school_npsn + "  •  Kepala Sekolah: " + cfg.headmaster;
    drawText(dl, font_body_sm_, ImVec2(tx, titleY + 66.0f), IM_COL32(148, 163, 184, 255), ellipsize(font_body_sm_, meta, maxTextW));

    // Tombol kanan header
    float btnY = (headerH - 38.0f) * 0.5f;
    float rx = W - 24.0f;
    ImGui::SetCursorScreenPos(ImVec2(rx - 92.0f, btnY));
    if (uiButton("Keluar", ImVec2(92.0f, 38.0f), BtnStyle::Secondary, Icon::Close)) {
        closeCapture();
        return;
    }
    rx -= 100.0f;
    ImGui::SetCursorScreenPos(ImVec2(rx - 132.0f, btnY));
    if (uiButton("Panel Admin", ImVec2(132.0f, 38.0f), BtnStyle::Primary, Icon::ArrowRight)) {
        if (!st_.logged_in && app_.config().remember_login) autoLogin();
        else closeCapture();
        return;
    }
    rx -= 140.0f;
    ImGui::SetCursorScreenPos(ImVec2(rx - 38.0f, btnY + 1.0f));
    if (uiIconButton(Icon::Palette, "Ganti tema terang/gelap", 38.0f, BtnStyle::Secondary)) {
        std::string nt = cfg.theme == "dark" ? "light" : "dark";
        app_.updateAppearance(nt, cfg.accent, cfg.sound_enabled, cfg.show_log_panel, cfg.kiosk_fullscreen);
        applied_theme_.clear();
        applyTheme();
    }

    // Layout utama 3 kolom
    float pad = 22.0f, gap = 18.0f, bottomH = 64.0f;
    float contentTop = headerH + 18.0f;
    float contentBottom = H - bottomH - 18.0f;
    float contentH = std::max(220.0f, contentBottom - contentTop);
    float innerW = W - pad * 2.0f - gap * 2.0f;
    float leftW = innerW * 0.27f;
    float rightW = innerW * 0.27f;
    float centerW = innerW - leftW - rightW;
    float leftX = pad, centerX = leftX + leftW + gap, rightX = centerX + centerW + gap;

    bool hasPerson = st_.cap_has_result && st_.cap_result.has_person;
    const Person* p = hasPerson ? &st_.cap_result.person : nullptr;
    const Attendance* a = (st_.cap_has_result && st_.cap_result.has_attendance) ? &st_.cap_result.attendance : nullptr;

    // Kartu kiri: profil siswa/guru
    ImVec2 lp(leftX, contentTop), lsz(leftW, contentH);
    drawCard(dl, lp, lsz, 18.0f);
    if (p) {
        float photoSize = std::clamp(std::min(leftW - 48.0f, contentH * 0.46f), 140.0f, 280.0f);
        float px = lp.x + (leftW - photoSize) * 0.5f;
        float py = lp.y + 26.0f;
        drawAvatar(dl, ImVec2(px, py), photoSize, p->name, p->photo, 20.0f);
        std::string role = p->type == "siswa" ? "SISWA" : "GURU";
        std::string group = p->type == "siswa" ? p->kelas : p->mapel;
        if (!group.empty()) role += " • " + group;
        float bw = badgeWidth(role, font_semibold_sm_, 26.0f);
        drawBadge(dl, ImVec2(lp.x + (leftW - bw) * 0.5f, py + photoSize + 18.0f), role, th_.accentSoft, th_.accentText, font_semibold_sm_, 26.0f);
        float ny = py + photoSize + 56.0f;
        std::string nm = ellipsize(font_h1_, p->name, leftW - 40.0f);
        ImVec2 nts = textSize(font_h1_, nm);
        drawText(dl, font_h1_, ImVec2(lp.x + (leftW - nts.x) * 0.5f, ny), th_.text, nm);
        ny += 40.0f;
        std::string code = std::string(p->type == "siswa" ? "NIS " : "NIP ") + p->code;
        ImVec2 cts = textSize(font_body_sm_, code);
        drawText(dl, font_body_sm_, ImVec2(lp.x + (leftW - cts.x) * 0.5f, ny), th_.textMuted, code);
        ny += 28.0f;
        std::string uid = "UID " + p->uid;
        ImVec2 uts = textSize(font_mono_, uid);
        drawText(dl, font_mono_, ImVec2(lp.x + (leftW - uts.x) * 0.5f, ny), th_.textFaint, uid);
    } else {
        ImVec2 center(lp.x + leftW * 0.5f, lp.y + contentH * 0.36f);
        double t = nowSec();
        for (int i = 0; i < 3; ++i) {
            float phase = static_cast<float>(std::fmod(t * 0.55 + i * 0.33, 1.0));
            float rad = 62.0f + phase * 78.0f;
            int alpha = static_cast<int>((1.0f - phase) * 70.0f);
            dl->AddCircle(center, rad, withAlpha(th_.accent, alpha), 64, 2.0f);
        }
        dl->AddCircleFilled(center, 58.0f, th_.accentSoft);
        drawIcon(dl, Icon::Scan, center, 52.0f, th_.accent, 2.0f);
        std::string title = "Tempelkan Kartu RFID";
        ImVec2 ts = textSize(font_h2_, title);
        drawText(dl, font_h2_, ImVec2(lp.x + (leftW - ts.x) * 0.5f, center.y + 96.0f), th_.text, title);
        std::string s1 = "Kartu siswa maupun guru";
        std::string s2 = "akan terbaca otomatis.";
        ImVec2 t1 = textSize(font_body_sm_, s1);
        ImVec2 t2 = textSize(font_body_sm_, s2);
        drawText(dl, font_body_sm_, ImVec2(lp.x + (leftW - t1.x) * 0.5f, center.y + 138.0f), th_.textMuted, s1);
        drawText(dl, font_body_sm_, ImVec2(lp.x + (leftW - t2.x) * 0.5f, center.y + 162.0f), th_.textMuted, s2);
    }

    // Kartu tengah: detail & status absensi
    ImVec2 cp(centerX, contentTop), csz(centerW, contentH);
    drawCard(dl, cp, csz, 18.0f);
    float cpad = 24.0f;
    float cx = cp.x + cpad;
    float cw = centerW - cpad * 2.0f;
    float cy = cp.y + 22.0f;
    drawText(dl, font_bold_, ImVec2(cx, cy), th_.text, "Detail Absensi");

    std::string statusText = st_.serial_status.empty() ? "Reader RFID Siap" : st_.serial_status;
    bool serialWarn = st_.serial_attempted && cfg.reader_mode == "serial" && !st_.serial_ok;
    ImU32 pillCol = serialWarn ? th_.warning : th_.success;
    ImU32 pillSoft = serialWarn ? th_.warningSoft : th_.successSoft;
    float pillMaxW = std::max(120.0f, cw - 170.0f);
    statusText = ellipsize(font_semibold_sm_, statusText, std::max(80.0f, pillMaxW - 34.0f));
    float pillW = textSize(font_semibold_sm_, statusText).x + 34.0f;
    ImVec2 pp(cx + cw - pillW, cy + 1.0f), pp2(cx + cw, cy + 31.0f);
    dl->AddRectFilled(pp, pp2, pillSoft, 15.0f);
    dl->AddCircleFilled(ImVec2(pp.x + 15.0f, pp.y + 15.0f), 4.0f, pillCol);
    drawText(dl, font_semibold_sm_, ImVec2(pp.x + 25.0f, pp.y + 4.0f), pillCol, statusText);
    cy += 44.0f;

    if (st_.cap_has_result && !st_.cap_result.ok) {
        float bh = 56.0f;
        ImVec2 bp(cx, cy), bp2(cx + cw, cy + bh);
        dl->AddRectFilled(bp, bp2, th_.dangerSoft, 12.0f);
        drawIcon(dl, Icon::Warning, ImVec2(bp.x + 24.0f, bp.y + bh * 0.5f), 20.0f, th_.danger);
        std::string msg = ellipsize(font_body_sm_, st_.cap_result.message, cw - 64.0f);
        drawText(dl, font_body_sm_, ImVec2(bp.x + 48.0f, bp.y + (bh - 23.0f) * 0.5f), th_.danger, msg);
        cy += bh + 14.0f;
    }

    bool isGuru = p && p->type == "guru";
    std::string kelasLabel = isGuru ? "Mapel" : "Kelas";
    std::string nisLabel = isGuru ? "NIP" : "NIS";
    std::string kelasVal = p ? (isGuru ? p->mapel : p->kelas) : "-";
    if (kelasVal.empty()) kelasVal = "-";
    std::string nisVal = (p && !p->code.empty()) ? p->code : "-";
    std::string rfidVal = (p && !p->uid.empty()) ? p->uid : "-";
    std::string waVal = (p && !p->phone.empty()) ? p->phone : "-";
    std::string tanggalVal = a ? fullDateIndo(a->date) : (p ? fullDateIndo(today) : "-");
    std::string statusVal = a ? a->status : (p ? "Belum Absen" : "-");
    std::string masukVal = (a && !a->check_in.empty()) ? a->check_in.substr(0, 5) : "-";
    std::string pulangVal = (a && !a->check_out.empty()) ? a->check_out.substr(0, 5) : "-";

    float bottomY = cp.y + contentH - cpad;
    float sectionH = 34.0f;
    float gapY = 12.0f;
    float avail = bottomY - cy - sectionH - gapY * 3.0f;
    float rowH = std::clamp(avail / 4.0f, 68.0f, 120.0f);
    float colGap = 14.0f;
    float colW = (cw - colGap) * 0.5f;

    auto fieldBox = [&](float bx, float by, float bw, float bh, const std::string& label, const std::string& value, ImU32 valCol, bool monoVal) {
        ImVec2 bp(bx, by), bp2(bx + bw, by + bh);
        dl->AddRectFilled(bp, bp2, th_.cardAlt, 12.0f);
        drawText(dl, font_body_sm_, ImVec2(bp.x + 16.0f, bp.y + 12.0f), th_.textMuted, label);
        ImFont* vf = monoVal ? font_mono_lg_ : font_semibold_;
        float vy = bp.y + (monoVal ? 36.0f : 38.0f);
        std::string ev = ellipsize(vf, value, bw - 32.0f);
        drawText(dl, vf, ImVec2(bp.x + 16.0f, vy), valCol, ev);
    };
    auto badgeBox = [&](float bx, float by, float bw, float bh, const std::string& label, const std::string& status, const std::string& extra) {
        ImVec2 bp(bx, by), bp2(bx + bw, by + bh);
        dl->AddRectFilled(bp, bp2, th_.cardAlt, 12.0f);
        drawText(dl, font_body_sm_, ImVec2(bp.x + 16.0f, bp.y + 12.0f), th_.textMuted, label);
        ImU32 bg, fg;
        if (status == "Belum Absen") { bg = th_.warningSoft; fg = th_.warning; }
        else statusColors(status, bg, fg);
        float bxx = bp.x + 16.0f, byy = bp.y + 40.0f;
        drawBadge(dl, ImVec2(bxx, byy), status, bg, fg, font_semibold_sm_, 26.0f);
        if (!extra.empty()) {
            float bwid = badgeWidth(status, font_semibold_sm_, 26.0f);
            drawText(dl, font_body_sm_, ImVec2(bxx + bwid + 10.0f, byy + 1.0f), fg, ellipsize(font_body_sm_, extra, bw - bwid - 42.0f));
        }
    };

    float y1 = cy;
    fieldBox(cx, y1, colW, rowH, kelasLabel, kelasVal, th_.text, false);
    fieldBox(cx + colW + colGap, y1, colW, rowH, nisLabel, nisVal, th_.text, false);
    float y2 = y1 + rowH + gapY;
    fieldBox(cx, y2, colW, rowH, "RFID", rfidVal, th_.text, true);
    fieldBox(cx + colW + colGap, y2, colW, rowH, "WhatsApp", waVal, th_.text, false);
    float ySec = y2 + rowH + gapY;
    drawText(dl, font_bold_, ImVec2(cx, ySec + 2.0f), th_.accent, "Status Absensi");
    float y3 = ySec + sectionH;
    fieldBox(cx, y3, colW, rowH, "Tanggal", tanggalVal, th_.text, false);
    std::string lateExtra;
    if (a && a->status == "Terlambat" && !a->check_in.empty()) {
        int mins = std::max(1, util::elapsedSeconds(cfg.late_time + ":00", a->check_in) / 60);
        lateExtra = std::to_string(mins) + " menit";
    }
    badgeBox(cx + colW + colGap, y3, colW, rowH, "Status", statusVal, lateExtra);
    float y4 = y3 + rowH + gapY;
    fieldBox(cx, y4, colW, rowH, "Masuk", masukVal, masukVal == "-" ? th_.textFaint : th_.text, true);
    fieldBox(cx + colW + colGap, y4, colW, rowH, "Pulang", pulangVal, pulangVal == "-" ? th_.textFaint : th_.text, true);

    float usedBottom = y4 + rowH;
    if (bottomY - usedBottom > 76.0f) {
        ImVec2 hp(cx, bottomY - 56.0f), hp2(cx + cw, bottomY);
        dl->AddRectFilled(hp, hp2, th_.accentSoft, 12.0f);
        drawIcon(dl, Icon::Info, ImVec2(hp.x + 24.0f, (hp.y + hp2.y) * 0.5f), 18.0f, th_.accentText);
        drawText(dl, font_body_sm_, ImVec2(hp.x + 46.0f, (hp.y + hp2.y) * 0.5f - 12.0f), th_.accentText,
                 "Cukup tempelkan kartu RFID — data terbaca otomatis tanpa form input.");
    }

    // Kartu kanan: 5 absen terakhir
    ImVec2 rp(rightX, contentTop), rsz(rightW, contentH);
    drawCard(dl, rp, rsz, 18.0f);
    drawText(dl, font_bold_, ImVec2(rp.x + 22.0f, rp.y + 20.0f), th_.text, "5 Absen Terakhir");
    drawText(dl, font_body_sm_, ImVec2(rp.x + 22.0f, rp.y + 50.0f), th_.textMuted, fullDateIndo(today));
    float listY = rp.y + 84.0f;
    float listH = contentH - 84.0f - 18.0f;
    int count = std::min<int>(5, static_cast<int>(st_.capture.recent.size()));
    if (count == 0) {
        ImVec2 center(rp.x + rightW * 0.5f, listY + listH * 0.42f);
        dl->AddCircleFilled(center, 34.0f, th_.cardAlt);
        drawIcon(dl, Icon::List, center, 30.0f, th_.textFaint);
        std::string msg = "Belum ada absensi hari ini";
        ImVec2 ms = textSize(font_body_sm_, msg);
        drawText(dl, font_body_sm_, ImVec2(rp.x + (rightW - ms.x) * 0.5f, center.y + 48.0f), th_.textMuted, msg);
    } else {
        float rowGap = 10.0f;
        float rowH = std::min(110.0f, (listH - rowGap * (count - 1)) / count);
        for (int i = 0; i < count; ++i) {
            const Attendance& ra = st_.capture.recent[i];
            ImVec2 rowP(rp.x + 16.0f, listY + i * (rowH + rowGap));
            ImVec2 rowP2(rp.x + rightW - 16.0f, rowP.y + rowH);
            dl->AddRectFilled(rowP, rowP2, th_.cardAlt, 12.0f);
            float av = std::min(56.0f, rowH - 18.0f);
            std::string photo;
            if (auto pp = app_.findPerson(ra.person_id)) photo = pp->photo;
            drawAvatar(dl, ImVec2(rowP.x + 12.0f, rowP.y + (rowH - av) * 0.5f), av, ra.person_name, photo, 10.0f);
            float rtx = rowP.x + 12.0f + av + 12.0f;
            float maxW = rowP2.x - rtx - 12.0f;
            float nameY = rowP.y + std::max(6.0f, rowH * 0.10f);
            float grpY = rowP.y + std::max(28.0f, rowH * 0.36f);
            float stY = rowP.y + std::max(50.0f, rowH * 0.62f);
            drawText(dl, font_semibold_, ImVec2(rtx, nameY), th_.text, ellipsize(font_semibold_, ra.person_name, maxW));
            std::string grp = ra.person_group.empty() ? (ra.person_type == "siswa" ? "Siswa" : "Guru") : ra.person_group;
            drawText(dl, font_body_sm_, ImVec2(rtx, grpY), th_.textMuted, ellipsize(font_body_sm_, grp, maxW));
            std::string stText;
            ImU32 stCol;
            if (ra.status == "Terlambat") {
                int mins = 1;
                if (!ra.check_in.empty()) mins = std::max(1, util::elapsedSeconds(cfg.late_time + ":00", ra.check_in) / 60);
                stText = "Terlambat " + std::to_string(mins) + " Menit";
                stCol = th_.danger;
            } else if (ra.status == "Hadir") {
                stText = "Hadir";
                if (!ra.check_in.empty()) stText += " " + ra.check_in.substr(0, 5);
                stCol = th_.success;
            } else {
                ImU32 bg, fg;
                statusColors(ra.status, bg, fg);
                stText = ra.status;
                stCol = fg;
            }
            drawText(dl, font_body_sm_, ImVec2(rtx, stY), stCol, ellipsize(font_body_sm_, stText, maxW));
        }
    }

    // Bar tanggal & jam
    ImVec2 bp(pad, H - bottomH - 18.0f), bp2(W - pad, H - 18.0f);
    dl->AddRectFilled(bp, bp2, th_.accentSoft, 16.0f);
    std::string timeStr = util::nowTime();
    for (char& c : timeStr) if (c == ':') c = '.';
    std::string full = fullDayIndo(today) + ", " + fullDateIndo(today) + "  -  " + timeStr;
    ImVec2 fts = textSize(font_big_, full);
    drawText(dl, font_big_, ImVec2((W - fts.x) * 0.5f, bp.y + (bottomH - fts.y) * 0.5f), th_.text, full);
}
