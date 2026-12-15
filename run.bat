@echo off
REM ==========================================================================
REM  run.bat - Boot MiniOS in QEMU on Windows.
REM  Uses build\minios.iso (run build.bat first), or prebuilt\minios.iso.
REM ==========================================================================
cd /d "%~dp0"

set "QEMU=qemu-system-i386"
if exist "C:\Program Files\qemu\qemu-system-i386.exe" set "QEMU=C:\Program Files\qemu\qemu-system-i386.exe"

set "IMG=build\minios.iso"
if not exist "%IMG%" set "IMG=prebuilt\minios.iso"

echo Starting MiniOS from %IMG% ...
"%QEMU%" -cdrom "%IMG%" -m 64M
if errorlevel 1 (
    echo.
    echo [ERROR] Could not start QEMU. Install it from https://qemu.weilnetz.de/w64/
    echo         (default folder C:\Program Files\qemu)
    pause
)
