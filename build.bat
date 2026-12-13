@echo off
setlocal

set RAYLIB_DIR=C:\raylib
set OUT_EXE=plinko.exe
set "ML64_EXE=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\MSVC\14.52.37025\bin\Hostx64\x64\ml64.exe"

if not exist build mkdir build

echo [1/3] Assembling asm/board_data.asm with MASM (ml64)...
"%ML64_EXE%" /c /nologo /Fo build\board_data.obj asm\board_data.asm
if errorlevel 1 goto :fail

echo [2/3] Assembling asm/physics.asm with MASM (ml64)...
"%ML64_EXE%" /c /nologo /Fo build\physics.obj asm\physics.asm
if errorlevel 1 goto :fail

echo [3/3] Compiling src/*.cpp and linking with raylib...
g++ src/main.cpp src/renderer.cpp src/sound_fx.cpp src/ime_helper.cpp build/board_data.obj build/physics.obj -o %OUT_EXE% -Iinclude -I"%RAYLIB_DIR%\include" -L"%RAYLIB_DIR%\lib" -lraylibdll -lopengl32 -lgdi32 -lwinmm -limm32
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