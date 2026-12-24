#pragma once

#include "logger.hpp"
#include "storage.hpp"

#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

struct Config {
    std::string admin_user = "admin";
    std::string admin_salt;
    std::string admin_hash;
    int admin_iterations = 12000;
    bool remember_login = false;

    std::string db_type = "mysql";
    MySqlConfig mysql;

    std::string school_name = "SMK Negeri 1 Nusantara";
    std::string school_npsn = "20123456";
    std::string school_address = "Jl. Pendidikan No. 1, Nusantara";
    std::string headmaster = "Drs. H. Bambang Sutrisno, M.Pd.";
    std::string school_logo;
    std::string academic_year = "2026/2027";
    std::string semester = "Ganjil";

    std::string entry_time = "07:00";
    std::string late_time = "07:15";
    int checkout_delay_minutes = 1;

    std::string theme = "light";
    std::string accent = "blue";
    bool sound_enabled = true;
    bool show_log_panel = true;
    bool kiosk_fullscreen = true;
    bool start_in_kiosk = true;

    std::string reader_mode = "keyboard";
    std::string serial_port = "COM3";
    int serial_baud = 9600;
};

struct ScanResult {
    bool ok = false;
    std::string action;  // masuk, pulang, duplikat, sudah_pulang, unknown, inactive, error
    std::string message;
    bool has_person = false;
    Person person;
    bool has_attendance = false;
    Attendance attendance;
};

struct DayStat {
    std::string date;
    std::string label;
    int hadir = 0, terlambat = 0, izin = 0, sakit = 0, alpa = 0, total = 0;
    double rate = 0.0;
};

struct ClassStat {
    std::string name;
    int total = 0, hadir = 0, terlambat = 0, izin = 0, sakit = 0, alpa = 0, belum = 0;
    double rate = 0.0;
};

struct TypeStat {
    std::string type;
    int total = 0, hadir = 0, terlambat = 0, izin = 0, sakit = 0, alpa = 0, belum = 0;
    double rate = 0.0;
};

struct DashboardData {
    std::string date;
    int total_siswa = 0, total_guru = 0, total_active = 0;
    int hadir = 0, terlambat = 0, izin = 0, sakit = 0, alpa = 0, belum = 0, total_records = 0;
    double attendance_rate = 0.0;
    std::vector<DayStat> trend;
    std::vector<Attendance> recent;
    std::vector<Person> pending;
    std::vector<ClassStat> by_class;
    std::vector<TypeStat> by_type;
};

struct ReportData {
    std::string date_from, date_to;
    int days = 0;
    int total_siswa = 0, total_guru = 0, total_active = 0;
    int hadir = 0, terlambat = 0, izin = 0, sakit = 0, alpa = 0, total_records = 0;
    double attendance_rate = 0.0;
    std::vector<DayStat> daily;
    std::vector<ClassStat> by_class;
    std::vector<TypeStat> by_type;
    std::vector<std::pair<Person, int>> top_present;
    std::vector<std::pair<Person, int>> top_late;
};

struct RosterItem {
    Person person;
    bool has_attendance = false;
    Attendance today;
};

struct CaptureData {
    std::string date;
    int total_siswa = 0, total_guru = 0, total_active = 0;
    int hadir = 0, terlambat = 0, izin = 0, sakit = 0, alpa = 0, belum = 0, total_records = 0;
    std::vector<Attendance> recent;
    std::vector<RosterItem> roster;
};

struct ImportResult {
    int imported = 0;
    int skipped = 0;
    std::vector<std::string> errors;
};

struct AttendanceSummary {
    int hadir = 0, terlambat = 0, izin = 0, sakit = 0, alpa = 0, total = 0;
};

class App {
public:
    explicit App(std::string base_dir);
    bool init(std::string& err);

    Config& config() { return config_; }
    const Config& config() const { return config_; }
    Logger& logger() { return logger_; }
    const Logger& logger() const { return logger_; }
    Storage& storage() { return *storage_; }

    const std::string& baseDir() const { return base_dir_; }
    std::string dataDir() const { return data_dir_; }
    std::string uploadsDir() const { return uploads_dir_; }
    std::string excelPath() const { return excel_path_; }
    std::string configPath() const { return config_path_; }
    std::string version() const { return "1.0.0"; }
    std::string buildDate() const { return "24 Des 2026"; }

    int dataVersion() const { return data_version_; }
    void bumpVersion();

    bool login(const std::string& username, const std::string& password, std::string& err);
    bool verifyPassword(const std::string& password) const;
    bool updateAccount(const std::string& current_pass, const std::string& new_user, const std::string& new_pass, std::string& err);

    void saveConfig();
    void updateAppearance(const std::string& theme, const std::string& accent, bool sound, bool show_log, bool kiosk_fullscreen);
    void setStartInKiosk(bool enabled);
    bool updateAttendanceSettings(const std::string& entry, const std::string& late, int delay, const std::string& year,
                                  const std::string& semester, const std::string& reader_mode, const std::string& serial_port,
                                  int serial_baud, std::string& err);
    bool updateSchoolSettings(const std::string& name, const std::string& npsn, const std::string& address, const std::string& headmaster, std::string& err);
    std::string importSchoolLogo(const std::string& source_path, std::string& err);
    void setSchoolLogo(const std::string& rel_path);
    void deleteSchoolLogo(const std::string& rel_path);
    bool testDatabase(const MySqlConfig& cfg, MySqlTestResult& result, std::string& err);
    bool switchDatabase(const std::string& type, const MySqlConfig& cfg, bool migrate, std::string& err);

    const std::vector<Person>& personsCache();
    std::optional<Person> findPerson(int id);
    std::optional<Person> findPersonByUid(const std::string& uid);
    Paged<Person> listPersons(const PersonFilter& f);
    bool addPerson(Person& p, std::string& err);
    bool updatePerson(const Person& p, std::string& err);
    bool deletePerson(int id, std::string& err);

    Paged<Attendance> listAttendance(const AttendanceFilter& f);
    AttendanceSummary attendanceSummary(const AttendanceFilter& f);
    bool addAttendanceManual(Attendance& a, std::string& err);
    bool updateAttendance(const Attendance& a, std::string& err);
    bool deleteAttendance(int id, std::string& err);
    bool checkoutAttendance(int id, std::string& err);
    ScanResult scan(const std::string& uid, const std::string& mode, const std::string& source);

    DashboardData dashboard(const std::string& date);
    ReportData report(const std::string& from, const std::string& to);
    CaptureData captureOverview();

    std::string importPhoto(const std::string& source_path, std::string& err);
    void deletePhoto(const std::string& rel_path);
    bool importPersons(const std::string& type, const std::string& file_path, ImportResult& result, std::string& err);
    bool exportPersons(const std::string& type, const std::string& file_path, std::string& err);
    bool exportAttendance(const AttendanceFilter& filter, const std::string& file_path, std::string& err);
    bool exportTemplate(const std::string& type, const std::string& file_path, std::string& err);
    bool exportBackup(const std::string& file_path, std::string& err);
    bool restoreBackup(const std::string& file_path, std::string& err);

    bool resetAttendance(std::string& err);
    bool resetDemo(std::string& err);
    void clearLogs();

private:
    bool loadConfig(std::string& err);
    void makeDefaultAdmin();
    std::string typeLabel(const std::string& type) const { return type == "siswa" ? "Siswa" : "Guru"; }
    std::string groupOf(const Person& p) const { return p.type == "siswa" ? p.kelas : p.mapel; }
    std::string lateLimit() const;
    void logScan(const std::string& level, const std::string& msg);

    std::string base_dir_, data_dir_, uploads_dir_, excel_path_, config_path_;
    Config config_;
    Logger logger_;
    std::unique_ptr<Storage> storage_;
    mutable std::recursive_mutex mtx_;
    int data_version_ = 1;
    std::vector<Person> persons_cache_;
    int persons_cache_version_ = -1;
    bool persons_cache_loaded_ = false;
    std::string last_scan_uid_;
    double last_scan_time_ = 0.0;
};
