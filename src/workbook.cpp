#include "workbook.hpp"

#include "util.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>

namespace workbook {

std::string normalizeHeader(const std::string& s) {
    std::string out;
    for (unsigned char c : s) {
        if (std::isalnum(c)) out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
}

namespace {

std::string cellAt(const std::vector<std::string>& row, int idx) {
    if (idx < 0 || idx >= static_cast<int>(row.size())) return "";
    return util::trim(row[idx]);
}

int findCol(const std::vector<std::string>& headers, std::initializer_list<const char*> aliases, int fallback = -1) {
    for (const char* a : aliases) {
        std::string target = normalizeHeader(a);
        for (size_t i = 0; i < headers.size(); ++i) {
            if (headers[i] == target) return static_cast<int>(i);
        }
    }
    return fallback;
}

bool rowEmpty(const std::vector<std::string>& row) {
    for (const auto& c : row) if (!util::trim(c).empty()) return false;
    return true;
}

bool looksLikePersonHeader(const std::vector<std::string>& row) {
    for (const auto& c : row) {
        std::string h = normalizeHeader(c);
        if (h == "nama" || h == "namalengkap" || h == "uid" || h == "uidrfid" || h == "rfid" || h == "nis" || h == "nip" || h == "nisnip") return true;
    }
    return false;
}

bool looksLikeAttendanceHeader(const std::vector<std::string>& row) {
    for (const auto& c : row) {
        std::string h = normalizeHeader(c);
        if (h == "tanggal" || h == "date" || h == "jammasuk" || h == "masuk" || h == "checkin" || h == "status") return true;
    }
    return false;
}

std::string normalizeGender(const std::string& v) {
    std::string s = util::toUpper(util::trim(v));
    if (s == "P" || s == "PEREMPUAN" || s == "F" || s == "FEMALE" || s == "W" || s == "WANITA") return "P";
    return "L";
}

std::string normalizeStatus(const std::string& v) {
    std::string s = util::toLower(util::trim(v));
    if (s == "nonaktif" || s == "non aktif" || s == "non-aktif" || s == "tidak aktif" || s == "inactive" || s == "0") return "Nonaktif";
    return "Aktif";
}

std::string normalizeAttendanceStatus(const std::string& v) {
    std::string s = util::toLower(util::trim(v));
    if (s == "hadir" || s == "present") return "Hadir";
    if (s == "terlambat" || s == "late") return "Terlambat";
    if (s == "izin" || s == "ijin" || s == "permission") return "Izin";
    if (s == "sakit" || s == "sick") return "Sakit";
    if (s == "alpa" || s == "alpha" || s == "tidak hadir" || s == "absen") return "Alpa";
    return "";
}

}  // namespace

std::vector<std::vector<std::string>> personRows(const std::vector<Person>& persons, const std::string& type) {
    std::vector<std::vector<std::string>> rows;
    if (type == "siswa") {
        rows.push_back({"ID", "UID RFID", "NIS", "Nama Lengkap", "Jenis Kelamin", "Kelas", "No HP", "Status", "Foto", "Dibuat"});
        for (const auto& p : persons) {
            if (p.type != "siswa") continue;
            rows.push_back({std::to_string(p.id), p.uid, p.code, p.name, p.gender, p.kelas, p.phone, p.status, p.photo, p.created_at});
        }
    } else {
        rows.push_back({"ID", "UID RFID", "NIP", "Nama Lengkap", "Jenis Kelamin", "Mapel", "No HP", "Status", "Foto", "Dibuat"});
        for (const auto& p : persons) {
            if (p.type != "guru") continue;
            rows.push_back({std::to_string(p.id), p.uid, p.code, p.name, p.gender, p.mapel, p.phone, p.status, p.photo, p.created_at});
        }
    }
    return rows;
}

std::vector<std::vector<std::string>> attendanceRows(const std::vector<Attendance>& attendance) {
    std::vector<std::vector<std::string>> rows;
    rows.push_back({"ID", "Tipe", "Person ID", "UID RFID", "Nama", "Kelas/Mapel", "Tanggal", "Jam Masuk", "Jam Pulang", "Status", "Keterangan", "Bukti Foto", "Dibuat"});
    for (const auto& a : attendance) {
        rows.push_back({std::to_string(a.id), a.person_type, std::to_string(a.person_id), a.uid, a.person_name, a.person_group,
                        a.date, a.check_in, a.check_out, a.status, a.note, a.capture, a.created_at});
    }
    return rows;
}

std::vector<XlsxSheet> buildDataSheets(const std::vector<Person>& persons, const std::vector<Attendance>& attendance) {
    std::vector<XlsxSheet> sheets;
    sheets.push_back({"Siswa", personRows(persons, "siswa")});
    sheets.push_back({"Guru", personRows(persons, "guru")});
    sheets.push_back({"Absensi", attendanceRows(attendance)});
    return sheets;
}

std::vector<XlsxSheet> buildBackupSheets(const std::vector<Person>& persons, const std::vector<Attendance>& attendance,
                                         const std::vector<std::pair<std::string, std::string>>& info) {
    auto sheets = buildDataSheets(persons, attendance);
    std::vector<std::vector<std::string>> infoRows;
    infoRows.push_back({"Kunci", "Nilai"});
    for (const auto& kv : info) infoRows.push_back({kv.first, kv.second});
    sheets.push_back({"Info", infoRows});
    return sheets;
}

bool parsePersonsSheet(const XlsxSheet& sheet, const std::string& type, std::vector<Person>& out, std::vector<std::string>& errors) {
    if (sheet.rows.empty()) return true;
    std::vector<std::string> headers;
    for (const auto& h : sheet.rows[0]) headers.push_back(normalizeHeader(h));
    bool hasHeader = looksLikePersonHeader(sheet.rows[0]);
    size_t start = hasHeader ? 1 : 0;

    int cId = -1, cUid = 0, cCode = 1, cName = 2, cGender = 3, cGroup = 4, cPhone = 5, cStatus = 6, cPhoto = 7, cCreated = 8;
    if (hasHeader) {
        cId = findCol(headers, {"id"});
        cUid = findCol(headers, {"uidrfid", "uid", "rfid", "rfiduid", "kartu", "nokartu", "idkartu"});
        cCode = findCol(headers, {"nis", "nip", "nisnip", "kode", "nomorinduk", "nisn"});
        cName = findCol(headers, {"namalengkap", "nama", "namasiswa", "namaguru"});
        cGender = findCol(headers, {"jeniskelamin", "jk", "lp", "gender"});
        cGroup = findCol(headers, {"kelas", "mapel", "kelasmapel", "rombel", "matapelajaran", "jurusan"});
        cPhone = findCol(headers, {"nohp", "hp", "telepon", "notelp", "nowa", "whatsapp"});
        cStatus = findCol(headers, {"status", "keaktifan"});
        cPhoto = findCol(headers, {"foto", "photo", "fotoprofil", "gambar"});
        cCreated = findCol(headers, {"dibuat", "createdat", "tanggaldibuat", "created"});
        if (cName < 0 || cUid < 0) {
            errors.push_back("Sheet " + sheet.name + ": kolom Nama dan UID RFID tidak ditemukan");
            return false;
        }
    }

    for (size_t r = start; r < sheet.rows.size(); ++r) {
        const auto& row = sheet.rows[r];
        if (rowEmpty(row)) continue;
        std::string name = cellAt(row, cName);
        std::string uid = util::normalizeUid(cellAt(row, cUid));
        if (name.empty() && uid.empty()) continue;
        if (name.empty()) {
            errors.push_back("Sheet " + sheet.name + " baris " + std::to_string(r + 1) + ": nama kosong");
            continue;
        }
        if (uid.empty()) {
            errors.push_back("Sheet " + sheet.name + " baris " + std::to_string(r + 1) + ": UID RFID kosong");
            continue;
        }
        Person p;
        p.id = cId >= 0 ? util::parseInt(cellAt(row, cId), 0) : 0;
        p.type = type;
        p.uid = uid;
        p.code = cellAt(row, cCode);
        if (p.code.empty()) p.code = uid;
        p.name = name;
        p.gender = normalizeGender(cellAt(row, cGender));
        std::string group = cellAt(row, cGroup);
        if (type == "siswa") p.kelas = group;
        else p.mapel = group;
        p.phone = cellAt(row, cPhone);
        p.status = normalizeStatus(cellAt(row, cStatus));
        p.photo = cellAt(row, cPhoto);
        p.created_at = cellAt(row, cCreated);
        if (p.created_at.empty()) p.created_at = util::nowDateTime();
        out.push_back(p);
    }
    return true;
}

bool parseAttendanceSheet(const XlsxSheet& sheet, std::vector<Attendance>& out, std::vector<std::string>& errors) {
    if (sheet.rows.empty()) return true;
    std::vector<std::string> headers;
    for (const auto& h : sheet.rows[0]) headers.push_back(normalizeHeader(h));
    bool hasHeader = looksLikeAttendanceHeader(sheet.rows[0]);
    size_t start = hasHeader ? 1 : 0;

    int cId = -1, cType = 1, cPersonId = 2, cUid = 3, cName = 4, cGroup = 5, cDate = 6, cIn = 7, cOut = 8, cStatus = 9, cNote = 10, cCapture = 11, cCreated = 12;
    if (hasHeader) {
        cId = findCol(headers, {"id"});
        cType = findCol(headers, {"tipe", "tipepengguna", "jenis", "role", "persontype"});
        cPersonId = findCol(headers, {"personid", "idpengguna", "userid"});
        cUid = findCol(headers, {"uidrfid", "uid", "rfid"});
        cName = findCol(headers, {"nama", "namalengkap", "namasiswa", "namaguru"});
        cGroup = findCol(headers, {"kelasmapel", "kelas", "mapel", "grup", "group"});
        cDate = findCol(headers, {"tanggal", "date", "tgl"});
        cIn = findCol(headers, {"jammasuk", "masuk", "checkin", "waktumasuk"});
        cOut = findCol(headers, {"jampulang", "pulang", "checkout", "waktupulang"});
        cStatus = findCol(headers, {"status", "kehadiran"});
        cNote = findCol(headers, {"keterangan", "catatan", "note", "ket"});
        cCapture = findCol(headers, {"buktifoto", "capture", "fotoabsensi", "snapshot"});
        cCreated = findCol(headers, {"dibuat", "createdat", "tanggaldibuat", "created"});
        if (cDate < 0 || cName < 0) {
            errors.push_back("Sheet " + sheet.name + ": kolom Tanggal dan Nama tidak ditemukan");
            return false;
        }
    }

    for (size_t r = start; r < sheet.rows.size(); ++r) {
        const auto& row = sheet.rows[r];
        if (rowEmpty(row)) continue;
        std::string date = cellAt(row, cDate);
        std::string name = cellAt(row, cName);
        if (date.empty() && name.empty()) continue;
        if (!util::validDate(date)) {
            errors.push_back("Sheet " + sheet.name + " baris " + std::to_string(r + 1) + ": tanggal tidak valid (" + date + ")");
            continue;
        }
        if (name.empty()) {
            errors.push_back("Sheet " + sheet.name + " baris " + std::to_string(r + 1) + ": nama kosong");
            continue;
        }
        Attendance a;
        a.id = cId >= 0 ? util::parseInt(cellAt(row, cId), 0) : 0;
        a.person_type = util::toLower(cellAt(row, cType));
        if (a.person_type != "siswa" && a.person_type != "guru") {
            errors.push_back("Sheet " + sheet.name + " baris " + std::to_string(r + 1) + ": tipe pengguna tidak valid");
            a.person_type.clear();
        }
        a.person_id = cPersonId >= 0 ? util::parseInt(cellAt(row, cPersonId), 0) : 0;
        a.uid = util::normalizeUid(cellAt(row, cUid));
        a.person_name = name;
        a.person_group = cellAt(row, cGroup);
        a.date = date;
        std::string in = util::normalizeTime(cellAt(row, cIn));
        std::string outT = util::normalizeTime(cellAt(row, cOut));
        if (!in.empty() && !util::validTime(in)) {
            errors.push_back("Sheet " + sheet.name + " baris " + std::to_string(r + 1) + ": jam masuk tidak valid");
            in.clear();
        }
        if (!outT.empty() && !util::validTime(outT)) {
            errors.push_back("Sheet " + sheet.name + " baris " + std::to_string(r + 1) + ": jam pulang tidak valid");
            outT.clear();
        }
        a.check_in = in;
        a.check_out = outT;
        std::string st = normalizeAttendanceStatus(cellAt(row, cStatus));
        if (st.empty()) {
            if (!util::trim(cellAt(row, cStatus)).empty()) {
                errors.push_back("Sheet " + sheet.name + " baris " + std::to_string(r + 1) + ": status tidak valid");
            }
            st = "Hadir";
        }
        a.status = st;
        a.note = cellAt(row, cNote);
        a.capture = cellAt(row, cCapture);
        a.created_at = cellAt(row, cCreated);
        if (a.created_at.empty()) a.created_at = date + " " + (a.check_in.empty() ? "07:00:00" : a.check_in);
        out.push_back(a);
    }
    return true;
}

bool parseDataSheets(const std::vector<XlsxSheet>& sheets, std::vector<Person>& persons, std::vector<Attendance>& attendance,
                     std::vector<std::string>& errors, bool strict) {
    persons.clear();
    attendance.clear();
    const XlsxSheet* siswaSheet = nullptr;
    const XlsxSheet* guruSheet = nullptr;
    const XlsxSheet* absensiSheet = nullptr;
    for (const auto& s : sheets) {
        std::string n = util::toLower(util::trim(s.name));
        if (n == "siswa") siswaSheet = &s;
        else if (n == "guru") guruSheet = &s;
        else if (n == "absensi" || n == "attendance") absensiSheet = &s;
    }
    if (!siswaSheet || !guruSheet || !absensiSheet) {
        errors.push_back("Workbook harus memiliki sheet Siswa, Guru, dan Absensi");
        return false;
    }
    size_t errBefore = errors.size();
    parsePersonsSheet(*siswaSheet, "siswa", persons, errors);
    parsePersonsSheet(*guruSheet, "guru", persons, errors);
    parseAttendanceSheet(*absensiSheet, attendance, errors);

    // Perbaiki ID duplikat/kosong dan relasi absensi.
    std::set<int> usedIds;
    std::map<int, int> idMap;
    int nextId = 1;
    for (auto& p : persons) {
        int old = p.id;
        if (p.id <= 0 || usedIds.count(p.id)) {
            while (usedIds.count(nextId)) ++nextId;
            p.id = nextId;
        }
        usedIds.insert(p.id);
        if (old > 0 && !idMap.count(old)) idMap[old] = p.id;
        if (p.id >= nextId) nextId = p.id + 1;
    }
    std::map<std::string, int> uidToId;
    std::map<int, const Person*> idToPerson;
    for (const auto& p : persons) {
        uidToId[p.uid] = p.id;
        idToPerson[p.id] = &p;
    }
    std::set<int> usedAttIds;
    int nextAttId = 1;
    for (auto& a : attendance) {
        if (a.person_id > 0 && idMap.count(a.person_id)) a.person_id = idMap[a.person_id];
        if (a.person_id <= 0 || !idToPerson.count(a.person_id)) {
            auto it = uidToId.find(a.uid);
            if (it != uidToId.end()) a.person_id = it->second;
        }
        auto pit = idToPerson.find(a.person_id);
        if (pit != idToPerson.end()) {
            if (a.person_type.empty()) a.person_type = pit->second->type;
            if (a.uid.empty()) a.uid = pit->second->uid;
            if (a.person_name.empty()) a.person_name = pit->second->name;
            if (a.person_group.empty()) a.person_group = pit->second->type == "siswa" ? pit->second->kelas : pit->second->mapel;
        } else {
            errors.push_back("Absensi " + a.person_name + " (" + a.date + "): pengguna tidak ditemukan");
        }
        if (a.person_type.empty()) a.person_type = "siswa";
        if (a.id <= 0 || usedAttIds.count(a.id)) {
            while (usedAttIds.count(nextAttId)) ++nextAttId;
            a.id = nextAttId;
        }
        usedAttIds.insert(a.id);
        if (a.id >= nextAttId) nextAttId = a.id + 1;
    }
    if (strict && errors.size() > errBefore) return false;
    return true;
}

bool parseImportRows(const std::vector<std::vector<std::string>>& rows, const std::string& type, std::vector<Person>& out,
                     std::vector<std::string>& errors) {
    if (rows.empty()) {
        errors.push_back("File kosong");
        return false;
    }
    std::vector<std::string> headers;
    for (const auto& h : rows[0]) headers.push_back(normalizeHeader(h));
    bool hasHeader = looksLikePersonHeader(rows[0]);
    size_t start = hasHeader ? 1 : 0;
    int cUid = 0, cCode = 1, cName = 2, cGender = 3, cGroup = 4, cPhone = 5, cStatus = 6;
    if (hasHeader) {
        cUid = findCol(headers, {"uidrfid", "uid", "rfid", "rfiduid", "kartu", "nokartu", "idkartu"});
        cCode = findCol(headers, {"nis", "nip", "nisnip", "kode", "nomorinduk", "nisn"});
        cName = findCol(headers, {"namalengkap", "nama", "namasiswa", "namaguru"});
        cGender = findCol(headers, {"jeniskelamin", "jk", "lp", "gender"});
        cGroup = findCol(headers, {"kelas", "mapel", "kelasmapel", "rombel", "matapelajaran", "jurusan"});
        cPhone = findCol(headers, {"nohp", "hp", "telepon", "notelp", "nowa", "whatsapp"});
        cStatus = findCol(headers, {"status", "keaktifan"});
        if (cName < 0 || cUid < 0) {
            errors.push_back("Kolom Nama dan UID RFID tidak ditemukan pada header");
            return false;
        }
    }
    size_t before = out.size();
    for (size_t r = start; r < rows.size(); ++r) {
        const auto& row = rows[r];
        if (rowEmpty(row)) continue;
        std::string name = cellAt(row, cName);
        std::string uid = util::normalizeUid(cellAt(row, cUid));
        if (name.empty() && uid.empty()) continue;
        if (name.empty()) {
            errors.push_back("Baris " + std::to_string(r + 1) + ": nama kosong");
            continue;
        }
        if (uid.empty()) {
            errors.push_back("Baris " + std::to_string(r + 1) + ": UID RFID kosong");
            continue;
        }
        Person p;
        p.type = type;
        p.uid = uid;
        p.code = cellAt(row, cCode);
        if (p.code.empty()) p.code = uid;
        p.name = name;
        p.gender = normalizeGender(cellAt(row, cGender));
        std::string group = cellAt(row, cGroup);
        if (type == "siswa") p.kelas = group;
        else p.mapel = group;
        p.phone = cellAt(row, cPhone);
        p.status = normalizeStatus(cellAt(row, cStatus));
        p.created_at = util::nowDateTime();
        out.push_back(p);
    }
    if (out.size() == before && !errors.empty()) return false;
    return true;
}

}  // namespace workbook
