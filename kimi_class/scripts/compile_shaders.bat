@echo off
setlocal

REM This batch file is located at RealEngine/kimi_class/scripts/
REM Auto-detect RealEngine root as the grandparent directory.
set RE_ENGINE_ROOT=%~dp0..\..
set DXC=%RE_ENGINE_ROOT%\bin\dxc.exe

if not exist "%DXC%" (
    echo ERROR: dxc.exe not found at "%DXC%"
    echo Please make sure RealEngine is built or downloaded and bin/dxc.exe exists.
    exit /b 1
)

set SHADER_DIR=%~dp0..\shaders
set OUT_DIR=%SHADER_DIR%\restir_gi\compiled

if not exist "%OUT_DIR%" mkdir "%OUT_DIR%"

echo Compiling ReSTIR GI shaders...
echo Using dxc: %DXC%

"%DXC%" -T cs_6_6 -E main -HV 2021 -enable-16bit-types -Fo "%OUT_DIR%\initial_sampling.cso" "%SHADER_DIR%\restir_gi\initial_sampling.hlsl"
if %errorlevel% neq 0 goto error

"%DXC%" -T cs_6_6 -E main -HV 2021 -enable-16bit-types -Fo "%OUT_DIR%\temporal_resampling.cso" "%SHADER_DIR%\restir_gi\temporal_resampling.hlsl"
if %errorlevel% neq 0 goto error

"%DXC%" -T cs_6_6 -E main -HV 2021 -enable-16bit-types -Fo "%OUT_DIR%\spatial_resampling.cso" "%SHADER_DIR%\restir_gi\spatial_resampling.hlsl"
if %errorlevel% neq 0 goto error

"%DXC%" -T cs_6_6 -E main -HV 2021 -enable-16bit-types -Fo "%OUT_DIR%\restir_resolve.cso" "%SHADER_DIR%\restir_gi\restir_resolve.hlsl"
if %errorlevel% neq 0 goto error

"%DXC%" -T cs_6_6 -E main -HV 2021 -enable-16bit-types -D ENABLE_RESTIR=1 -Fo "%OUT_DIR%\restir_resolve_restir.cso" "%SHADER_DIR%\restir_gi\restir_resolve.hlsl"
if %errorlevel% neq 0 goto error

"%DXC%" -T cs_6_6 -E main -HV 2021 -enable-16bit-types -D ENABLE_RESTIR=1 -D OUTPUT_SH=1 -Fo "%OUT_DIR%\restir_resolve_sh.cso" "%SHADER_DIR%\restir_gi\restir_resolve.hlsl"
if %errorlevel% neq 0 goto error

"%DXC%" -T cs_6_6 -E main -HV 2021 -enable-16bit-types -D ENABLE_RESTIR=1 -D OUTPUT_RAYDIRECTION=1 -Fo "%OUT_DIR%\restir_resolve_ray.cso" "%SHADER_DIR%\restir_gi\restir_resolve.hlsl"
if %errorlevel% neq 0 goto error

echo.
echo All shaders compiled successfully to %OUT_DIR%
goto end

:error
echo.
echo ERROR: Shader compilation failed.
exit /b 1

:end
endlocal
