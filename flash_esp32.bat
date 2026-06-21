@echo off
setlocal enabledelayedexpansion

:: 1. Lấy tham số truyền vào
set PORT=%1
set BUILD_DIR=%2

:: 2. Gán giá trị mặc định cho mạch bơm tiêm nếu không truyền tham số
if "%PORT%"=="" set PORT=COM10
if "%BUILD_DIR%"=="" set BUILD_DIR=D:\pc\Documents\Micropump\Newversion\idf\Dual_Syringe_pump_idf\build

set LOGFILE=%~dp0flash_log.txt

echo. > "%LOGFILE%"
echo [INFO] Port: %PORT% >> "%LOGFILE%"
echo [INFO] Build dir: %BUILD_DIR% >> "%LOGFILE%"

:: ── Build Firmware ──
echo [INFO] Dang bien dich (build) code moi nhat... >> "%LOGFILE%"
echo [INFO] Vui long doi vai giay den vai phut... >> "%LOGFILE%"

:: Build project, ép thư mục build về đúng đường dẫn
call idf.py build -B "%BUILD_DIR%" >> "%LOGFILE%" 2>&1

if errorlevel 1 (
    echo [ERROR] Build that bai! Hay kiem tra file log. >> "%LOGFILE%"
    type "%LOGFILE%" & exit /b 1
)
echo [INFO] Build thanh cong! >> "%LOGFILE%"

:: ── Kiểm tra file ──
if not exist "%BUILD_DIR%\bootloader\bootloader.bin" (
    echo [ERROR] Khong tim thay bootloader.bin >> "%LOGFILE%"
    type "%LOGFILE%" & exit /b 1
)
if not exist "%BUILD_DIR%\partition_table\partition-table.bin" (
    echo [ERROR] Khong tim thay partition-table.bin >> "%LOGFILE%"
    type "%LOGFILE%" & exit /b 1
)
if not exist "%BUILD_DIR%\Syringe_pump.bin" (
    echo [ERROR] Khong tim thay Syringe_pump.bin >> "%LOGFILE%"
    type "%LOGFILE%" & exit /b 1
)

echo [INFO] Tat ca file bin OK >> "%LOGFILE%"
echo [INFO] Dang nap code vao ESP32... >> "%LOGFILE%"

:: ── Flash ──
python -m esptool --chip esp32 --port %PORT% --baud 460800 --before default_reset --after hard_reset write_flash --flash_mode dio --flash_freq 40m --flash_size detect 0x1000 "%BUILD_DIR%\bootloader\bootloader.bin" 0x8000 "%BUILD_DIR%\partition_table\partition-table.bin" 0x10000 "%BUILD_DIR%\Syringe_pump.bin" >> "%LOGFILE%" 2>&1

if errorlevel 1 (
    echo [ERROR] esptool that bai. Kiem tra lai ket noi cong %PORT% >> "%LOGFILE%"
    type "%LOGFILE%" & exit /b 1
)

echo [SUCCESS] Nap code thanh cong! >> "%LOGFILE%"
type "%LOGFILE%"
exit /b 0