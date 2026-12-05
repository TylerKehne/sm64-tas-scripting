@echo off
rem The database viewer (analysis/db_viewer.py) on a double click, with no argument needed.
rem Once scripts\.sc_db-venv is made, its pythonw starts the viewer with no console window.
rem Before that, the newest Python starts it in this console, which shows the environment
rem being made (Python 3.11 or later) and stays open when the start fails.
setlocal
set "HERE=%~dp0"
set "PYTHONW=%HERE%..\scripts\.sc_db-venv\Scripts\pythonw.exe"
if exist "%PYTHONW%" (
    start "" "%PYTHONW%" "%HERE%db_viewer.py" %*
    exit /b 0
)
where py >nul 2>nul
if errorlevel 1 (
    python "%HERE%db_viewer.py" %*
) else (
    py -3 "%HERE%db_viewer.py" %*
)
if errorlevel 1 pause
