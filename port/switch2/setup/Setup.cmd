@echo off
setlocal
where py.exe >nul 2>nul
if errorlevel 1 goto python
py -3 -B -X utf8 -c "import sys; sys.exit(sys.version_info < (3, 9))" >nul 2>nul
if errorlevel 1 goto python
py -3 -B -X utf8 "%~dp0prepare.py" --gui
goto done
:python
python -B -X utf8 -c "import sys; sys.exit(sys.version_info < (3, 9))" >nul 2>nul
if errorlevel 1 goto missing
python -B -X utf8 "%~dp0prepare.py" --gui
goto done
:missing
echo Install Python 3.9 or later from python.org and try again.
echo Press any key to close.
pause >nul
exit /b 1
:done
set "result=%errorlevel%"
echo Press any key to close.
pause >nul
exit /b %result%
