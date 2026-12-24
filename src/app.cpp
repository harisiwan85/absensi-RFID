#include "app.hpp"

#include "util.hpp"
#include "workbook.hpp"
#include "xlsx.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

double steadyNow() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

std::string csvFromRows(const std::vector<std::vector<std::string>>& rows) {
    std::string out = "\xEF\xBB\xBF";
    for (const auto& r : rows) {
        for (size_t i = 0; i < r.size(); ++i) {
            if (i) out += ",";
            out += util::csvEscape(r[i]);
        }
        out += "\r\n";
    }
    return out;
}

std::string statusLabel(const std::string& s) { return s; }

bool validAttendanceStatus(const std::string& s) {
    return s == "Hadir" || s == "Terlambat" || s == "Izin" || s == "Sakit" || s == "Alpa";
}

std::string normalizeHHMM(const std::string& s) {
    std::string t = util::trim(s);
    if (t.size() >= 5) t = t.substr(0, 5);
    return t;
}

bool isHexString(const std::string& s) {
    if (s.empty()) return false;
    for (unsigned char c : s) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return false;
    }
    return true;
}

bool parseAdminSheet(const std::vector<XlsxSheet>& sheets, std::string& user, std::string& salt, std::string& hash, int& iterations) {
    user.clear();
    salt.clear();
    hash.clear();
    iterations = 0;
    for (const auto& s : sheets) {
        std::string n = util::toLower(util::trim(s.name));
        if (n != "admin" && n != "login") continue;
        for (size_t i = 1; i < s.rows.size(); ++i) {
            if (s.rows[i].size() < 2) continue;
            std::string k = util::toLower(util::trim(s.rows[i][0]));
            std::string v = util::trim(s.rows[i][1]);
            if (k == "username" || k == "user" || k == "admin") user = v;
            else if (k == "hash" || k == "passwordhash" || k == "password_hash" || k == "hashpassword" || k.rfind("password hash", 0) == 0) hash = v;
            else if (k == "salt") salt = v;
            else if (k == "iterations" || k == "iteration") {
                try { iterations = std::stoi(v); } catch (...) { iterations = 0; }
            }
        }
    }
    if (user.empty() || salt.empty() || hash.size() != 64 || !isHexString(hash) || iterations <= 0 || iterations > 1000000) return false;
    return true;
}

}  // namespace

App::App(std::string base_dir) : base_dir_(std::move(base_dir)) {}

void App::makeDefaultAdmin() {
    config_.admin_salt = util::randomHex(16);
    config_.admin_iterations = 12000;
    config_.admin_hash = util::pbkdf2Sha256("admin123", config_.admin_salt, config_.admin_iterations);
}

bool App::loadConfig(std::string& err) {
    err.clear();
    if (!fs::exists(config_path_)) {
        config_ = Config{};
        makeDefaultAdmin();
        saveConfig();
        return true;
    }
    std::string raw;
    if (!util::readFile(config_path_, raw)) {
        err = "Tidak dapat membaca config.json";
        return false;
    }
    json j;
    try {
        j = json::parse(raw);
    } catch (const std::exception& e) {
        err = std::string("config.json rusak: ") + e.what();
        return false;
    }
    config_ = Config{};
    config_.admin_user = j.value("admin_user", config_.admin_user);
    config_.admin_salt = j.value("admin_salt", "");
    config_.admin_hash = j.value("admin_hash", "");
    config_.admin_iterations = j.value("admin_iterations", 12000);
    config_.remember_login = j.value("remember_login", config_.remember_login);
    config_.db_type = j.value("db_type", config_.db_type);
    if (j.contains("mysql") && j["mysql"].is_object()) {
        const auto& m = j["mysql"];
        config_.mysql.host = m.value("host", config_.mysql.host);
        config_.mysql.port = m.value("port", config_.mysql.port);
        config_.mysql.database = m.value("database", config_.mysql.database);
        config_.mysql.user = m.value("user", config_.mysql.user);
        config_.mysql.password = m.value("password", config_.mysql.password);
    }
    config_.school_name = j.value("school_name", config_.school_name);
    config_.school_npsn = j.value("school_npsn", config_.school_npsn);
    config_.school_address = j.value("school_address", config_.school_address);
    config_.headmaster = j.value("headmaster", config_.headmaster);
    config_.school_logo = j.value("school_logo", config_.school_logo);
    config_.academic_year = j.value("academic_year", config_.academic_year);
    config_.semester = j.value("semester", config_.semester);
    config_.entry_time = j.value("entry_time", config_.entry_time);
    config_.late_time = j.value("late_time", config_.late_time);
    config_.checkout_delay_minutes = j.value("checkout_delay_minutes", config_.checkout_delay_minutes);
    config_.theme = j.value("theme", config_.theme);
    config_.accent = j.value("accent", config_.accent);
    config_.sound_enabled = j.value("sound_enabled", config_.sound_enabled);
    config_.show_log_panel = j.value("show_log_panel", config_.show_log_panel);
    config_.kiosk_fullscreen = j.value("kiosk_fullscreen", config_.kiosk_fullscreen);
    config_.start_in_kiosk = j.value("start_in_kiosk", config_.start_in_kiosk);
    config_.reader_mode = j.value("reader_mode", config_.reader_mode);
    config_.serial_port = j.value("serial_port", config_.serial_port);
    config_.serial_baud = j.value("serial_baud", config_.serial_baud);

    if (config_.admin_salt.empty() || config_.admin_hash.empty()) makeDefaultAdmin();
    if (config_.admin_iterations <= 0) config_.admin_iterations = 12000;
    if (config_.db_type != "excel" && config_.db_type != "mysql") config_.db_type = "excel";
    if (config_.theme != "light" && config_.theme != "dark") config_.theme = "light";
    if (config_.accent != "blue" && config_.accent != "emerald" && config_.accent != "violet" && config_.accent != "amber" && config_.accent != "rose") config_.accent = "blue";
    if (config_.reader_mode != "keyboard" && config_.reader_mode != "serial") config_.reader_mode = "keyboard";
    config_.checkout_delay_minutes = std::clamp(config_.checkout_delay_minutes, 0, 720);
    return true;
}

void App::saveConfig() {
    json j;
    j["admin_user"] = config_.admin_user;
    j["admin_salt"] = config_.admin_salt;
    j["admin_hash"] = config_.admin_hash;
    j["admin_iterations"] = config_.admin_iterations;
    j["remember_login"] = config_.remember_login;
    j["db_type"] = config_.db_type;
    j["mysql"] = {{"host", config_.mysql.host}, {"port", config_.mysql.port}, {"database", config_.mysql.database},
                  {"user", config_.mysql.user}, {"password", config_.mysql.password}};
    j["school_name"] = config_.school_name;
    j["school_npsn"] = config_.school_npsn;
    j["school_address"] = config_.school_address;
    j["headmaster"] = config_.headmaster;
    j["school_logo"] = config_.school_logo;
    j["academic_year"] = config_.academic_year;
    j["semester"] = config_.semester;
    j["entry_time"] = config_.entry_time;
    j["late_time"] = config_.late_time;
    j["checkout_delay_minutes"] = config_.checkout_delay_minutes;
    j["theme"] = config_.theme;
    j["accent"] = config_.accent;
    j["sound_enabled"] = config_.sound_enabled;
    j["show_log_panel"] = config_.show_log_panel;
    j["kiosk_fullscreen"] = config_.kiosk_fullscreen;
    j["start_in_kiosk"] = config_.start_in_kiosk;
    j["reader_mode"] = config_.reader_mode;
    j["serial_port"] = config_.serial_port;
    j["serial_baud"] = config_.serial_baud;
    if (!util::writeFile(config_path_, j.dump(2))) {
        logger_.error("Gagal menyimpan config.json");
    }
}

bool App::init(std::string& err) {
    err.clear();
    data_dir_ = base_dir_ + "/data";
    uploads_dir_ = data_dir_ + "/uploads";
    excel_path_ = data_dir_ + "/absensi.xlsx";
    config_path_ = data_dir_ + "/config.json";
    util::ensureDir(data_dir_);
    util::ensureDir(uploads_dir_ + "/photos");
    util::ensureDir(uploads_dir_ + "/logos");
    util::ensureDir(data_dir_ + "/exports");
    logger_.init(data_dir_ + "/app.log");
    logger_.info("Aplikasi dimulai (AbsenRFID v" + version() + ")");
    if (!loadConfig(err)) {
        logger_.error("Gagal memuat konfigurasi: " + err);
        return false;
    }

    if (config_.db_type == "mysql") {
        auto ms = createMySqlStorage(config_.mysql);
        std::string e;
        if (ms->init(e)) {
            storage_ = std::move(ms);
            logger_.ok("Database MySQL terhubung: " + storage_->info());
        } else {
            logger_.error("MySQL gagal terhubung: " + e);
            logger_.warn("Beralih ke database Excel agar aplikasi tetap dapat digunakan");
            config_.db_type = "excel";
            saveConfig();
        }
    }
    if (!storage_) {
        auto ex = createExcelStorage(excel_path_);
        std::string e;
        if (!ex->init(e)) {
            err = "Gagal membuka database Excel: " + e;
            logger_.error(err);
            return false;
        }
        storage_ = std::move(ex);
        logger_.ok("Database Excel siap: " + excel_path_);
    }

    if (storage_->kind() == "excel") {
        std::string u, s, h;
        int it = 12000;
        if (storage_->readAdmin(u, s, h, it) && !u.empty() && !s.empty() && !h.empty() && it > 0) {
            config_.admin_user = u;
            config_.admin_salt = s;
            config_.admin_hash = h;
            config_.admin_iterations = it;
            saveConfig();
            logger_.ok("Akun admin dibaca dari sheet Admin Excel");
        } else {
            storage_->writeAdmin(config_.admin_user, config_.admin_salt, config_.admin_hash, config_.admin_iterations);
        }
    }

    bool empty = storage_->allPersons().empty();
    if (empty) {
        std::string e;
        if (storage_->seedDemo(e)) {
            bumpVersion();
            logger_.ok("Data demo awal dibuat: 12 siswa, 4 guru, dan riwayat absensi 7 hari");
        } else {
            logger_.warn("Gagal membuat data demo: " + e);
        }
    }
    bumpVersion();
    return true;
}

void App::bumpVersion() {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    ++data_version_;
    persons_cache_loaded_ = false;
}

bool App::verifyPassword(const std::string& password) const {
    std::string h = util::pbkdf2Sha256(password, config_.admin_salt, config_.admin_iterations);
    return util::constantTimeEquals(h, config_.admin_hash);
}

bool App::login(const std::string& username, const std::string& password, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    std::string u = util::trim(username);
    if (u.empty() || password.empty()) {
        err = "Username dan password wajib diisi";
        return false;
    }
    if (u != config_.admin_user || !verifyPassword(password)) {
        err = "Username atau password salah";
        logger_.warn("Login admin gagal untuk username: " + u);
        return false;
    }
    logger_.ok("Login admin berhasil: " + u);
    return true;
}

bool App::updateAccount(const std::string& current_pass, const std::string& new_user, const std::string& new_pass, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    if (!verifyPassword(current_pass)) {
        err = "Password saat ini salah";
        return false;
    }
    std::string u = util::trim(new_user);
    if (u.empty()) {
        err = "Username baru wajib diisi";
        return false;
    }
    if (!new_pass.empty() && new_pass.size() < 6) {
        err = "Password baru minimal 6 karakter";
        return false;
    }
    config_.admin_user = u;
    if (!new_pass.empty()) {
        config_.admin_salt = util::randomHex(16);
        config_.admin_iterations = 12000;
        config_.admin_hash = util::pbkdf2Sha256(new_pass, config_.admin_salt, config_.admin_iterations);
    }
    saveConfig();
    if (storage_) storage_->writeAdmin(config_.admin_user, config_.admin_salt, config_.admin_hash, config_.admin_iterations);
    logger_.ok("Akun admin diperbarui (username: " + u + (new_pass.empty() ? "" : ", password diubah") + ")");
    return true;
}

void App::updateAppearance(const std::string& theme, const std::string& accent, bool sound, bool show_log, bool kiosk_fullscreen) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    if (theme == "light" || theme == "dark") config_.theme = theme;
    if (accent == "blue" || accent == "emerald" || accent == "violet" || accent == "amber" || accent == "rose") config_.accent = accent;
    config_.sound_enabled = sound;
    config_.show_log_panel = show_log;
    config_.kiosk_fullscreen = kiosk_fullscreen;
    saveConfig();
    logger_.ok("Tampilan diperbarui: tema " + config_.theme + ", aksen " + config_.accent);
}

void App::setStartInKiosk(bool enabled) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    config_.start_in_kiosk = enabled;
    saveConfig();
    logger_.ok(std::string("Mode awal aplikasi: ") + (enabled ? "kiosk (tanpa login admin)" : "login/admin"));
}

bool App::updateAttendanceSettings(const std::string& entry, const std::string& late, int delay, const std::string& year,
                                   const std::string& semester, const std::string& reader_mode, const std::string& serial_port,
                                   int serial_baud, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    std::string e = normalizeHHMM(entry), l = normalizeHHMM(late);
    if (!util::validTime(e + ":00") || !util::validTime(l + ":00")) {
        err = "Format jam harus HH:MM (contoh 07:00)";
        return false;
    }
    if (delay < 0 || delay > 720) {
        err = "Jeda scan pulang harus 0–720 menit";
        return false;
    }
    if (util::trim(year).empty() || util::trim(semester).empty()) {
        err = "Tahun ajaran dan semester wajib diisi";
        return false;
    }
    if (reader_mode != "keyboard" && reader_mode != "serial") {
        err = "Mode reader tidak valid";
        return false;
    }
    if (serial_baud <= 0) serial_baud = 9600;
    config_.entry_time = e;
    config_.late_time = l;
    config_.checkout_delay_minutes = delay;
    config_.academic_year = util::trim(year);
    config_.semester = util::trim(semester);
    config_.reader_mode = reader_mode;
    config_.serial_port = util::trim(serial_port);
    config_.serial_baud = serial_baud;
    saveConfig();
    logger_.ok("Pengaturan absensi diperbarui: masuk " + e + ", batas terlambat " + l + ", jeda pulang " + std::to_string(delay) + " menit");
    return true;
}

bool App::updateSchoolSettings(const std::string& name, const std::string& npsn, const std::string& address, const std::string& headmaster, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    if (util::trim(name).empty()) {
        err = "Nama sekolah wajib diisi";
        return false;
    }
    config_.school_name = util::trim(name);
    config_.school_npsn = util::trim(npsn);
    config_.school_address = util::trim(address);
    config_.headmaster = util::trim(headmaster);
    saveConfig();
    logger_.ok("Identitas sekolah diperbarui: " + config_.school_name);
    return true;
}

std::string App::importSchoolLogo(const std::string& source_path, std::string& err) {
    err.clear();
    std::string ext = util::lowerExt(source_path);
    if (ext != ".jpg" && ext != ".jpeg" && ext != ".png" && ext != ".bmp") {
        err = "Format logo harus JPG, PNG, atau BMP";
        return "";
    }
    std::error_code ec;
    auto sz = fs::file_size(source_path, ec);
    if (ec) { err = "File logo tidak ditemukan"; return ""; }
    if (sz > 5 * 1024 * 1024) { err = "Ukuran logo maksimal 5 MB"; return ""; }
    std::string bytes;
    if (!util::readFile(source_path, bytes) || bytes.size() < 4) { err = "Gagal membaca file logo"; return ""; }
    unsigned char b0 = static_cast<unsigned char>(bytes[0]), b1 = static_cast<unsigned char>(bytes[1]);
    bool okMagic = (b0 == 0xFF && b1 == 0xD8) || (b0 == 0x89 && b1 == 0x50) || (b0 == 0x42 && b1 == 0x4D);
    if (!okMagic) { err = "File bukan gambar JPG/PNG/BMP yang valid"; return ""; }
    std::string name = util::randomHex(8) + ext;
    std::string rel = "logos/" + name;
    std::string dest = uploads_dir_ + "/" + rel;
    util::ensureDir(uploads_dir_ + "/logos");
    fs::copy_file(source_path, dest, fs::copy_options::overwrite_existing, ec);
    if (ec) { err = "Gagal menyalin logo: " + ec.message(); return ""; }
    logger_.ok("Logo sekolah diunggah: " + name);
    return rel;
}

void App::setSchoolLogo(const std::string& rel_path) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    config_.school_logo = rel_path;
    saveConfig();
    logger_.ok(rel_path.empty() ? "Logo sekolah dihapus" : "Logo sekolah diperbarui");
}

void App::deleteSchoolLogo(const std::string& rel_path) {
    if (!util::startsWith(rel_path, "logos/")) return;
    std::error_code ec;
    fs::remove(uploads_dir_ + "/" + rel_path, ec);
}

bool App::testDatabase(const MySqlConfig& cfg, MySqlTestResult& result, std::string& err) {
    result = testMySqlConnection(cfg, err);
    if (result.ok) {
        logger_.ok("Uji koneksi MySQL berhasil: " + result.server_version + " (database " + (result.database_exists ? "ada" : "belum ada") + ")");
    } else {
        logger_.error("Uji koneksi MySQL gagal: " + err);
    }
    return result.ok;
}

bool App::switchDatabase(const std::string& type, const MySqlConfig& cfg, bool migrate, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    if (type == "excel") {
        if (storage_ && storage_->kind() == "excel" && config_.db_type == "excel") {
            return true;
        }
        auto target = createExcelStorage(excel_path_);
        std::string e;
        if (!target->init(e)) {
            err = "Gagal membuka database Excel: " + e;
            logger_.error(err);
            return false;
        }
        if (migrate && storage_) {
            auto persons = storage_->allPersons();
            auto attendance = storage_->allAttendance();
            if (!target->replaceAll(persons, attendance, e)) {
                err = "Gagal menyalin data ke Excel: " + e;
                logger_.error(err);
                return false;
            }
        }
        target->writeAdmin(config_.admin_user, config_.admin_salt, config_.admin_hash, config_.admin_iterations);
        storage_ = std::move(target);
        config_.db_type = "excel";
        saveConfig();
        bumpVersion();
        logger_.ok("Database aktif beralih ke Excel Workbook" + std::string(migrate ? " (data disalin)" : ""));
        return true;
    }
    if (type == "mysql") {
        auto target = createMySqlStorage(cfg);
        std::string e;
        if (!target->init(e)) {
            err = "Gagal terhubung ke MySQL: " + e;
            logger_.error("Beralih ke MySQL gagal: " + e);
            return false;
        }
        if (migrate && storage_) {
            auto persons = storage_->allPersons();
            auto attendance = storage_->allAttendance();
            if (!target->replaceAll(persons, attendance, e)) {
                err = "Gagal menyalin data ke MySQL: " + e;
                logger_.error(err);
                return false;
            }
        }
        storage_ = std::move(target);
        config_.db_type = "mysql";
        config_.mysql = cfg;
        saveConfig();
        bumpVersion();
        logger_.ok("Database aktif beralih ke " + storage_->info() + (migrate ? " (data disalin)" : ""));
        return true;
    }
    err = "Jenis database tidak dikenal";
    return false;
}

const std::vector<Person>& App::personsCache() {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    if (!persons_cache_loaded_ || persons_cache_version_ != data_version_) {
        persons_cache_ = storage_->allPersons();
        persons_cache_version_ = data_version_;
        persons_cache_loaded_ = true;
    }
    return persons_cache_;
}

std::optional<Person> App::findPerson(int id) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    for (const auto& p : personsCache()) if (p.id == id) return p;
    return std::nullopt;
}

std::optional<Person> App::findPersonByUid(const std::string& uid) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    std::string u = util::normalizeUid(uid);
    for (const auto& p : personsCache()) if (p.uid == u) return p;
    return std::nullopt;
}

Paged<Person> App::listPersons(const PersonFilter& f) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    return storage_->listPersons(f);
}

bool App::addPerson(Person& p, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    if (!storage_->addPerson(p, err)) return false;
    bumpVersion();
    logger_.ok("Data " + typeLabel(p.type) + " ditambahkan: " + p.name + " (" + p.uid + ")");
    return true;
}

bool App::updatePerson(const Person& p, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    if (!storage_->updatePerson(p, err)) return false;
    bumpVersion();
    logger_.ok("Data " + typeLabel(p.type) + " diperbarui: " + p.name + " (" + p.uid + ")");
    return true;
}

bool App::deletePerson(int id, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    auto p = findPerson(id);
    if (!storage_->deletePerson(id, err)) return false;
    bumpVersion();
    logger_.ok("Data " + typeLabel(p ? p->type : "siswa") + " dihapus: " + (p ? p->name : ("#" + std::to_string(id))));
    return true;
}

Paged<Attendance> App::listAttendance(const AttendanceFilter& f) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    return storage_->listAttendance(f);
}

AttendanceSummary App::attendanceSummary(const AttendanceFilter& f) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    AttendanceFilter nf = f;
    nf.status.clear();
    nf.page = 1;
    nf.limit = 100000;
    auto paged = storage_->listAttendance(nf);
    AttendanceSummary s;
    for (const auto& a : paged.items) {
        if (a.status == "Hadir") ++s.hadir;
        else if (a.status == "Terlambat") ++s.terlambat;
        else if (a.status == "Izin") ++s.izin;
        else if (a.status == "Sakit") ++s.sakit;
        else if (a.status == "Alpa") ++s.alpa;
        ++s.total;
    }
    return s;
}

bool App::addAttendanceManual(Attendance& a, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    auto p = findPerson(a.person_id);
    if (!p) { err = "Pengguna tidak ditemukan"; return false; }
    if (!util::validDate(a.date)) { err = "Tanggal tidak valid"; return false; }
    if (!validAttendanceStatus(a.status)) { err = "Status tidak valid"; return false; }
    a.check_in = util::normalizeTime(a.check_in);
    a.check_out = util::normalizeTime(a.check_out);
    if (!a.check_in.empty() && !util::validTime(a.check_in)) { err = "Jam masuk tidak valid"; return false; }
    if (!a.check_out.empty() && !util::validTime(a.check_out)) { err = "Jam pulang tidak valid"; return false; }
    a.person_type = p->type;
    a.uid = p->uid;
    a.person_name = p->name;
    a.person_group = groupOf(*p);
    auto existing = storage_->findAttendance(a.person_id, a.date);
    if (existing) {
        a.id = existing->id;
        a.created_at = existing->created_at;
        if (a.capture.empty()) a.capture = existing->capture;
        if (!storage_->updateAttendance(a, err)) return false;
        bumpVersion();
        logger_.ok("Absensi manual diperbarui: " + a.person_name + " • " + a.date + " • " + a.status);
        return true;
    }
    a.created_at = util::nowDateTime();
    if (!storage_->addAttendance(a, err)) return false;
    bumpVersion();
    logger_.ok("Absensi manual ditambahkan: " + a.person_name + " • " + a.date + " • " + a.status);
    return true;
}

bool App::updateAttendance(const Attendance& a, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    if (!util::validDate(a.date)) { err = "Tanggal tidak valid"; return false; }
    if (!validAttendanceStatus(a.status)) { err = "Status tidak valid"; return false; }
    Attendance na = a;
    na.check_in = util::normalizeTime(na.check_in);
    na.check_out = util::normalizeTime(na.check_out);
    if (!na.check_in.empty() && !util::validTime(na.check_in)) { err = "Jam masuk tidak valid"; return false; }
    if (!na.check_out.empty() && !util::validTime(na.check_out)) { err = "Jam pulang tidak valid"; return false; }
    if (!storage_->updateAttendance(na, err)) return false;
    bumpVersion();
    logger_.ok("Absensi diperbarui: " + na.person_name + " • " + na.date + " • " + na.status);
    return true;
}

bool App::deleteAttendance(int id, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    auto a = storage_->getAttendance(id);
    if (!storage_->deleteAttendance(id, err)) return false;
    bumpVersion();
    logger_.ok("Absensi dihapus: " + (a ? a->person_name + " • " + a->date : ("#" + std::to_string(id))));
    return true;
}

bool App::checkoutAttendance(int id, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    auto a = storage_->getAttendance(id);
    if (!a) { err = "Data absensi tidak ditemukan"; return false; }
    if (!a->check_out.empty()) { err = "Jam pulang sudah tercatat"; return false; }
    a->check_out = util::nowTime();
    if (!storage_->updateAttendance(*a, err)) return false;
    bumpVersion();
    logger_.ok("Pulang dicatat manual: " + a->person_name + " • " + a->check_out);
    return true;
}

std::string App::lateLimit() const {
    if (config_.late_time.size() == 5) return config_.late_time + ":00";
    return config_.late_time;
}

void App::logScan(const std::string& level, const std::string& msg) {
    logger_.add(level, msg);
}

ScanResult App::scan(const std::string& raw_uid, const std::string& mode, const std::string& source) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    ScanResult r;
    std::string uid = util::normalizeUid(raw_uid);
    if (uid.empty()) {
        r.action = "invalid";
        r.message = "UID RFID kosong. Tempelkan kartu atau ketik UID.";
        return r;
    }
    auto p = findPersonByUid(uid);
    if (!p) {
        r.action = "unknown";
        r.message = "Kartu RFID " + uid + " tidak terdaftar. Daftarkan kartu di menu Data Siswa atau Data Guru.";
        logScan("WARN", "SCAN • Kartu RFID " + uid + " tidak terdaftar");
        return r;
    }
    r.has_person = true;
    r.person = *p;
    if (p->status != "Aktif") {
        r.action = "inactive";
        r.message = "Kartu atas nama " + p->name + " berstatus Nonaktif.";
        logScan("WARN", "SCAN • Kartu " + p->name + " berstatus Nonaktif");
        return r;
    }
    double now = steadyNow();
    if (mode != "pulang") {
        if (last_scan_uid_ == uid && now - last_scan_time_ < 2.0) {
            r.action = "duplikat";
            r.message = "Tap ganda terdeteksi, data tidak diubah.";
            auto existing = storage_->findAttendance(p->id, util::todayDate());
            if (existing) { r.has_attendance = true; r.attendance = *existing; }
            logScan("WARN", "SCAN • Tap ganda diabaikan: " + p->name);
            return r;
        }
        last_scan_uid_ = uid;
        last_scan_time_ = now;
    } else {
        last_scan_uid_.clear();
    }

    std::string today = util::todayDate();
    std::string nowT = util::nowTime();
    std::string late = lateLimit();
    auto existing = storage_->findAttendance(p->id, today);
    std::string group = groupOf(*p);
    std::string who = p->name + " (" + typeLabel(p->type) + (group.empty() ? "" : " • " + group) + ")";

    if (mode == "pulang") {
        if (!existing || existing->check_in.empty()) {
            r.action = "error";
            r.message = "Belum ada absensi masuk hari ini untuk " + p->name + ".";
            logScan("WARN", "SCAN PULANG ditolak (belum masuk): " + who);
            return r;
        }
        if (!existing->check_out.empty()) {
            r.ok = true;
            r.action = "sudah_pulang";
            r.message = "Sudah absen pulang pukul " + existing->check_out + ".";
            r.has_attendance = true;
            r.attendance = *existing;
            return r;
        }
        existing->check_out = nowT;
        std::string err;
        if (!storage_->updateAttendance(*existing, err)) {
            r.action = "error";
            r.message = "Gagal menyimpan absensi pulang: " + err;
            logScan("ERR", "SCAN PULANG gagal: " + err);
            return r;
        }
        bumpVersion();
        r.ok = true;
        r.action = "pulang";
        r.message = "Absensi pulang berhasil dicatat pukul " + nowT + ".";
        r.has_attendance = true;
        r.attendance = *existing;
        logScan("OK", "SCAN PULANG • " + who + " • " + nowT);
        return r;
    }

    if (!existing) {
        Attendance a;
        a.person_type = p->type;
        a.person_id = p->id;
        a.uid = p->uid;
        a.person_name = p->name;
        a.person_group = group;
        a.date = today;
        a.check_in = nowT;
        a.status = nowT > late ? "Terlambat" : "Hadir";
        a.note = "";
        a.capture = "";
        a.created_at = util::nowDateTime();
        std::string err;
        if (!storage_->addAttendance(a, err)) {
            r.action = "error";
            r.message = "Gagal menyimpan absensi: " + err;
            logScan("ERR", "SCAN MASUK gagal: " + err);
            return r;
        }
        bumpVersion();
        r.ok = true;
        r.action = "masuk";
        r.message = "Absensi masuk berhasil dicatat pukul " + nowT + ".";
        r.has_attendance = true;
        r.attendance = a;
        logScan("OK", "SCAN MASUK • " + who + " • " + a.status + " • " + nowT);
        return r;
    }

    if (existing->check_in.empty()) {
        existing->check_in = nowT;
        existing->status = nowT > late ? "Terlambat" : "Hadir";
        std::string err;
        if (!storage_->updateAttendance(*existing, err)) {
            r.action = "error";
            r.message = "Gagal memperbarui absensi: " + err;
            logScan("ERR", "SCAN MASUK gagal: " + err);
            return r;
        }
        bumpVersion();
        r.ok = true;
        r.action = "masuk";
        r.message = "Absensi masuk berhasil dicatat pukul " + nowT + " (menggantikan status sebelumnya).";
        r.has_attendance = true;
        r.attendance = *existing;
        logScan("OK", "SCAN MASUK • " + who + " • " + existing->status + " • " + nowT);
        return r;
    }

    if (existing->check_out.empty()) {
        int elapsed = std::max(0, util::elapsedSeconds(existing->check_in, nowT));
        int delaySec = std::max(0, config_.checkout_delay_minutes) * 60;
        if (elapsed >= delaySec) {
            existing->check_out = nowT;
            std::string err;
            if (!storage_->updateAttendance(*existing, err)) {
                r.action = "error";
                r.message = "Gagal menyimpan absensi pulang: " + err;
                logScan("ERR", "SCAN PULANG gagal: " + err);
                return r;
            }
            bumpVersion();
            r.ok = true;
            r.action = "pulang";
            r.message = "Absensi pulang berhasil dicatat pukul " + nowT + ".";
            r.has_attendance = true;
            r.attendance = *existing;
            logScan("OK", "SCAN PULANG • " + who + " • " + nowT);
            return r;
        }
        int remain = delaySec - elapsed;
        r.ok = true;
        r.action = "duplikat";
        r.message = "Sudah absen masuk pukul " + existing->check_in + ". Tap lagi dalam " + std::to_string(remain) + " detik untuk absen pulang.";
        r.has_attendance = true;
        r.attendance = *existing;
        logScan("WARN", "SCAN • Tap diabaikan (jeda pulang belum tercapai): " + who);
        return r;
    }

    r.ok = true;
    r.action = "sudah_pulang";
    r.message = "Sudah absen masuk pukul " + existing->check_in + " dan pulang pukul " + existing->check_out + ".";
    r.has_attendance = true;
    r.attendance = *existing;
    logScan("INFO", "SCAN • Sudah lengkap hari ini: " + who);
    return r;
}

DashboardData App::dashboard(const std::string& date_in) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    DashboardData d;
    std::string date = util::validDate(date_in) ? date_in : util::todayDate();
    d.date = date;
    auto persons = storage_->allPersons();
    auto att = storage_->allAttendance();

    std::map<std::string, int> classTotals;
    for (const auto& p : persons) {
        if (p.type == "siswa") {
            ++d.total_siswa;
            if (p.status == "Aktif") {
                ++d.total_active;
                classTotals[p.kelas.empty() ? "Tanpa Kelas" : p.kelas]++;
            }
        } else if (p.type == "guru") {
            ++d.total_guru;
            if (p.status == "Aktif") ++d.total_active;
        }
    }

    std::map<std::string, ClassStat> classMap;
    for (const auto& kv : classTotals) {
        ClassStat cs;
        cs.name = kv.first;
        cs.total = kv.second;
        classMap[kv.first] = cs;
    }
    TypeStat tsSiswa, tsGuru;
    tsSiswa.type = "siswa";
    tsGuru.type = "guru";
    for (const auto& p : persons) {
        if (p.status != "Aktif") continue;
        if (p.type == "siswa") tsSiswa.total++;
        else tsGuru.total++;
    }

    std::map<int, bool> hasToday;
    std::vector<Attendance> todayRecords;
    std::map<std::string, DayStat> dayMap;
    for (int i = 6; i >= 0; --i) {
        std::string dt = util::addDays(date, -i);
        DayStat ds;
        ds.date = dt;
        ds.label = util::dayNameIndo(dt) + " " + dt.substr(8, 2);
        dayMap[dt] = ds;
    }
    for (const auto& a : att) {
        auto dit = dayMap.find(a.date);
        if (dit != dayMap.end()) {
            DayStat& ds = dit->second;
            if (a.status == "Hadir") ds.hadir++;
            else if (a.status == "Terlambat") ds.terlambat++;
            else if (a.status == "Izin") ds.izin++;
            else if (a.status == "Sakit") ds.sakit++;
            else if (a.status == "Alpa") ds.alpa++;
            ds.total++;
        }
        if (a.date != date) continue;
        todayRecords.push_back(a);
        hasToday[a.person_id] = true;
        if (a.status == "Hadir") d.hadir++;
        else if (a.status == "Terlambat") d.terlambat++;
        else if (a.status == "Izin") d.izin++;
        else if (a.status == "Sakit") d.sakit++;
        else if (a.status == "Alpa") d.alpa++;
        ++d.total_records;
        if (a.person_type == "siswa") {
            std::string g = a.person_group.empty() ? "Tanpa Kelas" : a.person_group;
            auto& cs = classMap[g];
            cs.name = g;
            if (a.status == "Hadir") cs.hadir++;
            else if (a.status == "Terlambat") cs.terlambat++;
            else if (a.status == "Izin") cs.izin++;
            else if (a.status == "Sakit") cs.sakit++;
            else if (a.status == "Alpa") cs.alpa++;
        }
        TypeStat& ts = a.person_type == "siswa" ? tsSiswa : tsGuru;
        if (a.status == "Hadir") ts.hadir++;
        else if (a.status == "Terlambat") ts.terlambat++;
        else if (a.status == "Izin") ts.izin++;
        else if (a.status == "Sakit") ts.sakit++;
        else if (a.status == "Alpa") ts.alpa++;
    }
    d.belum = std::max(0, d.total_active - d.total_records);
    d.attendance_rate = d.total_active > 0 ? std::round((d.hadir + d.terlambat) * 1000.0 / d.total_active) / 10.0 : 0.0;

    for (auto& kv : dayMap) {
        DayStat& ds = kv.second;
        ds.rate = d.total_active > 0 ? std::min(100.0, std::round((ds.hadir + ds.terlambat) * 1000.0 / d.total_active) / 10.0) : 0.0;
        d.trend.push_back(ds);
    }

    std::sort(todayRecords.begin(), todayRecords.end(), [](const Attendance& a, const Attendance& b) {
        std::string ta = std::max(a.check_in, a.check_out);
        std::string tb = std::max(b.check_in, b.check_out);
        if (ta != tb) return ta > tb;
        return a.id > b.id;
    });
    if (todayRecords.size() > 8) todayRecords.resize(8);
    d.recent = todayRecords;

    for (const auto& p : persons) {
        if (p.status != "Aktif") continue;
        if (hasToday.count(p.id)) continue;
        d.pending.push_back(p);
    }
    std::sort(d.pending.begin(), d.pending.end(), [](const Person& a, const Person& b) {
        if (a.type != b.type) return a.type == "siswa";
        return a.name < b.name;
    });
    if (d.pending.size() > 8) d.pending.resize(8);

    for (auto& kv : classMap) {
        ClassStat& cs = kv.second;
        int recorded = cs.hadir + cs.terlambat + cs.izin + cs.sakit + cs.alpa;
        cs.belum = std::max(0, cs.total - recorded);
        cs.rate = cs.total > 0 ? std::round((cs.hadir + cs.terlambat) * 1000.0 / cs.total) / 10.0 : 0.0;
        d.by_class.push_back(cs);
    }
    std::sort(d.by_class.begin(), d.by_class.end(), [](const ClassStat& a, const ClassStat& b) { return a.name < b.name; });

    tsSiswa.belum = std::max(0, tsSiswa.total - (tsSiswa.hadir + tsSiswa.terlambat + tsSiswa.izin + tsSiswa.sakit + tsSiswa.alpa));
    tsGuru.belum = std::max(0, tsGuru.total - (tsGuru.hadir + tsGuru.terlambat + tsGuru.izin + tsGuru.sakit + tsGuru.alpa));
    tsSiswa.rate = tsSiswa.total > 0 ? std::round((tsSiswa.hadir + tsSiswa.terlambat) * 1000.0 / tsSiswa.total) / 10.0 : 0.0;
    tsGuru.rate = tsGuru.total > 0 ? std::round((tsGuru.hadir + tsGuru.terlambat) * 1000.0 / tsGuru.total) / 10.0 : 0.0;
    d.by_type = {tsSiswa, tsGuru};
    return d;
}

ReportData App::report(const std::string& from_in, const std::string& to_in) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    ReportData r;
    std::string from = util::validDate(from_in) ? from_in : util::todayDate();
    std::string to = util::validDate(to_in) ? to_in : util::todayDate();
    if (from > to) std::swap(from, to);
    int days = util::daysBetween(from, to) + 1;
    if (days > 366) {
        from = util::addDays(to, -365);
        days = 366;
    }
    r.date_from = from;
    r.date_to = to;
    r.days = days;

    auto persons = storage_->allPersons();
    auto att = storage_->allAttendance();
    std::map<int, Person> personMap;
    std::map<std::string, int> classTotals;
    for (const auto& p : persons) {
        personMap[p.id] = p;
        if (p.type == "siswa") {
            ++r.total_siswa;
            if (p.status == "Aktif") {
                ++r.total_active;
                classTotals[p.kelas.empty() ? "Tanpa Kelas" : p.kelas]++;
            }
        } else if (p.type == "guru") {
            ++r.total_guru;
            if (p.status == "Aktif") ++r.total_active;
        }
    }

    std::map<std::string, DayStat> dayMap;
    for (int i = 0; i < days; ++i) {
        std::string dt = util::addDays(from, i);
        DayStat ds;
        ds.date = dt;
        ds.label = util::dayNameIndo(dt) + " " + dt.substr(8, 2);
        dayMap[dt] = ds;
    }
    std::map<std::string, ClassStat> classMap;
    for (const auto& kv : classTotals) {
        ClassStat cs;
        cs.name = kv.first;
        cs.total = kv.second;
        classMap[kv.first] = cs;
    }
    TypeStat tsSiswa, tsGuru;
    tsSiswa.type = "siswa";
    tsGuru.type = "guru";
    for (const auto& p : persons) {
        if (p.status != "Aktif") continue;
        if (p.type == "siswa") tsSiswa.total++;
        else tsGuru.total++;
    }
    std::map<int, int> presentCount, lateCount;

    for (const auto& a : att) {
        if (a.date < from || a.date > to) continue;
        ++r.total_records;
        if (a.status == "Hadir") r.hadir++;
        else if (a.status == "Terlambat") r.terlambat++;
        else if (a.status == "Izin") r.izin++;
        else if (a.status == "Sakit") r.sakit++;
        else if (a.status == "Alpa") r.alpa++;
        auto dit = dayMap.find(a.date);
        if (dit != dayMap.end()) {
            DayStat& ds = dit->second;
            if (a.status == "Hadir") ds.hadir++;
            else if (a.status == "Terlambat") ds.terlambat++;
            else if (a.status == "Izin") ds.izin++;
            else if (a.status == "Sakit") ds.sakit++;
            else if (a.status == "Alpa") ds.alpa++;
            ds.total++;
        }
        if (a.person_type == "siswa") {
            std::string g = a.person_group.empty() ? "Tanpa Kelas" : a.person_group;
            auto& cs = classMap[g];
            cs.name = g;
            if (a.status == "Hadir") cs.hadir++;
            else if (a.status == "Terlambat") cs.terlambat++;
            else if (a.status == "Izin") cs.izin++;
            else if (a.status == "Sakit") cs.sakit++;
            else if (a.status == "Alpa") cs.alpa++;
            if (a.status == "Hadir") presentCount[a.person_id]++;
            if (a.status == "Terlambat") lateCount[a.person_id]++;
        }
        TypeStat& ts = a.person_type == "siswa" ? tsSiswa : tsGuru;
        if (a.status == "Hadir") ts.hadir++;
        else if (a.status == "Terlambat") ts.terlambat++;
        else if (a.status == "Izin") ts.izin++;
        else if (a.status == "Sakit") ts.sakit++;
        else if (a.status == "Alpa") ts.alpa++;
    }
    r.attendance_rate = r.total_records > 0 ? std::round((r.hadir + r.terlambat) * 1000.0 / r.total_records) / 10.0 : 0.0;
    for (auto& kv : dayMap) {
        DayStat& ds = kv.second;
        ds.rate = ds.total > 0 ? std::round((ds.hadir + ds.terlambat) * 1000.0 / ds.total) / 10.0 : 0.0;
        r.daily.push_back(ds);
    }
    for (auto& kv : classMap) {
        ClassStat& cs = kv.second;
        int rec = cs.hadir + cs.terlambat + cs.izin + cs.sakit + cs.alpa;
        cs.rate = rec > 0 ? std::round((cs.hadir + cs.terlambat) * 1000.0 / rec) / 10.0 : 0.0;
        r.by_class.push_back(cs);
    }
    std::sort(r.by_class.begin(), r.by_class.end(), [](const ClassStat& a, const ClassStat& b) { return a.name < b.name; });
    tsSiswa.rate = (tsSiswa.hadir + tsSiswa.terlambat + tsSiswa.izin + tsSiswa.sakit + tsSiswa.alpa) > 0
                       ? std::round((tsSiswa.hadir + tsSiswa.terlambat) * 1000.0 / (tsSiswa.hadir + tsSiswa.terlambat + tsSiswa.izin + tsSiswa.sakit + tsSiswa.alpa)) / 10.0 : 0.0;
    tsGuru.rate = (tsGuru.hadir + tsGuru.terlambat + tsGuru.izin + tsGuru.sakit + tsGuru.alpa) > 0
                      ? std::round((tsGuru.hadir + tsGuru.terlambat) * 1000.0 / (tsGuru.hadir + tsGuru.terlambat + tsGuru.izin + tsGuru.sakit + tsGuru.alpa)) / 10.0 : 0.0;
    r.by_type = {tsSiswa, tsGuru};

    auto buildTop = [&](const std::map<int, int>& counts) {
        std::vector<std::pair<Person, int>> v;
        for (const auto& kv : counts) {
            auto it = personMap.find(kv.first);
            if (it != personMap.end() && it->second.type == "siswa" && kv.second > 0) v.push_back({it->second, kv.second});
        }
        std::sort(v.begin(), v.end(), [](const auto& a, const auto& b) {
            if (a.second != b.second) return a.second > b.second;
            return a.first.name < b.first.name;
        });
        if (v.size() > 5) v.resize(5);
        return v;
    };
    r.top_present = buildTop(presentCount);
    r.top_late = buildTop(lateCount);
    return r;
}

CaptureData App::captureOverview() {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    CaptureData c;
    std::string today = util::todayDate();
    c.date = today;
    auto persons = storage_->allPersons();
    auto att = storage_->allAttendance();
    std::map<int, Attendance> todayMap;
    for (const auto& a : att) {
        if (a.date != today) continue;
        todayMap[a.person_id] = a;
        if (a.status == "Hadir") c.hadir++;
        else if (a.status == "Terlambat") c.terlambat++;
        else if (a.status == "Izin") c.izin++;
        else if (a.status == "Sakit") c.sakit++;
        else if (a.status == "Alpa") c.alpa++;
        ++c.total_records;
        c.recent.push_back(a);
    }
    for (const auto& p : persons) {
        if (p.type == "siswa") ++c.total_siswa;
        else ++c.total_guru;
        if (p.status != "Aktif") continue;
        ++c.total_active;
        RosterItem ri;
        ri.person = p;
        auto it = todayMap.find(p.id);
        if (it != todayMap.end()) {
            ri.has_attendance = true;
            ri.today = it->second;
        }
        c.roster.push_back(ri);
    }
    c.belum = std::max(0, c.total_active - c.total_records);
    std::sort(c.recent.begin(), c.recent.end(), [](const Attendance& a, const Attendance& b) {
        std::string ta = std::max(a.check_in, a.check_out);
        std::string tb = std::max(b.check_in, b.check_out);
        if (ta != tb) return ta > tb;
        return a.id > b.id;
    });
    if (c.recent.size() > 40) c.recent.resize(40);
    std::sort(c.roster.begin(), c.roster.end(), [](const RosterItem& a, const RosterItem& b) {
        if (a.person.type != b.person.type) return a.person.type == "siswa";
        return a.person.name < b.person.name;
    });
    return c;
}

std::string App::importPhoto(const std::string& source_path, std::string& err) {
    err.clear();
    std::string ext = util::lowerExt(source_path);
    if (ext != ".jpg" && ext != ".jpeg" && ext != ".png" && ext != ".bmp") {
        err = "Format foto harus JPG, PNG, atau BMP";
        return "";
    }
    std::error_code ec;
    auto sz = fs::file_size(source_path, ec);
    if (ec) { err = "File foto tidak ditemukan"; return ""; }
    if (sz > 5 * 1024 * 1024) { err = "Ukuran foto maksimal 5 MB"; return ""; }
    std::string bytes;
    if (!util::readFile(source_path, bytes) || bytes.size() < 4) { err = "Gagal membaca file foto"; return ""; }
    unsigned char b0 = static_cast<unsigned char>(bytes[0]), b1 = static_cast<unsigned char>(bytes[1]);
    bool okMagic = (b0 == 0xFF && b1 == 0xD8) || (b0 == 0x89 && b1 == 0x50) || (b0 == 0x42 && b1 == 0x4D);
    if (!okMagic) { err = "File bukan gambar JPG/PNG/BMP yang valid"; return ""; }
    std::string name = util::randomHex(8) + ext;
    std::string rel = "photos/" + name;
    std::string dest = uploads_dir_ + "/" + rel;
    util::ensureDir(uploads_dir_ + "/photos");
    fs::copy_file(source_path, dest, fs::copy_options::overwrite_existing, ec);
    if (ec) { err = "Gagal menyalin foto: " + ec.message(); return ""; }
    logger_.ok("Foto profil diunggah: " + name);
    return rel;
}

void App::deletePhoto(const std::string& rel_path) {
    if (!util::startsWith(rel_path, "photos/")) return;
    std::error_code ec;
    fs::remove(uploads_dir_ + "/" + rel_path, ec);
}

bool App::importPersons(const std::string& type, const std::string& file_path, ImportResult& result, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    result = ImportResult{};
    std::string ext = util::lowerExt(file_path);
    std::vector<std::vector<std::string>> rows;
    if (ext == ".xlsx" || ext == ".xlsm") {
        std::vector<XlsxSheet> sheets;
        std::string e;
        if (!readXlsxFile(file_path, sheets, e)) { err = e; return false; }
        const XlsxSheet* chosen = nullptr;
        for (const auto& s : sheets) {
            if (util::toLower(util::trim(s.name)) == type) { chosen = &s; break; }
        }
        if (!chosen && !sheets.empty()) chosen = &sheets[0];
        if (!chosen) { err = "Workbook tidak memiliki sheet data"; return false; }
        rows = chosen->rows;
    } else if (ext == ".csv" || ext == ".txt") {
        std::string text;
        if (!util::readFile(file_path, text)) { err = "File tidak dapat dibaca"; return false; }
        char delim = ',';
        size_t lineEnd = text.find_first_of("\r\n");
        std::string firstLine = text.substr(0, lineEnd == std::string::npos ? text.size() : lineEnd);
        size_t cComma = std::count(firstLine.begin(), firstLine.end(), ',');
        size_t cSemi = std::count(firstLine.begin(), firstLine.end(), ';');
        size_t cTab = std::count(firstLine.begin(), firstLine.end(), '\t');
        if (cSemi > cComma && cSemi >= cTab) delim = ';';
        else if (cTab > cComma && cTab > cSemi) delim = '\t';
        rows = util::csvParse(text, delim);
    } else {
        err = "Format file harus .xlsx atau .csv";
        return false;
    }
    std::vector<Person> parsed;
    std::vector<std::string> errors;
    if (!workbook::parseImportRows(rows, type, parsed, errors)) {
        result.errors = errors;
        err = errors.empty() ? "Tidak ada data yang dapat diimpor" : errors.front();
        logger_.warn("Import " + typeLabel(type) + " gagal: " + err);
        return false;
    }
    for (auto& p : parsed) {
        std::string e;
        if (storage_->addPerson(p, e)) {
            ++result.imported;
        } else {
            ++result.skipped;
            if (result.errors.size() < 30) result.errors.push_back(p.name + " (" + p.uid + "): " + e);
        }
    }
    result.errors.insert(result.errors.begin(), errors.begin(), errors.end());
    if (result.imported > 0) bumpVersion();
    logger_.ok("Import " + typeLabel(type) + ": " + std::to_string(result.imported) + " berhasil, " + std::to_string(result.skipped) + " dilewati");
    if (result.imported == 0) {
        err = "Tidak ada data yang berhasil diimpor";
        return false;
    }
    return true;
}

bool App::exportPersons(const std::string& type, const std::string& file_path, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    auto persons = storage_->allPersons();
    auto rows = workbook::personRows(persons, type);
    std::string ext = util::lowerExt(file_path);
    bool ok = false;
    if (ext == ".csv") {
        ok = util::writeFile(file_path, csvFromRows(rows));
        if (!ok) err = "Gagal menulis file CSV";
    } else {
        std::vector<XlsxSheet> sheets = {{type == "siswa" ? "Siswa" : "Guru", rows}};
        ok = writeXlsxFile(file_path, sheets, err);
    }
    if (ok) logger_.ok("Export data " + typeLabel(type) + " ke " + util::baseName(file_path));
    else logger_.error("Export data " + typeLabel(type) + " gagal: " + err);
    return ok;
}

bool App::exportAttendance(const AttendanceFilter& filter, const std::string& file_path, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    AttendanceFilter f = filter;
    f.page = 1;
    f.limit = 100000;
    auto paged = storage_->listAttendance(f);
    auto rows = workbook::attendanceRows(paged.items);
    std::string ext = util::lowerExt(file_path);
    bool ok = false;
    if (ext == ".csv") {
        ok = util::writeFile(file_path, csvFromRows(rows));
        if (!ok) err = "Gagal menulis file CSV";
    } else {
        AttendanceSummary s;
        for (const auto& a : paged.items) {
            if (a.status == "Hadir") s.hadir++;
            else if (a.status == "Terlambat") s.terlambat++;
            else if (a.status == "Izin") s.izin++;
            else if (a.status == "Sakit") s.sakit++;
            else if (a.status == "Alpa") s.alpa++;
            ++s.total;
        }
        std::vector<std::vector<std::string>> info;
        info.push_back({"Kunci", "Nilai"});
        info.push_back({"Sekolah", config_.school_name});
        info.push_back({"Tahun Ajaran", config_.academic_year + " • " + config_.semester});
        info.push_back({"Periode", (filter.date_from.empty() ? "Awal" : filter.date_from) + " s/d " + (filter.date_to.empty() ? "Sekarang" : filter.date_to)});
        info.push_back({"Total Data", std::to_string(s.total)});
        info.push_back({"Hadir", std::to_string(s.hadir)});
        info.push_back({"Terlambat", std::to_string(s.terlambat)});
        info.push_back({"Izin", std::to_string(s.izin)});
        info.push_back({"Sakit", std::to_string(s.sakit)});
        info.push_back({"Alpa", std::to_string(s.alpa)});
        info.push_back({"Diekspor", util::nowDateTime()});
        std::vector<XlsxSheet> sheets = {{"Rekap Absensi", rows}, {"Ringkasan", info}};
        ok = writeXlsxFile(file_path, sheets, err);
    }
    if (ok) logger_.ok("Export rekap absensi (" + std::to_string(paged.items.size()) + " data) ke " + util::baseName(file_path));
    else logger_.error("Export rekap absensi gagal: " + err);
    return ok;
}

bool App::exportTemplate(const std::string& type, const std::string& file_path, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    std::vector<Person> empty;
    auto rows = workbook::personRows(empty, type);
    std::vector<std::vector<std::string>> guide;
    guide.push_back({"Petunjuk Import " + typeLabel(type)});
    guide.push_back({"1", "Isi data mulai baris ke-2 pada sheet " + std::string(type == "siswa" ? "Siswa" : "Guru") + ". Jangan mengubah baris header."});
    guide.push_back({"2", "Kolom wajib: UID RFID dan Nama Lengkap. NIS/NIP jika kosong akan memakai UID."});
    guide.push_back({"3", "Jenis Kelamin: L atau P. Status: Aktif atau Nonaktif."});
    guide.push_back({"4", "Untuk siswa isi kolom Kelas. Untuk guru isi kolom Mapel."});
    guide.push_back({"5", "Simpan sebagai .xlsx lalu gunakan tombol Import di aplikasi."});
    std::vector<XlsxSheet> sheets = {{type == "siswa" ? "Siswa" : "Guru", rows}, {"Petunjuk", guide}};
    bool ok = writeXlsxFile(file_path, sheets, err);
    if (ok) logger_.ok("Template import " + typeLabel(type) + " disimpan: " + util::baseName(file_path));
    return ok;
}

bool App::exportBackup(const std::string& file_path, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    auto persons = storage_->allPersons();
    auto att = storage_->allAttendance();
    int ns = 0, ng = 0;
    for (const auto& p : persons) (p.type == "siswa" ? ns : ng)++;
    std::vector<std::pair<std::string, std::string>> info = {
        {"Aplikasi", "AbsenRFID v" + version()},
        {"Sekolah", config_.school_name},
        {"Tahun Ajaran", config_.academic_year + " • " + config_.semester},
        {"Diekspor", util::nowDateTime()},
        {"Database Aktif", storage_->kind()},
        {"Jumlah Siswa", std::to_string(ns)},
        {"Jumlah Guru", std::to_string(ng)},
        {"Jumlah Absensi", std::to_string(att.size())},
    };
    auto sheets = workbook::buildBackupSheets(persons, att, info);
    std::vector<std::vector<std::string>> adminRows;
    adminRows.push_back({"Kunci", "Nilai"});
    adminRows.push_back({"Username", config_.admin_user});
    adminRows.push_back({"Password Hash (PBKDF2-HMAC-SHA256)", config_.admin_hash});
    adminRows.push_back({"Salt", config_.admin_salt});
    adminRows.push_back({"Iterations", std::to_string(config_.admin_iterations)});
    adminRows.push_back({"Catatan", "Login admin (hash PBKDF2). Ubah lewat Pengaturan > Akun."});
    sheets.push_back({"Admin", adminRows});
    bool ok = writeXlsxFile(file_path, sheets, err);
    if (ok) logger_.ok("Backup data disimpan: " + util::baseName(file_path));
    else logger_.error("Backup gagal: " + err);
    return ok;
}

bool App::restoreBackup(const std::string& file_path, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    std::vector<XlsxSheet> sheets;
    std::string e;
    if (!readXlsxFile(file_path, sheets, e)) { err = e; logger_.error("Restore gagal: " + err); return false; }
    std::vector<Person> persons;
    std::vector<Attendance> att;
    std::vector<std::string> errors;
    if (!workbook::parseDataSheets(sheets, persons, att, errors, true)) {
        std::string msg = "Backup tidak valid";
        if (!errors.empty()) {
            msg += ": " + errors.front();
            if (errors.size() > 1) msg += " (+" + std::to_string(errors.size() - 1) + " kesalahan lain)";
        }
        err = msg;
        logger_.error("Restore gagal: " + err);
        return false;
    }
    if (!storage_->replaceAll(persons, att, e)) {
        err = "Gagal memulihkan data: " + e;
        logger_.error(err);
        return false;
    }
    std::string au, as, ah;
    int ai = 0;
    if (parseAdminSheet(sheets, au, as, ah, ai)) {
        config_.admin_user = au;
        config_.admin_salt = as;
        config_.admin_hash = ah;
        config_.admin_iterations = ai;
        saveConfig();
        storage_->writeAdmin(config_.admin_user, config_.admin_salt, config_.admin_hash, config_.admin_iterations);
        logger_.ok("Akun admin dipulihkan dari sheet Admin backup");
    }
    bumpVersion();
    logger_.ok("Backup dipulihkan: " + std::to_string(persons.size()) + " pengguna, " + std::to_string(att.size()) + " absensi");
    return true;
}

bool App::resetAttendance(std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    if (!storage_->clearAttendance(err)) {
        logger_.error("Reset absensi gagal: " + err);
        return false;
    }
    bumpVersion();
    logger_.ok("Semua data absensi dihapus");
    return true;
}

bool App::resetDemo(std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    if (!storage_->clearAll(err)) {
        logger_.error("Reset data demo gagal: " + err);
        return false;
    }
    if (!storage_->seedDemo(err)) {
        logger_.error("Reset data demo gagal: " + err);
        return false;
    }
    bumpVersion();
    logger_.ok("Data direset ke data demo awal");
    return true;
}

void App::clearLogs() {
    logger_.clear();
    logger_.ok("Log dibersihkan");
}
