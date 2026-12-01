@echo off
rem 0:Tracker release build (MSYS2 UCRT64 gcc, raylib static link)
rem usage: build.bat          -> tracker.exe (no console window)
rem        build.bat debug    -> tracker.exe (console window, -g)
setlocal
cd /d "%~dp0"

set SRC=src\main.c src\gui.c src\flow.c src\setup.c src\detect.c src\warning.c ^
 src\keyword.c src\record.c src\timer.c src\point.c src\analysis.c src\ghost.c

set LIBS=-Llib -lraylib -lopengl32 -lgdi32 -lwinmm -lgdiplus -lole32 -luser32 -lshell32

if /i "%1"=="debug" (
    set FLAGS=-g -O0 -Wall
) else (
    set FLAGS=-O2 -Wall -mwindows
)

gcc %FLAGS% -std=gnu11 -finput-charset=UTF-8 -fexec-charset=UTF-8 -Iinclude %SRC% -o tracker.exe -static %LIBS%
if errorlevel 1 (
    echo [BUILD FAILED]
    exit /b 1
)
echo [BUILD OK] tracker.exe  (assets 폴더와 같은 위치에서 실행)
endlocal
