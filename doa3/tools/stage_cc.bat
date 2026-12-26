@echo off
rem Syntax-only compile check of game source files with the Release build's
rem includes and defines (cl /Zs: no object, no pdb, nothing written to
rem build/). For parallel stage agents that must not run msbuild on the
rem shared build directory. Usage: tools\stage_cc.bat src\game\recomp\kokuan.c [more.c ...]
setlocal
set ROOT=%~dp0..
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
set INC=/I"%ROOT%\src\game\recomp\gen" /I"%ROOT%\src" /I"%ROOT%\src\game" /I"%ROOT%\src\game\recomp" /I"%ROOT%\third_party" /I"%ROOT%\src\nv2a" /I"%ROOT%\src\platform" /I"%ROOT%\src\kernel" /I"%ROOT%\src\d3d" /I"%ROOT%\src\audio" /I"%ROOT%\src\input" /I"%ROOT%\src\ui"
set DEF=/DWIN32 /D_WINDOWS /DNDEBUG /DDOA3_LOCAL_REGS=1 /D_CRT_SECURE_NO_WARNINGS /DWIN32_LEAN_AND_MEAN /DNOMINMAX
set RC=0
:loop
if "%~1"=="" goto done
cl /nologo /Zs /W3 /std:c11 %INC% %DEF% "%ROOT%\%~1"
if errorlevel 1 set RC=1
shift
goto loop
:done
exit /b %RC%
