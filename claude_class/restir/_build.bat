@echo off
setlocal

call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 (
    echo FAILED to invoke vcvars64.bat
    exit /b 1
)
echo vcvars OK, CMake version:
cmake --version
echo --- configuring ---
cmake -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 exit /b 1
echo --- building ---
cmake --build build --config Release
if errorlevel 1 exit /b 1
echo --- done ---
echo.
echo Built binaries in bin\:
if exist bin\Class1_ReSTIR_Edu.exe echo   bin\Class1_ReSTIR_Edu.exe
if exist bin\Class2_ReSTIR_Edu.exe echo   bin\Class2_ReSTIR_Edu.exe
if exist bin\Class3_ReSTIR_Edu.exe echo   bin\Class3_ReSTIR_Edu.exe
if exist bin\Class4_ReSTIR_Edu.exe echo   bin\Class4_ReSTIR_Edu.exe
if exist bin\Class5_ReSTIR_Edu.exe echo   bin\Class5_ReSTIR_Edu.exe
if exist bin\Class6_ReSTIR_Edu.exe echo   bin\Class6_ReSTIR_Edu.exe
