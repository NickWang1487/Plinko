@echo off
setlocal

set RAYLIB_DIR=C:\raylib
set OUT_EXE=plinko.exe

echo [1/2] Assembling logic.asm (x86_64 win64)...
nasm -f win64 logic.asm -o logic.obj
if errorlevel 1 goto :fail

echo [2/2] Compiling main.cpp and linking with Raylib...
g++ main.cpp logic.obj -o %OUT_EXE% ^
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