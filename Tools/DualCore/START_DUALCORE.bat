@echo off
cd /d "%~dp0"
where pyw >nul 2>nul && (start "" pyw -3 start.py %* & exit /b)
where pythonw >nul 2>nul && (start "" pythonw start.py %* & exit /b)
echo Nie znaleziono Pythona 3. Zainstaluj go z https://www.python.org/downloads/ i zaznacz "Add python.exe to PATH".
pause
