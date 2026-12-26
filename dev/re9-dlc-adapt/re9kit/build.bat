@echo off
rem Needs: py -m pip install ziglang
cd /d "%~dp0"
if not exist build mkdir build
py -m ziglang c++ -target x86_64-windows-gnu -std=c++20 -O2 -static src\main.cpp -o build\re9kit.exe || exit /b 1
py -m ziglang c++ -target x86_64-windows-gnu -std=c++20 -O2 -static test\fake_game.cpp -o build\fake_game.exe || exit /b 1
echo OK: build\re9kit.exe
