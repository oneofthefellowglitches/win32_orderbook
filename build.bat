@echo off
setlocal enabledelayedexpansion
call loadenv.bat
call %msvcl_build_path%\vcvarsall.bat x64

cl ^
  /O2 ^
  /GS- ^
  /arch:AVX2 ^
  /W4 /permissive- /Tc ^
  order_book.c ^
  /link kernel32.lib user32.lib ^
  /MACHINE:X64 ^
  /NODEFAULTLIB ^
  /ENTRY:WinMainCRTStartup ^
  /SUBSYSTEM:WINDOWS ^
  /OUT:order_book.exe

pause
