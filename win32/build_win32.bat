@echo off
setlocal
cd /d "%~dp0"

set "VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\2017\Community\VC\Auxiliary\Build\vcvars32.bat"
if not exist "%VCVARS%" (
    echo ERROR: Visual Studio 2017 vcvars32.bat not found.
    exit /b 1
)

call "%VCVARS%"
if errorlevel 1 exit /b 1

echo.
echo === Building OTP_RTTY_KeyTracker.exe (Win32 x86, Windows XP SP2/SP3 -> Windows 11) ===
cl /nologo /W3 /O2 /MT /arch:IA32 /D_CRT_SECURE_NO_WARNINGS /D_WIN32_WINNT=0x0501 /DWINVER=0x0501 ^
   main_win32.c audio_winmm.c ..\..\core\keybook.c ..\..\core\otp_core.c ..\..\core\rtty_dsp.c ..\..\core\wav_io.c ^
   /Fe:..\..\OTP_RTTY_KeyTracker.exe ^
   /link /SUBSYSTEM:WINDOWS,5.01 kernel32.lib user32.lib gdi32.lib winmm.lib comdlg32.lib comctl32.lib shell32.lib advapi32.lib

if errorlevel 1 (
    echo BUILD FAILED.
    exit /b 1
)

del /q main_win32.obj audio_winmm.obj keybook.obj otp_core.obj rtty_dsp.obj wav_io.obj 2>nul

echo.
echo === PE Header Summary ===
dumpbin /headers ..\..\OTP_RTTY_KeyTracker.exe | findstr /C:"machine" /C:"operating system version" /C:"subsystem"

echo.
echo === Imported DLLs ===
dumpbin /imports ..\..\OTP_RTTY_KeyTracker.exe | findstr /I ".dll"

echo.
echo Build succeeded: OTP_RTTY_KeyTracker.exe
exit /b 0
