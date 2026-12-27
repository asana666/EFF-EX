@echo off
cd /d "C:\Users\asus\Desktop\EFF-EX\repo"
call "C:\Users\asus\Desktop\EFF-EX\toolchain\msvc-portable\msvc\setup_x64.bat" > "C:\Users\asus\Desktop\EFF-EX\repo\build_diag_v2.log" 2>&1
call build.bat >> "C:\Users\asus\Desktop\EFF-EX\repo\build_diag_v2.log" 2>&1
echo EXIT=%ERRORLEVEL% > "C:\Users\asus\Desktop\EFF-EX\repo\build_diag_v2.done"
