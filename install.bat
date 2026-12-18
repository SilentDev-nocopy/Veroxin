@echo off
setlocal
set "VEROXIN_ACTION=install"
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
echo What would you like to install?
echo   1) app only (build + compiler exe)
echo   2) icons only (file manager + VS Code)
echo   3) everything (default, builds the compiler)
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
echo Usage: install.bat [1^|2^|3]
echo.
echo   1, app    build and install only the Veroxin compiler executable
echo   2, icons  install only the file-manager and VS Code icons
echo   3, all    build and install both (default when Enter is pressed)
echo   -h        show this help
echo.
echo VEROXIN_INSTALL_DIR overrides the destination directory (default: %%LOCALAPPDATA%%\Veroxin\bin).
echo VEROXIN_SKIP_BUILD=1 skips the build step for app and all modes.
exit /b 0

:help_error
echo Usage: install.bat [1^|2^|3]
exit /b 2

:run
powershell -NoProfile -ExecutionPolicy Bypass -Command "$m = 'VEROXIN' + '_PS_BLOCK_' + 'BEGIN'; Invoke-Expression ((Get-Content -Raw '%~f0') -split $m)[1]"
exit /b %ERRORLEVEL%

# VEROXIN_PS_BLOCK_BEGIN
$ErrorActionPreference = 'Stop'

$action = $env:VEROXIN_ACTION
$root = $env:VEROXIN_ROOT
$mode = $env:VEROXIN_MODE

if (-not $root) { throw 'VEROXIN_ROOT is not set' }
if (-not $mode) { throw 'VEROXIN_MODE is not set' }

$themeValues = @{ iconTheme = 'Veroxin Icons'; colorTheme = 'Veroxin Dark' }
$themeSettings = @{ iconTheme = 'workbench.iconTheme'; colorTheme = 'workbench.colorTheme' }
$themeKeys = @('iconTheme', 'colorTheme')
$themePatterns = @{}
foreach ($key in $themeKeys) {
    $themePatterns[$key] = [regex]::new('"' + [regex]::Escape($themeSettings[$key]) + '"\s*:\s*"([^"]*)"')
}
$marker = '.veroxin-installed-by-install-file-icons'
$exeMarker = '.veroxin-installed-by-install.bat'
$extensionId = 'veroxin.veroxin-0.1.0'

$localBin = if ($env:LOCALAPPDATA) { Join-Path $env:LOCALAPPDATA 'Veroxin\bin' } else { Join-Path $env:USERPROFILE '.local\bin' }
$installDir = if ($env:VEROXIN_INSTALL_DIR) { $env:VEROXIN_INSTALL_DIR } else { $localBin }
$backup = if ($env:APPDATA) { Join-Path $env:APPDATA 'veroxin\vscode-theme-backup.json' } else { $null }

function Get-SettingsPaths {
    $paths = @()
    if ($env:APPDATA) {
        foreach ($name in @('Code', 'VSCodium', 'Code - Insiders')) {
            $paths += Join-Path $env:APPDATA "$name\User\settings.json"
        }
    }
    return $paths
}

function Get-ExtensionParents {
    $paths = @()
    if ($env:USERPROFILE) {
        foreach ($name in @('.vscode\extensions', '.vscode-oss\extensions', '.vscode-insiders\extensions')) {
            $paths += Join-Path $env:USERPROFILE $name
        }
    }
    return $paths
}

function Get-CurrentTheme([string]$text, [string]$key) {
    $match = $themePatterns[$key].Match($text)
    if ($match.Success) { return $match.Groups[1].Value }
    return $null
}

function Set-Theme([string]$path, [string]$key, [string]$value) {
    New-Item -ItemType Directory -Path (Split-Path -Parent $path) -Force | Out-Null
    if (Test-Path -LiteralPath $path) { $text = [System.IO.File]::ReadAllText($path) } else { $text = "{`n}`n" }
    $escaped = ConvertTo-Json -InputObject $value -Compress
    $setting = '"' + $themeSettings[$key] + '": ' + $escaped
    if ($themePatterns[$key].IsMatch($text)) {
        $updated = $themePatterns[$key].Replace($text, $setting, 1)
    } else {
        $trimmed = $text.TrimEnd()
        $index = $trimmed.LastIndexOf('}')
        if ($index -lt 0) {
            $updated = "{`n  $setting`n}`n"
        } else {
            $before = $trimmed.Substring(0, $index).TrimEnd()
            $before = $before.TrimEnd([char[]]@(',', ' ', "`r", "`n", "`t"))
            $separator = if ($before.EndsWith('{')) { '' } else { ',' }
            $updated = $before + $separator + "`n  " + $setting + "`n" + $trimmed.Substring($index) + "`n"
        }
    }
    if ($updated -ne $text) { [System.IO.File]::WriteAllText($path, $updated) }
    Write-Host "VS Code $($themeSettings[$key]) set to $value in $path"
}

function Remove-Theme([string]$path, [string]$key) {
    if (-not (Test-Path -LiteralPath $path)) { return }
    $text = [System.IO.File]::ReadAllText($path)
    $literal = '"' + $themeSettings[$key] + '": ' + (ConvertTo-Json -InputObject $themeValues[$key] -Compress)
    $pattern = '^\s*' + [regex]::Escape($literal) + '\s*,?\s*$'
    $kept = @()
    foreach ($line in ($text -split "`r?`n")) {
        if ($line -match $pattern) { continue }
        $kept += $line
    }
    $updated = [regex]::Replace(($kept -join "`n"), ',(\s*})', '$1')
    if ($updated -ne $text) { [System.IO.File]::WriteAllText($path, $updated) }
    Write-Host "VS Code $($themeSettings[$key]) reset in $path"
}

function Get-SavedThemes($value) {
    # Older backups stored a single icon theme string; newer ones store both themes.
    $saved = @{}
    if ($null -eq $value) { return $saved }
    if ($value -is [System.Management.Automation.PSCustomObject]) {
        foreach ($entry in $value.PSObject.Properties) { $saved[$entry.Name] = $entry.Value }
    } else {
        $saved['iconTheme'] = $value
    }
    return $saved
}

function Write-BuildDownloadLinks {
    Write-Host "Download the required tools from:"
    Write-Host "  CMake: https://cmake.org/download/"
    Write-Host "  LLVM and clang: https://llvm.org/downloads/"
    Write-Host "  Visual Studio Build Tools (C++): https://visualstudio.microsoft.com/downloads/"
}

function Invoke-Build {
    if ($env:VEROXIN_SKIP_BUILD -eq '1') {
        Write-Host "Skipping build (VEROXIN_SKIP_BUILD=1)"
        return
    }
    Write-Host "Building Veroxin (Release)..."
    $cmake = Get-Command cmake -ErrorAction SilentlyContinue
    if (-not $cmake) {
        Write-Host "error: cmake was not found on PATH" -ForegroundColor Red
        Write-Host "Download CMake from: https://cmake.org/download/"
        throw "Missing build dependency: cmake"
    }
    $buildDir = Join-Path $root 'build'
    & $cmake.Source -S $root -B $buildDir -DCMAKE_BUILD_TYPE=Release
    if ($LASTEXITCODE -ne 0) {
        Write-Host "error: CMake configuration failed; LLVM development files or a C++ compiler may be missing." -ForegroundColor Red
        Write-BuildDownloadLinks
        throw "CMake configuration failed"
    }
    & $cmake.Source --build $buildDir --target vxc --config Release
    if ($LASTEXITCODE -ne 0) {
        Write-Host "error: the Veroxin compiler failed to build." -ForegroundColor Red
        Write-BuildDownloadLinks
        throw "Build failed"
    }
}

function Get-BuiltExe {
    foreach ($candidate in @(
        (Join-Path $root 'build\vxc.exe'),
        (Join-Path $root 'build\Release\vxc.exe'),
        (Join-Path $root 'build\Debug\vxc.exe'),
        (Join-Path $root 'build\vxc')
    )) {
        if (Test-Path -LiteralPath $candidate) { return $candidate }
    }
    return $null
}

function Install-App {
    $exe = Get-BuiltExe
    if (-not $exe) {
        throw "Compiler not found in $root\build; run without VEROXIN_SKIP_BUILD=1 to build it"
    }
    New-Item -ItemType Directory -Path $installDir -Force | Out-Null
    Copy-Item -LiteralPath $exe -Destination (Join-Path $installDir 'vxc.exe') -Force
    Set-Content -Path (Join-Path $installDir $exeMarker) -Value 'installed by install.bat'
    $userPath = [Environment]::GetEnvironmentVariable('Path', 'User')
    if (-not $userPath) { $userPath = '' }
    if (($userPath -split ';') -notcontains $installDir) {
        $newPath = if ($userPath) { $userPath.TrimEnd(';') + ';' + $installDir } else { $installDir }
        [Environment]::SetEnvironmentVariable('Path', $newPath, 'User')
        Write-Host "Added $installDir to the user PATH (restart the shell to use it)."
    }
    Write-Host "vxc installed to $installDir\vxc.exe"
    Install-PowerShellCompletion
}

function Get-CompletionScript {
    return Join-Path $root 'completions\vxc.ps1'
}

function Install-PowerShellCompletion {
    $script = Get-CompletionScript
    if (-not (Test-Path -LiteralPath $script)) { return }
    $destDir = if ($env:APPDATA) { Join-Path $env:APPDATA 'veroxin\completions' } else { Join-Path $HOME '.config\veroxin\completions' }
    New-Item -ItemType Directory -Path $destDir -Force | Out-Null
    $dest = Join-Path $destDir 'vxc.ps1'
    Copy-Item -LiteralPath $script -Destination $dest -Force
    Write-Host "PowerShell completion installed to $dest"

    $profilePath = $PROFILE.CurrentUserAllHosts
    if (-not $profilePath) { return }
    $begin = '# VEROXIN_VXC_COMPLETION_BEGIN'
    $end = '# VEROXIN_VXC_COMPLETION_END'
    $block = @(
        $begin,
        ('$vxcCompletion = "' + $dest.Replace('"', '`"') + '"'),
        'if (Test-Path -LiteralPath $vxcCompletion) { . $vxcCompletion }',
        $end
    ) -join "`n"

    New-Item -ItemType Directory -Path (Split-Path -Parent $profilePath) -Force | Out-Null
    $text = if (Test-Path -LiteralPath $profilePath) { [System.IO.File]::ReadAllText($profilePath) } else { '' }
    $pattern = '(?ms)^\s*# VEROXIN_VXC_COMPLETION_BEGIN.*?# VEROXIN_VXC_COMPLETION_END\s*'
    if ([regex]::IsMatch($text, $pattern)) {
        $updated = [regex]::Replace($text, $pattern, $block + "`n")
    } elseif ($text.Trim().Length -eq 0) {
        $updated = $block + "`n"
    } else {
        $updated = $text.TrimEnd() + "`n`n" + $block + "`n"
    }
    if ($updated -ne $text) { [System.IO.File]::WriteAllText($profilePath, $updated) }
    Write-Host "PowerShell completion enabled in $profilePath (restart PowerShell to use it)."
}

function Uninstall-PowerShellCompletion {
    $destDir = if ($env:APPDATA) { Join-Path $env:APPDATA 'veroxin\completions' } else { Join-Path $HOME '.config\veroxin\completions' }
    $dest = Join-Path $destDir 'vxc.ps1'
    if (Test-Path -LiteralPath $dest) {
        Remove-Item -LiteralPath $dest -Force
        Write-Host "PowerShell completion removed from $dest"
    } else {
        Write-Host "PowerShell completion not present at $dest"
    }

    $profilePath = $PROFILE.CurrentUserAllHosts
    if ($profilePath -and (Test-Path -LiteralPath $profilePath)) {
        $text = [System.IO.File]::ReadAllText($profilePath)
        $pattern = '(?ms)^\s*# VEROXIN_VXC_COMPLETION_BEGIN.*?# VEROXIN_VXC_COMPLETION_END\s*'
        $updated = [regex]::Replace($text, $pattern, '')
        if ($updated -ne $text) {
            [System.IO.File]::WriteAllText($profilePath, $updated.TrimEnd() + "`n")
            Write-Host "PowerShell completion block removed from $profilePath"
        }
    }
}

function Uninstall-App {
    $markerPath = Join-Path $installDir $exeMarker
    if (-not (Test-Path -LiteralPath $markerPath)) {
        Write-Host "vxc was not installed by install.bat at $installDir; left untouched."
        return
    }
    $target = Join-Path $installDir 'vxc.exe'
    if (Test-Path -LiteralPath $target) { Remove-Item -LiteralPath $target -Force }
    Remove-Item -LiteralPath $markerPath -Force
    $userPath = [Environment]::GetEnvironmentVariable('Path', 'User')
    if ($userPath) {
        $parts = @($userPath -split ';' | Where-Object { $_ -and $_ -ne $installDir })
        [Environment]::SetEnvironmentVariable('Path', ($parts -join ';'), 'User')
    }
    Write-Host "vxc removed from $target"
    Uninstall-PowerShellCompletion
}

function Install-FileIcons {
    $vexIco = Join-Path $root 'assets\icons\veroxin_vex_file_icon.ico'
    $cfgIco = Join-Path $root 'assets\icons\veroxin_vexcfg_icon.ico'
    foreach ($file in @($vexIco, $cfgIco)) {
        if (-not (Test-Path -LiteralPath $file)) { throw "Missing icon: $file" }
    }
    $classes = 'HKCU:\Software\Classes'
    $vex = Join-Path $classes '.vex'
    $vexProg = Join-Path $classes 'Veroxin.Source'
    $vexIcon = Join-Path $vexProg 'DefaultIcon'
    $cfg = Join-Path $classes '.vexcfg'
    $cfgProg = Join-Path $classes 'Veroxin.Config'
    $cfgIcon = Join-Path $cfgProg 'DefaultIcon'

    New-Item -Path $vex -Force | Out-Null
    Set-Item -Path $vex -Value 'Veroxin.Source'
    New-Item -Path $vexProg -Force | Out-Null
    Set-Item -Path $vexProg -Value 'Veroxin source file'
    New-Item -Path $vexIcon -Force | Out-Null
    Set-Item -Path $vexIcon -Value ('"' + $vexIco + '",0')

    New-Item -Path $cfg -Force | Out-Null
    Set-Item -Path $cfg -Value 'Veroxin.Config'
    New-Item -Path $cfgProg -Force | Out-Null
    Set-Item -Path $cfgProg -Value 'Veroxin native module metadata'
    New-Item -Path $cfgIcon -Force | Out-Null
    Set-Item -Path $cfgIcon -Value ('"' + $cfgIco + '",0')

    Write-Host "Veroxin file-manager icons registered for the current user."
    Write-Host "  .vex    -> veroxin_vex_file_icon.ico"
    Write-Host "  .vexcfg -> veroxin_vexcfg_icon.ico"
}

function Uninstall-FileIcons {
    $classes = 'HKCU:\Software\Classes'
    foreach ($pair in @(
        @{ Ext = '.vex'; Prog = 'Veroxin.Source' },
        @{ Ext = '.vexcfg'; Prog = 'Veroxin.Config' }
    )) {
        $extPath = Join-Path $classes $pair.Ext
        if (Test-Path -LiteralPath $extPath) {
            $current = (Get-Item -LiteralPath $extPath).GetValue('')
            if ($current -eq $pair.Prog) { Remove-Item -LiteralPath $extPath -Recurse -Force }
            else { Write-Host "Kept $($pair.Ext); it is associated with '$current'." }
        }
        $progPath = Join-Path $classes $pair.Prog
        if (Test-Path -LiteralPath $progPath) { Remove-Item -LiteralPath $progPath -Recurse -Force }
    }
    Write-Host "Veroxin file-manager icon associations removed."
}

function Install-Vscode {
    $previous = @{}
    if ($backup -and (Test-Path -LiteralPath $backup)) {
        try {
            $saved = Get-Content -Raw $backup | ConvertFrom-Json
            foreach ($entry in $saved.PSObject.Properties) { $previous[$entry.Name] = $entry.Value }
        } catch { }
    }
    foreach ($path in Get-SettingsPaths) {
        $text = if (Test-Path -LiteralPath $path) { [System.IO.File]::ReadAllText($path) } else { '' }
        $saved = Get-SavedThemes $(if ($previous.ContainsKey($path)) { $previous[$path] } else { $null })
        foreach ($key in $themeKeys) {
            if (-not $saved.ContainsKey($key)) { $saved[$key] = Get-CurrentTheme $text $key }
            Set-Theme $path $key $themeValues[$key]
        }
        $previous[$path] = $saved
    }
    if ($backup) {
        New-Item -ItemType Directory -Path (Split-Path -Parent $backup) -Force | Out-Null
        $previous | ConvertTo-Json -Depth 4 | Set-Content -Path $backup
    }

    $source = Join-Path $root 'editors\vscode'
    if (-not (Test-Path -LiteralPath $source)) { throw "Missing extension source: $source" }
    foreach ($parent in Get-ExtensionParents) {
        $destination = Join-Path $parent $extensionId
        $markerPath = Join-Path $destination $marker
        if ((Test-Path -LiteralPath $destination) -and -not (Test-Path -LiteralPath $markerPath)) {
            Write-Host "VS Code extension already installed at $destination; left untouched"
            continue
        }
        if (Test-Path -LiteralPath $destination) { Remove-Item -Recurse -Force $destination }
        New-Item -ItemType Directory -Path $parent -Force | Out-Null
        Copy-Item -Path $source -Destination $destination -Recurse -Force
        Set-Content -Path $markerPath -Value 'installed by install.bat'
        Write-Host "VS Code extension installed to $destination"
    }
}

function Uninstall-Vscode {
    if ($backup -and (Test-Path -LiteralPath $backup)) {
        $previous = Get-Content -Raw $backup | ConvertFrom-Json
        foreach ($entry in $previous.PSObject.Properties) {
            $saved = Get-SavedThemes $entry.Value
            foreach ($key in $themeKeys) {
                if (-not $saved.ContainsKey($key)) { continue }
                if ([string]::IsNullOrEmpty($saved[$key])) { Remove-Theme $entry.Name $key }
                else { Set-Theme $entry.Name $key $saved[$key] }
            }
        }
        Remove-Item -LiteralPath $backup
    }
    foreach ($parent in Get-ExtensionParents) {
        $destination = Join-Path $parent $extensionId
        if ((Test-Path -LiteralPath $destination) -and (Test-Path -LiteralPath (Join-Path $destination $marker))) {
            Remove-Item -Recurse -Force $destination
            Write-Host "VS Code extension removed from $destination"
        }
    }
}

if ($action -eq 'install') {
    switch ($mode) {
        'app'   { Invoke-Build; Install-App }
        'icons' { Install-FileIcons; Install-Vscode }
        'all'   { Invoke-Build; Install-App; Install-FileIcons; Install-Vscode }
        default { throw "Unknown mode: $mode" }
    }
} else {
    switch ($mode) {
        'app'   { Uninstall-App }
        'icons' { Uninstall-FileIcons; Uninstall-Vscode }
        'all'   { Uninstall-App; Uninstall-FileIcons; Uninstall-Vscode }
        default { throw "Unknown mode: $mode" }
    }
}
