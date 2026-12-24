#include "excel_storage.hpp"

#include "util.hpp"
#include "workbook.hpp"
#include "xlsx.hpp"

#include <algorithm>
#include <filesystem>

ExcelStorage::ExcelStorage(std::string file_path) : file_path_(std::move(file_path)) {}

std::string ExcelStorage::info() const {
    return "Excel Workbook • " + file_path_;
}

bool ExcelStorage::init(std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    std::error_code ec;
    if (std::filesystem::exists(file_path_, ec)) {
        if (!load(err)) return false;
    } else {
        persons_.clear();
        attendance_.clear();
        recomputeIds();
        if (!save(err)) return false;
    }
    return true;
}

bool ExcelStorage::load(std::string& err) {
    std::vector<XlsxSheet> sheets;
    if (!readXlsxFile(file_path_, sheets, err)) return false;
    std::vector<std::string> errors;
    if (!workbook::parseDataSheets(sheets, persons_, attendance_, errors, false)) {
        err = errors.empty() ? "Format workbook tidak dikenali" : errors.front();
        return false;
    }
    has_admin_ = false;
    for (const auto& s : sheets) {
        std::string n = util::toLower(util::trim(s.name));
        if (n != "admin" && n != "login") continue;
        for (size_t i = 1; i < s.rows.size(); ++i) {
            if (s.rows[i].size() < 2) continue;
            std::string k = util::toLower(util::trim(s.rows[i][0]));
            std::string v = util::trim(s.rows[i][1]);
            if (k == "username" || k == "user" || k == "admin") admin_user_ = v;
            else if (k == "hash" || k == "passwordhash" || k == "password_hash" || k == "hashpassword" || k.rfind("password hash", 0) == 0) admin_hash_ = v;
            else if (k == "salt") admin_salt_ = v;
            else if (k == "iterations" || k == "iteration") {
                try { admin_iterations_ = std::stoi(v); } catch (...) {}
            }
        }
        if (!admin_user_.empty() && !admin_salt_.empty() && !admin_hash_.empty() && admin_iterations_ > 0) has_admin_ = true;
    }
    recomputeIds();
    return true;
}

bool ExcelStorage::save(std::string& err) {
    auto sheets = workbook::buildDataSheets(persons_, attendance_);
    if (has_admin_) {
        std::vector<std::vector<std::string>> adminRows;
        adminRows.push_back({"Kunci", "Nilai"});
        adminRows.push_back({"Username", admin_user_});
        adminRows.push_back({"Password Hash (PBKDF2-HMAC-SHA256)", admin_hash_});
        adminRows.push_back({"Salt", admin_salt_});
        adminRows.push_back({"Iterations", std::to_string(admin_iterations_)});
        adminRows.push_back({"Catatan", "Login admin untuk mode Excel. Ubah lewat Pengaturan > Akun."});
        sheets.push_back({"Admin", adminRows});
    }
    return writeXlsxFile(file_path_, sheets, err);
}

bool ExcelStorage::readAdmin(std::string& user, std::string& salt, std::string& hash, int& iterations) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    if (!has_admin_) return false;
    user = admin_user_;
    salt = admin_salt_;
    hash = admin_hash_;
    iterations = admin_iterations_;
    return true;
}

bool ExcelStorage::writeAdmin(const std::string& user, const std::string& salt, const std::string& hash, int iterations) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    admin_user_ = user;
    admin_salt_ = salt;
    admin_hash_ = hash;
    admin_iterations_ = iterations > 0 ? iterations : 12000;
    has_admin_ = !admin_user_.empty() && !admin_salt_.empty() && !admin_hash_.empty();
    std::string err;
    return save(err);
}

void ExcelStorage::recomputeIds() {
    next_person_id_ = 1;
    for (const auto& p : persons_) next_person_id_ = std::max(next_person_id_, p.id + 1);
    next_attendance_id_ = 1;
    for (const auto& a : attendance_) next_attendance_id_ = std::max(next_attendance_id_, a.id + 1);
}

void ExcelStorage::sortPersons(std::vector<Person>& v) {
    std::sort(v.begin(), v.end(), [](const Person& a, const Person& b) {
        if (a.type != b.type) return a.type == "siswa";
        std::string ga = a.type == "siswa" ? a.kelas : a.mapel;
        std::string gb = b.type == "siswa" ? b.kelas : b.mapel;
        if (ga != gb) return ga < gb;
        return a.name < b.name;
    });
}

void ExcelStorage::sortAttendance(std::vector<Attendance>& v) {
    std::sort(v.begin(), v.end(), [](const Attendance& a, const Attendance& b) {
        if (a.date != b.date) return a.date > b.date;
        std::string ta = std::max(a.check_in, a.check_out);
        std::string tb = std::max(b.check_in, b.check_out);
        if (ta != tb) return ta > tb;
        return a.id > b.id;
    });
}

std::vector<Person> ExcelStorage::allPersons() {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    auto v = persons_;
    sortPersons(v);
    return v;
}

Paged<Person> ExcelStorage::listPersons(const PersonFilter& f) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    Paged<Person> out;
    std::string search = util::toLower(util::trim(f.search));
    for (const auto& p : persons_) {
        if (!f.type.empty() && p.type != f.type) continue;
        if (!f.status.empty() && p.status != f.status) continue;
        if (!f.kelas.empty() && p.kelas != f.kelas) continue;
        if (!search.empty()) {
            std::string hay = util::toLower(p.name + " " + p.code + " " + p.uid + " " + p.kelas + " " + p.mapel + " " + p.phone);
            if (hay.find(search) == std::string::npos) continue;
        }
        out.items.push_back(p);
    }
    sortPersons(out.items);
    out.total = static_cast<int>(out.items.size());
    int page = std::max(1, f.page);
    int limit = std::clamp(f.limit, 1, 500);
    int start = (page - 1) * limit;
    if (start >= static_cast<int>(out.items.size())) out.items.clear();
    else {
        int end = std::min<int>(static_cast<int>(out.items.size()), start + limit);
        out.items = std::vector<Person>(out.items.begin() + start, out.items.begin() + end);
    }
    return out;
}

std::optional<Person> ExcelStorage::getPerson(int id) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    for (const auto& p : persons_) if (p.id == id) return p;
    return std::nullopt;
}

std::optional<Person> ExcelStorage::findPersonByUid(const std::string& uid) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    std::string u = util::normalizeUid(uid);
    for (const auto& p : persons_) if (p.uid == u) return p;
    return std::nullopt;
}

bool ExcelStorage::addPerson(Person& p, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    p.uid = util::normalizeUid(p.uid);
    p.code = util::trim(p.code);
    p.name = util::trim(p.name);
    if (p.type != "siswa" && p.type != "guru") { err = "Tipe pengguna tidak valid"; return false; }
    if (p.name.empty()) { err = "Nama wajib diisi"; return false; }
    if (p.uid.empty()) { err = "UID RFID wajib diisi"; return false; }
    if (p.code.empty()) { err = "NIS/NIP wajib diisi"; return false; }
    for (const auto& o : persons_) {
        if (o.uid == p.uid) { err = "UID RFID " + p.uid + " sudah terdaftar untuk " + o.name; return false; }
        if (o.type == p.type && util::toLower(o.code) == util::toLower(p.code)) { err = "NIS/NIP " + p.code + " sudah digunakan"; return false; }
    }
    if (p.gender != "L" && p.gender != "P") p.gender = "L";
    if (p.status != "Aktif" && p.status != "Nonaktif") p.status = "Aktif";
    p.id = next_person_id_++;
    if (p.created_at.empty()) p.created_at = util::nowDateTime();
    persons_.push_back(p);
    if (!save(err)) {
        persons_.pop_back();
        --next_person_id_;
        return false;
    }
    return true;
}

bool ExcelStorage::updatePerson(const Person& p, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    Person np = p;
    np.uid = util::normalizeUid(np.uid);
    np.code = util::trim(np.code);
    np.name = util::trim(np.name);
    if (np.name.empty()) { err = "Nama wajib diisi"; return false; }
    if (np.uid.empty()) { err = "UID RFID wajib diisi"; return false; }
    if (np.code.empty()) { err = "NIS/NIP wajib diisi"; return false; }
    int idx = -1;
    for (size_t i = 0; i < persons_.size(); ++i) if (persons_[i].id == np.id) { idx = static_cast<int>(i); break; }
    if (idx < 0) { err = "Pengguna tidak ditemukan"; return false; }
    for (const auto& o : persons_) {
        if (o.id == np.id) continue;
        if (o.uid == np.uid) { err = "UID RFID " + np.uid + " sudah terdaftar untuk " + o.name; return false; }
        if (o.type == np.type && util::toLower(o.code) == util::toLower(np.code)) { err = "NIS/NIP " + np.code + " sudah digunakan"; return false; }
    }
    if (np.gender != "L" && np.gender != "P") np.gender = "L";
    if (np.status != "Aktif" && np.status != "Nonaktif") np.status = "Aktif";
    np.created_at = persons_[idx].created_at;
    Person old = persons_[idx];
    persons_[idx] = np;
    if (!save(err)) {
        persons_[idx] = old;
        return false;
    }
    return true;
}

bool ExcelStorage::deletePerson(int id, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    auto it = std::find_if(persons_.begin(), persons_.end(), [id](const Person& p) { return p.id == id; });
    if (it == persons_.end()) { err = "Pengguna tidak ditemukan"; return false; }
    Person old = *it;
    persons_.erase(it);
    if (!save(err)) {
        persons_.push_back(old);
        return false;
    }
    return true;
}

std::vector<Attendance> ExcelStorage::allAttendance() {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    auto v = attendance_;
    sortAttendance(v);
    return v;
}

Paged<Attendance> ExcelStorage::listAttendance(const AttendanceFilter& f) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    Paged<Attendance> out;
    std::string search = util::toLower(util::trim(f.search));
    for (const auto& a : attendance_) {
        if (!f.date_from.empty() && a.date < f.date_from) continue;
        if (!f.date_to.empty() && a.date > f.date_to) continue;
        if (!f.type.empty() && a.person_type != f.type) continue;
        if (!f.status.empty() && a.status != f.status) continue;
        if (!f.group.empty() && a.person_group != f.group) continue;
        if (!search.empty()) {
            std::string hay = util::toLower(a.person_name + " " + a.uid + " " + a.person_group + " " + a.note + " " + a.status);
            if (hay.find(search) == std::string::npos) continue;
        }
        out.items.push_back(a);
    }
    sortAttendance(out.items);
    out.total = static_cast<int>(out.items.size());
    int page = std::max(1, f.page);
    int limit = std::clamp(f.limit, 1, 100000);
    int start = (page - 1) * limit;
    if (start >= static_cast<int>(out.items.size())) out.items.clear();
    else {
        int end = std::min<int>(static_cast<int>(out.items.size()), start + limit);
        out.items = std::vector<Attendance>(out.items.begin() + start, out.items.begin() + end);
    }
    return out;
}

std::optional<Attendance> ExcelStorage::getAttendance(int id) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    for (const auto& a : attendance_) if (a.id == id) return a;
    return std::nullopt;
}

std::optional<Attendance> ExcelStorage::findAttendance(int person_id, const std::string& date) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    for (const auto& a : attendance_) if (a.person_id == person_id && a.date == date) return a;
    return std::nullopt;
}

bool ExcelStorage::addAttendance(Attendance& a, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    if (a.date.empty() || !util::validDate(a.date)) { err = "Tanggal tidak valid"; return false; }
    if (a.person_name.empty()) { err = "Nama pengguna wajib diisi"; return false; }
    for (const auto& o : attendance_) {
        if (o.person_id == a.person_id && o.person_type == a.person_type && o.date == a.date) {
            err = "Absensi untuk pengguna ini pada tanggal " + a.date + " sudah ada";
            return false;
        }
    }
    a.id = next_attendance_id_++;
    if (a.created_at.empty()) a.created_at = util::nowDateTime();
    attendance_.push_back(a);
    if (!save(err)) {
        attendance_.pop_back();
        --next_attendance_id_;
        return false;
    }
    return true;
}

bool ExcelStorage::updateAttendance(const Attendance& a, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    int idx = -1;
    for (size_t i = 0; i < attendance_.size(); ++i) if (attendance_[i].id == a.id) { idx = static_cast<int>(i); break; }
    if (idx < 0) { err = "Data absensi tidak ditemukan"; return false; }
    Attendance old = attendance_[idx];
    Attendance na = a;
    na.created_at = old.created_at;
    attendance_[idx] = na;
    if (!save(err)) {
        attendance_[idx] = old;
        return false;
    }
    return true;
}

bool ExcelStorage::deleteAttendance(int id, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    auto it = std::find_if(attendance_.begin(), attendance_.end(), [id](const Attendance& a) { return a.id == id; });
    if (it == attendance_.end()) { err = "Data absensi tidak ditemukan"; return false; }
    Attendance old = *it;
    attendance_.erase(it);
    if (!save(err)) {
        attendance_.push_back(old);
        return false;
    }
    return true;
}

bool ExcelStorage::clearAttendance(std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    auto old = attendance_;
    attendance_.clear();
    if (!save(err)) {
        attendance_ = old;
        return false;
    }
    recomputeIds();
    return true;
}

bool ExcelStorage::clearAll(std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    auto oldP = persons_;
    auto oldA = attendance_;
    persons_.clear();
    attendance_.clear();
    if (!save(err)) {
        persons_ = oldP;
        attendance_ = oldA;
        return false;
    }
    recomputeIds();
    return true;
}

bool ExcelStorage::replaceAll(const std::vector<Person>& persons, const std::vector<Attendance>& attendance, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    auto oldP = persons_;
    auto oldA = attendance_;
    persons_ = persons;
    attendance_ = attendance;
    recomputeIds();
    if (!save(err)) {
        persons_ = oldP;
        attendance_ = oldA;
        recomputeIds();
        return false;
    }
    return true;
}

bool ExcelStorage::seedDemo(std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    if (!persons_.empty()) return true;
    persons_ = makeDemoPersons();
    attendance_ = makeDemoAttendance(persons_, util::todayDate(), util::nowTime());
    recomputeIds();
    return save(err);
}

std::unique_ptr<Storage> createExcelStorage(const std::string& file_path) {
    return std::make_unique<ExcelStorage>(file_path);
}
