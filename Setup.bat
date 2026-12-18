@echo off
setlocal

title KLSGameEngine Setup

echo.
echo ==========================================
echo       KLSGameEngine - Setup
echo ==========================================
echo.

rem Locate repository root and remove trailing backslash.
for %%I in ("%~dp0.") do set "KLS_ROOT=%%~fI"
cd /d "%KLS_ROOT%"

rem Default external dependencies location.
rem Default location is a sibling of the repository.
for %%I in ("%KLS_ROOT%\..\_Externals") do set "KLS_EXTERNALS=%%~fI"

echo Repository:
echo   %KLS_ROOT%
echo.
echo External dependencies:
echo   %KLS_EXTERNALS%
echo.

rem Prompt if the default directory does not exist.
if exist "%KLS_EXTERNALS%\" goto :check_externals

echo Default _Externals directory was not found.
echo.
set /p "KLS_EXTERNALS=Enter the full path to _Externals: "

:check_externals

if not exist "%KLS_EXTERNALS%\" (
    echo.
    echo ERROR: External dependencies directory not found.
    goto :failed
)

rem Check CMake.
where cmake >nul 2>&1
if errorlevel 1 (
    echo.
    echo ERROR: CMake was not found in PATH.
    goto :failed
)

echo.
echo Configuring KLSGameEngine...
echo.

cmake -S "%KLS_ROOT%" -B "%KLS_ROOT%\_Build\CMake" -G "Visual Studio 18 2026" -A x64 -DKLS_EXTERNALS_ROOT="%KLS_EXTERNALS%"

if errorlevel 1 (
    echo.
    echo ERROR: CMake configuration failed.
    goto :failed
)

echo.
echo ==========================================
echo       Setup completed successfully!
echo ==========================================
echo.
echo Build directory:
echo   %KLS_ROOT%\_Build\CMake
echo.

pause
exit /b 0

:failed
echo.
echo Setup failed. Review the error messages above.
echo.
pause
exit /b 1