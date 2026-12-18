# PowerShell tab completion for vxc (Veroxin compiler)
# Install by dot-sourcing this file from your PowerShell profile, e.g.:
#   . "$HOME\.config\veroxin\completions\vxc.ps1"

$vxcCompleter = {
    param($wordToComplete, $commandAst, $cursorPosition)

    $commands = @('version', 'check', 'build', 'clean', '--help', '-h', '--version')
    $targets  = @('linux-x64', 'linux-arm64', 'windows-x64', 'windows-arm64', 'macos-arm64', 'macos-x64')

    $elements = @($commandAst.CommandElements | ForEach-Object { $_.Extent.Text })
    $args = @()
    if ($elements.Count -gt 1) { $args = @($elements[1..($elements.Count - 1)]) }

    # Determine the previous token (ignore the word currently being completed).
    $prev = ''
    $effective = @($args)
    if ($wordToComplete -and $effective.Count -gt 0 -and $effective[$effective.Count - 1] -eq $wordToComplete) {
        if ($effective.Count -gt 1) { $prev = $effective[$effective.Count - 2] }
        $effective = if ($effective.Count -gt 1) { @($effective[0..($effective.Count - 2)]) } else { @() }
    } elseif ($effective.Count -gt 0) {
        $prev = $effective[$effective.Count - 1]
    }

    # Complete target value.
    if ($prev -eq '-t' -or $prev -eq '--target') {
        foreach ($t in $targets) {
            if ($t -like "$wordToComplete*") {
                [System.Management.Automation.CompletionResult]::new($t, $t, 'ParameterValue', "target: $t")
            }
        }
        return
    }

    # Find the subcommand (first non-option token, skipping -t value).
    $cmd = ''
    for ($i = 0; $i -lt $effective.Count; $i++) {
        $a = $effective[$i]
        if ($a -eq '-t' -or $a -eq '--target') { $i++; continue }
        if ($a -like '-*') { continue }
        $cmd = $a
        break
    }

    $completeVexFiles = {
        param($prefix)
        $dir = Split-Path -Parent $prefix
        $leaf = Split-Path -Leaf $prefix
        if (-not $dir) { $dir = '.' }
        $search = Join-Path $dir "$leaf*"
        $items = @(Get-ChildItem -Path $search -ErrorAction SilentlyContinue)
        foreach ($item in $items) {
            if (-not $item.PSIsContainer -and $item.Name -notlike '*.vex') { continue }
            $text = if ($dir -eq '.') { $item.Name } else { Join-Path $dir $item.Name }
            if ($item.PSIsContainer) { $text = $text + [IO.Path]::DirectorySeparatorChar }
            $listText = $item.Name
            [System.Management.Automation.CompletionResult]::new($text, $listText, 'ProviderItem', $item.FullName)
        }
    }

    if (-not $cmd) {
        $candidates = @($commands) + @('--verbose')
        foreach ($c in $candidates) {
            if ($c -like "$wordToComplete*") {
                $kind = if ($c -like '-*') { 'ParameterName' } else { 'Command' }
                [System.Management.Automation.CompletionResult]::new($c, $c, $kind, $c)
            }
        }
        return
    }

    switch ($cmd) {
        'build' {
            if ($wordToComplete -like '-*') {
                foreach ($o in @('-t', '--target', '--verbose', '--help', '-h')) {
                    if ($o -like "$wordToComplete*") {
                        [System.Management.Automation.CompletionResult]::new($o, $o, 'ParameterName', $o)
                    }
                }
            } else {
                & $completeVexFiles $wordToComplete
            }
        }
        { $_ -in @('check', 'clean') } {
            if ($wordToComplete -like '-*') {
                foreach ($o in @('--verbose', '--help', '-h')) {
                    if ($o -like "$wordToComplete*") {
                        [System.Management.Automation.CompletionResult]::new($o, $o, 'ParameterName', $o)
                    }
                }
            } else {
                & $completeVexFiles $wordToComplete
            }
        }
        default { }
    }
}

Register-ArgumentCompleter -CommandName vxc -ScriptBlock $vxcCompleter
Register-ArgumentCompleter -CommandName vxc.exe -ScriptBlock $vxcCompleter
