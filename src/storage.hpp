#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

struct Person {
    int id = 0;
    std::string type;  // "siswa" | "guru"
    std::string uid;
    std::string code;  // NIS / NIP
    std::string name;
    std::string gender = "L";
    std::string kelas;
    std::string mapel;
    std::string phone;
    std::string status = "Aktif";
    std::string photo;
    std::string created_at;
};

struct Attendance {
    int id = 0;
    std::string person_type;  // "siswa" | "guru"
    int person_id = 0;
    std::string uid;
    std::string person_name;
    std::string person_group;  // kelas atau mapel
    std::string date;          // YYYY-MM-DD
    std::string check_in;      // HH:MM:SS atau kosong
    std::string check_out;     // HH:MM:SS atau kosong
    std::string status = "Hadir";
    std::string note;
    std::string capture;
    std::string created_at;
};

struct PersonFilter {
    std::string type;
    std::string search;
    std::string status;
    std::string kelas;
    int page = 1;
    int limit = 50;
};

struct AttendanceFilter {
    std::string date_from;
    std::string date_to;
    std::string type;
    std::string status;
    std::string group;
    std::string search;
    int page = 1;
    int limit = 50;
};

template <typename T>
struct Paged {
    std::vector<T> items;
    int total = 0;
};

struct MySqlConfig {
    std::string host = "127.0.0.1";
    int port = 3306;
    std::string database = "absensi_rfid_cpp";
    std::string user = "root";
    std::string password;
};

struct MySqlTestResult {
    bool ok = false;
    std::string server_version;
    bool database_exists = false;
    int persons = 0;
    int attendance = 0;
};

class Storage {
public:
    virtual ~Storage() = default;
    virtual std::string kind() const = 0;  // "excel" | "mysql"
    virtual std::string info() const = 0;
    virtual bool init(std::string& err) = 0;

    virtual std::vector<Person> allPersons() = 0;
    virtual Paged<Person> listPersons(const PersonFilter& f) = 0;
    virtual std::optional<Person> getPerson(int id) = 0;
    virtual std::optional<Person> findPersonByUid(const std::string& uid) = 0;
    virtual bool addPerson(Person& p, std::string& err) = 0;
    virtual bool updatePerson(const Person& p, std::string& err) = 0;
    virtual bool deletePerson(int id, std::string& err) = 0;

    virtual std::vector<Attendance> allAttendance() = 0;
    virtual Paged<Attendance> listAttendance(const AttendanceFilter& f) = 0;
    virtual std::optional<Attendance> getAttendance(int id) = 0;
    virtual std::optional<Attendance> findAttendance(int person_id, const std::string& date) = 0;
    virtual bool addAttendance(Attendance& a, std::string& err) = 0;
    virtual bool updateAttendance(const Attendance& a, std::string& err) = 0;
    virtual bool deleteAttendance(int id, std::string& err) = 0;

    virtual bool clearAttendance(std::string& err) = 0;
    virtual bool clearAll(std::string& err) = 0;
    virtual bool replaceAll(const std::vector<Person>& persons, const std::vector<Attendance>& attendance, std::string& err) = 0;
    virtual bool seedDemo(std::string& err) = 0;

    virtual bool readAdmin(std::string& user, std::string& salt, std::string& hash, int& iterations) { return false; }
    virtual bool writeAdmin(const std::string& user, const std::string& salt, const std::string& hash, int iterations) { return true; }
};

std::unique_ptr<Storage> createExcelStorage(const std::string& file_path);
std::unique_ptr<Storage> createMySqlStorage(const MySqlConfig& cfg);
MySqlTestResult testMySqlConnection(const MySqlConfig& cfg, std::string& err);

// Shared demo seed data
std::vector<Person> makeDemoPersons();
std::vector<Attendance> makeDemoAttendance(const std::vector<Person>& persons, const std::string& today, const std::string& now_time);
