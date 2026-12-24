# AbsenRFID — Aplikasi Absensi Siswa & Guru Berbasis RFID

[![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)](#teknologi)
[![Win32](https://img.shields.io/badge/Platform-Win32%20%2F%20DirectX%2011-0078D6?logo=windows&logoColor=white)](#teknologi)
[![ImGui](https://img.shields.io/badge/UI-ImGui%201.91.5-FF6B6B)](#teknologi)
[![MySQL](https://img.shields.io/badge/Database-MySQL%208.4-4479A1?logo=mysql&logoColor=white)](#database--penyimpanan)
[![Excel](https://img.shields.io/badge/Storage-Excel%20%2F%20XLSX-217346?logo=microsoft-excel&logoColor=white)](#database--penyimpanan)
[![License](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

Aplikasi desktop **native C++** untuk absensi siswa dan guru menggunakan kartu RFID. Seluruh antarmuka digambar langsung dengan **Win32 + DirectX 11 + ImGui** — tanpa webview, browser, Electron, atau HTML.

Aplikasi mendukung **dua mode penyimpanan**: **MySQL/MariaDB** untuk multi-user dan data besar, atau **Excel Workbook (`.xlsx`)** untuk penggunaan lokal tanpa server. Mode kiosk dapat langsung digunakan siswa/guru tanpa login admin, sementara panel admin tetap dilindungi password.

![Dashboard](docs/screenshots/dashboard.png)

## Daftar Isi

- [Fitur Utama](#fitur-utama)
- [Tangkapan Layar](#tangkapan-layar)
- [Teknologi](#teknologi)
- [Arsitektur](#arsitektur)
- [Struktur Proyek](#struktur-proyek)
- [Menjalankan Aplikasi](#menjalankan-aplikasi)
- [Mode Kiosk & Login Admin](#mode-kiosk--login-admin)
- [Database & Penyimpanan](#database--penyimpanan)
- [Format Import/Export](#format-importexport)
- [Aturan Absensi & RFID](#aturan-absensi--rfid)
- [Konfigurasi](#konfigurasi)
- [Opsi CLI](#opsi-cli)
- [Pengujian](#pengujian)
- [Build & Rilis](#build--rilis)
- [Troubleshooting](#troubleshooting)
- [Keamanan](#keamanan)
- [Lisensi & Kredit](#lisensi--kredit)

## Fitur Utama

- **Kiosk absensi tanpa login admin** — aplikasi langsung terbuka di layar Tap Absensi; siswa/guru tinggal scan kartu RFID.
- **Panel admin aman** — login username/password dengan hash **PBKDF2-HMAC-SHA256** (12.000 iterasi + salt acak), opsi **Ingat saya**, dan logout.
- **Dashboard** — ringkasan siswa/guru, kehadiran hari ini, tren 7 hari, komposisi status (donut), aktivitas terbaru, daftar belum absen, dan akses cepat.
- **Data Siswa & Data Guru** — CRUD lengkap, foto profil, kartu RFID, pencarian, filter status/kelas, paginasi, import/export Excel (`.xlsx`) dan CSV.
- **Rekap Absensi** — filter tanggal, tipe, status, pencarian; ringkasan hadir/terlambat/izin/sakit/alpa; absensi manual; catat pulang; edit/hapus; export Excel/CSV.
- **Laporan** — analisis per periode, tren harian, rekap per kelas, rekap per tipe, sorotan siswa paling rajin/terlambat, export Excel/CSV.
- **Kiosk RFID** — layar penuh dengan header sekolah (logo sekolah yang dapat diunggah, nama, alamat, NPSN, kepala sekolah), kartu profil siswa/guru, detail & status absensi, daftar **5 absen terakhir**, serta bar tanggal & jam. Pembacaan RFID berjalan otomatis tanpa form input dan tanpa panel simulasi/statistik.
- **Pengaturan lengkap** — tema terang/gelap, 5 warna aksen, suara beep, panel log, mode layar penuh kiosk, mode awal kiosk, database Excel/MySQL + uji koneksi + migrasi data, aturan jam masuk/terlambat/jeda pulang, mode reader keyboard wedge/serial COM, identitas sekolah + **upload logo sekolah**, akun admin, backup/restore Excel, hapus absensi, reset data demo, bersihkan log.
- **Penyimpanan ganda** — Excel Workbook (`data/absensi.xlsx`) atau MySQL/MariaDB (`absensi_rfid_cpp`).
- **Log aktivitas** — panel log di sisi kanan aplikasi dan file `data/app.log`.
- **Tanpa jendela console** — executable dibangun dengan subsystem Windows GUI; double-click langsung membuka aplikasi.
- **Ikon aplikasi tertanam** — resource icon di `assets/app.ico` dikompilasi ke dalam `.exe`.

## Tangkapan Layar

Semua screenshot diambil langsung dari aplikasi native (bukan mockup). Tampilan **terang (light)** menjadi tema default, dan tersedia juga tema **gelap (dark)**.

### Tema Terang (Light)

#### Kiosk Absensi

| Kiosk siap scan | Hasil scan masuk |
| --- | --- |
| ![Kiosk](docs/screenshots/kiosk.png) | ![Hasil scan](docs/screenshots/kiosk-result.png) |

#### Panel Admin

| Login Admin | Dashboard |
| --- | --- |
| ![Login](docs/screenshots/login.png) | ![Dashboard](docs/screenshots/dashboard.png) |

| Data Siswa | Data Guru |
| --- | --- |
| ![Data Siswa](docs/screenshots/data-siswa.png) | ![Data Guru](docs/screenshots/data-guru.png) |

| Rekap Absensi | Laporan |
| --- | --- |
| ![Rekap Absensi](docs/screenshots/rekap-absensi.png) | ![Laporan](docs/screenshots/laporan.png) |

#### Pengaturan

| Tampilan | Database | Absensi |
| --- | --- | --- |
| ![Pengaturan Tampilan](docs/screenshots/pengaturan-tampilan.png) | ![Pengaturan Database](docs/screenshots/pengaturan-database.png) | ![Pengaturan Absensi](docs/screenshots/pengaturan-absensi.png) |

| Sekolah | Akun | Data & Reset |
| --- | --- | --- |
| ![Pengaturan Sekolah](docs/screenshots/pengaturan-sekolah.png) | ![Pengaturan Akun](docs/screenshots/pengaturan-akun.png) | ![Pengaturan Data](docs/screenshots/pengaturan-data.png) |

### Tema Gelap (Dark)

| Kiosk Absensi | Dashboard | Login Admin |
| --- | --- | --- |
| ![Kiosk gelap](docs/screenshots/kiosk-dark.png) | ![Dashboard gelap](docs/screenshots/dashboard-dark.png) | ![Login gelap](docs/screenshots/login-dark.png) |

## Teknologi

| Komponen | Teknologi |
| --- | --- |
| Bahasa | C++17 |
| Platform | Windows 10/11 64-bit |
| GUI | Win32 API + DirectX 11 + ImGui 1.91.5 |
| Font | Segoe UI / Segoe UI Semibold / Segoe UI Bold / Consolas (system font) |
| Database | MySQL 8.4 / MariaDB via `libmysqlclient` |
| File Excel | Custom XLSX reader/writer + `miniz` (ZIP/DEFLATE) |
| JSON | `nlohmann/json` (single header) |
| Gambar | `stb_image` / `stb_image_write` |
| Kriptografi | SHA-256, HMAC-SHA256, PBKDF2-HMAC-SHA256 (implementasi internal) |
| Build | Zig 0.13.0 (`zig c++`, `zig rc`) |
| Resource | `assets/app.rc` + `assets/app.ico` |

## Arsitektur

```mermaid
flowchart TD
    A[absensi_rfid.exe] --> B{Mode awal}
    B -->|start_in_kiosk = true| C[Kiosk Tap Absensi]
    B -->|--admin / toggle off| D{Ingat saya?}
    D -->|true| E[Panel Admin]
    D -->|false| F[Login Admin]
    F -->|login berhasil| E
    C -->|Panel Admin| D
    C -->|Scan RFID / keyboard wedge| G[App::scan]
    G --> H{Storage aktif}
    H -->|MySQL| I[(MySQL: persons, attendance)]
    H -->|Excel| J[(data/absensi.xlsx)]
    E --> K[Dashboard / Data / Rekap / Laporan / Pengaturan]
    K --> H
```

### Alur Scan RFID

1. UID dinormalisasi (huruf besar, tanpa spasi/pemisah).
2. Aplikasi mencari pengguna aktif berdasarkan UID.
3. Tap ganda dalam **2 detik** diabaikan.
4. Scan pertama membuat absensi masuk dengan status **Hadir** atau **Terlambat** sesuai `late_time`.
5. Scan berikutnya setelah `checkout_delay_minutes` dicatat sebagai **jam pulang**.
6. Jika sudah lengkap, scan berikutnya hanya menampilkan status **sudah pulang**.
7. Semua kejadian dicatat ke panel log dan `data/app.log`.

## Struktur Proyek

```text
.
├── assets/
│   ├── app.ico              # Ikon aplikasi (tertanam di exe)
│   └── app.rc               # Resource script
├── data/
│   ├── contoh/              # Contoh template, data, rekap, backup Excel/CSV
│   ├── config.json          # Dibuat saat runtime (tidak di-commit)
│   ├── absensi.xlsx         # Database Excel (dibuat saat runtime)
│   ├── uploads/             # Foto profil & bukti capture (tidak di-commit)
│   └── app.log              # Log aktivitas (tidak di-commit)
├── docs/
│   └── screenshots/         # Screenshot untuk README
├── src/
│   ├── main.cpp             # Entry point, Win32 + DX11, CLI, screenshot
│   ├── app.hpp/.cpp         # Config, auth, scan, dashboard, laporan, backup
│   ├── storage.hpp          # Antarmuka storage
│   ├── excel_storage.*      # Storage Excel Workbook (.xlsx)
│   ├── mysql_storage.*      # Storage MySQL/MariaDB
│   ├── workbook.*           # Mapping sheet Excel <-> model data
│   ├── xlsx.*               # Reader/writer XLSX
│   ├── seed.cpp             # Data demo 12 siswa + 4 guru + riwayat
│   ├── serial.*             # Reader RFID serial COM (Win32)
│   ├── file_dialog.*        # Dialog buka/simpan file native
│   ├── util.*               # String, tanggal, CSV, hash, PBKDF2, file
│   ├── logger.*             # Logger aplikasi
│   ├── selftest.cpp         # 91 pengujian backend
│   ├── ui.hpp               # State & deklarasi UI
│   ├── ui_core.cpp          # Tema, font, ikon vektor, widget
│   ├── ui_pages.cpp         # Login, sidebar, dashboard, laporan
│   ├── ui_data.cpp          # Data siswa/guru, rekap absensi
│   ├── ui_settings.cpp      # Pengaturan & modal
│   └── ui_capture.cpp       # Kiosk absensi & hasil scan
├── vendor/                  # ImGui, miniz, nlohmann/json, stb
├── build.sh                 # Script build (Git Bash + Zig)
├── run.bat                  # Launcher Windows
├── LICENSE
└── README.md
```

## Menjalankan Aplikasi

### Prasyarat

- Windows 10/11 64-bit dengan DirectX 11.
- **MySQL/MariaDB** (opsional; aplikasi tetap bisa memakai Excel Workbook tanpa server).
  - Default pengembangan: Laragon MySQL 8.4.6 di `127.0.0.1:3306`, database `absensi_rfid_cpp`, user `root`, password kosong.
- Untuk build ulang:
  - [Zig 0.13.0](https://ziglang.org/download/) (default path di `build.sh`: `E:\zig-windows-x86_64-0.13.0\zig.exe`, bisa dioverride lewat env `ZIG`).
  - MySQL client library (`libmysql.lib`, `libmysql.dll`, `libssl-3-x64.dll`, `libcrypto-3-x64.dll`) dari instalasi MySQL/Laragon.

### Menjalankan

1. Pastikan MySQL berjalan jika memakai mode MySQL.
2. Double-click **`absensi_rfid.exe`** (atau `run.bat`).
3. Aplikasi langsung terbuka di **mode kiosk** — siswa/guru bisa langsung scan kartu tanpa login admin.
4. Untuk masuk panel admin, klik **Panel Admin** di kanan atas kiosk.
5. Login default:

   | Field | Nilai |
   | --- | --- |
   | Username | `admin` |
   | Password | `admin123` |

6. Segera ubah password di **Pengaturan → Akun**.

> Jika MySQL belum aktif, buka Laragon lalu **Start MySQL**, atau alihkan ke Excel Workbook melalui **Pengaturan → Database → Aktifkan Excel**.

### Build dari Source

```bash
# Git Bash di folder proyek
./build.sh

# Rebuild penuh jika header berubah
FORCE=1 ./build.sh
```

`build.sh` dapat dikonfigurasi lewat environment variable:

```bash
ZIG="/path/ke/zig" \
MYSQL_ROOT="C:/laragon/bin/mysql/mysql-8.4.6-winx64" \
./build.sh
```

Variabel yang didukung: `ZIG`, `MYSQL_ROOT`, `MYSQL_INC`, `MYSQL_LIB`, `MYSQL_LIBDIR`, `MYSQL_BIN`.

## Mode Kiosk & Login Admin

- **Default**: `start_in_kiosk = true` — aplikasi langsung membuka kiosk tanpa login admin.
- **Panel Admin**: tombol di kanan atas kiosk.
  - Jika **Ingat saya** aktif → langsung masuk panel admin.
  - Jika tidak aktif → halaman login admin.
- **Tanpa form input**: kiosk langsung siap membaca UID dari reader RFID (keyboard wedge maupun serial COM).
- **Logo sekolah**: unggah lewat **Pengaturan → Sekolah → Upload Logo** (JPG/PNG/BMP, maks. 5 MB); logo tampil di header kiosk dan dapat dihapus kapan saja.
- **Keluar / ESC**: keluar dari kiosk menuju halaman login.
- **Toggle**: **Pengaturan → Tampilan → “Mulai aplikasi di mode kiosk (tanpa login admin)”**.
- **CLI override**:
  - `absensi_rfid.exe --kiosk` → paksa mulai di kiosk.
  - `absensi_rfid.exe --admin` → paksa mulai di login/admin.

## Database & Penyimpanan

### Mode MySQL

Database default: `absensi_rfid_cpp` (dibuat otomatis jika belum ada). Skema:

```sql
CREATE TABLE persons (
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
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

CREATE TABLE attendance (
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
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
```

### Mode Excel Workbook

File: `data/absensi.xlsx`. Sheet yang digunakan:

| Sheet | Isi |
| --- | --- |
| `Siswa` | Data siswa: ID, UID RFID, NIS, Nama Lengkap, Jenis Kelamin, Kelas, No HP, Status, Foto, Dibuat |
| `Guru` | Data guru: ID, UID RFID, NIP, Nama Lengkap, Jenis Kelamin, Mapel, No HP, Status, Foto, Dibuat |
| `Absensi` | Riwayat absensi: ID, Tipe, Person ID, UID RFID, Nama, Kelas/Mapel, Tanggal, Jam Masuk, Jam Pulang, Status, Keterangan, Bukti Foto, Dibuat |
| `Info` | Metadata workbook (versi, tanggal backup, jumlah data) |
| `Admin` | Kredensial admin mode Excel: Username, Password Hash (PBKDF2-HMAC-SHA256), Salt, Iterations |

### Lokasi Data Login Admin

- **Mode MySQL**: `data/config.json` — field `admin_user`, `admin_salt`, `admin_hash`, `admin_iterations`. Password asli tidak pernah disimpan.
- **Mode Excel**: sheet **Admin** di `data/absensi.xlsx`. Saat aplikasi dibuka dalam mode Excel, sheet Admin dibaca dan disinkronkan ke `data/config.json`; perubahan dari **Pengaturan → Akun** langsung ditulis kembali ke sheet Admin.
- **Backup Excel** menyertakan sheet **Admin**; saat restore, akun admin dari sheet Admin backup ikut dipulihkan jika tersedia.
- Verifikasi password memakai **PBKDF2-HMAC-SHA256** dengan perbandingan constant-time.

### Backup, Restore & Migrasi

- **Backup Excel**: **Pengaturan → Data & Reset → Unduh Backup Excel** (sheet Siswa, Guru, Absensi, Info, Admin).
- **Restore**: **Pulihkan dari Backup** — mengganti seluruh data pada database aktif dan memulihkan akun admin dari sheet **Admin** backup jika tersedia.
- **Migrasi Excel ↔ MySQL**: **Pengaturan → Database** — menyalin seluruh siswa, guru, dan absensi ke tujuan; opsi “Salin data dari database aktif ke database tujuan” tersedia.
- **Reset Demo**: membuat ulang 12 siswa, 4 guru, dan riwayat absensi demo.
- **Hapus Semua Absensi**: menghapus riwayat absensi tanpa menghapus data siswa/guru.

## Format Import/Export

### Import Siswa/Guru

Format yang didukung: `.xlsx`, `.xlsm`, `.csv` (pemisah koma atau titik koma).

Kolom wajib: **UID RFID** dan **Nama Lengkap**.

| Kolom | Keterangan |
| --- | --- |
| UID RFID | Wajib, unik; dinormalisasi huruf besar tanpa pemisah |
| NIS / NIP | Opsional; jika kosong memakai UID |
| Nama Lengkap | Wajib |
| Jenis Kelamin | `L` / `P` |
| Kelas | Untuk siswa |
| Mapel | Untuk guru |
| No HP | Opsional |
| Status | `Aktif` / `Nonaktif` |

Contoh siap pakai tersedia di `data/contoh/`:

- `template-import-siswa.xlsx`, `template-import-guru.xlsx`
- `contoh-data-siswa.xlsx`, `contoh-data-guru.xlsx`, versi `.csv`
- `contoh-rekap-absensi.xlsx`, `contoh-rekap-absensi.csv`
- `contoh-backup-absensirfid.xlsx` (dengan sheet Admin)

Buat ulang semua contoh:

```bash
absensi_rfid.exe --export-examples
```

### Export Rekap

- **Excel (`.xlsx`)**: sheet `Rekap Absensi` + sheet `Ringkasan`.
- **CSV**: dilindungi dari formula injection (nilai berawalan `=`, `+`, `-`, `@` diberi prefix `'`).

## Aturan Absensi & RFID

- **Jam masuk** (`entry_time`, default `07:00`) dan **batas terlambat** (`late_time`, default `07:15`) dapat diatur di **Pengaturan → Absensi**.
- Scan masuk setelah `late_time` otomatis berstatus **Terlambat**.
- **Jeda pulang** (`checkout_delay_minutes`, default `1` menit): scan kedua sebelum jeda dianggap tap duplikat; setelah jeda dicatat sebagai jam pulang.
- **Tap ganda** dalam 2 detik diabaikan.
- **Kartu Nonaktif** ditolak dengan pesan peringatan.
- **Reader RFID**:
  - **USB Keyboard Wedge** (default) — reader USB bekerja tanpa konfigurasi. Kiosk menangkap karakter UID secara otomatis tanpa kolom input; UID diproses saat menerima Enter/Tab atau setelah jeda singkat jika reader tidak mengirim Enter.
  - **Serial COM** — pilih port dan baud rate (9600–115200) di **Pengaturan → Absensi**; jika gagal, aplikasi fallback ke keyboard wedge.
- **Suara beep** dapat diaktifkan/nonaktifkan di **Pengaturan → Tampilan**.

## Konfigurasi

File: `data/config.json` (dibuat otomatis; jangan dibagikan karena berisi hash/salt password admin).

| Key | Default | Keterangan |
| --- | --- | --- |
| `db_type` | `mysql` | `mysql` atau `excel` |
| `mysql.host` / `port` / `database` / `user` / `password` | `127.0.0.1` / `3306` / `absensi_rfid_cpp` / `root` / kosong | Koneksi MySQL |
| `admin_user` | `admin` | Username admin |
| `admin_salt` / `admin_hash` / `admin_iterations` | acak / hash / `12000` | Kredensial admin (PBKDF2) |
| `remember_login` | `false` | Ingat sesi admin |
| `start_in_kiosk` | `true` | Mulai aplikasi di mode kiosk tanpa login admin |
| `kiosk_fullscreen` | `true` | Kiosk layar penuh |
| `theme` | `light` | `light` atau `dark` |
| `accent` | `blue` | `blue`, `emerald`, `violet`, `amber`, `rose` |
| `sound_enabled` | `true` | Beep saat scan |
| `show_log_panel` | `true` | Panel log di sisi kanan |
| `entry_time` / `late_time` | `07:00` / `07:15` | Jam masuk & batas terlambat |
| `checkout_delay_minutes` | `1` | Jeda scan pulang (menit) |
| `reader_mode` | `keyboard` | `keyboard` atau `serial` |
| `serial_port` / `serial_baud` | `COM3` / `9600` | Konfigurasi serial |
| `school_name`, `school_npsn`, `school_address`, `headmaster` | — | Identitas sekolah |
| `school_logo` | kosong | Path relatif logo sekolah di `data/uploads/logos/` (diatur lewat **Pengaturan → Sekolah → Upload Logo**) |
| `academic_year` / `semester` | `2026/2027` / `Ganjil` | Tahun ajaran & semester |

## Opsi CLI

```text
absensi_rfid.exe --help
absensi_rfid.exe --selftest
absensi_rfid.exe --reset-demo
absensi_rfid.exe --export-examples
absensi_rfid.exe --kiosk
absensi_rfid.exe --admin
absensi_rfid.exe --screenshot <file.png> --view login|main|capture
                 [--page dashboard|siswa|guru|rekap|laporan|settings]
                 [--settings-tab 0-5] [--simulate-scan <uid>]
                 [--theme light|dark] [--size 1366x768] [--frames 20]
```

Contoh:

```bash
# Jalankan self-test backend
./absensi_rfid.exe --selftest

# Buat ulang contoh Excel di data/contoh
./absensi_rfid.exe --export-examples

# Ambil screenshot dashboard 1366x768
./absensi_rfid.exe --screenshot dashboard-1366.png --view main --page dashboard --size 1366x768

# Simulasi scan kartu untuk screenshot kiosk (bukan input reader asli)
./absensi_rfid.exe --screenshot kiosk-result.png --view capture --simulate-scan 1001000012
```

## Pengujian

```bash
./absensi_rfid.exe --selftest
```

Selftest mencakup **91 pengujian backend**:

- SHA-256, HMAC-SHA256, PBKDF2-HMAC-SHA256 (vektor uji RFC)
- Base64, normalisasi UID RFID, validasi tanggal/waktu, aritmetika tanggal
- Parser & escape CSV (termasuk proteksi formula)
- Roundtrip XLSX (UTF-8, karakter khusus)
- ExcelStorage: seed demo, CRUD, persistensi reload, sheet Admin
- App end-to-end mode Excel: login, scan masuk/pulang, debounce, dashboard, laporan, capture overview
- CRUD pengguna & absensi manual, checkout, hapus
- Export/import/backup/restore
- Migrasi Excel ↔ MySQL (database uji `absensi_rfid_cpp_selftest`)
- Mode awal kiosk & perubahan akun admin (termasuk sinkronisasi sheet Admin)
- Restore backup yang memulihkan akun admin dari sheet Admin
- Upload, simpan, dan hapus logo sekolah

## Build & Rilis

- Compiler: **Zig 0.13.0** (`zig c++` dan `zig rc`).
- C++ standard: **C++17**, optimasi `-O2`, `-DNDEBUG`.
- Link: `libmysql.lib`, `d3d11`, `dxgi`, `d3dcompiler_47`, `dwmapi`, `gdi32`, `user32`, `shell32`, `comdlg32`, `advapi32`, `ole32`.
- Subsystem: **Windows GUI** (`-mwindows -Wl,--subsystem,windows`) — tidak membuka jendela Command Prompt.
- Resource: `assets/app.rc` mengompilasi `assets/app.ico` ke dalam executable.
- DLL runtime yang disalin otomatis ke folder aplikasi: `libmysql.dll`, `libssl-3-x64.dll`, `libcrypto-3-x64.dll`.
- Output: `absensi_rfid.exe` (±2,8 MB).

## Troubleshooting

| Masalah | Solusi |
| --- | --- |
| Aplikasi tidak mau terhubung MySQL | Pastikan MySQL Laragon berjalan; cek host/port/database/user/password di **Pengaturan → Database → Uji Koneksi** |
| `libmysql.dll` / `libssl-3-x64.dll` tidak ditemukan | Pastikan ketiga DLL ada di folder yang sama dengan `absensi_rfid.exe`; jalankan `./build.sh` untuk menyalin ulang |
| Ingin login admin saat aplikasi dibuka | Matikan toggle **Mulai aplikasi di mode kiosk** di **Pengaturan → Tampilan**, atau jalankan `absensi_rfid.exe --admin` |
| Lupa password admin | Hapus `data/config.json` agar akun `admin` / `admin123` dibuat ulang; data di database tetap aman. Catat konfigurasi database sebelum menghapus |
| Reader USB tidak terbaca | Pastikan jendela kiosk aktif dan reader dalam mode keyboard wedge; UID akan terbaca otomatis tanpa form input |
| Reader serial COM gagal | Cek port dan baud rate di **Pengaturan → Absensi**; aplikasi otomatis fallback ke keyboard wedge |
| Layar kiosk tidak penuh | Aktifkan **Mode layar penuh untuk halaman kiosk absensi** di **Pengaturan → Tampilan** |
| Ingin data bersih lagi | **Pengaturan → Data & Reset → Reset ke Data Demo** atau jalankan `absensi_rfid.exe --reset-demo` |

## Keamanan

- Password admin **tidak pernah disimpan dalam bentuk plaintext**; hanya hash PBKDF2-HMAC-SHA256 + salt acak.
- `data/config.json`, `data/absensi.xlsx`, `data/uploads/`, `data/app.log`, dan `data/screenshots/` diabaikan oleh Git (lihat `.gitignore`).
- Ganti password default `admin123` sebelum digunakan di lingkungan nyata.
- Backup Excel menyertakan sheet **Admin** (hash + salt); simpan file backup di tempat aman.
- Aplikasi berjalan lokal di komputer; tidak ada koneksi internet atau telemetri.

## Lisensi & Kredit

Proyek ini dilisensikan di bawah [MIT License](LICENSE).

Terima kasih kepada proyek open source yang digunakan:

- [Dear ImGui](https://github.com/ocornut/imgui) — MIT
- [miniz](https://github.com/richgel999/miniz) — MIT
- [nlohmann/json](https://github.com/nlohmann/json) — MIT
- [stb](https://github.com/nothings/stb) — MIT / public domain
- MySQL Client Library & OpenSSL (dari instalasi MySQL/Laragon)

---

Dibuat untuk kebutuhan absensi sekolah berbasis RFID — native, cepat, dan tanpa webview.
