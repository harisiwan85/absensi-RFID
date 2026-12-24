@echo off
setlocal
cd /d "%~dp0"
if not exist "absensi_rfid.exe" (
  echo absensi_rfid.exe tidak ditemukan. Jalankan build.sh terlebih dahulu.
  pause
  exit /b 1
)
start "" "%~dp0absensi_rfid.exe"
endlocal
