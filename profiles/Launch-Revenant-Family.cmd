@echo off
setlocal
pushd "%~dp0" || exit /b 1
if "%~1"=="" goto steam
"me3\bin\me3.exe" launch -g nightreign -p "Revenant-Family.me3" -e "%~f1"
goto done
:steam
"me3\bin\me3.exe" launch -g nightreign -p "Revenant-Family.me3"
:done
set "launch_status=%errorlevel%"
popd
if "%launch_status%"=="0" exit /b 0
echo ME3 exited with code %launch_status%.
pause
exit /b %launch_status%
