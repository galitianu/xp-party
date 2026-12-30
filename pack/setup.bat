@echo off
rem Copies the show to C:\party and starts it at every login.
rem an earlier copy may be running (taskkill is missing on XP Home: press Ctrl+Alt+Q first)
taskkill /f /im launcher.exe >nul 2>nul
taskkill /f /im show.exe >nul 2>nul
if not exist C:\party mkdir C:\party
copy /y "%~dp0show.exe" C:\party\ >nul
copy /y "%~dp0launcher.exe" C:\party\ >nul
copy /y "%~dp0show.ini" C:\party\ >nul
reg add "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v XPParty /d C:\party\launcher.exe /f
reg add "HKCU\Control Panel\Desktop" /v ScreenSaveActive /d 0 /f
start "" C:\party\launcher.exe
