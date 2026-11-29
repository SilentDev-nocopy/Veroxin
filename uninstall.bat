@echo off
setlocal
set "VEROXIN_ACTION=uninstall"
set "VEROXIN_ROOT=%~dp0"

if "%~1"=="" goto menu
if /I "%~1"=="1" goto mode_app
if /I "%~1"=="app" goto mode_app
if /I "%~1"=="2" goto mode_icons
if /I "%~1"=="icons" goto mode_icons
if /I "%~1"=="3" goto mode_all
if /I "%~1"=="all" goto mode_all
if /I "%~1"=="-h" goto help
if /I "%~1"=="--help" goto help
echo error: unknown option '%~1' 1>&2
goto help_error

:menu
echo What would you like to remove?
echo   1) app only (compiler exe)
echo   2) icons only (file manager + VS Code)
echo   3) everything (default)
set "CHOICE="
set /p "CHOICE=Choice [1-3, Enter=3]: "
if "%CHOICE%"=="" goto mode_all
if /I "%CHOICE%"=="3" goto mode_all
if /I "%CHOICE%"=="all" goto mode_all
if /I "%CHOICE%"=="1" goto mode_app
if /I "%CHOICE%"=="app" goto mode_app
if /I "%CHOICE%"=="2" goto mode_icons
if /I "%CHOICE%"=="icons" goto mode_icons
echo error: invalid choice '%CHOICE%' 1>&2
goto help_error

:mode_app
set "VEROXIN_MODE=app"
goto run

:mode_icons
set "VEROXIN_MODE=icons"
goto run

:mode_all
set "VEROXIN_MODE=all"
goto run

:help
echo Usage: uninstall.bat [1^|2^|3]
echo.
echo   1, app    remove only the Veroxin compiler executable
echo   2, icons  remove only the file-manager and VS Code icons
echo   3, all    remove both (default when Enter is pressed)
echo   -h        show this help
echo.
echo VEROXIN_INSTALL_DIR selects the destination directory (default: %%LOCALAPPDATA%%\Veroxin\bin).
exit /b 0

:help_error
echo Usage: uninstall.bat [1^|2^|3]
exit /b 2

:run
rem The implementation lives in install.bat so both scripts share one code path.
powershell -NoProfile -ExecutionPolicy Bypass -Command "$m = 'VEROXIN' + '_PS_BLOCK_' + 'BEGIN'; Invoke-Expression ((Get-Content -Raw '%~dp0install.bat') -split $m)[1]"
exit /b %ERRORLEVEL%
