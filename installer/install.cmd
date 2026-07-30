@echo off
setlocal
set "TARGET=%LOCALAPPDATA%\TurboAI"
if not exist "%TARGET%" mkdir "%TARGET%"
copy /Y "TurboAI.exe" "%TARGET%\TurboAI.exe" >nul
copy /Y "README.txt" "%TARGET%\README.txt" >nul
start "TurboAI" "%TARGET%\TurboAI.exe"
endlocal
