#pragma once

#include "storage.hpp"

#include <mutex>

class ExcelStorage : public Storage {
public:
    explicit ExcelStorage(std::string file_path);
    std::string kind() const override { return "excel"; }
    std::string info() const override;
    bool init(std::string& err) override;

    std::vector<Person> allPersons() override;
    Paged<Person> listPersons(const PersonFilter& f) override;
    std::optional<Person> getPerson(int id) override;
    std::optional<Person> findPersonByUid(const std::string& uid) override;
    bool addPerson(Person& p, std::string& err) override;
    bool updatePerson(const Person& p, std::string& err) override;
    bool deletePerson(int id, std::string& err) override;

    std::vector<Attendance> allAttendance() override;
    Paged<Attendance> listAttendance(const AttendanceFilter& f) override;
    std::optional<Attendance> getAttendance(int id) override;
    std::optional<Attendance> findAttendance(int person_id, const std::string& date) override;
    bool addAttendance(Attendance& a, std::string& err) override;
    bool updateAttendance(const Attendance& a, std::string& err) override;
    bool deleteAttendance(int id, std::string& err) override;

    bool clearAttendance(std::string& err) override;
    bool clearAll(std::string& err) override;
    bool replaceAll(const std::vector<Person>& persons, const std::vector<Attendance>& attendance, std::string& err) override;
    bool seedDemo(std::string& err) override;
    bool readAdmin(std::string& user, std::string& salt, std::string& hash, int& iterations) override;
    bool writeAdmin(const std::string& user, const std::string& salt, const std::string& hash, int iterations) override;

private:
    bool load(std::string& err);
    bool save(std::string& err);
    void recomputeIds();
    static void sortPersons(std::vector<Person>& v);
    static void sortAttendance(std::vector<Attendance>& v);

    std::string file_path_;
    std::vector<Person> persons_;
    std::vector<Attendance> attendance_;
    int next_person_id_ = 1;
    int next_attendance_id_ = 1;
    bool has_admin_ = false;
    std::string admin_user_;
    std::string admin_salt_;
    std::string admin_hash_;
    int admin_iterations_ = 12000;
    mutable std::recursive_mutex mtx_;
};
