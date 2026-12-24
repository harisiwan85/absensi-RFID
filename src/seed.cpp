#include "storage.hpp"
#include "util.hpp"

#include <algorithm>
#include <map>

namespace {

std::string hms(int totalSeconds) {
    totalSeconds %= 86400;
    if (totalSeconds < 0) totalSeconds += 86400;
    int h = totalSeconds / 3600;
    int m = (totalSeconds % 3600) / 60;
    int s = totalSeconds % 60;
    return util::pad2(h) + ":" + util::pad2(m) + ":" + util::pad2(s);
}

int toSeconds(const std::string& t) {
    if (t.size() < 8) return 0;
    return util::parseInt(t.substr(0, 2)) * 3600 + util::parseInt(t.substr(3, 2)) * 60 + util::parseInt(t.substr(6, 2));
}

std::string groupOf(const Person& p) {
    return p.type == "siswa" ? p.kelas : p.mapel;
}

}  // namespace

std::vector<Person> makeDemoPersons() {
    std::string created = util::nowDateTime();
    std::vector<Person> v;
    auto add = [&](const std::string& type, const std::string& uid, const std::string& code, const std::string& name,
                   const std::string& gender, const std::string& kelas, const std::string& mapel, const std::string& phone) {
        Person p;
        p.id = static_cast<int>(v.size()) + 1;
        p.type = type;
        p.uid = uid;
        p.code = code;
        p.name = name;
        p.gender = gender;
        p.kelas = kelas;
        p.mapel = mapel;
        p.phone = phone;
        p.status = "Aktif";
        p.created_at = created;
        v.push_back(p);
    };

    add("siswa", "1001000001", "2026001", "Ahmad Fauzi", "L", "X IPA 1", "", "081234560001");
    add("siswa", "1001000002", "2026002", "Siti Nurhaliza", "P", "X IPA 1", "", "081234560002");
    add("siswa", "1001000003", "2026003", "Budi Santoso", "L", "X IPA 1", "", "081234560003");
    add("siswa", "1001000004", "2026004", "Dewi Lestari", "P", "X IPA 2", "", "081234560004");
    add("siswa", "1001000005", "2026005", "Rizky Pratama", "L", "X IPA 2", "", "081234560005");
    add("siswa", "1001000006", "2026006", "Putri Ramadhani", "P", "XI IPS 1", "", "081234560006");
    add("siswa", "1001000007", "2026007", "Andi Wijaya", "L", "XI IPS 1", "", "081234560007");
    add("siswa", "1001000008", "2026008", "Nabila Azzahra", "P", "XI IPS 1", "", "081234560008");
    add("siswa", "1001000009", "2026009", "Fajar Nugroho", "L", "XI IPA 1", "", "081234560009");
    add("siswa", "1001000010", "2026010", "Intan Permata", "P", "XI IPA 1", "", "081234560010");
    add("siswa", "1001000011", "2026011", "Dimas Saputra", "L", "XII AKL 1", "", "081234560011");
    add("siswa", "1001000012", "2026012", "Ayu Wulandari", "P", "XII AKL 1", "", "081234560012");

    add("guru", "2002000001", "197805122005012001", "Dra. Sri Wahyuni", "P", "", "Matematika", "081234570001");
    add("guru", "2002000002", "198203152008011002", "Budi Hartono, S.Pd.", "L", "", "Bahasa Indonesia", "081234570002");
    add("guru", "2002000003", "198611202010012003", "Rina Kartika, M.Pd.", "P", "", "Bahasa Inggris", "081234570003");
    add("guru", "2002000004", "199001052015011004", "Agus Setiawan, S.Kom.", "L", "", "Informatika", "081234570004");
    return v;
}

std::vector<Attendance> makeDemoAttendance(const std::vector<Person>& persons, const std::string& today, const std::string& now_time) {
    std::vector<Attendance> out;
    int nextId = 1;
    const std::string lateLimit = "07:15:00";

    auto baseAttendance = [&](const Person& p, const std::string& date) {
        Attendance a;
        a.id = nextId++;
        a.person_type = p.type;
        a.person_id = p.id;
        a.uid = p.uid;
        a.person_name = p.name;
        a.person_group = groupOf(p);
        a.date = date;
        return a;
    };

    // Enam hari sebelumnya: pola deterministik agar grafik dashboard langsung terisi.
    for (int d = 6; d >= 1; --d) {
        std::string date = util::addDays(today, -d);
        for (size_t i = 0; i < persons.size(); ++i) {
            const Person& p = persons[i];
            int pct = static_cast<int>((d * 37 + static_cast<int>(i) * 17 + 11) % 100);
            if (pct < 5) {
                Attendance a = baseAttendance(p, date);
                a.status = "Sakit";
                a.created_at = date + " 07:00:00";
                out.push_back(a);
                continue;
            }
            if (pct < 10) {
                Attendance a = baseAttendance(p, date);
                a.status = "Izin";
                a.created_at = date + " 07:00:00";
                out.push_back(a);
                continue;
            }
            if (pct < 13) {
                Attendance a = baseAttendance(p, date);
                a.status = "Alpa";
                a.created_at = date + " 07:00:00";
                out.push_back(a);
                continue;
            }
            int inSec = 6 * 3600 + 40 * 60 + ((d * 11 + static_cast<int>(i) * 5) % 50) * 60 + ((d * 7 + static_cast<int>(i) * 13) % 60);
            int outSec = 13 * 3600 + ((d * 7 + static_cast<int>(i) * 3) % 75) * 60 + ((d * 5 + static_cast<int>(i) * 11) % 60);
            Attendance a = baseAttendance(p, date);
            a.check_in = hms(inSec);
            a.check_out = hms(outSec);
            a.status = a.check_in > lateLimit ? "Terlambat" : "Hadir";
            a.created_at = date + " " + a.check_in;
            out.push_back(a);
        }
    }

    // Hari ini: komposisi yang memperlihatkan semua status (hadir, terlambat, izin, sakit, alpa, belum absen).
    struct TodayPlan {
        int personIndex;
        std::string status;
        std::string checkIn;
    };
    std::vector<TodayPlan> plan = {
        {0, "Hadir", "06:52:10"},
        {1, "Hadir", "06:58:45"},
        {2, "Terlambat", "07:18:20"},
        {3, "Hadir", "07:05:11"},
        {4, "Terlambat", "07:22:05"},
        {5, "Hadir", "06:49:30"},
        {6, "Sakit", ""},
        {7, "Hadir", "07:01:44"},
        {8, "Hadir", "07:12:00"},
        {9, "Izin", ""},
        {10, "Terlambat", "07:25:33"},
        {12, "Hadir", "06:40:12"},
        {13, "Hadir", "06:55:20"},
        {14, "Hadir", "07:10:05"},
    };
    int nowSec = toSeconds(now_time);
    int idx = 0;
    for (const auto& tp : plan) {
        if (tp.personIndex < 0 || tp.personIndex >= static_cast<int>(persons.size())) continue;
        const Person& p = persons[tp.personIndex];
        Attendance a = baseAttendance(p, today);
        a.status = tp.status;
        if (!tp.checkIn.empty()) {
            int inSec = toSeconds(tp.checkIn);
            if (nowSec > 0 && inSec > nowSec - 60) {
                inSec = std::max(6 * 3600 + 30 * 60, nowSec - 90 - idx * 150);
            }
            a.check_in = hms(inSec);
            a.status = a.check_in > lateLimit ? "Terlambat" : "Hadir";
            a.created_at = today + " " + a.check_in;
        } else {
            a.created_at = today + " 07:00:00";
        }
        out.push_back(a);
        ++idx;
    }
    return out;
}
