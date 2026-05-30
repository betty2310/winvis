@echo off
rem ============================================================
rem  Build a C++ project (no run).  %1 = .vcxproj  %2 = config (default Debug)
rem  Builds x64 with the v145 toolset; output under <proj>\x64\<config>\.
rem ============================================================
setlocal
set "PATH=C:\Program Files (x86)\Microsoft Visual Studio\Installer;%PATH%"
call "C:\Program Files\Microsoft Visual Studio\18\Insiders\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 ( echo [build] vcvars64 failed & exit /b 1 )

set "PROJ=%~1"
set "CONFIG=%~2"
if "%CONFIG%"=="" set "CONFIG=Debug"
set "OUT=%~dp1x64\%CONFIG%\"
set "INT=%OUT%obj\"

msbuild "%PROJ%" /p:Configuration=%CONFIG% /p:Platform=x64 /nologo /v:minimal /p:OutDir="%OUT%\" /p:IntDir="%INT%\"
exit /b %errorlevel%
