@echo off
rem ============================================================
rem  Build and run a GoogleTest-based native test project.
rem    %1 = path to the .vcxproj   %2 = configuration (default Debug)
rem  Builds x64 with the v145 toolset, then runs the produced .exe.
rem  Output (exe/obj) lands under <proj>\x64\<config>\ (git-ignored).
rem ============================================================
setlocal
set "PATH=C:\Program Files (x86)\Microsoft Visual Studio\Installer;%PATH%"
call "C:\Program Files\Microsoft Visual Studio\18\Insiders\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 ( echo [run-cpp-tests] vcvars64 failed & exit /b 1 )

set "PROJ=%~1"
set "CONFIG=%~2"
if "%CONFIG%"=="" set "CONFIG=Debug"
set "OUT=%~dp1x64\%CONFIG%\"
set "INT=%OUT%obj\"

rem Doubled trailing backslash so the closing quote is not escaped by msbuild.
msbuild "%PROJ%" /p:Configuration=%CONFIG% /p:Platform=x64 /nologo /v:minimal /p:OutDir="%OUT%\" /p:IntDir="%INT%\"
if errorlevel 1 ( echo [run-cpp-tests] BUILD FAILED & exit /b 2 )

echo.
echo === running %~n1.exe (%CONFIG%^|x64) ===
"%OUT%%~n1.exe"
exit /b %errorlevel%
