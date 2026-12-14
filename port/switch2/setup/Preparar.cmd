@echo off
setlocal
where py.exe >nul 2>nul
if errorlevel 1 goto python
py -3 -B -X utf8 "%~dp0prepare.py" --gui
goto done
:python
python -B -X utf8 -c "import sys; sys.exit(sys.version_info < (3, 9))" >nul 2>nul
if errorlevel 1 goto missing
python -B -X utf8 "%~dp0prepare.py" --gui
goto done
:missing
echo Instala Python 3.9 o posterior desde python.org y vuelve a intentarlo.
echo Install Python 3.9 or later from python.org and try again.
pause
exit /b 1
:done
set "result=%errorlevel%"
pause
exit /b %result%
