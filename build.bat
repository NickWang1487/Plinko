@echo off
setlocal

set RAYLIB_DIR=C:\raylib
set OUT_EXE=plinko.exe

if not exist build mkdir build

echo [1/3] Assembling asm/board_data.asm...
nasm -f win64 asm/board_data.asm -o build/board_data.obj
if errorlevel 1 goto :fail

echo [2/3] Assembling asm/physics.asm...
nasm -f win64 asm/physics.asm -o build/physics.obj
if errorlevel 1 goto :fail

echo [3/3] Compiling src/*.cpp and linking with Raylib...
g++ src/main.cpp src/renderer.cpp build/board_data.obj build/physics.obj -o %OUT_EXE% ^
    -Iinclude ^
    -I"%RAYLIB_DIR%\include" ^
    -L"%RAYLIB_DIR%\lib" ^
    -lraylib -lopengl32 -lgdi32 -lwinmm
if errorlevel 1 goto :fail

echo Build succeeded! Running %OUT_EXE%...
%OUT_EXE%
goto :end

:fail
echo.
echo Build FAILED. Please check the error messages above.
exit /b 1

:end
endlocal