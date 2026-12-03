@echo off
rem POLYBREAK - build + run on Windows (MinGW gcc / llvm-mingw)
setlocal
if not exist build mkdir build

gcc -std=c11 -O2 -Wall -Wextra -Wno-unused-parameter ^
    -Ivendor\raylib\include src\*.c ^
    -Lvendor\raylib\lib -lraylib -lopengl32 -lgdi32 -lwinmm ^
    -o build\polybreak.exe

if errorlevel 1 (
    echo.
    echo BUILD FAILED - is vendor\raylib present? See README.md
    exit /b 1
)

echo Built build\polybreak.exe
start "" build\polybreak.exe
