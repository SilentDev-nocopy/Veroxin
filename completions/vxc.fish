# fish completion for vxc (Veroxin compiler)

function __vxc_using_command
    set -l cmd (commandline -opc)
    test (count $cmd) -gt 1; and test $cmd[2] = $argv[1]
end

function __vxc_needs_command
    set -l cmd (commandline -opc)
    test (count $cmd) -eq 1
end

set -l __vxc_commands version check build clean
set -l __vxc_targets linux-x64 linux-arm64 windows-x64 windows-arm64 macos-arm64 macos-x64

complete -c vxc -f

# commands
complete -c vxc -n __vxc_needs_command -a version -d 'Print compiler and language version'
complete -c vxc -n __vxc_needs_command -a check -d 'Parse and type-check a .vex file'
complete -c vxc -n __vxc_needs_command -a build -d 'Build a .vex file into an executable'
complete -c vxc -n __vxc_needs_command -a clean -d 'Remove generated build artifacts'

# global options
complete -c vxc -n __vxc_needs_command -s h -l help -d 'Show help'
complete -c vxc -n __vxc_needs_command -l version -d 'Print compiler version'
complete -c vxc -l verbose -d 'Print every compiler step'

# build options
complete -c vxc -n '__vxc_using_command build' -s t -l target -d 'Build target' -r -a "$__vxc_targets"
complete -c vxc -n '__vxc_using_command build' -s h -l help -d 'Show help'
complete -c vxc -n '__vxc_using_command build' -l verbose -d 'Print every compiler step'
complete -c vxc -n '__vxc_using_command build' -a '(__fish_complete_suffix .vex)' -d 'Veroxin source file'

# check/clean
complete -c vxc -n '__vxc_using_command check' -s h -l help -d 'Show help'
complete -c vxc -n '__vxc_using_command check' -l verbose -d 'Print every compiler step'
complete -c vxc -n '__vxc_using_command check' -a '(__fish_complete_suffix .vex)' -d 'Veroxin source file'

complete -c vxc -n '__vxc_using_command clean' -s h -l help -d 'Show help'
complete -c vxc -n '__vxc_using_command clean' -l verbose -d 'Print every compiler step'
complete -c vxc -n '__vxc_using_command clean' -a '(__fish_complete_suffix .vex)' -d 'Veroxin source file'
