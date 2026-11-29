@echo off
setlocal
set "ROOT=%~dp0"

if /I "%~1"=="/uninstall" goto uninstall

reg add "HKCU\Software\Classes\.vex" /ve /t REG_SZ /d "Veroxin.Source" /f >nul
reg add "HKCU\Software\Classes\Veroxin.Source" /ve /t REG_SZ /d "Veroxin source file" /f >nul
reg add "HKCU\Software\Classes\Veroxin.Source\DefaultIcon" /ve /t REG_SZ /d "\"%ROOT%assets\icons\veroxin_vex_file_icon.ico\",0" /f >nul

reg add "HKCU\Software\Classes\.vexcfg" /ve /t REG_SZ /d "Veroxin.Config" /f >nul
reg add "HKCU\Software\Classes\Veroxin.Config" /ve /t REG_SZ /d "Veroxin native module metadata" /f >nul
reg add "HKCU\Software\Classes\Veroxin.Config\DefaultIcon" /ve /t REG_SZ /d "\"%ROOT%assets\icons\veroxin_vexcfg_icon.ico\",0" /f >nul

echo Veroxin file icons registered for the current user.
echo   .vex    -^> veroxin_vex_file_icon.ico
echo   .vexcfg -^> veroxin_vexcfg_icon.ico
goto end

:uninstall
reg delete "HKCU\Software\Classes\.vex" /f >nul 2>&1
reg delete "HKCU\Software\Classes\Veroxin.Source" /f >nul 2>&1
reg delete "HKCU\Software\Classes\.vexcfg" /f >nul 2>&1
reg delete "HKCU\Software\Classes\Veroxin.Config" /f >nul 2>&1
echo Veroxin file icon associations removed.

:end
endlocal
