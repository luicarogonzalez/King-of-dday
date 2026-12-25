@echo off
"C:\Program Files\Microsoft Visual Studio\2022\Enterprise\MSBuild\Current\Bin\amd64\MSBuild.exe" quake2.vcxproj /p:Configuration=Release /p:Platform=Win32 /p:PlatformToolset=v143 /t:Rebuild
if %ERRORLEVEL% NEQ 0 (
    echo BUILD FAILED
    exit /b 1
)
echo.
echo r1q2.exe built successfully: Release\r1q2.exe
