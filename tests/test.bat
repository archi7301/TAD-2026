@echo off
setlocal DisableDelayedExpansion
set "exe=%~1"
if not defined exe set "exe=%~dp0..\Release\TAD-2026.exe"

where py >nul 2>nul
if errorlevel 1 goto python
py -3 "%~dp0test_tad.py" "%exe%"
goto done

:python
python "%~dp0test_tad.py" "%exe%"

:done
set "status=%errorlevel%"
echo(
pause
exit /b %status%
