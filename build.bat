@echo off
chcp 65001 >nul
rem 0:Tracker release build (MSYS2 UCRT64 gcc, raylib static link)
rem usage: build.bat          -> tracker.exe (no console window)
rem        build.bat debug    -> tracker.exe (console window, -g)
setlocal
cd /d "%~dp0"

set SRC=src\main.c src\gui.c src\flow.c src\setup.c src\detect.c src\warning.c ^
 src\keyword.c src\record.c src\timer.c src\point.c src\analysis.c src\ghost.c

set LIBS=-Llib -lraylib -lopengl32 -lgdi32 -lwinmm -lgdiplus -lole32 -luser32 -lshell32

set "GCC="
where gcc >nul 2>nul && set "GCC=gcc"
if not defined GCC if exist "C:\msys64\ucrt64\bin\gcc.exe" (
    rem 전체 경로만 지정하면 gcc가 쓰는 DLL을 못 찾을 수 있어 PATH에 넣음
    set "PATH=C:\msys64\ucrt64\bin;%PATH%"
    set "GCC=gcc"
)
if not defined GCC (
    echo gcc not found. Install MSYS2 UCRT64 gcc.
    pause
    exit /b 1
)

if /i "%1"=="debug" (
    set FLAGS=-g -O0 -Wall
) else (
    set FLAGS=-O2 -Wall -mwindows
)

gcc %FLAGS% -std=gnu11 -finput-charset=UTF-8 -fexec-charset=UTF-8 -Iinclude %SRC% -o tracker.exe -static %LIBS%
if errorlevel 1 (
    echo [BUILD FAILED]
    pause
    exit /b 1
)
echo [BUILD OK] tracker.exe  (assets 폴더와 같은 위치에서 실행)
pause
endlocal
