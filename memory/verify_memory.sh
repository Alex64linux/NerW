#!/usr/bin/env bash
# verify_memory.sh - audit di memoria di NerW con ASan + LSan + UBSan.
#
# Non modifica nerw.c e non disattiva nessun controllo dei sanitizer.
# Compila una copia instrumentata in memory_audit/nerw_san ed esegue 7 casi.
#
# Uso:    ./verify_memory.sh
# Exit:   0 = tutti PASS, 1 = almeno un FAIL, 2 = compilazione fallita
#
# Variabili opzionali:
#   NERW_SRC   sorgente da compilare   (default: nerw.c accanto allo script)
#   TIMEOUT_S  timeout per caso, in s  (default: 120)
#   CC         compilatore             (default: gcc)

set -u
set -o pipefail
shopt -s nullglob

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SRC="${NERW_SRC:-$SCRIPT_DIR/nerw.c}"
WORK="${AUDIT_DIR:-$SCRIPT_DIR/memory_audit}"
REPORT="${REPORT:-$SCRIPT_DIR/memory_audit_report.txt}"
TIMEOUT_S="${TIMEOUT_S:-120}"
CC="${CC:-gcc}"
BIN="$WORK/nerw_san"
CFLAGS=(-std=c11 -O1 -g -Wall -Wextra -Wpedantic -fsanitize=address,undefined)

CASES=(empty log vars10k str1m io10m proc err_unterm)

declare -A R_STATUS R_RC R_LEAK R_TYPE R_NOTE R_DIR

# ------------------------------------------------------------------ compilazione
if [[ ! -f "$SRC" ]]; then
    echo "Sorgente non trovato: $SRC" >&2
    exit 2
fi
mkdir -p "$WORK"

echo "Compilo $SRC con sanitizer..."
"$CC" "${CFLAGS[@]}" "$SRC" -o "$BIN" \
    >"$WORK/build.stdout.log" 2>"$WORK/build.stderr.log"
BUILD_RC=$?
WARN_COUNT=$(grep -c 'warning:' "$WORK/build.stderr.log" 2>/dev/null || true)
WARN_COUNT=${WARN_COUNT:-0}

if [[ $BUILD_RC -ne 0 ]]; then
    {
        echo "NERW MEMORY AUDIT - COMPILAZIONE FALLITA"
        echo "Sorgente : $SRC"
        echo "Log      : $WORK/build.stderr.log"
    } >"$REPORT"
    echo "Compilazione fallita. Vedi $WORK/build.stderr.log" >&2
    exit 2
fi

# ------------------------------------------------------------------ generatori
prepare_case() {
    local name="$1" dir="$WORK/$1"
    rm -rf "$dir"
    mkdir -p "$dir"
    local f="$dir/input.Nerw"

    case "$name" in
        empty)
            : >"$f"
            ;;
        log)
            printf 'log "hello"\n' >"$f"
            ;;
        vars10k)
            awk 'BEGIN { for (i = 1; i <= 10000; i++) printf "let v%d be %d\n", i, i;
                         print "log \"vars ok\"" }' >"$f"
            ;;
        str1m)
            {
                printf 'let s be "'
                head -c 1048576 /dev/zero | tr '\0' 'a'
                printf '"\nlog "str ok"\n'
            } >"$f"
            ;;
        io10m)
            head -c 10485760 /dev/zero | tr '\0' 'x' >"$dir/data.in"
            {
                printf 'read "%s/data.in" into blob\n' "$dir"
                printf 'write blob to "%s/data.out"\n' "$dir"
                printf 'log "io ok"\n'
            } >"$f"
            ;;
        proc)
            printf 'run "echo hello" into out status code\nlog out code\n' >"$f"
            ;;
        err_unterm)
            printf 'log "stringa mai chiusa\n' >"$f"
            ;;
    esac
}

# ------------------------------------------------------------------ esecuzione
run_case() {
    local name="$1" expect="$2"      # expect: ok | error
    local dir="$WORK/$name"
    local out="$dir/stdout.txt" err="$dir/stderr.txt"

    prepare_case "$name"
    R_DIR[$name]="$dir"

    ASAN_OPTIONS="detect_leaks=1:exitcode=97:log_path=$dir/asan.log" \
    UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=1:log_path=$dir/ubsan.log" \
        timeout -k 5 "$TIMEOUT_S" "$BIN" "$dir/input.Nerw" \
        <"/dev/null" >"$out" 2>"$err"
    local rc=$?
    R_RC[$name]=$rc

    local asan_files=("$dir"/asan.log*) ubsan_files=("$dir"/ubsan.log*)
    local all_logs=("$err" "${asan_files[@]}" "${ubsan_files[@]}")

    local types=()
    grep -qs 'ERROR: LeakSanitizer'    "${all_logs[@]}" && types+=("LeakSanitizer")
    grep -qs 'ERROR: AddressSanitizer' "${all_logs[@]}" && types+=("AddressSanitizer")
    grep -qs 'runtime error:'          "${all_logs[@]}" && types+=("UBSan")

    local leak="-"
    if [[ ${#asan_files[@]} -gt 0 || -s "$err" ]]; then
        local m
        m=$(grep -hoE '[0-9]+ byte\(s\) leaked in [0-9]+ allocation\(s\)' \
                "$err" "${asan_files[@]}" 2>/dev/null | head -1)
        [[ -n "$m" ]] && leak="$m"
    fi
    R_LEAK[$name]="$leak"

    local type_str="nessuno"
    if [[ ${#types[@]} -gt 0 ]]; then
        type_str=$(IFS=,; echo "${types[*]}")
    fi
    R_TYPE[$name]="$type_str"

    local status="PASS" note=""

    if [[ ${#types[@]} -gt 0 ]]; then
        status="FAIL"; note="errore di memoria/UB rilevato dai sanitizer"
    elif [[ $rc -eq 124 || $rc -eq 137 ]]; then
        status="FAIL"; note="timeout (${TIMEOUT_S}s)"
    elif [[ $rc -eq 97 ]]; then
        status="FAIL"; note="exit code 97 del sanitizer senza marker nei log"
    elif [[ $rc -ge 128 ]]; then
        status="FAIL"; note="terminato da segnale (exit $rc)"
    elif [[ "$expect" == "ok" ]]; then
        if [[ $rc -ne 0 ]]; then
            status="FAIL"; note="exit code $rc inatteso (previsto 0)"
        fi
    else
        if [[ $rc -eq 0 ]]; then
            status="FAIL"; note="errore del linguaggio atteso ma exit code 0"
        elif [[ ! -s "$err" ]]; then
            status="FAIL"; note="exit $rc ma nessun messaggio di errore su stderr"
        else
            note="errore del linguaggio atteso (exit $rc), nessun errore di memoria"
        fi
    fi

    # controllo funzionale minimo (non e' un controllo di memoria)
    if [[ "$name" == "io10m" && "$status" == "PASS" ]]; then
        local sz
        sz=$(stat -c %s "$dir/data.out" 2>/dev/null || echo 0)
        if [[ $sz -lt 10485760 ]]; then
            status="FAIL"; note="data.out di $sz byte, attesi almeno 10485760"
        else
            note="data.out di $sz byte"
        fi
    fi

    R_STATUS[$name]="$status"
    R_NOTE[$name]="$note"
}

for c in "${CASES[@]}"; do
    if [[ "$c" == "err_unterm" ]]; then
        run_case "$c" error
    else
        run_case "$c" ok
    fi
done

# ------------------------------------------------------------------ report
PASS_N=0
FAIL_N=0
for c in "${CASES[@]}"; do
    if [[ "${R_STATUS[$c]}" == "PASS" ]]; then
        PASS_N=$((PASS_N + 1))
    else
        FAIL_N=$((FAIL_N + 1))
    fi
done

{
    echo "NERW MEMORY AUDIT"
    echo "================="
    echo "Data         : $(date '+%Y-%m-%d %H:%M:%S')"
    echo "Sorgente     : $SRC"
    echo "SHA256       : $(sha256sum "$SRC" | cut -d' ' -f1)"
    echo "Compilatore  : $("$CC" --version | head -1)"
    echo "Flag         : ${CFLAGS[*]}"
    echo "Warning      : $WARN_COUNT (vedi $WORK/build.stderr.log)"
    echo "Timeout/caso : ${TIMEOUT_S}s"
    echo "LeakSanitizer: attivo (detect_leaks=1), nessuna soppressione"
    echo
    for c in "${CASES[@]}"; do
        echo "[$c]"
        echo "  Esito       : ${R_STATUS[$c]}"
        echo "  Exit code   : ${R_RC[$c]}"
        echo "  Byte persi  : ${R_LEAK[$c]}"
        echo "  Sanitizer   : ${R_TYPE[$c]}"
        echo "  Nota        : ${R_NOTE[$c]}"
        echo "  Log         : ${R_DIR[$c]}/"
        echo "                (stdout.txt, stderr.txt, asan.log.*, ubsan.log.*)"
        echo
    done
    echo "RIEPILOGO: $PASS_N PASS, $FAIL_N FAIL su ${#CASES[@]} casi"
} >"$REPORT"

echo
printf '%-12s %-5s %-5s %s\n' CASO ESITO EXIT "BYTE PERSI / TIPO"
for c in "${CASES[@]}"; do
    printf '%-12s %-5s %-5s %s / %s\n' "$c" "${R_STATUS[$c]}" "${R_RC[$c]}" \
        "${R_LEAK[$c]}" "${R_TYPE[$c]}"
done
echo
echo "Riepilogo: $PASS_N PASS, $FAIL_N FAIL"
echo "Report   : $REPORT"

[[ $FAIL_N -eq 0 ]]
