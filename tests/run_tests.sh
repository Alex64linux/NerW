#!/usr/bin/env bash
set -u

NERW_BIN="${NERW_BIN:-/home/alex64/projects/auto-lang/native-c/nerw}"
TEST_TIMEOUT="${TEST_TIMEOUT:-5}"
ROOT="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d /tmp/nerw_ext.XXXXXX)"
trap 'rm -rf "$WORK"' EXIT

echo "NerW binary : $NERW_BIN"
echo "Timeout/test: ${TEST_TIMEOUT}s"

if [ ! -x "$NERW_BIN" ]; then
    echo "ERROR: NerW binary not executable: $NERW_BIN" >&2
    exit 2
fi

PASS=0
FAIL=0
SKIP=0
FAIL_IDS=()
LOG_ROWS=()

record() {
    local id="$1" bucket="$2" desc="$3" status="$4" detail="$5"
    case "$status" in
        PASS) PASS=$((PASS + 1)) ;;
        FAIL) FAIL=$((FAIL + 1)); FAIL_IDS+=("$id") ;;
        SKIP) SKIP=$((SKIP + 1)) ;;
    esac
    printf "[%-4s] %-8s (%s) %s -- %s\n" "$status" "$id" "$bucket" "$desc" "$detail"
    LOG_ROWS+=("| $id | $bucket | $desc | **$status** | $detail |")
}

run_nerw_test() {
    local id="$1" bucket="$2" desc="$3" expect_rc="$4" mode="$5" pat="$6" src_file="$7"
    local out_f="$WORK/${id}.out"
    local err_f="$WORK/${id}.err"

    timeout -k 1 "$TEST_TIMEOUT" "$NERW_BIN" "$src_file" >"$out_f" 2>"$err_f"
    local rc=$?
    local out_lines
    out_lines="$(wc -l < "$out_f")"

    if [ "$rc" -eq 124 ] || [ "$rc" -eq 137 ]; then
        record "$id" "$bucket" "$desc" "FAIL" "timeout (rc=$rc)"
        return
    fi

    local rc_ok=0
    if [ "$expect_rc" = "ANY_ERR" ]; then
        [ "$rc" -ne 0 ] && rc_ok=1
    else
        [ "$rc" -eq "$expect_rc" ] && rc_ok=1
    fi

    if [ "$rc_ok" -ne 1 ]; then
        record "$id" "$bucket" "$desc" "FAIL" "rc=$rc (expected $expect_rc) err=$(head -n1 "$err_f" | tr '\n' ' ')"
        return
    fi

    local ok=1
    case "$mode" in
        exact_out) [ "$(cat "$out_f")" = "$pat" ] || ok=0 ;;
        contains_out) grep -qF -- "$pat" "$out_f" || ok=0 ;;
        contains_err) grep -qF -- "$pat" "$err_f" || ok=0 ;;
        lines_eq) [ "$out_lines" -eq "$pat" ] || ok=0 ;;
        non_empty_out) [ -s "$out_f" ] || ok=0 ;;
        empty_out) [ ! -s "$out_f" ] || ok=0 ;;
        none) ;;
    esac

    if [ "$ok" -eq 1 ]; then
        record "$id" "$bucket" "$desc" "PASS" "rc=$rc lines=$out_lines"
    else
        record "$id" "$bucket" "$desc" "FAIL" "rc=$rc mismatch ($mode:$pat) out_len=$(wc -c < "$out_f") err=$(head -n1 "$err_f" | tr '\n' ' ')"
    fi
}

# --- Generate test fixtures ---
printf 'log ""\n' > "$ROOT/tests/lex_empty.Nerw"
printf 'log "a\\tb\\n"\n' > "$ROOT/tests/lex_escape.Nerw"
printf '# comment\nlog "ok"\n' > "$ROOT/tests/lex_comment.Nerw"
printf 'log -42\n' > "$ROOT/tests/lex_neg.Nerw"
printf 'log "ciao 🌍"\n' > "$ROOT/tests/lex_unicode.Nerw"

python3 - "$ROOT/tests/edge" << 'PYEOF'
import sys, os
d = sys.argv[1]
for name, sz in [("str_4k.Nerw", 4096), ("str_64k.Nerw", 65536), ("str_1m.Nerw", 1048576)]:
    with open(os.path.join(d, name), "w") as f:
        f.write('log "' + ('a' * sz) + '"\n')

with open(os.path.join(d, "vars_1k.Nerw"), "w") as f:
    for i in range(1, 1001):
        f.write(f"let v{i} be {i}\n")
    f.write("log v1000\n")

with open(os.path.join(d, "vars_10k.Nerw"), "w") as f:
    for i in range(1, 10001):
        f.write(f"let v{i} be {i}\n")
    f.write("log v10000\n")

with open(os.path.join(d, "deep_nest_20.Nerw"), "w") as f:
    for _ in range(20):
        f.write("if 1 is 1 then\n")
    f.write('log "deep"\n')
    for _ in range(20):
        f.write("end\n")
PYEOF

printf 'repeat 0 times\nlog "no"\nend\nlog "ok"\n' > "$ROOT/tests/edge/rep_0.Nerw"
printf 'repeat 1 times\nlog "1"\nend\n' > "$ROOT/tests/edge/rep_1.Nerw"
printf 'repeat 10000 times\nlet x be 1\nend\nlog "done"\n' > "$ROOT/tests/edge/rep_10k.Nerw"
printf 'repeat 1000000 times\nlet x be 1\nend\nlog "done"\n' > "$ROOT/tests/edge/rep_1m.Nerw"
printf 'repeat 5 times\nif 1 is 1 then\nlog "y"\nelse\nlog "n"\nend\nend\n' > "$ROOT/tests/edge/rep_if.Nerw"
printf 'let i be 0\nwhile i is less than 50\nlet i be i + 1\nend\nlog i\n' > "$ROOT/tests/edge/while_50.Nerw"

printf 'log "unterminated\n' > "$ROOT/tests/errors/unterm_str.Nerw"
printf 'log @\n' > "$ROOT/tests/errors/bad_char.Nerw"
printf 'end\n' > "$ROOT/tests/errors/extra_end.Nerw"
printf 'repeat 1 times\nlog "x"\n' > "$ROOT/tests/errors/missing_end.Nerw"
printf 'log missing_var\n' > "$ROOT/tests/errors/undef_var.Nerw"
printf 'log 10 - "x"\n' > "$ROOT/tests/errors/bad_type.Nerw"
printf 'keep k as "1"\nlet k be "2"\n' > "$ROOT/tests/errors/const_reassign.Nerw"

# Large I/O fixtures
BIG1M="$WORK/big1m.bin"
BIG10M="$WORK/big10m.bin"
EMPTY_F="$WORK/empty.bin"
: > "$EMPTY_F"
head -c 1048576 < /dev/zero | tr '\0' 'X' > "$BIG1M"
head -c 10485760 < /dev/zero | tr '\0' 'Y' > "$BIG10M"

printf 'read "%s" into d\nwrite d to "%s"\nread "%s" into d2\nlog d2\n' "$BIG1M" "$WORK/out1m.bin" "$WORK/out1m.bin" > "$ROOT/tests/edge/io_1m.Nerw"
printf 'read "%s" into d\nwrite d to "%s"\nread "%s" into d2\nlog d2\n' "$BIG10M" "$WORK/out10m.bin" "$WORK/out10m.bin" > "$ROOT/tests/edge/io_10m.Nerw"
printf 'read "%s" into e\nlog e\n' "$EMPTY_F" > "$ROOT/tests/edge/io_empty.Nerw"
printf 'read "%s" into x\n' "$WORK/does_not_exist" > "$ROOT/tests/errors/io_missing.Nerw"
printf 'write "x" to "/no_such_dir_nerw_ext/a"\n' > "$ROOT/tests/errors/io_badpath.Nerw"

# Process tests
printf 'run "echo hi" into o status s\nlog o\n' > "$ROOT/tests/proc_ok.Nerw"
printf 'run "/bin/false"\n' > "$ROOT/tests/errors/proc_fail.Nerw"
printf 'let in_s be "ping"\nrun "cat" from in_s into o\nlog o\n' > "$ROOT/tests/proc_stdin.Nerw"
printf 'run "sh -c '\''echo err >&2'\''" errors e status s\nlog e\n' > "$ROOT/tests/proc_stderr.Nerw"

# --- Execute tests ---
run_nerw_test "LEX-E01" "tests" "Empty string" 0 exact_out "" "$ROOT/tests/lex_empty.Nerw"
run_nerw_test "LEX-E02" "tests" "Escaped chars" 0 contains_out "a	b" "$ROOT/tests/lex_escape.Nerw"
run_nerw_test "LEX-E03" "tests" "Comment ignored" 0 exact_out "ok" "$ROOT/tests/lex_comment.Nerw"
run_nerw_test "LEX-E04" "tests" "Negative number" 0 exact_out "-42" "$ROOT/tests/lex_neg.Nerw"
run_nerw_test "LEX-E05" "tests" "Unicode string" 0 contains_out "🌍" "$ROOT/tests/lex_unicode.Nerw"

run_nerw_test "EDG-01" "edge" "String 4KB" 0 lines_eq 1 "$ROOT/tests/edge/str_4k.Nerw"
run_nerw_test "EDG-02" "edge" "String 64KB" 0 lines_eq 1 "$ROOT/tests/edge/str_64k.Nerw"
run_nerw_test "EDG-03" "edge" "String 1MB" 0 lines_eq 1 "$ROOT/tests/edge/str_1m.Nerw"
run_nerw_test "EDG-04" "edge" "1000 variables" 0 exact_out "1000" "$ROOT/tests/edge/vars_1k.Nerw"
run_nerw_test "EDG-05" "edge" "10000 variables" 0 exact_out "10000" "$ROOT/tests/edge/vars_10k.Nerw"
run_nerw_test "EDG-06" "edge" "Deep nesting (20)" 0 exact_out "deep" "$ROOT/tests/edge/deep_nest_20.Nerw"
run_nerw_test "EDG-07" "edge" "Repeat 0 times" 0 exact_out "ok" "$ROOT/tests/edge/rep_0.Nerw"
run_nerw_test "EDG-08" "edge" "Repeat 1 time" 0 exact_out "1" "$ROOT/tests/edge/rep_1.Nerw"
run_nerw_test "EDG-09" "edge" "Repeat 10000 times" 0 exact_out "done" "$ROOT/tests/edge/rep_10k.Nerw"
run_nerw_test "EDG-10" "edge" "Repeat 1000000 times" 0 exact_out "done" "$ROOT/tests/edge/rep_1m.Nerw"
run_nerw_test "EDG-11" "edge" "Repeat with if/else" 0 lines_eq 5 "$ROOT/tests/edge/rep_if.Nerw"
run_nerw_test "EDG-12" "edge" "While 50 iterations" 0 exact_out "50" "$ROOT/tests/edge/while_50.Nerw"
run_nerw_test "EDG-13" "edge" "IO empty file" 0 exact_out "" "$ROOT/tests/edge/io_empty.Nerw"
run_nerw_test "EDG-14" "edge" "IO 1MB roundtrip" 0 lines_eq 1 "$ROOT/tests/edge/io_1m.Nerw"
run_nerw_test "EDG-15" "edge" "IO 10MB roundtrip" 0 lines_eq 1 "$ROOT/tests/edge/io_10m.Nerw"

run_nerw_test "ERR-E01" "errors" "Unterminated string" ANY_ERR contains_err "Unterminated" "$ROOT/tests/errors/unterm_str.Nerw"
run_nerw_test "ERR-E02" "errors" "Unexpected character" ANY_ERR contains_err "Unexpected character" "$ROOT/tests/errors/bad_char.Nerw"
run_nerw_test "ERR-E03" "errors" "Extra top-level end (known loop bug)" ANY_ERR none "" "$ROOT/tests/errors/extra_end.Nerw"
run_nerw_test "ERR-E04" "errors" "Missing end" ANY_ERR contains_err "Expected 'end'" "$ROOT/tests/errors/missing_end.Nerw"
run_nerw_test "ERR-E05" "errors" "Undefined variable" ANY_ERR contains_err "Undefined variable" "$ROOT/tests/errors/undef_var.Nerw"
run_nerw_test "ERR-E06" "errors" "Invalid operand type" ANY_ERR contains_err "Expected numeric value" "$ROOT/tests/errors/bad_type.Nerw"
run_nerw_test "ERR-E07" "errors" "Constant reassignment" ANY_ERR contains_err "Cannot modify constant" "$ROOT/tests/errors/const_reassign.Nerw"
run_nerw_test "ERR-E08" "errors" "Missing file read" ANY_ERR contains_err "Cannot read" "$ROOT/tests/errors/io_missing.Nerw"
run_nerw_test "ERR-E09" "errors" "Invalid write path" ANY_ERR contains_err "Cannot write" "$ROOT/tests/errors/io_badpath.Nerw"
run_nerw_test "ERR-E10" "errors" "Failed command without status" ANY_ERR contains_err "Command failed" "$ROOT/tests/errors/proc_fail.Nerw"

run_nerw_test "PRC-E01" "tests" "Run stdout capture" 0 exact_out "hi" "$ROOT/tests/proc_ok.Nerw"
run_nerw_test "PRC-E02" "tests" "Run stdin pipe" 0 exact_out "ping" "$ROOT/tests/proc_stdin.Nerw"
run_nerw_test "PRC-E03" "tests" "Run stderr capture" 0 contains_out "err" "$ROOT/tests/proc_stderr.Nerw"

# Explicit SKIP for binary NUL payload check (documented limitation)
record "BIN-E01" "edge" "Raw NUL binary roundtrip" "SKIP" "NerW C-strings cannot represent embedded NUL bytes without syntax change"

TOTAL=$((PASS + FAIL + SKIP))
{
    echo "# NerW Extreme Suite Report"
    echo ""
    echo "- Binary: \`$NERW_BIN\`"
    echo "- Total: **$TOTAL** | PASS: **$PASS** | FAIL: **$FAIL** | SKIP: **$SKIP**"
    if [ "${#FAIL_IDS[@]}" -gt 0 ]; then
        echo "- Failing IDs: ${FAIL_IDS[*]}"
    fi
    echo ""
    echo "| ID | Bucket | Description | Status | Detail |"
    echo "|---|---|---|---|---|"
    printf '%s\n' "${LOG_ROWS[@]}"
} > "$ROOT/EXTREME_REPORT.md"

echo "Summary: TOTAL=$TOTAL PASS=$PASS FAIL=$FAIL SKIP=$SKIP"
