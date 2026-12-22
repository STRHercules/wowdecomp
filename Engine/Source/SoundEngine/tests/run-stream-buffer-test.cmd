@echo off
rem run-stream-buffer-test.cmd OUTDIR FMODEX_LIB [new^|old [SOUND]]
setlocal
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do set VS=%%i
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
cd /d "%~1" || exit /b 1
cl /nologo /EHsc /O2 /MD /D_CRT_SECURE_NO_WARNINGS /I "%~dp0..\fmodex\src" "%~dp0StreamBufferTest.cpp" /link "%~2" winmm.lib ws2_32.lib msacm32.lib psapi.lib user32.lib advapi32.lib ole32.lib shell32.lib || exit /b 1
.\StreamBufferTest.exe %3 %4
