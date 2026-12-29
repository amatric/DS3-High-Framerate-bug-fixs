@echo off
if not exist "%~dp0..\release" mkdir "%~dp0..\release"
python -m ziglang c++ -target x86-windows-gnu -O2 -shared -s -fno-exceptions -fno-rtti "%~dp0DS3PhysicsFix.cpp" "%~dp0dinput8.def" -o "%~dp0..\release\dinput8.dll"
if %errorlevel% neq 0 (
    echo Build failed!
    pause
    exit /b 1
)
if exist "%~dp0..\release\dinput8.lib" del "%~dp0..\release\dinput8.lib"
echo Build succeeded: ..\release\dinput8.dll
