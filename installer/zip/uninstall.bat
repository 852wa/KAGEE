@echo off
if not exist "%~dp0files\install.ps1" goto missing
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0files\install.ps1" -Uninstall
exit /b
:missing
chcp 65001 >nul
echo zip をすべて展開してから、展開したフォルダーの uninstall.bat を実行してください。
echo Please extract the whole zip first, then run uninstall.bat from the extracted folder.
pause
exit /b 1
