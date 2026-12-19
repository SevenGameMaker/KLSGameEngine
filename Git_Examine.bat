@echo off
setlocal

title KLSGameEngine - Git Examine

cd /d "%~dp0"

echo.
echo ==========================================
echo       KLSGameEngine - Git Examine
echo ==========================================
echo.

where git >nul 2>&1
if errorlevel 1 (
    echo ERROR: Git was not found in PATH.
    goto :failed
)

echo Repository:
echo   %CD%
echo.

echo ==========================================
echo       FILE STATUS
echo ==========================================
echo.

git status

echo.
echo ==========================================
echo       CHANGE SUMMARY
echo ==========================================
echo.

git diff --stat

echo.
echo ==========================================
echo       CODE DIFFERENCES
echo ==========================================
echo.

git diff

echo.
echo ==========================================
echo       UNTRACKED FILES
echo ==========================================
echo.

git ls-files --others --exclude-standard

echo.
echo ==========================================
echo       EXAMINATION COMPLETE
echo ==========================================
echo.

pause
exit /b 0

:failed
echo.
echo Git examination failed.
echo.
pause
exit /b 1