@echo off
setlocal
set "MINGW=C:\Program Files\CodeBlocks\MinGW\bin"
if exist "%MINGW%\g++.exe" (
    set "CXX=%MINGW%\g++.exe"
    set "WINDRES=%MINGW%\windres.exe"
) else (
    set "CXX=g++"
    set "WINDRES=windres"
)

echo Compiling Windows resources...
"%WINDRES%" campus_dash\resources\app.rc -O coff -o campus_dash\resources\app.res
if errorlevel 1 exit /b 1

echo Building MDCKendallDash.exe...
"%CXX%" -std=c++17 -O2 -Wall -Wextra -mwindows -static -static-libgcc -static-libstdc++ ^
    campus_dash\src\main.cpp ^
    campus_dash\src\CampusMap.cpp ^
    campus_dash\src\MapRenderer.cpp ^
    campus_dash\src\ScoreManager.cpp ^
    campus_dash\src\Audio.cpp ^
    campus_dash\src\Game.cpp ^
    campus_dash\resources\app.res ^
    -lgdiplus -lgdi32 -luser32 -lwinmm -o MDCKendallDash.exe
if errorlevel 1 exit /b 1

echo Build succeeded: MDCKendallDash.exe
endlocal
