# bash completion for vxc (Veroxin compiler)

_vxc_completions() {
    local cur prev words cword
    _init_completion 2>/dev/null || {
        COMPREPLY=()
        cur="${COMP_WORDS[COMP_CWORD]}"
        prev="${COMP_WORDS[COMP_CWORD-1]}"
        words=("${COMP_WORDS[@]}")
        cword=$COMP_CWORD
    }

    local commands="version check build clean --help -h --version"
    local targets="linux-x64 linux-arm64 windows-x64 windows-arm64 macos-arm64 macos-x64"

    # complete target value
    if [[ "$prev" == "-t" || "$prev" == "--target" ]]; then
        COMPREPLY=( $(compgen -W "$targets" -- "$cur") )
        return 0
    fi

    # find command (first non-option arg after vxc)
    local cmd=""
    local i
    for (( i=1; i < cword; i++ )); do
        case "${words[i]}" in
            -t|--target) ((i++)) ;; # skip target value
            --verbose|-h|--help|--version) ;;
            -* ) ;;
            *) cmd="${words[i]}"; break ;;
        esac
    done

    # no command yet: offer commands and global options
    if [[ -z "$cmd" ]]; then
        if [[ "$cur" == -* ]]; then
            COMPREPLY=( $(compgen -W "--help -h --version --verbose" -- "$cur") )
        else
            COMPREPLY=( $(compgen -W "$commands" -- "$cur") )
        fi
        return 0
    fi

    case "$cmd" in
        build)
            if [[ "$cur" == -* ]]; then
                COMPREPLY=( $(compgen -W "-t --target --verbose --help -h" -- "$cur") )
            else
                compopt -o filenames 2>/dev/null || true
                COMPREPLY=( $(compgen -f -- "$cur") )
                local filtered=() x
                for x in "${COMPREPLY[@]}"; do
                    if [[ -d "$x" || "$x" == *.vex ]]; then filtered+=("$x"); fi
                done
                COMPREPLY=("${filtered[@]}")
            fi
            ;;
        check|clean)
            if [[ "$cur" == -* ]]; then
                COMPREPLY=( $(compgen -W "--verbose --help -h" -- "$cur") )
            else
                compopt -o filenames 2>/dev/null || true
                COMPREPLY=( $(compgen -f -- "$cur") )
                local filtered=() x
                for x in "${COMPREPLY[@]}"; do
                    if [[ -d "$x" || "$x" == *.vex ]]; then filtered+=("$x"); fi
                done
                COMPREPLY=("${filtered[@]}")
            fi
            ;;
        version|--help|-h|--version)
            COMPREPLY=()
            ;;
        *)
            COMPREPLY=( $(compgen -f -- "$cur") )
            compopt -o filenames 2>/dev/null || true
            ;;
    esac
    return 0
}

complete -F _vxc_completions vxc
