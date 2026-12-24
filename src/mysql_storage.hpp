#pragma once

#include "storage.hpp"

#include <mutex>

class MySqlStorage : public Storage {
public:
    explicit MySqlStorage(MySqlConfig cfg);
    ~MySqlStorage() override;
    std::string kind() const override { return "mysql"; }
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

private:
    bool connect(bool create_db, std::string& err);
    bool ensureConnected(std::string& err);
    bool ensureSchema(std::string& err);
    bool exec(const std::string& sql, std::string& err);
    void* query(const std::string& sql, std::string& err);
    std::string esc(const std::string& s);
    void close();
    bool insertPersonRaw(const Person& p, int* new_id, std::string& err);
    bool insertAttendanceRaw(const Attendance& a, int* new_id, std::string& err);

    MySqlConfig cfg_;
    void* conn_ = nullptr;
    std::string server_version_;
    mutable std::recursive_mutex mtx_;
};
