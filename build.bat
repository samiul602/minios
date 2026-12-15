@echo off
REM ==========================================================================
REM  build.bat - Build MiniOS on Windows using Docker Desktop.
REM  Docker gives us a small Linux environment with gcc, nasm and GRUB tools,
REM  so you do NOT need to install Linux yourself.
REM  Result: build\minios.iso  (and build\kernel.bin)
REM ==========================================================================
cd /d "%~dp0"

where docker >nul 2>nul
if errorlevel 1 (
    echo [ERROR] Docker is not installed or not in PATH.
    echo         Install Docker Desktop: https://www.docker.com/products/docker-desktop/
    pause
    exit /b 1
)

echo [1/2] Preparing build environment (first time takes a few minutes)...
docker build -t minios-build . || goto :error

echo [2/2] Compiling the kernel...
docker run --rm -v "%cd%":/src minios-build make || goto :error

echo.
echo Build OK!  Output: build\minios.iso
echo Now run:   run.bat
exit /b 0

:error
echo.
echo [ERROR] Build failed. Is Docker Desktop running?
pause
exit /b 1
