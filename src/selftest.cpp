#include "app.hpp"
#include "excel_storage.hpp"
#include "mysql_storage.hpp"
#include "util.hpp"
#include "workbook.hpp"
#include "xlsx.hpp"

#include <mysql.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

int g_pass = 0, g_fail = 0;

void check(bool cond, const std::string& name, const std::string& detail = "") {
    if (cond) {
        ++g_pass;
        std::cout << "[PASS] " << name << "\n";
    } else {
        ++g_fail;
        std::cout << "[FAIL] " << name << (detail.empty() ? "" : " -> " + detail) << "\n";
    }
}

void dropDatabase(const std::string& db) {
    MYSQL* c = mysql_init(nullptr);
    if (!c) return;
    if (mysql_real_connect(c, "127.0.0.1", "root", "", nullptr, 3306, nullptr, 0)) {
        std::string sql = "DROP DATABASE IF EXISTS `" + db + "`";
        mysql_query(c, sql.c_str());
    }
    mysql_close(c);
}

}  // namespace

int runSelfTest() {
    std::cout << "=== AbsenRFID Self Test ===\n";
    // 1. Util & kriptografi
    check(util::sha256Hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "SHA-256 vektor uji 'abc'");
    std::string key1(20, '\x0b');
    check(util::toHex(util::hmacSha256(key1, "Hi There")) == "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7", "HMAC-SHA256 RFC 4231");
    check(util::pbkdf2Sha256("password", "salt", 1) == "120fb6cffcf8b32c43e7225256c4f837a86548c92ccc35480805987cb70be17b", "PBKDF2-HMAC-SHA256 iterasi 1");
    check(util::pbkdf2Sha256("password", "salt", 2) == "ae4d0c95af6b46d32d0adff928f06dd02a303f8ef3c251dfd6e2d85a95474c43", "PBKDF2-HMAC-SHA256 iterasi 2");
    std::string b64 = util::base64Encode(std::string("AbsenRFID 2026!"));
    auto dec = util::base64Decode(b64);
    check(dec.has_value() && *dec == "AbsenRFID 2026!", "Base64 encode/decode");
    check(util::normalizeUid(" a1:b2-c3 d4 ") == "A1B2C3D4", "Normalisasi UID RFID");
    check(util::validDate("2026-12-24") && !util::validDate("2026-02-30"), "Validasi tanggal");
    check(util::validTime("07:15:00") && !util::validTime("25:00:00"), "Validasi waktu");
    check(util::addDays("2026-12-24", -6) == "2026-12-18", "Aritmetika tanggal");
    check(util::daysBetween("2026-12-01", "2026-12-24") == 23, "Selisih hari");
    auto csv = util::csvParse("nama,kelas\r\n\"Ahmad, Fauzi\",X IPA 1\r\n\"Siti \"\"N\"\"\",X IPA 2\r\n");
    check(csv.size() == 3 && csv[1][0] == "Ahmad, Fauzi" && csv[2][0] == "Siti \"N\"", "Parser CSV (kutip & koma)");
    check(util::csvEscape("=SUM(A1)") == "'=SUM(A1)", "Proteksi formula CSV");

    // 2. XLSX roundtrip
    {
        std::vector<XlsxSheet> sheets;
        sheets.push_back({"Siswa", {{"ID", "Nama", "Kelas"}, {"1", "Ahmad & <Fauzi>", "X IPA 1"}, {"2", "Siti — Nurhaliza", "X IPA 2"}}});
        sheets.push_back({"Absensi", {{"Tanggal", "Status"}, {"2026-12-24", "Hadir"}}});
        std::string err;
        std::string bytes = buildXlsxMemory(sheets, err);
        check(!bytes.empty() && bytes.size() > 500, "Tulis XLSX ke memori", err);
        std::vector<XlsxSheet> back;
        bool ok = readXlsxMemory(bytes, back, err);
        check(ok && back.size() == 2 && back[0].name == "Siswa" && back[0].rows.size() == 3, "Baca ulang XLSX", err);
        check(ok && back[0].rows[1][1] == "Ahmad & <Fauzi>" && back[0].rows[2][1] == "Siti — Nurhaliza", "Karakter khusus & UTF-8 XLSX");
    }

    // 3. ExcelStorage langsung
    fs::path tmp = fs::temp_directory_path() / ("absensirfid_selftest_" + util::randomHex(4));
    fs::create_directories(tmp);
    {
        std::string err;
        auto ex = createExcelStorage((tmp / "direct.xlsx").string());
        check(ex->init(err), "Inisialisasi ExcelStorage", err);
        check(ex->seedDemo(err), "Seed demo ExcelStorage", err);
        auto persons = ex->allPersons();
        check(persons.size() == 16, "Jumlah pengguna demo = 16", std::to_string(persons.size()));
        int siswa = 0, guru = 0;
        for (const auto& p : persons) (p.type == "siswa" ? siswa : guru)++;
        check(siswa == 12 && guru == 4, "Komposisi demo 12 siswa + 4 guru");
        auto att = ex->allAttendance();
        check(att.size() > 50, "Riwayat absensi demo terisi", std::to_string(att.size()));
        Person np;
        np.type = "siswa"; np.uid = "9999000001"; np.code = "TST001"; np.name = "Uji Coba"; np.gender = "L"; np.kelas = "XII TKJ 1";
        check(ex->addPerson(np, err) && np.id > 0, "Tambah pengguna Excel", err);
        Person dup = np; dup.id = 0; dup.code = "TST002";
        check(!ex->addPerson(dup, err), "Tolak UID duplikat Excel");
        np.name = "Uji Coba Edit";
        check(ex->updatePerson(np, err), "Update pengguna Excel", err);
        auto found = ex->findPersonByUid("9999000001");
        check(found.has_value() && found->name == "Uji Coba Edit", "Cari pengguna berdasarkan UID Excel");
        check(ex->deletePerson(np.id, err), "Hapus pengguna Excel", err);
        auto reloaded = createExcelStorage((tmp / "direct.xlsx").string());
        check(reloaded->init(err) && reloaded->allPersons().size() == 16, "Persistensi Excel setelah reload", err);
        check(ex->writeAdmin("admin", "salt123", "hash123", 12000), "Tulis akun admin ke sheet Admin Excel", err);
        std::string au, as, ah;
        int ai = 0;
        check(ex->readAdmin(au, as, ah, ai) && au == "admin" && as == "salt123" && ah == "hash123" && ai == 12000, "Baca akun admin dari sheet Admin Excel");
        auto reloadedAdmin = createExcelStorage((tmp / "direct.xlsx").string());
        std::string au2, as2, ah2;
        int ai2 = 0;
        check(reloadedAdmin->init(err) && reloadedAdmin->readAdmin(au2, as2, ah2, ai2) && au2 == "admin" && ah2 == "hash123" && ai2 == 12000, "Sheet Admin bertahan setelah reload Excel");
    }

    // 4. App end-to-end dengan Excel
    {
        fs::path appDir = tmp / "app";
        fs::create_directories(appDir / "data");
        util::writeFile((appDir / "data").string() + "/config.json", "{\"db_type\":\"excel\"}");
        App app(appDir.string());
        std::string err;
        bool initOk = app.init(err);
        check(initOk, "App::init dengan database Excel", err);
        if (initOk) {
            check(app.storage().kind() == "excel", "Storage aktif = Excel");
            check(app.config().start_in_kiosk, "Mode awal kiosk aktif secara default");
            app.setStartInKiosk(false);
            check(!app.config().start_in_kiosk, "Ubah mode awal ke login/admin");
            app.setStartInKiosk(true);
            check(app.config().admin_user == "admin", "Akun admin default dibuat");
            std::string logoPath = (tmp / "logo.bmp").string();
            std::string bmp(128, '\0');
            bmp[0] = 'B'; bmp[1] = 'M';
            util::writeFile(logoPath, bmp);
            std::string logoRel = app.importSchoolLogo(logoPath, err);
            check(!logoRel.empty() && util::startsWith(logoRel, "logos/"), "Upload logo sekolah", err);
            app.setSchoolLogo(logoRel);
            check(app.config().school_logo == logoRel, "Logo sekolah tersimpan di config");
            app.deleteSchoolLogo(logoRel);
            check(!fs::exists(app.uploadsDir() + "/" + logoRel), "Hapus file logo sekolah");
            app.setSchoolLogo("");
            std::string lerr;
            check(!app.login("admin", "salah", lerr), "Login password salah ditolak");
            check(app.login("admin", "admin123", lerr), "Login admin/admin123 berhasil", lerr);
            check(app.personsCache().size() == 16, "Cache pengguna terisi");

            // Scan alur lengkap
            ScanResult r = app.scan("0000000000", "", "test");
            check(!r.ok && r.action == "unknown", "Scan kartu tidak terdaftar");
            r = app.scan("1001000012", "", "test");  // Ayu, belum absen hari ini
            check(r.ok && r.action == "masuk" && r.has_attendance, "Scan masuk pengguna belum absen", r.message);
            std::string statusAwal = r.attendance.status;
            check(statusAwal == "Hadir" || statusAwal == "Terlambat", "Status masuk otomatis (Hadir/Terlambat)");
            ScanResult r2 = app.scan("1001000012", "", "test");
            check(r2.action == "duplikat", "Debounce tap ganda", r2.message);
            ScanResult r3 = app.scan("1001000012", "pulang", "test");
            check(r3.ok && r3.action == "pulang" && !r3.attendance.check_out.empty(), "Catat pulang via scan mode pulang", r3.message);
            ScanResult r4 = app.scan("1001000012", "", "test");
            check(r4.action == "sudah_pulang", "Scan setelah lengkap", r4.message);

            // Dashboard, laporan, capture
            DashboardData d = app.dashboard(util::todayDate());
            check(d.total_siswa == 12 && d.total_guru == 4 && d.trend.size() == 7, "Dashboard: statistik & tren 7 hari");
            check(d.total_records >= 14, "Dashboard: record hari ini terhitung", std::to_string(d.total_records));
            check(!d.by_class.empty() && d.by_type.size() == 2, "Dashboard: rekap kelas & tipe");
            ReportData rep = app.report(util::addDays(util::todayDate(), -6), util::todayDate());
            check(rep.days == 7 && rep.daily.size() == 7 && rep.total_records > 0, "Laporan 7 hari");
            CaptureData cap = app.captureOverview();
            check(cap.roster.size() == 16 && !cap.recent.empty(), "Capture overview: roster & recent");

            // CRUD manual
            Person np;
            np.type = "guru"; np.uid = "8888000001"; np.code = "198001012005011001"; np.name = "Guru Uji"; np.gender = "L"; np.mapel = "Sejarah";
            check(app.addPerson(np, err) && np.id > 0, "App tambah guru", err);
            np.name = "Guru Uji Edit";
            check(app.updatePerson(np, err), "App update guru", err);
            Attendance ma;
            ma.person_id = np.id; ma.date = util::todayDate(); ma.check_in = "07:05:00"; ma.check_out = ""; ma.status = "Hadir"; ma.note = "Manual";
            check(app.addAttendanceManual(ma, err) && ma.id > 0, "Absensi manual tambah", err);
            ma.note = "Manual edit";
            check(app.updateAttendance(ma, err), "Absensi manual edit", err);
            check(app.checkoutAttendance(ma.id, err), "Checkout manual", err);
            check(app.deleteAttendance(ma.id, err), "Hapus absensi", err);
            check(app.deletePerson(np.id, err), "App hapus guru", err);

            // Export / import / backup
            std::string fPersons = (tmp / "siswa.xlsx").string();
            check(app.exportPersons("siswa", fPersons, err), "Export siswa XLSX", err);
            std::string fCsv = (tmp / "rekap.csv").string();
            AttendanceFilter af;
            af.date_from = util::addDays(util::todayDate(), -6);
            af.date_to = util::todayDate();
            check(app.exportAttendance(af, fCsv, err), "Export rekap CSV", err);
            std::string fAtt = (tmp / "rekap.xlsx").string();
            check(app.exportAttendance(af, fAtt, err), "Export rekap XLSX", err);
            std::string fTpl = (tmp / "template-siswa.xlsx").string();
            check(app.exportTemplate("siswa", fTpl, err), "Export template import", err);

            std::string csvPath = (tmp / "import-siswa.csv").string();
            util::writeFile(csvPath, "UID RFID;NIS;Nama;JK;Kelas;No HP;Status\r\n7777000001;2026991;Siswa Import Satu;L;X TKJ 1;0812000001;Aktif\r\n7777000002;2026992;Siswa Import Dua;P;X TKJ 1;0812000002;Aktif\r\n1001000001;2026001;Duplikat;L;X IPA 1;;Aktif\r\n");
            ImportResult ir;
            bool impOk = app.importPersons("siswa", csvPath, ir, err);
            check(impOk && ir.imported == 2 && ir.skipped == 1, "Import CSV siswa (2 baru, 1 duplikat)", "imported=" + std::to_string(ir.imported) + " skipped=" + std::to_string(ir.skipped) + " " + err);
            check(app.personsCache().size() == 18, "Jumlah pengguna setelah import = 18");

            std::string backupPath = (tmp / "backup.xlsx").string();
            check(app.exportBackup(backupPath, err), "Export backup XLSX", err);
            auto before = app.personsCache().size();
            check(app.deletePerson(app.personsCache().back().id, err), "Hapus pengguna sebelum restore");
            check(app.restoreBackup(backupPath, err), "Restore backup XLSX", err);
            check(app.personsCache().size() == before, "Jumlah pengguna kembali setelah restore");

            // Ganti database ke MySQL dengan migrasi
            MySqlConfig mcfg;
            mcfg.host = "127.0.0.1"; mcfg.port = 3306; mcfg.database = "absensi_rfid_cpp_selftest"; mcfg.user = "root"; mcfg.password = "";
            MySqlTestResult tres;
            bool mysqlOk = app.testDatabase(mcfg, tres, err);
            if (!mysqlOk) {
                std::cout << "[SKIP] MySQL tidak tersedia: " << err << "\n";
            } else {
                check(tres.ok && tres.server_version.find("8.") != std::string::npos, "Uji koneksi MySQL: " + tres.server_version);
                size_t personsBefore = app.personsCache().size();
                size_t attBefore = app.storage().allAttendance().size();
                check(app.switchDatabase("mysql", mcfg, true, err), "Beralih ke MySQL + migrasi data", err);
                check(app.storage().kind() == "mysql", "Storage aktif = MySQL");
                check(app.personsCache().size() == personsBefore, "Jumlah pengguna sama di MySQL", std::to_string(app.personsCache().size()) + " vs " + std::to_string(personsBefore));
                check(app.storage().allAttendance().size() == attBefore, "Jumlah absensi sama di MySQL");
                // Scan di MySQL
                ScanResult mr = app.scan("1001000012", "pulang", "test");
                check(mr.ok, "Scan di MySQL berjalan", mr.message);
                // CRUD di MySQL
                Person mp;
                mp.type = "siswa"; mp.uid = "6666000001"; mp.code = "MYSQL001"; mp.name = "Siswa MySQL"; mp.gender = "P"; mp.kelas = "XII RPL 1";
                check(app.addPerson(mp, err) && mp.id > 0, "Tambah pengguna di MySQL", err);
                mp.name = "Siswa MySQL Edit";
                check(app.updatePerson(mp, err), "Update pengguna di MySQL", err);
                check(app.deletePerson(mp.id, err), "Hapus pengguna di MySQL", err);
                // Kembali ke Excel dengan migrasi
                check(app.switchDatabase("excel", mcfg, true, err), "Beralih kembali ke Excel + migrasi", err);
                check(app.storage().kind() == "excel", "Storage aktif = Excel lagi");
                check(app.personsCache().size() == personsBefore, "Jumlah pengguna setelah kembali ke Excel");
                dropDatabase("absensi_rfid_cpp_selftest");
            }

            // Reset demo
            check(app.resetDemo(err), "Reset ke data demo", err);
            check(app.personsCache().size() == 16, "Jumlah pengguna setelah reset demo = 16");
            // Ganti akun
            check(app.updateAccount("admin123", "admin", "rahasia123", err), "Ubah password admin", err);
            std::string lerr2;
            check(!app.login("admin", "admin123", lerr2), "Password lama tidak berlaku");
            check(app.login("admin", "rahasia123", lerr2), "Password baru berlaku");
            auto exCheck = createExcelStorage((appDir / "data" / "absensi.xlsx").string());
            std::string au, as, ah;
            int ai = 0;
            check(exCheck->init(err) && exCheck->readAdmin(au, as, ah, ai) && au == "admin" && ah == app.config().admin_hash && ai == app.config().admin_iterations,
                  "Perubahan akun admin tersimpan ke sheet Admin Excel");
            std::string adminBackup = (tmp / "backup-admin.xlsx").string();
            check(app.exportBackup(adminBackup, err), "Export backup dengan akun admin", err);
            check(app.updateAccount("rahasia123", "admin", "passwordbaru456", err), "Ubah password lagi sebelum restore", err);
            check(app.restoreBackup(adminBackup, err), "Restore backup termasuk akun admin", err);
            std::string lerr3;
            check(!app.login("admin", "passwordbaru456", lerr3), "Password sebelum restore tidak berlaku");
            check(app.login("admin", "rahasia123", lerr3), "Password admin kembali sesuai backup");
        }
    }

    std::error_code ec;
    fs::remove_all(tmp, ec);
    std::cout << "=== Hasil: " << g_pass << " lulus, " << g_fail << " gagal ===\n";
    return g_fail == 0 ? 0 : 1;
}
