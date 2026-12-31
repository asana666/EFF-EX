@echo off
setlocal
pushd "%~dp0..\.."
set "leg_vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%i in (`"%leg_vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
if not exist bin\leg-fit mkdir bin\leg-fit
cl /nologo /utf-8 /O2 /MT /EHsc /std:c++17 /Fobin\leg-fit\smoke.obj tools\diagnostics\leg_fit_smoke.cpp /Febin\leg-fit\smoke.exe
set "leg_result=%errorlevel%"
popd
exit /b %leg_result%
