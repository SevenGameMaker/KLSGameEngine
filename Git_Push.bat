@echo off
setlocal

title KLSGameEngine - Git Push

cd /d "%~dp0"

echo.
echo ==========================================
echo        KLSGameEngine - Git Push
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

echo Checking repository status...
echo.

git status

echo.
echo Staging all changes...
echo.

git add -A
if errorlevel 1 goto :failed

rem Check whether there is anything to commit.
git diff --cached --quiet
if errorlevel 2 goto :failed
if errorlevel 1 goto :commit_changes

echo.
echo No changes to commit.
echo Checking GitHub for pending pushes...
echo.

git push origin main
if errorlevel 1 goto :failed

goto :success

:commit_changes

echo.
set /p "COMMIT_MESSAGE=Enter commit description: "

if not defined COMMIT_MESSAGE set "COMMIT_MESSAGE=Update KLSGameEngine"

echo.
echo Creating commit:
echo   %COMMIT_MESSAGE%
echo.

git commit -m "%COMMIT_MESSAGE%"
if errorlevel 1 goto :failed

echo.
echo Pushing changes to GitHub...
echo.

git push origin main
if errorlevel 1 goto :failed

:success

echo.
echo ==========================================
echo          GITHUB UPDATE COMPLETE
echo ==========================================
echo.

git status

echo.
pause
exit /b 0

:failed

echo.
echo ==========================================
echo              GIT ERROR
echo ==========================================
echo.
echo An operation failed. Review the messages above.
echo Your changes have not been intentionally discarded.
echo.

pause
exit /b 1