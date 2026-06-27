@echo off
setlocal

call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
set BIN_DIR=%~dp0bin

if not exist "%BIN_DIR%\Class1_ReSTIR_Edu.exe" (
    echo No binaries found. Run _build.bat first.
    exit /b 1
)

echo =============================================================
echo  Running the 6 ReSTIR class demos in sequence
echo =============================================================
echo.

echo --- Class 1: Why ReSTIR? The 1-Sample Miracle ---
"%BIN_DIR%\Class1_ReSTIR_Edu.exe"
echo.

echo --- Class 2: The Reservoir Data Model ---
"%BIN_DIR%\Class2_ReSTIR_Edu.exe"
echo.

echo --- Class 3: Stage 1 - Initial Sampling ---
"%BIN_DIR%\Class3_ReSTIR_Edu.exe"
echo.

echo --- Class 4: Stage 2 - Temporal Resampling ---
"%BIN_DIR%\Class4_ReSTIR_Edu.exe"
echo.

echo --- Class 5: Stages 3 & 4 - Spatial Resampling ---
"%BIN_DIR%\Class5_ReSTIR_Edu.exe"
echo.

echo --- Class 6: Stage 5 - Resolve + Denoiser Handoff ---
"%BIN_DIR%\Class6_ReSTIR_Edu.exe"
echo.

echo --- all 6 demos finished ---
