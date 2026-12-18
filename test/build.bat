@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
cl /nologo /MD /O2 /DWIN32 /I "..\..\src" test_recv.c /link /LIBPATH:"..\..\player-windows\x64\Release" fanplayer.lib user32.lib gdi32.lib /OUT:test_recv.exe
echo BUILD_EXIT=%ERRORLEVEL%
