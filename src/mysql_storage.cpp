#include "mysql_storage.hpp"

#include "util.hpp"

#include <mysql.h>

#include <algorithm>
#include <cctype>
#include <map>
#include <set>

namespace {

MYSQL* H(void* p) { return static_cast<MYSQL*>(p); }

bool validDbName(const std::string& s) {
    if (s.empty() || s.size() > 64) return false;
    for (unsigned char c : s) {
        if (!std::isalnum(c) && c != '_') return false;
    }
    return true;
}

std::string colStr(MYSQL_ROW row, unsigned long* lengths, int i) {
    if (!row || !row[i]) return "";
    return std::string(row[i], lengths ? lengths[i] : std::char_traits<char>::length(row[i]));
}

std::string sqlTimeOrNull(const std::string& t) {
    if (t.empty()) return "NULL";
    return "'" + t + "'";
}

Person rowToPerson(MYSQL_ROW row, unsigned long* lengths) {
    Person p;
    p.id = util::parseInt(colStr(row, lengths, 0));
    p.type = colStr(row, lengths, 1);
    p.uid = colStr(row, lengths, 2);
    p.code = colStr(row, lengths, 3);
    p.name = colStr(row, lengths, 4);
    p.gender = colStr(row, lengths, 5);
    p.kelas = colStr(row, lengths, 6);
    p.mapel = colStr(row, lengths, 7);
    p.phone = colStr(row, lengths, 8);
    p.status = colStr(row, lengths, 9);
    p.photo = colStr(row, lengths, 10);
    p.created_at = colStr(row, lengths, 11);
    return p;
}

Attendance rowToAttendance(MYSQL_ROW row, unsigned long* lengths) {
    Attendance a;
    a.id = util::parseInt(colStr(row, lengths, 0));
    a.person_type = colStr(row, lengths, 1);
    a.person_id = util::parseInt(colStr(row, lengths, 2));
    a.uid = colStr(row, lengths, 3);
    a.person_name = colStr(row, lengths, 4);
    a.person_group = colStr(row, lengths, 5);
    a.date = colStr(row, lengths, 6);
    a.check_in = colStr(row, lengths, 7);
    a.check_out = colStr(row, lengths, 8);
    a.status = colStr(row, lengths, 9);
    a.note = colStr(row, lengths, 10);
    a.capture = colStr(row, lengths, 11);
    a.created_at = colStr(row, lengths, 12);
    return a;
}

const char* PERSON_COLS = "id, type, uid, code, name, gender, kelas, mapel, phone, status, photo, created_at";
const char* ATT_COLS = "id, person_type, person_id, uid, person_name, person_group, date, check_in, check_out, status, note, capture, created_at";

}  // namespace

MySqlStorage::MySqlStorage(MySqlConfig cfg) : cfg_(std::move(cfg)) {}

MySqlStorage::~MySqlStorage() {
    close();
}

void MySqlStorage::close() {
    if (conn_) {
        mysql_close(H(conn_));
        conn_ = nullptr;
    }
}

std::string MySqlStorage::info() const {
    return "MySQL " + server_version_ + " • " + cfg_.database + " @ " + cfg_.host + ":" + std::to_string(cfg_.port);
}

bool MySqlStorage::connect(bool create_db, std::string& err) {
    close();
    MYSQL* c = mysql_init(nullptr);
    if (!c) {
        err = "mysql_init gagal";
        return false;
    }
    mysql_options(c, MYSQL_SET_CHARSET_NAME, "utf8mb4");
    unsigned int timeout = 5;
    mysql_options(c, MYSQL_OPT_CONNECT_TIMEOUT, &timeout);
    if (create_db) {
        if (!validDbName(cfg_.database)) {
            err = "Nama database hanya boleh berisi huruf, angka, dan underscore";
            mysql_close(c);
            return false;
        }
        if (!mysql_real_connect(c, cfg_.host.c_str(), cfg_.user.c_str(), cfg_.password.c_str(), nullptr, cfg_.port, nullptr, 0)) {
            err = std::string("Tidak dapat terhubung ke MySQL: ") + mysql_error(c);
            mysql_close(c);
            return false;
        }
        std::string sql = "CREATE DATABASE IF NOT EXISTS `" + cfg_.database + "` CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci";
        if (mysql_query(c, sql.c_str())) {
            err = std::string("Gagal membuat database: ") + mysql_error(c);
            mysql_close(c);
            return false;
        }
        if (mysql_select_db(c, cfg_.database.c_str())) {
            err = std::string("Gagal memilih database: ") + mysql_error(c);
            mysql_close(c);
            return false;
        }
    } else {
        if (!mysql_real_connect(c, cfg_.host.c_str(), cfg_.user.c_str(), cfg_.password.c_str(), cfg_.database.c_str(), cfg_.port, nullptr, 0)) {
            err = std::string("Tidak dapat terhubung ke MySQL: ") + mysql_error(c);
            mysql_close(c);
            return false;
        }
    }
    mysql_set_character_set(c, "utf8mb4");
    conn_ = c;
    server_version_ = mysql_get_server_info(c);
    return true;
}

bool MySqlStorage::exec(const std::string& sql, std::string& err) {
    if (!conn_) {
        err = "Koneksi MySQL tidak tersedia";
        return false;
    }
    if (mysql_query(H(conn_), sql.c_str())) {
        err = mysql_error(H(conn_));
        return false;
    }
    return true;
}

void* MySqlStorage::query(const std::string& sql, std::string& err) {
    if (!conn_) {
        err = "Koneksi MySQL tidak tersedia";
        return nullptr;
    }
    if (mysql_query(H(conn_), sql.c_str())) {
        err = mysql_error(H(conn_));
        return nullptr;
    }
    MYSQL_RES* res = mysql_store_result(H(conn_));
    if (!res && mysql_field_count(H(conn_)) != 0) {
        err = mysql_error(H(conn_));
        return nullptr;
    }
    return res;
}

std::string MySqlStorage::esc(const std::string& s) {
    if (!conn_) return s;
    std::string out(s.size() * 2 + 1, '\0');
    unsigned long len = mysql_real_escape_string(H(conn_), out.data(), s.data(), static_cast<unsigned long>(s.size()));
    out.resize(len);
    return out;
}

bool MySqlStorage::ensureSchema(std::string& err) {
    const char* personsSql = R"SQL(
CREATE TABLE IF NOT EXISTS persons (
  id INT AUTO_INCREMENT PRIMARY KEY,
  type ENUM('siswa','guru') NOT NULL,
  uid VARCHAR(64) NOT NULL,
  code VARCHAR(64) NOT NULL,
  name VARCHAR(160) NOT NULL,
  gender ENUM('L','P') NOT NULL DEFAULT 'L',
  kelas VARCHAR(80) NOT NULL DEFAULT '',
  mapel VARCHAR(120) NOT NULL DEFAULT '',
  phone VARCHAR(40) NOT NULL DEFAULT '',
  status ENUM('Aktif','Nonaktif') NOT NULL DEFAULT 'Aktif',
  photo VARCHAR(255) NOT NULL DEFAULT '',
  created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
  UNIQUE KEY uq_person_uid (uid),
  UNIQUE KEY uq_person_code (type, code),
  KEY idx_person_type (type)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci
)SQL";
    const char* attSql = R"SQL(
CREATE TABLE IF NOT EXISTS attendance (
  id INT AUTO_INCREMENT PRIMARY KEY,
  person_type ENUM('siswa','guru') NOT NULL,
  person_id INT NOT NULL,
  uid VARCHAR(64) NOT NULL DEFAULT '',
  person_name VARCHAR(160) NOT NULL,
  person_group VARCHAR(120) NOT NULL DEFAULT '',
  date DATE NOT NULL,
  check_in TIME NULL,
  check_out TIME NULL,
  status ENUM('Hadir','Terlambat','Izin','Sakit','Alpa') NOT NULL DEFAULT 'Hadir',
  note VARCHAR(255) NOT NULL DEFAULT '',
  capture VARCHAR(255) NOT NULL DEFAULT '',
  created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
  UNIQUE KEY uq_att_person_date (person_id, person_type, date),
  KEY idx_att_date (date),
  KEY idx_att_uid (uid),
  KEY idx_att_type (person_type)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci
)SQL";
    if (!exec(personsSql, err)) return false;
    if (!exec(attSql, err)) return false;
    return true;
}

bool MySqlStorage::ensureConnected(std::string& err) {
    if (conn_ && mysql_ping(H(conn_)) == 0) return true;
    close();
    if (!connect(true, err)) return false;
    return ensureSchema(err);
}

bool MySqlStorage::init(std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    if (!connect(true, err)) return false;
    return ensureSchema(err);
}

std::vector<Person> MySqlStorage::allPersons() {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    std::vector<Person> out;
    std::string err;
    if (!ensureConnected(err)) return out;
    std::string sql = std::string("SELECT ") + PERSON_COLS + " FROM persons ORDER BY CASE WHEN type='siswa' THEN 0 ELSE 1 END, kelas, mapel, name";
    MYSQL_RES* res = static_cast<MYSQL_RES*>(query(sql, err));
    if (!res) return out;
    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res))) out.push_back(rowToPerson(row, mysql_fetch_lengths(res)));
    mysql_free_result(res);
    return out;
}

Paged<Person> MySqlStorage::listPersons(const PersonFilter& f) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    Paged<Person> out;
    std::string err;
    if (!ensureConnected(err)) return out;
    std::string where = " WHERE 1=1";
    if (!f.type.empty()) where += " AND type='" + esc(f.type) + "'";
    if (!f.status.empty()) where += " AND status='" + esc(f.status) + "'";
    if (!f.kelas.empty()) where += " AND kelas='" + esc(f.kelas) + "'";
    std::string search = util::trim(f.search);
    if (!search.empty()) {
        std::string s = esc(search);
        where += " AND (name LIKE '%" + s + "%' OR code LIKE '%" + s + "%' OR uid LIKE '%" + s + "%' OR kelas LIKE '%" + s + "%' OR mapel LIKE '%" + s + "%' OR phone LIKE '%" + s + "%')";
    }
    MYSQL_RES* countRes = static_cast<MYSQL_RES*>(query("SELECT COUNT(*) FROM persons" + where, err));
    if (!countRes) return out;
    MYSQL_ROW crow = mysql_fetch_row(countRes);
    out.total = crow ? util::parseInt(crow[0]) : 0;
    mysql_free_result(countRes);

    int page = std::max(1, f.page);
    int limit = std::clamp(f.limit, 1, 500);
    int offset = (page - 1) * limit;
    std::string sql = std::string("SELECT ") + PERSON_COLS + " FROM persons" + where +
                      " ORDER BY CASE WHEN type='siswa' THEN 0 ELSE 1 END, kelas, mapel, name LIMIT " + std::to_string(offset) + ", " + std::to_string(limit);
    MYSQL_RES* res = static_cast<MYSQL_RES*>(query(sql, err));
    if (!res) return out;
    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res))) out.items.push_back(rowToPerson(row, mysql_fetch_lengths(res)));
    mysql_free_result(res);
    return out;
}

std::optional<Person> MySqlStorage::getPerson(int id) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    std::string err;
    if (!ensureConnected(err)) return std::nullopt;
    std::string sql = std::string("SELECT ") + PERSON_COLS + " FROM persons WHERE id=" + std::to_string(id) + " LIMIT 1";
    MYSQL_RES* res = static_cast<MYSQL_RES*>(query(sql, err));
    if (!res) return std::nullopt;
    std::optional<Person> out;
    MYSQL_ROW row = mysql_fetch_row(res);
    if (row) out = rowToPerson(row, mysql_fetch_lengths(res));
    mysql_free_result(res);
    return out;
}

std::optional<Person> MySqlStorage::findPersonByUid(const std::string& uid) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    std::string err;
    if (!ensureConnected(err)) return std::nullopt;
    std::string u = esc(util::normalizeUid(uid));
    std::string sql = std::string("SELECT ") + PERSON_COLS + " FROM persons WHERE uid='" + u + "' LIMIT 1";
    MYSQL_RES* res = static_cast<MYSQL_RES*>(query(sql, err));
    if (!res) return std::nullopt;
    std::optional<Person> out;
    MYSQL_ROW row = mysql_fetch_row(res);
    if (row) out = rowToPerson(row, mysql_fetch_lengths(res));
    mysql_free_result(res);
    return out;
}

bool MySqlStorage::insertPersonRaw(const Person& p, int* new_id, std::string& err) {
    bool withId = p.id > 0;
    std::string sql = "INSERT INTO persons (";
    if (withId) sql += "id, ";
    sql += "type, uid, code, name, gender, kelas, mapel, phone, status, photo, created_at) VALUES (";
    if (withId) sql += std::to_string(p.id) + ", ";
    sql += "'" + esc(p.type) + "', '" + esc(p.uid) + "', '" + esc(p.code) + "', '" + esc(p.name) + "', '" + esc(p.gender) + "', '" +
           esc(p.kelas) + "', '" + esc(p.mapel) + "', '" + esc(p.phone) + "', '" + esc(p.status) + "', '" + esc(p.photo) + "', '" +
           esc(p.created_at.empty() ? util::nowDateTime() : p.created_at) + "')";
    if (!exec(sql, err)) return false;
    if (new_id) *new_id = static_cast<int>(mysql_insert_id(H(conn_)));
    return true;
}

bool MySqlStorage::insertAttendanceRaw(const Attendance& a, int* new_id, std::string& err) {
    bool withId = a.id > 0;
    std::string sql = "INSERT INTO attendance (";
    if (withId) sql += "id, ";
    sql += "person_type, person_id, uid, person_name, person_group, date, check_in, check_out, status, note, capture, created_at) VALUES (";
    if (withId) sql += std::to_string(a.id) + ", ";
    sql += "'" + esc(a.person_type) + "', " + std::to_string(a.person_id) + ", '" + esc(a.uid) + "', '" + esc(a.person_name) + "', '" +
           esc(a.person_group) + "', '" + esc(a.date) + "', " + sqlTimeOrNull(a.check_in) + ", " + sqlTimeOrNull(a.check_out) + ", '" +
           esc(a.status) + "', '" + esc(a.note) + "', '" + esc(a.capture) + "', '" +
           esc(a.created_at.empty() ? util::nowDateTime() : a.created_at) + "')";
    if (!exec(sql, err)) return false;
    if (new_id) *new_id = static_cast<int>(mysql_insert_id(H(conn_)));
    return true;
}

bool MySqlStorage::addPerson(Person& p, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    if (!ensureConnected(err)) return false;
    p.uid = util::normalizeUid(p.uid);
    p.code = util::trim(p.code);
    p.name = util::trim(p.name);
    if (p.type != "siswa" && p.type != "guru") { err = "Tipe pengguna tidak valid"; return false; }
    if (p.name.empty()) { err = "Nama wajib diisi"; return false; }
    if (p.uid.empty()) { err = "UID RFID wajib diisi"; return false; }
    if (p.code.empty()) { err = "NIS/NIP wajib diisi"; return false; }
    if (p.gender != "L" && p.gender != "P") p.gender = "L";
    if (p.status != "Aktif" && p.status != "Nonaktif") p.status = "Aktif";
    {
        MYSQL_RES* r = static_cast<MYSQL_RES*>(query("SELECT name FROM persons WHERE uid='" + esc(p.uid) + "' LIMIT 1", err));
        if (!r) return false;
        MYSQL_ROW row = mysql_fetch_row(r);
        if (row) {
            std::string other = row[0] ? row[0] : "";
            mysql_free_result(r);
            err = "UID RFID " + p.uid + " sudah terdaftar untuk " + other;
            return false;
        }
        mysql_free_result(r);
    }
    {
        MYSQL_RES* r = static_cast<MYSQL_RES*>(query("SELECT id FROM persons WHERE type='" + esc(p.type) + "' AND code='" + esc(p.code) + "' LIMIT 1", err));
        if (!r) return false;
        bool exists = mysql_fetch_row(r) != nullptr;
        mysql_free_result(r);
        if (exists) { err = "NIS/NIP " + p.code + " sudah digunakan"; return false; }
    }
    p.id = 0;
    if (p.created_at.empty()) p.created_at = util::nowDateTime();
    int newId = 0;
    if (!insertPersonRaw(p, &newId, err)) {
        if (err.find("Duplicate") != std::string::npos) err = "UID RFID atau NIS/NIP sudah digunakan";
        return false;
    }
    p.id = newId;
    return true;
}

bool MySqlStorage::updatePerson(const Person& p, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    if (!ensureConnected(err)) return false;
    Person np = p;
    np.uid = util::normalizeUid(np.uid);
    np.code = util::trim(np.code);
    np.name = util::trim(np.name);
    if (np.name.empty()) { err = "Nama wajib diisi"; return false; }
    if (np.uid.empty()) { err = "UID RFID wajib diisi"; return false; }
    if (np.code.empty()) { err = "NIS/NIP wajib diisi"; return false; }
    if (np.gender != "L" && np.gender != "P") np.gender = "L";
    if (np.status != "Aktif" && np.status != "Nonaktif") np.status = "Aktif";
    {
        MYSQL_RES* r = static_cast<MYSQL_RES*>(query("SELECT id FROM persons WHERE id=" + std::to_string(np.id) + " LIMIT 1", err));
        if (!r) return false;
        bool exists = mysql_fetch_row(r) != nullptr;
        mysql_free_result(r);
        if (!exists) { err = "Pengguna tidak ditemukan"; return false; }
    }
    {
        MYSQL_RES* r = static_cast<MYSQL_RES*>(query("SELECT name FROM persons WHERE uid='" + esc(np.uid) + "' AND id<>" + std::to_string(np.id) + " LIMIT 1", err));
        if (!r) return false;
        MYSQL_ROW row = mysql_fetch_row(r);
        if (row) {
            std::string other = row[0] ? row[0] : "";
            mysql_free_result(r);
            err = "UID RFID " + np.uid + " sudah terdaftar untuk " + other;
            return false;
        }
        mysql_free_result(r);
    }
    {
        MYSQL_RES* r = static_cast<MYSQL_RES*>(query("SELECT id FROM persons WHERE type='" + esc(np.type) + "' AND code='" + esc(np.code) + "' AND id<>" + std::to_string(np.id) + " LIMIT 1", err));
        if (!r) return false;
        bool exists = mysql_fetch_row(r) != nullptr;
        mysql_free_result(r);
        if (exists) { err = "NIS/NIP " + np.code + " sudah digunakan"; return false; }
    }
    std::string sql = "UPDATE persons SET type='" + esc(np.type) + "', uid='" + esc(np.uid) + "', code='" + esc(np.code) + "', name='" + esc(np.name) +
                      "', gender='" + esc(np.gender) + "', kelas='" + esc(np.kelas) + "', mapel='" + esc(np.mapel) + "', phone='" + esc(np.phone) +
                      "', status='" + esc(np.status) + "', photo='" + esc(np.photo) + "' WHERE id=" + std::to_string(np.id);
    if (!exec(sql, err)) {
        if (err.find("Duplicate") != std::string::npos) err = "UID RFID atau NIS/NIP sudah digunakan";
        return false;
    }
    return true;
}

bool MySqlStorage::deletePerson(int id, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    if (!ensureConnected(err)) return false;
    if (!exec("DELETE FROM persons WHERE id=" + std::to_string(id), err)) return false;
    if (mysql_affected_rows(H(conn_)) == 0) { err = "Pengguna tidak ditemukan"; return false; }
    return true;
}

std::vector<Attendance> MySqlStorage::allAttendance() {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    std::vector<Attendance> out;
    std::string err;
    if (!ensureConnected(err)) return out;
    std::string sql = std::string("SELECT ") + ATT_COLS + " FROM attendance ORDER BY date DESC, GREATEST(COALESCE(check_in,'00:00:00'), COALESCE(check_out,'00:00:00')) DESC, id DESC";
    MYSQL_RES* res = static_cast<MYSQL_RES*>(query(sql, err));
    if (!res) return out;
    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res))) out.push_back(rowToAttendance(row, mysql_fetch_lengths(res)));
    mysql_free_result(res);
    return out;
}

Paged<Attendance> MySqlStorage::listAttendance(const AttendanceFilter& f) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    Paged<Attendance> out;
    std::string err;
    if (!ensureConnected(err)) return out;
    std::string where = " WHERE 1=1";
    if (!f.date_from.empty()) where += " AND date>='" + esc(f.date_from) + "'";
    if (!f.date_to.empty()) where += " AND date<='" + esc(f.date_to) + "'";
    if (!f.type.empty()) where += " AND person_type='" + esc(f.type) + "'";
    if (!f.status.empty()) where += " AND status='" + esc(f.status) + "'";
    if (!f.group.empty()) where += " AND person_group='" + esc(f.group) + "'";
    std::string search = util::trim(f.search);
    if (!search.empty()) {
        std::string s = esc(search);
        where += " AND (person_name LIKE '%" + s + "%' OR uid LIKE '%" + s + "%' OR person_group LIKE '%" + s + "%' OR note LIKE '%" + s + "%')";
    }
    MYSQL_RES* countRes = static_cast<MYSQL_RES*>(query("SELECT COUNT(*) FROM attendance" + where, err));
    if (!countRes) return out;
    MYSQL_ROW crow = mysql_fetch_row(countRes);
    out.total = crow ? util::parseInt(crow[0]) : 0;
    mysql_free_result(countRes);

    int page = std::max(1, f.page);
    int limit = std::clamp(f.limit, 1, 100000);
    int offset = (page - 1) * limit;
    std::string sql = std::string("SELECT ") + ATT_COLS + " FROM attendance" + where +
                      " ORDER BY date DESC, GREATEST(COALESCE(check_in,'00:00:00'), COALESCE(check_out,'00:00:00')) DESC, id DESC LIMIT " +
                      std::to_string(offset) + ", " + std::to_string(limit);
    MYSQL_RES* res = static_cast<MYSQL_RES*>(query(sql, err));
    if (!res) return out;
    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res))) out.items.push_back(rowToAttendance(row, mysql_fetch_lengths(res)));
    mysql_free_result(res);
    return out;
}

std::optional<Attendance> MySqlStorage::getAttendance(int id) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    std::string err;
    if (!ensureConnected(err)) return std::nullopt;
    std::string sql = std::string("SELECT ") + ATT_COLS + " FROM attendance WHERE id=" + std::to_string(id) + " LIMIT 1";
    MYSQL_RES* res = static_cast<MYSQL_RES*>(query(sql, err));
    if (!res) return std::nullopt;
    std::optional<Attendance> out;
    MYSQL_ROW row = mysql_fetch_row(res);
    if (row) out = rowToAttendance(row, mysql_fetch_lengths(res));
    mysql_free_result(res);
    return out;
}

std::optional<Attendance> MySqlStorage::findAttendance(int person_id, const std::string& date) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    std::string err;
    if (!ensureConnected(err)) return std::nullopt;
    std::string sql = std::string("SELECT ") + ATT_COLS + " FROM attendance WHERE person_id=" + std::to_string(person_id) + " AND date='" + esc(date) + "' LIMIT 1";
    MYSQL_RES* res = static_cast<MYSQL_RES*>(query(sql, err));
    if (!res) return std::nullopt;
    std::optional<Attendance> out;
    MYSQL_ROW row = mysql_fetch_row(res);
    if (row) out = rowToAttendance(row, mysql_fetch_lengths(res));
    mysql_free_result(res);
    return out;
}

bool MySqlStorage::addAttendance(Attendance& a, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    if (!ensureConnected(err)) return false;
    if (a.date.empty() || !util::validDate(a.date)) { err = "Tanggal tidak valid"; return false; }
    if (a.person_name.empty()) { err = "Nama pengguna wajib diisi"; return false; }
    {
        MYSQL_RES* r = static_cast<MYSQL_RES*>(query("SELECT id FROM attendance WHERE person_id=" + std::to_string(a.person_id) + " AND person_type='" + esc(a.person_type) + "' AND date='" + esc(a.date) + "' LIMIT 1", err));
        if (!r) return false;
        bool exists = mysql_fetch_row(r) != nullptr;
        mysql_free_result(r);
        if (exists) { err = "Absensi untuk pengguna ini pada tanggal " + a.date + " sudah ada"; return false; }
    }
    a.id = 0;
    if (a.created_at.empty()) a.created_at = util::nowDateTime();
    int newId = 0;
    if (!insertAttendanceRaw(a, &newId, err)) {
        if (err.find("Duplicate") != std::string::npos) err = "Absensi untuk pengguna ini pada tanggal " + a.date + " sudah ada";
        return false;
    }
    a.id = newId;
    return true;
}

bool MySqlStorage::updateAttendance(const Attendance& a, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    if (!ensureConnected(err)) return false;
    {
        MYSQL_RES* r = static_cast<MYSQL_RES*>(query("SELECT id FROM attendance WHERE id=" + std::to_string(a.id) + " LIMIT 1", err));
        if (!r) return false;
        bool exists = mysql_fetch_row(r) != nullptr;
        mysql_free_result(r);
        if (!exists) { err = "Data absensi tidak ditemukan"; return false; }
    }
    std::string sql = "UPDATE attendance SET person_type='" + esc(a.person_type) + "', person_id=" + std::to_string(a.person_id) +
                      ", uid='" + esc(a.uid) + "', person_name='" + esc(a.person_name) + "', person_group='" + esc(a.person_group) +
                      "', date='" + esc(a.date) + "', check_in=" + sqlTimeOrNull(a.check_in) + ", check_out=" + sqlTimeOrNull(a.check_out) +
                      ", status='" + esc(a.status) + "', note='" + esc(a.note) + "', capture='" + esc(a.capture) + "' WHERE id=" + std::to_string(a.id);
    if (!exec(sql, err)) {
        if (err.find("Duplicate") != std::string::npos) err = "Absensi untuk pengguna ini pada tanggal " + a.date + " sudah ada";
        return false;
    }
    return true;
}

bool MySqlStorage::deleteAttendance(int id, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    if (!ensureConnected(err)) return false;
    if (!exec("DELETE FROM attendance WHERE id=" + std::to_string(id), err)) return false;
    if (mysql_affected_rows(H(conn_)) == 0) { err = "Data absensi tidak ditemukan"; return false; }
    return true;
}

bool MySqlStorage::clearAttendance(std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    if (!ensureConnected(err)) return false;
    if (!exec("DELETE FROM attendance", err)) return false;
    exec("ALTER TABLE attendance AUTO_INCREMENT = 1", err);
    err.clear();
    return true;
}

bool MySqlStorage::clearAll(std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    if (!ensureConnected(err)) return false;
    if (!exec("START TRANSACTION", err)) return false;
    if (!exec("DELETE FROM attendance", err) || !exec("DELETE FROM persons", err)) {
        exec("ROLLBACK", err);
        return false;
    }
    if (!exec("COMMIT", err)) return false;
    exec("ALTER TABLE attendance AUTO_INCREMENT = 1", err);
    exec("ALTER TABLE persons AUTO_INCREMENT = 1", err);
    err.clear();
    return true;
}

bool MySqlStorage::replaceAll(const std::vector<Person>& personsIn, const std::vector<Attendance>& attendanceIn, std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    if (!ensureConnected(err)) return false;

    std::vector<Person> persons = personsIn;
    std::set<int> usedP;
    std::map<int, int> idMap;
    int nextP = 1;
    for (auto& p : persons) {
        int old = p.id;
        if (p.id <= 0 || usedP.count(p.id)) {
            while (usedP.count(nextP)) ++nextP;
            p.id = nextP;
        }
        usedP.insert(p.id);
        if (old > 0 && !idMap.count(old)) idMap[old] = p.id;
        if (p.id >= nextP) nextP = p.id + 1;
    }
    std::vector<Attendance> attendance = attendanceIn;
    std::set<int> usedA;
    int nextA = 1;
    for (auto& a : attendance) {
        if (a.person_id > 0 && idMap.count(a.person_id)) a.person_id = idMap[a.person_id];
        if (a.id <= 0 || usedA.count(a.id)) {
            while (usedA.count(nextA)) ++nextA;
            a.id = nextA;
        }
        usedA.insert(a.id);
        if (a.id >= nextA) nextA = a.id + 1;
    }

    if (!exec("START TRANSACTION", err)) return false;
    if (!exec("DELETE FROM attendance", err) || !exec("DELETE FROM persons", err)) {
        exec("ROLLBACK", err);
        return false;
    }
    for (const auto& p : persons) {
        if (!insertPersonRaw(p, nullptr, err)) {
            exec("ROLLBACK", err);
            return false;
        }
    }
    for (const auto& a : attendance) {
        if (!insertAttendanceRaw(a, nullptr, err)) {
            exec("ROLLBACK", err);
            return false;
        }
    }
    if (!exec("COMMIT", err)) {
        exec("ROLLBACK", err);
        return false;
    }
    return true;
}

bool MySqlStorage::seedDemo(std::string& err) {
    std::lock_guard<std::recursive_mutex> lk(mtx_);
    err.clear();
    if (!ensureConnected(err)) return false;
    MYSQL_RES* res = static_cast<MYSQL_RES*>(query("SELECT COUNT(*) FROM persons", err));
    if (!res) return false;
    MYSQL_ROW row = mysql_fetch_row(res);
    int count = row ? util::parseInt(row[0]) : 0;
    mysql_free_result(res);
    if (count > 0) return true;
    auto persons = makeDemoPersons();
    auto attendance = makeDemoAttendance(persons, util::todayDate(), util::nowTime());
    return replaceAll(persons, attendance, err);
}

std::unique_ptr<Storage> createMySqlStorage(const MySqlConfig& cfg) {
    return std::make_unique<MySqlStorage>(cfg);
}

MySqlTestResult testMySqlConnection(const MySqlConfig& cfg, std::string& err) {
    err.clear();
    MySqlTestResult result;
    if (!validDbName(cfg.database)) {
        err = "Nama database hanya boleh berisi huruf, angka, dan underscore";
        return result;
    }
    auto tryConnect = [&](bool withDb, std::string& outErr) -> MYSQL* {
        MYSQL* c = mysql_init(nullptr);
        if (!c) { outErr = "mysql_init gagal"; return nullptr; }
        mysql_options(c, MYSQL_SET_CHARSET_NAME, "utf8mb4");
        unsigned int timeout = 5;
        mysql_options(c, MYSQL_OPT_CONNECT_TIMEOUT, &timeout);
        if (!mysql_real_connect(c, cfg.host.c_str(), cfg.user.c_str(), cfg.password.c_str(), withDb ? cfg.database.c_str() : nullptr, cfg.port, nullptr, 0)) {
            outErr = mysql_error(c);
            mysql_close(c);
            return nullptr;
        }
        return c;
    };

    std::string firstErr;
    MYSQL* c = tryConnect(true, firstErr);
    if (c) {
        result.ok = true;
        result.database_exists = true;
        result.server_version = mysql_get_server_info(c);
        auto countTable = [&](const char* table) -> int {
            if (mysql_query(c, (std::string("SELECT COUNT(*) FROM `") + table + "`").c_str())) return 0;
            MYSQL_RES* r = mysql_store_result(c);
            int n = 0;
            if (r) {
                MYSQL_ROW row = mysql_fetch_row(r);
                if (row) n = util::parseInt(row[0]);
                mysql_free_result(r);
            }
            return n;
        };
        result.persons = countTable("persons");
        result.attendance = countTable("attendance");
        mysql_close(c);
        return result;
    }
    std::string secondErr;
    MYSQL* c2 = tryConnect(false, secondErr);
    if (c2) {
        result.ok = true;
        result.database_exists = false;
        result.server_version = mysql_get_server_info(c2);
        mysql_close(c2);
        return result;
    }
    err = firstErr.empty() ? secondErr : firstErr;
    return result;
}
