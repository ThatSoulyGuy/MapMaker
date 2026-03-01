@echo off
call "D:\VisualStudio\Installs\2026\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "D:\Qt\Projects\MapMaker"
cmake --build build 2>&1
echo BUILD_EXIT_CODE=%ERRORLEVEL%
