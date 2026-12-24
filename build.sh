#!/usr/bin/env bash
set -e
ZIG="${ZIG:-/e/zig-windows-x86_64-0.13.0/zig.exe}"
ROOT="$(cd "$(dirname "$0")" && pwd)"
cd "$ROOT"
mkdir -p build/obj
MYSQL_ROOT="${MYSQL_ROOT:-C:/laragon/bin/mysql/mysql-8.4.6-winx64}"
MYSQL_INC="${MYSQL_INC:-$MYSQL_ROOT/include}"
MYSQL_LIB="${MYSQL_LIB:-$MYSQL_ROOT/lib/libmysql.lib}"
MYSQL_LIBDIR="${MYSQL_LIBDIR:-$MYSQL_ROOT/lib}"
MYSQL_BIN="${MYSQL_BIN:-$MYSQL_ROOT/bin}"
INCLUDES=(-Isrc -Ivendor -Ivendor/imgui -Ivendor/imgui/backends -I"$MYSQL_INC")
CXXFLAGS=(-O2 -std=c++17 -DNDEBUG -Wno-unused-parameter -Wno-missing-field-initializers -Wno-deprecated-declarations)

echo "[1/3] Compiling miniz (C)..."
for f in vendor/miniz.c vendor/miniz_tdef.c vendor/miniz_tinfl.c vendor/miniz_zip.c; do
  out="build/obj/$(basename "$f" .c).o"
  if [ "${FORCE:-0}" != "1" ] && [ -f "$out" ] && [ "$out" -nt "$f" ]; then continue; fi
  "$ZIG" cc -O2 -Ivendor -c "$f" -o "$out" &
done
wait

echo "[2/3] Compiling C++ sources..."
SRCS=(
  src/main.cpp src/app.cpp src/logger.cpp src/util.cpp src/xlsx.cpp src/workbook.cpp src/seed.cpp
  src/excel_storage.cpp src/mysql_storage.cpp src/serial.cpp src/file_dialog.cpp
  src/ui_core.cpp src/ui_pages.cpp src/ui_data.cpp src/ui_settings.cpp src/ui_capture.cpp
  src/selftest.cpp
  vendor/imgui/imgui.cpp vendor/imgui/imgui_draw.cpp vendor/imgui/imgui_tables.cpp vendor/imgui/imgui_widgets.cpp
  vendor/imgui/backends/imgui_impl_win32.cpp vendor/imgui/backends/imgui_impl_dx11.cpp
)
pids=()
for f in "${SRCS[@]}"; do
  out="build/obj/$(echo "$f" | tr '/' '_' | sed 's/\.cpp$/.o/')"
  if [ "${FORCE:-0}" != "1" ] && [ -f "$out" ] && [ "$out" -nt "$f" ]; then continue; fi
  "$ZIG" c++ "${CXXFLAGS[@]}" "${INCLUDES[@]}" -c "$f" -o "$out" &
  pids+=($!)
  if [ "${#pids[@]}" -ge 4 ]; then
    wait "${pids[0]}" || exit 1
    pids=("${pids[@]:1}")
  fi
done
for p in "${pids[@]}"; do wait "$p" || exit 1; done

echo "[3/3] Linking..."
"$ZIG" rc /fo build/app.res assets/app.rc
"$ZIG" c++ -O2 -mwindows -Wl,--subsystem,windows build/obj/*.o build/app.res "$MYSQL_LIB" -ld3d11 -ldxgi -ld3dcompiler_47 -ldwmapi -lgdi32 -luser32 -lshell32 -lcomdlg32 -ladvapi32 -lole32 -o absensi_rfid.exe
cp -f "$MYSQL_LIBDIR/libmysql.dll" ./libmysql.dll 2>/dev/null || true
cp -f "$MYSQL_BIN/libssl-3-x64.dll" ./libssl-3-x64.dll 2>/dev/null || true
cp -f "$MYSQL_BIN/libcrypto-3-x64.dll" ./libcrypto-3-x64.dll 2>/dev/null || true
echo "Build selesai: absensi_rfid.exe"
