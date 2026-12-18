#!/usr/bin/env python3
import csv
import os
import platform
import shutil
import statistics
import subprocess
import tempfile
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BDIR = os.path.join(ROOT, "benchmarks")
SRC_DIR = os.path.join(BDIR, "src")
NERW = os.environ.get("NERW_BIN", "/home/alex64/projects/auto-lang/native-c/nerw")
RUNS = int(os.environ.get("BENCH_RUNS", "20"))
WARMUP = int(os.environ.get("BENCH_WARMUP", "2"))

WORKLOADS = [
    ("A. Startup", "empty", "empty", ""),
    ("B. Basic", "print", "print", "ok"),
    ("B. Basic", "assign", "assign", ""),
    ("B. Basic", "reassign", "reassign", ""),
    ("B. Basic", "arith", "arith", ""),
    ("B. Basic", "concat", "concat", "hi5"),
    ("B. Basic", "cond", "cond", "ok"),
    ("C. Loops", "loop_1k", "loop_1k", "1000"),
    ("C. Loops", "loop_100k", "loop_100k", "100000"),
    ("C. Loops", "nested_100", "nested_100", "10000"),
    ("D. Data", "vars_1k", "vars_1k", "1000"),
    ("E. I/O", "io_rw", "io_rw", "hello"),
    ("F. Processes", "proc", "proc", ""),
]

def compile_artifact(cmd, label):
    if shutil.which(cmd[0]) is None:
        return None, None, f"{cmd[0]} not found in PATH"
    t0 = time.perf_counter_ns()
    p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    dt_ms = (time.perf_counter_ns() - t0) / 1e6
    if p.returncode != 0:
        return None, dt_ms, p.stderr.strip() or f"exit {p.returncode}"
    return dt_ms, dt_ms, None

def run_measured(cmd, expected_out, runs=RUNS, warmup=WARMUP):
    for _ in range(warmup):
        subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False)
    samples = []
    last_rc = None
    out_ok = True
    for _ in range(runs):
        t0 = time.perf_counter_ns()
        p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        dt_ms = (time.perf_counter_ns() - t0) / 1e6
        last_rc = p.returncode
        if p.returncode != 0:
            return None, last_rc, "FAIL_RC"
        got = p.stdout.strip()
        if expected_out != "" and got != expected_out:
            out_ok = False
        samples.append(dt_ms)
    return {
        "min": min(samples),
        "median": statistics.median(samples),
        "max": max(samples),
        "stdev": statistics.stdev(samples) if len(samples) > 1 else 0.0,
    }, last_rc, ("OK" if out_ok else "OUTPUT_DIFF")

def main():
    if not os.path.isfile(NERW) or not os.access(NERW, os.X_OK):
        raise SystemExit(f"NerW binary not executable: {NERW}")

    with tempfile.TemporaryDirectory(prefix="nerw_bench4_") as work:
        c_bin = os.path.join(work, "bench_c")
        rs_bin = os.path.join(work, "bench_rs")
        io_file = os.path.join(work, "payload.txt")

        compile_info = {}
        c_compile_ms, _, c_err = compile_artifact(
            ["gcc", "-O2", "-Wall", "-Wextra", os.path.join(SRC_DIR, "bench.c"), "-o", c_bin],
            "c_gcc",
        )
        compile_info["c_gcc"] = (c_compile_ms, c_err)

        rs_compile_ms, _, rs_err = compile_artifact(
            ["rustc", "-O", os.path.join(SRC_DIR, "bench.rs"), "-o", rs_bin],
            "rust_rustc",
        )
        compile_info["rust_rustc"] = (rs_compile_ms, rs_err)

        nerw_sources = {
            "empty": "",
            "print": 'log "ok"',
            "assign": "let x be 1",
            "reassign": "let x be 1\nlet x be 2",
            "arith": "let x be 10 - 3 + 5",
            "concat": 'let a be "hi"\nlog a + 5',
            "cond": 'if 1 is 1 then\nlog "ok"\nend',
            "loop_1k": "let s be 0\nrepeat 1000 times\nlet s be s + 1\nend\nlog s",
            "loop_100k": "let s be 0\nrepeat 100000 times\nlet s be s + 1\nend\nlog s",
            "nested_100": "let s be 0\nrepeat 100 times\nrepeat 100 times\nlet s be s + 1\nend\nend\nlog s",
            "vars_1k": "\n".join(f"let v{i} be {i}" for i in range(1, 1001)) + "\nlog v1000",
            "io_rw": f'write "hello" to "{io_file}"\nread "{io_file}" into d\nlog d',
            "proc": 'run "true"',
        }

        csv_rows = []
        table_rows = []

        for group, case, mode, expected in WORKLOADS:
            nf = os.path.join(work, f"{case}.Nerw")
            with open(nf, "w", encoding="utf-8") as f:
                f.write(nerw_sources[case] + "\n")

            cmds = {
                "nerw": [NERW, nf],
                "python3": ["python3", os.path.join(SRC_DIR, "bench.py"), mode] + ([io_file] if mode == "io_rw" else []),
                "c_gcc": [c_bin, mode] + ([io_file] if mode == "io_rw" else []) if c_compile_ms is not None else None,
                "rust_rustc": [rs_bin, mode] + ([io_file] if mode == "io_rw" else []) if rs_compile_ms is not None else None,
            }

            results = {}
            for lang in ("nerw", "python3", "c_gcc", "rust_rustc"):
                cmd = cmds[lang]
                if cmd is None:
                    err_msg = compile_info[lang][1]
                    results[lang] = None
                    csv_rows.append([group, case, lang, "UNAVAILABLE", "", "", "", "", "", err_msg, "true", "true"])
                    continue
                stats, rc, status = run_measured(cmd, expected)
                results[lang] = stats
                if stats is None:
                    csv_rows.append([group, case, lang, status, "", "", "", "", rc, "", "true", "true"])
                else:
                    csv_rows.append([
                        group, case, lang, status,
                        f"{stats['min']:.4f}", f"{stats['median']:.4f}",
                        f"{stats['max']:.4f}", f"{stats['stdev']:.4f}",
                        rc, "", "true", "true",
                    ])

            valid_meds = {k: v["median"] for k, v in results.items() if v is not None}
            fastest = min(valid_meds, key=valid_meds.get) if valid_meds else "N/A"
            n_med = valid_meds.get("nerw")

            def fmt_cell(lang):
                st = results[lang]
                if st is None:
                    return "UNAVAILABLE" if lang in compile_info else "ERR"
                return f"{st['median']:.3f}"

            def fmt_speed(lang):
                st = results[lang]
                if st is None or n_med is None or st["median"] <= 0:
                    return "N/A"
                ratio = n_med / st["median"]
                return f"{ratio:.2f}x faster"

            table_rows.append({
                "group": group,
                "case": case,
                "nerw": fmt_cell("nerw"),
                "py": fmt_cell("python3"),
                "c": fmt_cell("c_gcc"),
                "rs": fmt_cell("rust_rustc"),
                "fastest": fastest,
                "sp_nerw": "1.00x (baseline)",
                "sp_py": fmt_speed("python3"),
                "sp_c": fmt_speed("c_gcc"),
                "sp_rs": fmt_speed("rust_rustc"),
            })

    csv_path = os.path.join(BDIR, "results.csv")
    with open(csv_path, "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow([
            "group", "case", "lang", "status",
            "min_ms", "median_ms", "max_ms", "stdev_ms",
            "exit_code", "note", "startup_included", "compile_excluded",
        ])
        w.writerows(csv_rows)

    md_path = os.path.join(ROOT, "BENCHMARK_REPORT.md")
    with open(md_path, "w", encoding="utf-8") as f:
        f.write("# NerW 4-Language Benchmark Audit Report\n\n")
        f.write(f"- Host: `{platform.system()} {platform.release()} ({platform.machine()})`\n")
        f.write(f"- NerW binary: `{NERW}`\n")
        f.write(f"- Methodology: {WARMUP} warmup runs, {RUNS} measured runs, `time.perf_counter_ns()`\n")
        f.write("- Startup included: **YES** (wall-clock process execution)\n")
        f.write("- Execution-only (no process spawn): **NOT MEASURED** across external binaries (would require an in-process harness)\n")
        f.write("- Compilation time excluded from runtime: **YES**\n\n")

        f.write("## Compilation Times (Excluded from Runtime)\n")
        for k, (ms, err) in compile_info.items():
            if ms is not None:
                f.write(f"- `{k}`: {ms:.2f} ms\n")
            else:
                f.write(f"- `{k}`: **UNAVAILABLE** ({err})\n")
        f.write("\n")

        f.write("## Median Runtime Comparison (ms)\n")
        f.write("| Group | Benchmark | NerW | Python | C | Rust | Fastest |\n")
        f.write("|---|---|---:|---:|---:|---:|---|\n")
        for r in table_rows:
            f.write(f"| {r['group']} | {r['case']} | {r['nerw']} | {r['py']} | {r['c']} | {r['rs']} | {r['fastest']} |\n")
        f.write("\n")

        f.write("## Speed Relative to NerW (`median_nerw / median_lang`)\n")
        f.write("| Benchmark | NerW | Python | C | Rust |\n")
        f.write("|---|---|---|---|---|\n")
        for r in table_rows:
            f.write(f"| {r['case']} | {r['sp_nerw']} | {r['sp_py']} | {r['sp_c']} | {r['sp_rs']} |\n")
        f.write("\n")

        f.write("## Analysis Notes\n")
        f.write("- **Startup & sub-millisecond noise**: Very short workloads (`empty`, `print`, `assign`, `reassign`, `arith`, `cond`) are dominated by process spawn, dynamic linking, and timer jitter.\n")
        f.write("- **Meaningful scripting comparisons**: `loop_100k`, `nested_100`, `vars_1k`, `io_rw`, and `proc` separate language/VM work from pure startup overhead far better than `empty`.\n")
        f.write("- **Scope caveat**: No single language is universally faster across all workloads; interpret ratios alongside startup inclusion and compiler availability.\n")

    print(f"Updated {csv_path} and {md_path}")

if __name__ == "__main__":
    main()
