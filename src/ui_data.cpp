#include "ui.hpp"

#include "file_dialog.hpp"
#include "util.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>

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

int findPersonIndex(const std::vector<Person>& v, int id) {
    for (int i = 0; i < static_cast<int>(v.size()); ++i) if (v[i].id == id) return i;
    return -1;
}

}  // namespace

void UI::openPersonModal(bool edit, const Person* p) {
    st_.person_edit = edit;
    st_.person_edit_id = p ? p->id : 0;
    st_.pf_error.clear();
    if (p) {
        std::snprintf(st_.pf_name, sizeof(st_.pf_name), "%s", p->name.c_str());
        std::snprintf(st_.pf_code, sizeof(st_.pf_code), "%s", p->code.c_str());
        std::snprintf(st_.pf_uid, sizeof(st_.pf_uid), "%s", p->uid.c_str());
        std::snprintf(st_.pf_kelas, sizeof(st_.pf_kelas), "%s", p->kelas.c_str());
        std::snprintf(st_.pf_mapel, sizeof(st_.pf_mapel), "%s", p->mapel.c_str());
        std::snprintf(st_.pf_phone, sizeof(st_.pf_phone), "%s", p->phone.c_str());
        std::snprintf(st_.pf_photo, sizeof(st_.pf_photo), "%s", p->photo.c_str());
        st_.pf_gender = p->gender == "P" ? 1 : 0;
        st_.pf_status = p->status == "Nonaktif" ? 1 : 0;
        st_.pf_old_photo = p->photo;
    } else {
        st_.pf_name[0] = 0;
        st_.pf_code[0] = 0;
        st_.pf_uid[0] = 0;
        st_.pf_kelas[0] = 0;
        st_.pf_mapel[0] = 0;
        st_.pf_phone[0] = 0;
        st_.pf_photo[0] = 0;
        st_.pf_gender = 0;
        st_.pf_status = 0;
        st_.pf_old_photo.clear();
    }
    st_.person_modal_open = true;
}

void UI::openAttendanceModal(bool edit, const Attendance* a) {
    st_.att_edit = edit;
    st_.att_edit_id = a ? a->id : 0;
    st_.af_error.clear();
    auto fillPersons = [&](const std::string& t) {
        st_.af_persons.clear();
        for (const auto& p : app_.personsCache()) if (p.type == t) st_.af_persons.push_back(p);
    };
    if (a) {
        st_.af_type = a->person_type == "guru" ? 1 : 0;
        fillPersons(a->person_type);
        st_.af_person_idx = std::max(0, findPersonIndex(st_.af_persons, a->person_id));
        st_.af_edit_person_name = a->person_name;
        std::snprintf(st_.af_date, sizeof(st_.af_date), "%s", a->date.c_str());
        std::snprintf(st_.af_in, sizeof(st_.af_in), "%s", a->check_in.c_str());
        std::snprintf(st_.af_out, sizeof(st_.af_out), "%s", a->check_out.c_str());
        std::snprintf(st_.af_note, sizeof(st_.af_note), "%s", a->note.c_str());
        st_.af_status = 0;
        const char* sts[] = {"Hadir", "Terlambat", "Izin", "Sakit", "Alpa"};
        for (int i = 0; i < 5; ++i) if (a->status == sts[i]) st_.af_status = i;
    } else {
        st_.af_type = 0;
        fillPersons("siswa");
        st_.af_person_idx = 0;
        st_.af_edit_person_name.clear();
        std::snprintf(st_.af_date, sizeof(st_.af_date), "%s", util::todayDate().c_str());
        st_.af_in[0] = 0;
        st_.af_out[0] = 0;
        st_.af_note[0] = 0;
        st_.af_status = 0;
    }
    st_.att_modal_open = true;
}

// ---------------- DATA SISWA / GURU ----------------

void UI::renderPersons(ImVec2 pos, ImVec2 size, const std::string& type) {
    refreshPersons();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    bool isSiswa = type == "siswa";
    std::string title = isSiswa ? "Data Siswa" : "Data Guru";
    std::string addLabel = isSiswa ? "Tambah Siswa" : "Tambah Guru";
    std::string colGroupLabel = isSiswa ? "KELAS" : "MAPEL";
    std::string groupField = isSiswa ? "Kelas" : "Mapel";
    std::string codeLabel = isSiswa ? "NIS" : "NIP";
    float W = size.x;

    // Header (judul sudah tampil di topbar)
    float actionY = pos.y + 2.0f;
    float bx = pos.x + W;
    bx -= 164.0f;
    ImGui::SetCursorScreenPos(ImVec2(bx, actionY));
    if (uiButton(addLabel.c_str(), ImVec2(164.0f, 38.0f), BtnStyle::Primary, Icon::Plus)) openPersonModal(false);
    bx -= 106.0f;
    ImGui::SetCursorScreenPos(ImVec2(bx, actionY));
    if (uiButton("Export", ImVec2(96.0f, 38.0f), BtnStyle::Secondary, Icon::Download)) {
        std::string path;
        int fi = 1;
        if (saveFileDialog("Export " + title, isSiswa ? "data-siswa.xlsx" : "data-guru.xlsx",
                           "Excel Workbook (*.xlsx)|*.xlsx|CSV (*.csv)|*.csv|", path, &fi)) {
            if (util::lowerExt(path).empty()) path += (fi == 2 ? ".csv" : ".xlsx");
            std::string err;
            if (app_.exportPersons(type, path, err)) toast("Data berhasil diexport ke " + util::baseName(path), 1);
            else toast("Export gagal: " + err, 3);
        }
    }
    bx -= 106.0f;
    ImGui::SetCursorScreenPos(ImVec2(bx, actionY));
    if (uiButton("Import", ImVec2(96.0f, 38.0f), BtnStyle::Secondary, Icon::Upload)) {
        std::string path;
        if (openFileDialog("Import " + title, "Excel / CSV (*.xlsx;*.xlsm;*.csv)|*.xlsx;*.xlsm;*.csv|Semua File (*.*)|*.*|", path)) {
            ImportResult res;
            std::string err;
            bool ok = app_.importPersons(type, path, res, err);
            st_.import_result = res;
            st_.import_title = "Hasil Import " + title;
            st_.import_result_ok = ok;
            st_.import_result_open = true;
            if (ok) {
                toast("Import selesai: " + std::to_string(res.imported) + " data ditambahkan", 1);
                st_.person_page = 1;
                refreshPersons(true);
            } else {
                toast("Import gagal: " + err, 3);
            }
        }
    }
    bx -= 114.0f;
    ImGui::SetCursorScreenPos(ImVec2(bx, actionY));
    if (uiButton("Template", ImVec2(104.0f, 38.0f), BtnStyle::Secondary, Icon::Download)) {
        std::string path;
        if (saveFileDialog("Unduh Template Import " + title, isSiswa ? "template-import-siswa.xlsx" : "template-import-guru.xlsx",
                           "Excel Workbook (*.xlsx)|*.xlsx|", path)) {
            if (util::lowerExt(path).empty()) path += ".xlsx";
            std::string err;
            if (app_.exportTemplate(type, path, err)) toast("Template import disimpan: " + util::baseName(path), 1);
            else toast("Gagal menyimpan template: " + err, 3);
        }
    }

    // Ringkasan
    int total = 0, aktif = 0, withUid = 0;
    std::set<std::string> groups;
    for (const auto& p : app_.personsCache()) {
        if (p.type != type) continue;
        ++total;
        if (p.status == "Aktif") ++aktif;
        if (!p.uid.empty()) ++withUid;
        if (isSiswa && !p.kelas.empty()) groups.insert(p.kelas);
        if (!isSiswa && !p.mapel.empty()) groups.insert(p.mapel);
    }
    float gap = 12.0f;
    float sw = (W - gap * 3.0f) / 4.0f;
    float sy = pos.y + 54.0f;
    float sh = 76.0f;
    struct MiniStat { const char* label; std::string val; Icon icon; ImU32 col; };
    MiniStat stats[] = {
        {isSiswa ? "Total Siswa" : "Total Guru", std::to_string(total), isSiswa ? Icon::People : Icon::Person, th_.info},
        {"Aktif", std::to_string(aktif), Icon::CheckCircle, th_.success},
        {"Kartu RFID", std::to_string(withUid), Icon::Card, th_.violet},
        {isSiswa ? "Total Kelas" : "Total Mapel", std::to_string(groups.size()), isSiswa ? Icon::School : Icon::List, th_.warning},
    };
    for (int i = 0; i < 4; ++i) {
        ImVec2 p(pos.x + (sw + gap) * i, sy), p2(p.x + sw, sy + sh);
        drawCard(dl, p, ImVec2(sw, sh), 12.0f);
        ImVec2 ip(p.x + 14.0f, p.y + 19.0f);
        dl->AddRectFilled(ip, ImVec2(ip.x + 38.0f, ip.y + 38.0f), mixColor(stats[i].col, th_.cardBg, th_.dark ? 0.80f : 0.86f), 10.0f);
        drawIcon(dl, stats[i].icon, ImVec2(ip.x + 19.0f, ip.y + 19.0f), 19.0f, stats[i].col);
        drawText(dl, font_body_sm_, ImVec2(ip.x + 50.0f, p.y + 12.0f), th_.textMuted, stats[i].label);
        drawText(dl, font_h2_, ImVec2(ip.x + 50.0f, p.y + 32.0f), th_.text, stats[i].val);
    }

    // Tabel
    float cardX = pos.x, cardY = sy + sh + 14.0f, cardW = W;
    int rows = static_cast<int>(st_.person_data.items.size());
    int totalData = st_.person_data.total;
    int totalPages = std::max(1, (totalData + st_.person_limit - 1) / st_.person_limit);
    float toolbarH = 60.0f, headerH = 38.0f, rowH = 58.0f, pagH = 50.0f;
    float emptyH = rows == 0 ? 140.0f : 0.0f;
    float cardH = toolbarH + headerH + rows * rowH + emptyH + pagH + 6.0f;
    drawCard(dl, ImVec2(cardX, cardY), ImVec2(cardW, cardH), 14.0f);

    // Toolbar
    float tx = cardX + 16.0f, ty = cardY + 10.0f;
    ImGui::SetCursorScreenPos(ImVec2(tx, ty + 4.0f));
    bool searchChanged = uiInput("", "Cari nama, NIS/NIP, UID...", st_.person_search, sizeof(st_.person_search), 280.0f);
    if (searchChanged) {
        st_.person_page = 1;
        refreshPersons(true);
    }
    tx += 290.0f;
    std::vector<std::string> statusItems = {"Semua Status", "Aktif", "Nonaktif"};
    int statusIdx = st_.person_filter.status == "Aktif" ? 1 : (st_.person_filter.status == "Nonaktif" ? 2 : 0);
    ImGui::SetCursorScreenPos(ImVec2(tx, ty + 4.0f));
    if (uiCombo("", statusItems, statusIdx, 132.0f)) {
        static const char* vals[] = {"", "Aktif", "Nonaktif"};
        st_.person_filter.status = vals[statusIdx];
        st_.person_page = 1;
        refreshPersons(true);
    }
    tx += 144.0f;
    if (isSiswa) {
        std::vector<std::string> kelasItems = {"Semua Kelas"};
        std::vector<std::string> kelasVals;
        kelasVals.push_back("");
        for (const auto& g : groups) { kelasItems.push_back(g); kelasVals.push_back(g); }
        int kidx = 0;
        for (size_t i = 1; i < kelasVals.size(); ++i) if (kelasVals[i] == st_.person_filter.kelas) kidx = static_cast<int>(i);
        ImGui::SetCursorScreenPos(ImVec2(tx, ty + 4.0f));
        if (uiCombo("", kelasItems, kidx, 150.0f)) {
            st_.person_filter.kelas = kelasVals[kidx];
            st_.person_page = 1;
            refreshPersons(true);
        }
        tx += 162.0f;
    }
    ImGui::SetCursorScreenPos(ImVec2(cardX + cardW - 16.0f - 86.0f, ty + 8.0f));
    if (uiButton("Reset", ImVec2(86.0f, 36.0f), BtnStyle::Ghost, Icon::Refresh)) {
        st_.person_search[0] = 0;
        st_.person_filter.status.clear();
        st_.person_filter.kelas.clear();
        st_.person_page = 1;
        refreshPersons(true);
    }

    // Header tabel
    float hy = cardY + toolbarH;
    dl->AddRectFilled(ImVec2(cardX + 1.0f, hy), ImVec2(cardX + cardW - 1.0f, hy + headerH), withAlpha(th_.cardAlt, 200));
    float colNo = cardX + 16.0f;
    float colName = cardX + 52.0f;
    bool compactCols = cardW < 950.0f;
    float colGroup = cardX + cardW * (compactCols ? 0.40f : 0.47f);
    float colGender = cardX + cardW * (compactCols ? 0.55f : 0.615f);
    float colUid = cardX + cardW * (compactCols ? 0.61f : 0.675f);
    float colStatus = cardX + cardW * (compactCols ? 0.78f : 0.835f);
    float colAction = cardX + cardW - (compactCols ? 76.0f : 84.0f);
    float hty = hy + 9.0f;
    drawText(dl, font_semibold_sm_, ImVec2(colNo, hty), th_.textFaint, "NO");
    drawText(dl, font_semibold_sm_, ImVec2(colName, hty), th_.textFaint, "NAMA");
    drawText(dl, font_semibold_sm_, ImVec2(colGroup, hty), th_.textFaint, colGroupLabel);
    drawText(dl, font_semibold_sm_, ImVec2(colGender, hty), th_.textFaint, "L/P");
    drawText(dl, font_semibold_sm_, ImVec2(colUid, hty), th_.textFaint, "UID RFID");
    drawText(dl, font_semibold_sm_, ImVec2(colStatus, hty), th_.textFaint, "STATUS");
    drawText(dl, font_semibold_sm_, ImVec2(colAction, hty), th_.textFaint, "AKSI");
    dl->AddLine(ImVec2(cardX + 1.0f, hy + headerH), ImVec2(cardX + cardW - 1.0f, hy + headerH), th_.border, 1.0f);

    // Rows
    float ry = hy + headerH;
    int startIdx = totalData == 0 ? 0 : (st_.person_page - 1) * st_.person_limit + 1;
    for (int i = 0; i < rows; ++i) {
        const Person& p = st_.person_data.items[i];
        ImVec2 rp(cardX + 6.0f, ry + 2.0f), rp2(cardX + cardW - 6.0f, ry + rowH - 2.0f);
        bool hover = ImGui::IsMouseHoveringRect(rp, rp2);
        if (hover) dl->AddRectFilled(rp, rp2, withAlpha(th_.cardAlt, th_.dark ? 200 : 150), 9.0f);
        drawText(dl, font_body_sm_, ImVec2(colNo, ry + 20.0f), th_.textFaint, std::to_string(startIdx + i));
        drawAvatar(dl, ImVec2(colName, ry + 11.0f), 36.0f, p.name, p.photo, 9.0f);
        drawText(dl, font_semibold_sm_, ImVec2(colName + 46.0f, ry + 8.0f), th_.text, ellipsize(font_semibold_sm_, p.name, colGroup - colName - 58.0f));
        drawText(dl, font_body_sm_, ImVec2(colName + 46.0f, ry + 29.0f), th_.textMuted, codeLabel + " " + p.code);
        drawText(dl, font_body_sm_, ImVec2(colGroup, ry + 19.0f), th_.text, ellipsize(font_body_sm_, isSiswa ? p.kelas : p.mapel, colGender - colGroup - 10.0f));
        drawText(dl, font_body_sm_, ImVec2(colGender, ry + 19.0f), th_.textMuted, p.gender);
        {
            std::string uid = p.uid;
            ImVec2 ts = textSize(font_mono_, uid);
            dl->AddRectFilled(ImVec2(colUid, ry + 16.0f), ImVec2(colUid + ts.x + 14.0f, ry + 42.0f), th_.cardAlt, 6.0f);
            drawText(dl, font_mono_, ImVec2(colUid + 7.0f, ry + 20.0f), th_.text, uid);
        }
        {
            ImU32 bg, fg;
            statusColors(p.status, bg, fg);
            drawBadge(dl, ImVec2(colStatus, ry + 18.0f), p.status, bg, fg);
        }
        ImGui::SetCursorScreenPos(ImVec2(colAction - 4.0f, ry + 14.0f));
        if (uiIconButton(Icon::Edit, "Edit data", 30.0f, BtnStyle::Ghost)) openPersonModal(true, &p);
        ImGui::SetCursorScreenPos(ImVec2(colAction + 32.0f, ry + 14.0f));
        if (uiIconButton(Icon::Trash, "Hapus data", 30.0f, BtnStyle::Ghost)) {
            st_.delete_person_id = p.id;
            st_.delete_person_name = p.name;
            st_.person_delete_open = true;
        }
        dl->AddLine(ImVec2(cardX + 12.0f, ry + rowH), ImVec2(cardX + cardW - 12.0f, ry + rowH), withAlpha(th_.border, 160), 1.0f);
        ry += rowH;
    }
    if (rows == 0) {
        float ey = ry + 22.0f;
        dl->AddCircleFilled(ImVec2(cardX + cardW * 0.5f, ey + 4.0f), 24.0f, th_.cardAlt);
        drawIcon(dl, Icon::Person, ImVec2(cardX + cardW * 0.5f, ey + 4.0f), 22.0f, th_.textFaint);
        ImVec2 ts = textSize(font_semibold_, "Belum ada data");
        drawText(dl, font_semibold_, ImVec2(cardX + cardW * 0.5f - ts.x * 0.5f, ey + 38.0f), th_.text, "Belum ada data");
        std::string hint = "Tambahkan data baru atau import dari Excel/CSV.";
        ImVec2 ts2 = textSize(font_body_sm_, hint);
        drawText(dl, font_body_sm_, ImVec2(cardX + cardW * 0.5f - ts2.x * 0.5f, ey + 58.0f), th_.textMuted, hint);
        ry += 140.0f;
    }

    // Pagination
    float py = cardY + cardH - pagH + 8.0f;
    dl->AddLine(ImVec2(cardX + 12.0f, py - 2.0f), ImVec2(cardX + cardW - 12.0f, py - 2.0f), th_.border, 1.0f);
    int from = totalData == 0 ? 0 : (st_.person_page - 1) * st_.person_limit + 1;
    int to = std::min(totalData, st_.person_page * st_.person_limit);
    std::string info = totalData == 0 ? "Tidak ada data" : ("Menampilkan " + std::to_string(from) + "–" + std::to_string(to) + " dari " + std::to_string(totalData) + " data");
    drawText(dl, font_body_sm_, ImVec2(cardX + 18.0f, py + 12.0f), th_.textMuted, info);
    float nextX = cardX + cardW - 16.0f - 34.0f;
    float prevX = nextX - 104.0f;
    ImGui::SetCursorScreenPos(ImVec2(nextX, py + 6.0f));
    if (uiIconButton(Icon::ChevronRight, "Halaman berikutnya", 34.0f, BtnStyle::Secondary, st_.person_page >= totalPages)) {
        st_.person_page++;
        refreshPersons(true);
    }
    ImGui::SetCursorScreenPos(ImVec2(prevX, py + 6.0f));
    if (uiIconButton(Icon::ChevronLeft, "Halaman sebelumnya", 34.0f, BtnStyle::Secondary, st_.person_page <= 1)) {
        st_.person_page--;
        refreshPersons(true);
    }
    {
        std::string pg = "Hal " + std::to_string(st_.person_page) + " / " + std::to_string(totalPages);
        ImVec2 ts = textSize(font_body_sm_, pg);
        drawText(dl, font_body_sm_, ImVec2((prevX + 34.0f + nextX) * 0.5f - ts.x * 0.5f, py + 15.0f), th_.textMuted, pg);
    }

    ImGui::SetCursorScreenPos(ImVec2(pos.x, cardY + cardH + 10.0f));
    ImGui::Dummy(ImVec2(1.0f, 1.0f));
}

// ---------------- REKAP ABSENSI ----------------

void UI::renderAttendance(ImVec2 pos, ImVec2 size) {
    refreshAttendance();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float W = size.x;
    float cardX = pos.x, cardW = W;

    // Header (judul sudah tampil di topbar)
    float actionY = pos.y + 2.0f;
    float bx = pos.x + W;
    bx -= 156.0f;
    ImGui::SetCursorScreenPos(ImVec2(bx, actionY));
    if (uiButton("Absensi Manual", ImVec2(156.0f, 38.0f), BtnStyle::Primary, Icon::Plus)) openAttendanceModal(false);
    bx -= 112.0f;
    ImGui::SetCursorScreenPos(ImVec2(bx, actionY));
    bool exportCsv = false, exportXlsx = false;
    if (uiButton("Export CSV", ImVec2(102.0f, 38.0f), BtnStyle::Secondary, Icon::Download)) exportCsv = true;
    bx -= 112.0f;
    ImGui::SetCursorScreenPos(ImVec2(bx, actionY));
    if (uiButton("Export Excel", ImVec2(102.0f, 38.0f), BtnStyle::Secondary, Icon::Download)) exportXlsx = true;
    if (exportXlsx || exportCsv) {
        std::string path;
        int fi = exportXlsx ? 1 : 2;
        if (saveFileDialog("Export Rekap Absensi", exportXlsx ? "rekap-absensi.xlsx" : "rekap-absensi.csv",
                           "Excel Workbook (*.xlsx)|*.xlsx|CSV (*.csv)|*.csv|", path, &fi)) {
            if (util::lowerExt(path).empty()) path += (fi == 2 ? ".csv" : ".xlsx");
            std::string err;
            if (app_.exportAttendance(st_.att_filter, path, err)) toast("Rekap absensi diexport ke " + util::baseName(path), 1);
            else toast("Export gagal: " + err, 3);
        }
    }

    // Filter card
    float fy = pos.y + 54.0f;
    float fh = 122.0f;
    drawCard(dl, ImVec2(cardX, fy), ImVec2(cardW, fh), 14.0f);
    bool compactFilter = cardW < 900.0f;
    float dateW = compactFilter ? 112.0f : 126.0f;
    float typeW = compactFilter ? 120.0f : 112.0f;
    float statusW = compactFilter ? 136.0f : 124.0f;
    std::vector<std::string> typeItems = {"Semua Tipe", "Siswa", "Guru"};
    int typeIdx = st_.att_filter.type == "siswa" ? 1 : (st_.att_filter.type == "guru" ? 2 : 0);
    std::vector<std::string> statusItems = {"Semua Status", "Hadir", "Terlambat", "Izin", "Sakit", "Alpa"};
    int statusIdx = 0;
    for (int i = 1; i < 6; ++i) if (st_.att_filter.status == statusItems[i]) statusIdx = i;
    bool typeChanged = false, statusChanged = false, searchEnter = false, apply = false;
    float searchW = 0.0f;
    if (!compactFilter) {
        float x = cardX + 16.0f;
        ImGui::SetCursorScreenPos(ImVec2(x, fy + 10.0f));
        uiInput("Dari Tanggal", "YYYY-MM-DD", st_.att_date_from, sizeof(st_.att_date_from), dateW);
        x += dateW + 10.0f;
        ImGui::SetCursorScreenPos(ImVec2(x, fy + 10.0f));
        uiInput("Sampai Tanggal", "YYYY-MM-DD", st_.att_date_to, sizeof(st_.att_date_to), dateW);
        x += dateW + 10.0f;
        ImGui::SetCursorScreenPos(ImVec2(x, fy + 10.0f));
        typeChanged = uiCombo("Tipe", typeItems, typeIdx, typeW);
        x += typeW + 10.0f;
        ImGui::SetCursorScreenPos(ImVec2(x, fy + 10.0f));
        statusChanged = uiCombo("Status", statusItems, statusIdx, statusW);
        x += statusW + 10.0f;
        searchW = std::max(80.0f, (cardX + cardW - 16.0f - 108.0f) - x);
        ImGui::SetCursorScreenPos(ImVec2(x, fy + 10.0f));
        searchEnter = uiInput("Cari", "Nama / UID / keterangan", st_.att_search, sizeof(st_.att_search), searchW, ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SetCursorScreenPos(ImVec2(cardX + cardW - 16.0f - 104.0f, fy + 34.0f));
        apply = uiButton("Terapkan", ImVec2(104.0f, 36.0f), BtnStyle::Primary, Icon::Filter);
    } else {
        float x = cardX + 16.0f;
        ImGui::SetCursorScreenPos(ImVec2(x, fy + 10.0f));
        uiInput("Dari Tanggal", "YYYY-MM-DD", st_.att_date_from, sizeof(st_.att_date_from), dateW);
        x += dateW + 10.0f;
        ImGui::SetCursorScreenPos(ImVec2(x, fy + 10.0f));
        uiInput("Sampai Tanggal", "YYYY-MM-DD", st_.att_date_to, sizeof(st_.att_date_to), dateW);
        x += dateW + 10.0f;
        searchW = std::max(120.0f, (cardX + cardW - 16.0f - 104.0f - 10.0f) - x);
        ImGui::SetCursorScreenPos(ImVec2(x, fy + 10.0f));
        searchEnter = uiInput("Cari", "Nama / UID / keterangan", st_.att_search, sizeof(st_.att_search), searchW, ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SetCursorScreenPos(ImVec2(cardX + cardW - 16.0f - 104.0f, fy + 34.0f));
        apply = uiButton("Terapkan", ImVec2(104.0f, 36.0f), BtnStyle::Primary, Icon::Filter);
        float rx = cardX + 16.0f;
        ImGui::SetCursorScreenPos(ImVec2(rx, fy + 82.0f));
        typeChanged = uiCombo("", typeItems, typeIdx, typeW);
        rx += typeW + 10.0f;
        ImGui::SetCursorScreenPos(ImVec2(rx, fy + 82.0f));
        statusChanged = uiCombo("", statusItems, statusIdx, statusW);
    }
    if (typeChanged) {
        static const char* vals[] = {"", "siswa", "guru"};
        st_.att_filter.type = vals[typeIdx];
    }
    if (statusChanged) st_.att_filter.status = (statusIdx == 0 ? "" : statusItems[statusIdx]);
    if (searchEnter) apply = true;

    auto applyFilters = [&]() {
        std::string df = util::trim(st_.att_date_from);
        std::string dt = util::trim(st_.att_date_to);
        if (!df.empty() && !util::validDate(df)) { toast("Tanggal 'Dari' tidak valid (format YYYY-MM-DD)", 2); return; }
        if (!dt.empty() && !util::validDate(dt)) { toast("Tanggal 'Sampai' tidak valid (format YYYY-MM-DD)", 2); return; }
        if (!df.empty() && !dt.empty() && df > dt) { toast("Tanggal 'Dari' harus sebelum tanggal 'Sampai'", 2); return; }
        std::snprintf(st_.att_date_from, sizeof(st_.att_date_from), "%s", df.c_str());
        std::snprintf(st_.att_date_to, sizeof(st_.att_date_to), "%s", dt.c_str());
        st_.att_page = 1;
        refreshAttendance(true);
    };
    if (apply) applyFilters();

    // Quick range chips
    float qy = compactFilter ? fy + 85.0f : fy + 82.0f;
    float qx = compactFilter ? (cardX + 16.0f + typeW + 10.0f + statusW + 10.0f) : (cardX + 16.0f);
    auto quick = [&](const char* label, const std::string& from, const std::string& to) {
        ImGui::SetCursorScreenPos(ImVec2(qx, qy));
        float w = textSize(font_semibold_sm_, label).x + 24.0f;
        if (uiButton(label, ImVec2(w, 28.0f), BtnStyle::Secondary)) {
            std::snprintf(st_.att_date_from, sizeof(st_.att_date_from), "%s", from.c_str());
            std::snprintf(st_.att_date_to, sizeof(st_.att_date_to), "%s", to.c_str());
            st_.att_page = 1;
            refreshAttendance(true);
        }
        qx += w + 8.0f;
    };
    std::string today = util::todayDate();
    quick("Hari Ini", today, today);
    quick("7 Hari", util::addDays(today, -6), today);
    quick("Bulan Ini", today.substr(0, 8) + "01", today);
    quick("Semua", "", "");
    ImGui::SetCursorScreenPos(ImVec2(cardX + cardW - 16.0f - 80.0f, qy));
    if (uiButton("Reset", ImVec2(80.0f, 28.0f), BtnStyle::Ghost, Icon::Refresh)) {
        st_.att_date_from[0] = 0;
        st_.att_date_to[0] = 0;
        st_.att_filter.type.clear();
        st_.att_filter.status.clear();
        st_.att_search[0] = 0;
        st_.att_page = 1;
        refreshAttendance(true);
    }

    // Ringkasan
    float sy = fy + fh + 12.0f;
    float sg = 10.0f;
    float cw = (W - sg * 5.0f) / 6.0f;
    struct SumItem { const char* label; int val; ImU32 col; Icon icon; };
    SumItem sums[] = {
        {"Hadir", st_.att_summary.hadir, th_.success, Icon::CheckCircle},
        {"Terlambat", st_.att_summary.terlambat, th_.warning, Icon::Clock},
        {"Izin", st_.att_summary.izin, th_.info, Icon::Info},
        {"Sakit", st_.att_summary.sakit, th_.violet, Icon::Shield},
        {"Alpa", st_.att_summary.alpa, th_.danger, Icon::XCircle},
        {"Total Data", st_.att_summary.total, th_.accent, Icon::List},
    };
    for (int i = 0; i < 6; ++i) {
        ImVec2 p(pos.x + (cw + sg) * i, sy), p2(p.x + cw, sy + 74.0f);
        drawCard(dl, p, ImVec2(cw, 74.0f), 12.0f);
        dl->AddCircleFilled(ImVec2(p.x + 20.0f, p.y + 24.0f), 12.0f, mixColor(sums[i].col, th_.cardBg, th_.dark ? 0.78f : 0.84f));
        drawIcon(dl, sums[i].icon, ImVec2(p.x + 20.0f, p.y + 24.0f), 13.0f, sums[i].col);
        drawText(dl, font_body_sm_, ImVec2(p.x + 40.0f, p.y + 10.0f), th_.textMuted, sums[i].label);
        drawText(dl, font_h2_, ImVec2(p.x + 14.0f, p.y + 36.0f), th_.text, std::to_string(sums[i].val));
    }

    // Tabel
    float ty = sy + 74.0f + 12.0f;
    int rows = static_cast<int>(st_.att_data.items.size());
    int totalData = st_.att_data.total;
    int totalPages = std::max(1, (totalData + st_.att_limit - 1) / st_.att_limit);
    float headerH = 38.0f, rowH = 58.0f, pagH = 50.0f;
    float emptyH = rows == 0 ? 140.0f : 0.0f;
    float cardH = headerH + rows * rowH + emptyH + pagH + 6.0f;
    drawCard(dl, ImVec2(cardX, ty), ImVec2(cardW, cardH), 14.0f);
    dl->AddRectFilled(ImVec2(cardX + 1.0f, ty), ImVec2(cardX + cardW - 1.0f, ty + headerH), withAlpha(th_.cardAlt, 200), 13.0f, ImDrawFlags_RoundCornersTop);
    float colDate = cardX + 16.0f;
    float colName = cardX + 138.0f;
    float colIn = cardX + cardW * 0.575f;
    float colOut = cardX + cardW * 0.665f;
    float colStatus = cardX + cardW * 0.755f;
    float colAction = cardX + cardW - 112.0f;
    float hty = ty + 9.0f;
    drawText(dl, font_semibold_sm_, ImVec2(colDate, hty), th_.textFaint, "TANGGAL");
    drawText(dl, font_semibold_sm_, ImVec2(colName, hty), th_.textFaint, "NAMA / TIPE");
    drawText(dl, font_semibold_sm_, ImVec2(colIn, hty), th_.textFaint, "MASUK");
    drawText(dl, font_semibold_sm_, ImVec2(colOut, hty), th_.textFaint, "PULANG");
    drawText(dl, font_semibold_sm_, ImVec2(colStatus, hty), th_.textFaint, "STATUS");
    drawText(dl, font_semibold_sm_, ImVec2(colAction, hty), th_.textFaint, "AKSI");
    dl->AddLine(ImVec2(cardX + 1.0f, ty + headerH), ImVec2(cardX + cardW - 1.0f, ty + headerH), th_.border, 1.0f);

    float ry = ty + headerH;
    for (int i = 0; i < rows; ++i) {
        const Attendance& a = st_.att_data.items[i];
        ImVec2 rp(cardX + 6.0f, ry + 2.0f), rp2(cardX + cardW - 6.0f, ry + rowH - 2.0f);
        bool hover = ImGui::IsMouseHoveringRect(rp, rp2);
        if (hover) dl->AddRectFilled(rp, rp2, withAlpha(th_.cardAlt, th_.dark ? 200 : 150), 9.0f);
        drawText(dl, font_mono_, ImVec2(colDate, ry + 20.0f), th_.textMuted, a.date);
        std::string photo;
        if (auto p = app_.findPerson(a.person_id)) photo = p->photo;
        drawAvatar(dl, ImVec2(colName, ry + 11.0f), 36.0f, a.person_name, photo, 9.0f);
        drawText(dl, font_semibold_sm_, ImVec2(colName + 46.0f, ry + 8.0f), th_.text, ellipsize(font_semibold_sm_, a.person_name, colIn - colName - 58.0f));
        std::string sub = (a.person_type == "siswa" ? "Siswa" : "Guru") + std::string(" • ") + (a.person_group.empty() ? "-" : a.person_group);
        if (!a.note.empty()) sub += " • " + a.note;
        drawText(dl, font_body_sm_, ImVec2(colName + 46.0f, ry + 29.0f), th_.textMuted, ellipsize(font_body_sm_, sub, colIn - colName - 58.0f));
        drawText(dl, font_mono_, ImVec2(colIn, ry + 20.0f), a.check_in.empty() ? th_.textFaint : th_.text, a.check_in.empty() ? "-" : a.check_in.substr(0, 5));
        drawText(dl, font_mono_, ImVec2(colOut, ry + 20.0f), a.check_out.empty() ? th_.textFaint : th_.text, a.check_out.empty() ? "-" : a.check_out.substr(0, 5));
        ImU32 bg, fg;
        statusColors(a.status, bg, fg);
        drawBadge(dl, ImVec2(colStatus, ry + 18.0f), a.status, bg, fg);
        if (!a.note.empty() && ImGui::IsMouseHoveringRect(ImVec2(colStatus, ry + 18.0f), ImVec2(colStatus + 80.0f, ry + 42.0f))) {
            ImGui::SetTooltip("Keterangan: %s", a.note.c_str());
        }
        ImGui::SetCursorScreenPos(ImVec2(colAction - 4.0f, ry + 14.0f));
        if (uiIconButton(Icon::Edit, "Edit absensi", 28.0f, BtnStyle::Ghost)) openAttendanceModal(true, &a);
        if (!a.check_out.empty()) {
            // tidak ada tombol checkout
        } else if (!a.check_in.empty()) {
            ImGui::SetCursorScreenPos(ImVec2(colAction + 26.0f, ry + 14.0f));
            if (uiIconButton(Icon::Clock, "Catat pulang sekarang", 28.0f, BtnStyle::Ghost)) {
                std::string err;
                if (app_.checkoutAttendance(a.id, err)) {
                    toast("Pulang dicatat untuk " + a.person_name, 1);
                    refreshAttendance(true);
                    refreshDashboard(true);
                } else toast(err, 3);
            }
        }
        ImGui::SetCursorScreenPos(ImVec2(colAction + 56.0f, ry + 14.0f));
        if (uiIconButton(Icon::Trash, "Hapus absensi", 28.0f, BtnStyle::Ghost)) {
            st_.delete_att_id = a.id;
            st_.delete_att_name = a.person_name + " • " + a.date;
            st_.att_delete_open = true;
        }
        dl->AddLine(ImVec2(cardX + 12.0f, ry + rowH), ImVec2(cardX + cardW - 12.0f, ry + rowH), withAlpha(th_.border, 160), 1.0f);
        ry += rowH;
    }
    if (rows == 0) {
        float ey = ry + 22.0f;
        dl->AddCircleFilled(ImVec2(cardX + cardW * 0.5f, ey + 4.0f), 24.0f, th_.cardAlt);
        drawIcon(dl, Icon::List, ImVec2(cardX + cardW * 0.5f, ey + 4.0f), 22.0f, th_.textFaint);
        ImVec2 ts = textSize(font_semibold_, "Tidak ada data absensi");
        drawText(dl, font_semibold_, ImVec2(cardX + cardW * 0.5f - ts.x * 0.5f, ey + 38.0f), th_.text, "Tidak ada data absensi");
        std::string hint = "Coba ubah filter tanggal atau tambah absensi manual.";
        ImVec2 ts2 = textSize(font_body_sm_, hint);
        drawText(dl, font_body_sm_, ImVec2(cardX + cardW * 0.5f - ts2.x * 0.5f, ey + 58.0f), th_.textMuted, hint);
        ry += 140.0f;
    }

    // Pagination
    float py = ty + cardH - pagH + 8.0f;
    dl->AddLine(ImVec2(cardX + 12.0f, py - 2.0f), ImVec2(cardX + cardW - 12.0f, py - 2.0f), th_.border, 1.0f);
    int from = totalData == 0 ? 0 : (st_.att_page - 1) * st_.att_limit + 1;
    int to = std::min(totalData, st_.att_page * st_.att_limit);
    std::string info = totalData == 0 ? "Tidak ada data" : ("Menampilkan " + std::to_string(from) + "–" + std::to_string(to) + " dari " + std::to_string(totalData) + " data");
    drawText(dl, font_body_sm_, ImVec2(cardX + 18.0f, py + 12.0f), th_.textMuted, info);
    float nextX = cardX + cardW - 16.0f - 34.0f;
    float prevX = nextX - 104.0f;
    ImGui::SetCursorScreenPos(ImVec2(nextX, py + 6.0f));
    if (uiIconButton(Icon::ChevronRight, "Halaman berikutnya", 34.0f, BtnStyle::Secondary, st_.att_page >= totalPages)) {
        st_.att_page++;
        refreshAttendance(true);
    }
    ImGui::SetCursorScreenPos(ImVec2(prevX, py + 6.0f));
    if (uiIconButton(Icon::ChevronLeft, "Halaman sebelumnya", 34.0f, BtnStyle::Secondary, st_.att_page <= 1)) {
        st_.att_page--;
        refreshAttendance(true);
    }
    {
        std::string pg = "Hal " + std::to_string(st_.att_page) + " / " + std::to_string(totalPages);
        ImVec2 ts = textSize(font_body_sm_, pg);
        drawText(dl, font_body_sm_, ImVec2((prevX + 34.0f + nextX) * 0.5f - ts.x * 0.5f, py + 15.0f), th_.textMuted, pg);
    }

    ImGui::SetCursorScreenPos(ImVec2(pos.x, ty + cardH + 10.0f));
    ImGui::Dummy(ImVec2(1.0f, 1.0f));
}

// ---------------- LAPORAN ----------------

void UI::renderReport(ImVec2 pos, ImVec2 size) {
    refreshReport();
    const ReportData& r = st_.report_data;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float W = size.x;

    float actionY = pos.y + 2.0f;
    float bx = pos.x + W;
    bx -= 112.0f;
    ImGui::SetCursorScreenPos(ImVec2(bx, actionY));
    bool exportCsv = false;
    if (uiButton("Export CSV", ImVec2(102.0f, 38.0f), BtnStyle::Secondary, Icon::Download)) exportCsv = true;
    bx -= 112.0f;
    ImGui::SetCursorScreenPos(ImVec2(bx, actionY));
    bool exportXlsx = false;
    if (uiButton("Export Excel", ImVec2(102.0f, 38.0f), BtnStyle::Secondary, Icon::Download)) exportXlsx = true;
    if (exportXlsx || exportCsv) {
        std::string path;
        int fi = exportXlsx ? 1 : 2;
        if (saveFileDialog("Export Laporan Kehadiran", exportXlsx ? "laporan-kehadiran.xlsx" : "laporan-kehadiran.csv",
                           "Excel Workbook (*.xlsx)|*.xlsx|CSV (*.csv)|*.csv|", path, &fi)) {
            if (util::lowerExt(path).empty()) path += (fi == 2 ? ".csv" : ".xlsx");
            AttendanceFilter f;
            f.date_from = r.date_from;
            f.date_to = r.date_to;
            std::string err;
            if (app_.exportAttendance(f, path, err)) toast("Laporan diexport ke " + util::baseName(path), 1);
            else toast("Export gagal: " + err, 3);
        }
    }

    // Filter card
    float fy = pos.y + 54.0f;
    float fh = 78.0f;
    drawCard(dl, ImVec2(pos.x, fy), ImVec2(W, fh), 14.0f);
    float x = pos.x + 16.0f;
    ImGui::SetCursorScreenPos(ImVec2(x, fy + 9.0f));
    uiInput("Dari Tanggal", "YYYY-MM-DD", st_.report_from, sizeof(st_.report_from), 128.0f);
    x += 138.0f;
    ImGui::SetCursorScreenPos(ImVec2(x, fy + 9.0f));
    uiInput("Sampai Tanggal", "YYYY-MM-DD", st_.report_to, sizeof(st_.report_to), 128.0f);
    x += 138.0f;
    ImGui::SetCursorScreenPos(ImVec2(x, fy + 34.0f));
    bool apply = uiButton("Terapkan", ImVec2(100.0f, 36.0f), BtnStyle::Primary, Icon::Filter);
    x += 112.0f;
    auto quickReport = [&](const char* label, const std::string& from, const std::string& to) {
        ImGui::SetCursorScreenPos(ImVec2(x, fy + 34.0f));
        float w = textSize(font_semibold_sm_, label).x + 22.0f;
        if (uiButton(label, ImVec2(w, 34.0f), BtnStyle::Secondary)) {
            std::snprintf(st_.report_from, sizeof(st_.report_from), "%s", from.c_str());
            std::snprintf(st_.report_to, sizeof(st_.report_to), "%s", to.c_str());
            refreshReport(true);
        }
        x += w + 8.0f;
    };
    std::string today = util::todayDate();
    quickReport("Bulan Ini", today.substr(0, 8) + "01", today);
    quickReport("30 Hari", util::addDays(today, -29), today);
    quickReport("7 Hari", util::addDays(today, -6), today);
    if (apply) {
        std::string df = util::trim(st_.report_from), dt = util::trim(st_.report_to);
        if (!util::validDate(df) || !util::validDate(dt)) toast("Format tanggal harus YYYY-MM-DD", 2);
        else if (df > dt) toast("Tanggal 'Dari' harus sebelum tanggal 'Sampai'", 2);
        else {
            std::snprintf(st_.report_from, sizeof(st_.report_from), "%s", df.c_str());
            std::snprintf(st_.report_to, sizeof(st_.report_to), "%s", dt.c_str());
            refreshReport(true);
        }
    }

    // Summary cards
    float sy = fy + fh + 12.0f;
    float gap = 14.0f;
    bool compactReport = W < 1000.0f;
    float cw = compactReport ? (W - gap) / 2.0f : (W - gap * 3.0f) / 4.0f;
    float statH = 124.0f;
    auto statPos = [&](int i) {
        if (compactReport) return ImVec2(pos.x + (i % 2) * (cw + gap), sy + (i / 2) * (statH + gap));
        return ImVec2(pos.x + (cw + gap) * i, sy);
    };
    {
        char sub[96];
        std::snprintf(sub, sizeof(sub), "dari %d data absensi", r.total_records);
        drawStatCard(statPos(0), ImVec2(cw, statH), "Total Kehadiran", std::to_string(r.hadir + r.terlambat), sub, Icon::CheckCircle, th_.success);
    }
    {
        char val[32], sub[96];
        std::snprintf(val, sizeof(val), "%.1f%%", r.attendance_rate);
        std::snprintf(sub, sizeof(sub), "%d hari • %s s/d %s", r.days, r.date_from.c_str(), r.date_to.c_str());
        drawStatCard(statPos(1), ImVec2(cw, statH), "Tingkat Kehadiran", val, sub, Icon::Chart, th_.accent);
    }
    {
        char sub[64];
        double pct = r.total_records > 0 ? r.terlambat * 100.0 / r.total_records : 0.0;
        std::snprintf(sub, sizeof(sub), "%.1f%% dari total absensi", pct);
        drawStatCard(statPos(2), ImVec2(cw, statH), "Terlambat", std::to_string(r.terlambat), sub, Icon::Clock, th_.warning);
    }
    {
        char sub[96];
        std::snprintf(sub, sizeof(sub), "Izin %d • Sakit %d • Alpa %d", r.izin, r.sakit, r.alpa);
        drawStatCard(statPos(3), ImVec2(cw, statH), "Tidak Hadir", std::to_string(r.izin + r.sakit + r.alpa), sub, Icon::Warning, th_.danger);
    }

    // Daily chart
    float cy = sy + (compactReport ? 2.0f : 1.0f) * (statH + gap);
    float chartCardH = 270.0f;
    drawCard(dl, ImVec2(pos.x, cy), ImVec2(W, chartCardH), 14.0f);
    drawText(dl, font_bold_, ImVec2(pos.x + 18.0f, cy + 12.0f), th_.text, "Tren Harian");
    drawText(dl, font_body_sm_, ImVec2(pos.x + 18.0f, cy + 42.0f), th_.textMuted,
             "Periode " + util::dateToIndo(r.date_from) + " s.d. " + util::dateToIndo(r.date_to) + " (" + std::to_string(r.days) + " hari)");
    {
        float wH = textSize(font_body_sm_, "Hadir").x;
        float wT = textSize(font_body_sm_, "Terlambat").x;
        float txT = pos.x + W - 18.0f - wT;
        float dotT = txT - 12.0f;
        float txH = dotT - 18.0f - wH;
        float dotH = txH - 12.0f;
        dl->AddCircleFilled(ImVec2(dotH, cy + 30.0f), 4.0f, th_.accent);
        drawText(dl, font_body_sm_, ImVec2(txH, cy + 20.0f), th_.textMuted, "Hadir");
        dl->AddCircleFilled(ImVec2(dotT, cy + 30.0f), 4.0f, th_.warning);
        drawText(dl, font_body_sm_, ImVec2(txT, cy + 20.0f), th_.textMuted, "Terlambat");
    }

    std::vector<DayStat> bars;
    if (r.daily.size() > 40) {
        for (size_t i = 0; i < r.daily.size(); i += 7) {
            DayStat agg;
            agg.label = r.daily[i].label.substr(r.daily[i].label.size() >= 2 ? r.daily[i].label.size() - 2 : 0);
            agg.date = r.daily[i].date;
            for (size_t j = i; j < std::min(r.daily.size(), i + 7); ++j) {
                agg.hadir += r.daily[j].hadir; agg.terlambat += r.daily[j].terlambat; agg.izin += r.daily[j].izin;
                agg.sakit += r.daily[j].sakit; agg.alpa += r.daily[j].alpa; agg.total += r.daily[j].total;
            }
            bars.push_back(agg);
        }
    } else bars = r.daily;

    float chartX = pos.x + 48.0f, chartY = cy + 82.0f, chartW = W - 68.0f, chartH = chartCardH - 82.0f - 40.0f;
    int maxVal = 1;
    for (const auto& b : bars) maxVal = std::max(maxVal, b.hadir + b.terlambat);
    for (int i = 0; i <= 4; ++i) {
        float gy = chartY + chartH - chartH * i / 4.0f;
        dl->AddLine(ImVec2(chartX, gy), ImVec2(chartX + chartW, gy), withAlpha(th_.border, 160), 1.0f);
        std::string lbl = std::to_string(maxVal * i / 4);
        ImVec2 ts = textSize(font_body_sm_, lbl);
        drawText(dl, font_body_sm_, ImVec2(chartX - ts.x - 8.0f, gy - ts.y * 0.5f), th_.textFaint, lbl);
    }
    if (bars.empty()) {
        drawText(dl, font_body_, ImVec2(chartX + 20.0f, chartY + chartH * 0.5f - 8.0f), th_.textMuted, "Belum ada data pada periode ini.");
    } else {
        float groupW = chartW / static_cast<float>(bars.size());
        float bw = std::clamp(groupW * 0.26f, 2.0f, 12.0f);
        int step = std::max(1, static_cast<int>(std::ceil(bars.size() * 48.0f / std::max(1.0f, chartW))));
        for (int i = 0; i < static_cast<int>(bars.size()); ++i) {
            const auto& b = bars[i];
            float cx = chartX + groupW * (i + 0.5f);
            float h1 = chartH * static_cast<float>(b.hadir) / maxVal;
            float h2 = chartH * static_cast<float>(b.terlambat) / maxVal;
            if (h1 > 0.5f) dl->AddRectFilled(ImVec2(cx - bw - 1.0f, chartY + chartH - h1), ImVec2(cx - 1.0f, chartY + chartH), th_.accent, 2.0f, ImDrawFlags_RoundCornersTop);
            if (h2 > 0.5f) dl->AddRectFilled(ImVec2(cx + 1.0f, chartY + chartH - h2), ImVec2(cx + bw + 1.0f, chartY + chartH), th_.warning, 2.0f, ImDrawFlags_RoundCornersTop);
            if (i % step == 0) {
                ImVec2 ts = textSize(font_body_sm_, b.label);
                drawText(dl, font_body_sm_, ImVec2(cx - ts.x * 0.5f, chartY + chartH + 8.0f), th_.textMuted, b.label);
            }
            if (ImGui::IsMouseHoveringRect(ImVec2(cx - groupW * 0.5f, chartY), ImVec2(cx + groupW * 0.5f, chartY + chartH))) {
                ImGui::SetTooltip("%s\nHadir: %d\nTerlambat: %d\nIzin: %d • Sakit: %d • Alpa: %d", b.date.c_str(), b.hadir, b.terlambat, b.izin, b.sakit, b.alpa);
            }
        }
    }

    // Bottom row
    float by = cy + chartCardH + 14.0f;
    float leftW = std::floor((W - 14.0f) * 0.60f);
    float rightW = W - 14.0f - leftW;
    float bottomH = 360.0f;
    drawCard(dl, ImVec2(pos.x, by), ImVec2(leftW, bottomH), 14.0f);
    drawText(dl, font_bold_, ImVec2(pos.x + 18.0f, by + 12.0f), th_.text, "Rekap per Kelas");
    drawText(dl, font_body_sm_, ImVec2(pos.x + 18.0f, by + 42.0f), th_.textMuted, "Kehadiran siswa berdasarkan kelas pada periode ini");
    float cClass = pos.x + 18.0f;
    float cTotal = pos.x + leftW * 0.42f;
    float cHadir = pos.x + leftW * 0.53f;
    float cLate = pos.x + leftW * 0.65f;
    float cAbs = pos.x + leftW * 0.77f;
    float cRate = pos.x + leftW * 0.89f;
    float hty = by + 76.0f;
    drawText(dl, font_semibold_sm_, ImVec2(cClass, hty), th_.textFaint, "KELAS");
    drawText(dl, font_semibold_sm_, ImVec2(cTotal, hty), th_.textFaint, "SISWA");
    drawText(dl, font_semibold_sm_, ImVec2(cHadir, hty), th_.textFaint, "HADIR");
    drawText(dl, font_semibold_sm_, ImVec2(cLate, hty), th_.textFaint, "TELAT");
    drawText(dl, font_semibold_sm_, ImVec2(cAbs, hty), th_.textFaint, "ABSEN");
    drawText(dl, font_semibold_sm_, ImVec2(cRate, hty), th_.textFaint, "RATE");
    dl->AddLine(ImVec2(pos.x + 18.0f, hty + 28.0f), ImVec2(pos.x + leftW - 18.0f, hty + 28.0f), th_.border, 1.0f);
    float rowy = hty + 36.0f;
    int shown = 0;
    for (const auto& c : r.by_class) {
        if (rowy + 28.0f > by + bottomH - 10.0f) break;
        int abs = c.izin + c.sakit + c.alpa;
        drawText(dl, font_semibold_sm_, ImVec2(cClass, rowy), th_.text, ellipsize(font_semibold_sm_, c.name, cTotal - cClass - 8.0f));
        drawText(dl, font_body_sm_, ImVec2(cTotal, rowy), th_.textMuted, std::to_string(c.total));
        drawText(dl, font_body_sm_, ImVec2(cHadir, rowy), th_.success, std::to_string(c.hadir));
        drawText(dl, font_body_sm_, ImVec2(cLate, rowy), th_.warning, std::to_string(c.terlambat));
        drawText(dl, font_body_sm_, ImVec2(cAbs, rowy), th_.danger, std::to_string(abs));
        char pct[32];
        std::snprintf(pct, sizeof(pct), "%.0f%%", c.rate);
        drawText(dl, font_semibold_sm_, ImVec2(cRate, rowy), th_.text, pct);
        // progress bar di bawah baris? cukup bar tipis di kolom rate bawah
        rowy += 32.0f;
        ++shown;
    }
    if (r.by_class.empty()) drawText(dl, font_body_sm_, ImVec2(cClass, rowy + 12.0f), th_.textMuted, "Belum ada data kelas.");

    // Kanan atas: per tipe
    float rx = pos.x + leftW + 14.0f;
    float typeH = 156.0f;
    drawCard(dl, ImVec2(rx, by), ImVec2(rightW, typeH), 14.0f);
    drawText(dl, font_bold_, ImVec2(rx + 18.0f, by + 12.0f), th_.text, "Rekap per Tipe");
    bool compactType = rightW < 380.0f;
    float ty2 = by + 54.0f;
    for (const auto& t : r.by_type) {
        std::string label = t.type == "siswa" ? "Siswa" : "Guru";
        drawText(dl, font_semibold_sm_, ImVec2(rx + 18.0f, ty2), th_.text, label);
        char info[96];
        if (compactType) std::snprintf(info, sizeof(info), "Hadir %d • Telat %d", t.hadir, t.terlambat);
        else std::snprintf(info, sizeof(info), "%d hadir • %d telat • %d absen", t.hadir, t.terlambat, t.izin + t.sakit + t.alpa);
        drawText(dl, font_body_sm_, ImVec2(rx + 74.0f, ty2), th_.textMuted, info);
        char pct[16];
        std::snprintf(pct, sizeof(pct), "%.0f%%", t.rate);
        ImVec2 ts = textSize(font_semibold_sm_, pct);
        drawText(dl, font_semibold_sm_, ImVec2(rx + rightW - 18.0f - ts.x, ty2), th_.text, pct);
        drawProgress(dl, ImVec2(rx + 18.0f, ty2 + 26.0f), rightW - 36.0f, 6.0f, t.rate, t.type == "siswa" ? th_.accent : th_.violet);
        ty2 += 48.0f;
    }

    // Kanan bawah: sorotan siswa
    float hlY = by + typeH + 12.0f;
    float hlH = bottomH - typeH - 12.0f;
    drawCard(dl, ImVec2(rx, hlY), ImVec2(rightW, hlH), 14.0f);
    drawText(dl, font_bold_, ImVec2(rx + 18.0f, hlY + 12.0f), th_.text, "Sorotan Siswa");
    float colW = (rightW - 36.0f - 12.0f) * 0.5f;
    drawText(dl, font_semibold_sm_, ImVec2(rx + 18.0f, hlY + 44.0f), th_.success, "Paling Rajin");
    drawText(dl, font_semibold_sm_, ImVec2(rx + 18.0f + colW + 12.0f, hlY + 44.0f), th_.warning, "Sering Terlambat");
    auto drawList = [&](const std::vector<std::pair<Person, int>>& list, float lx, ImU32 col) {
        float ly = hlY + 72.0f;
        if (list.empty()) {
            drawText(dl, font_body_sm_, ImVec2(lx, ly + 4.0f), th_.textFaint, "Belum ada data");
            return;
        }
        for (size_t i = 0; i < list.size() && i < 4; ++i) {
            if (ly + 28.0f > hlY + hlH - 6.0f) break;
            drawAvatar(dl, ImVec2(lx, ly), 26.0f, list[i].first.name, list[i].first.photo, 7.0f);
            drawText(dl, font_body_sm_, ImVec2(lx + 34.0f, ly + 2.0f), th_.text, ellipsize(font_body_sm_, list[i].first.name, colW - 60.0f));
            std::string cnt = std::to_string(list[i].second) + "x";
            ImVec2 ts = textSize(font_semibold_sm_, cnt);
            drawText(dl, font_semibold_sm_, ImVec2(lx + colW - ts.x, ly + 2.0f), col, cnt);
            ly += 32.0f;
        }
    };
    drawList(r.top_present, rx + 18.0f, th_.success);
    drawList(r.top_late, rx + 18.0f + colW + 12.0f, th_.warning);

    ImGui::SetCursorScreenPos(ImVec2(pos.x, by + bottomH + 10.0f));
    ImGui::Dummy(ImVec2(1.0f, 1.0f));
}
