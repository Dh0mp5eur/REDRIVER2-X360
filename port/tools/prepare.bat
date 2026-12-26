@echo off
rem Makes the game files from your own two Driver 2 discs: drop their .bin or .cue here,
rem or double-click and choose them. See prepare.py.
title Driver 2: prepare the game files
set "PY=%~dp0python\python.exe"
if exist "%PY%" goto run
set "PY=py"
py -3 -c "" >nul 2>nul && goto run
set "PY=python"
python -c "" >nul 2>nul && goto run
echo Python 3 is needed: https://www.python.org/downloads/
goto end
:run
"%PY%" -I -X utf8 "%~dp0prepare.py" %*
:end
echo.
pause
