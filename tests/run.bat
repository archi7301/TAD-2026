@echo off
setlocal DisableDelayedExpansion
set "exe=%~dp0..\Release\TAD-2026.exe"
set "src=%~1"
if not defined src set "src=%~dp0final.tad"

set "status=2"
if not exist "%exe%" (
    echo EXE not found: "%exe%"
    goto done
)
if not exist "%src%" (
    echo Source not found: "%src%"
    goto done
)

"%exe%" "-in:%src%" -run
set "status=%errorlevel%"

:done
echo(
echo Exit code: %status%
pause
exit /b %status%
