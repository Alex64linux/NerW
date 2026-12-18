#!/usr/bin/env python3
import csv
from pathlib import Path

ROOT = Path(__file__).resolve().parent
CSV_FILE = ROOT / "results.csv"
OUTPUT = ROOT / "BENCHMARK_COMPARISON.md"

LANGUAGES = [
    ("nerw", "NerW"),
    ("python3", "Python"),
    ("c_gcc", "C"),
    ("rust_rustc", "Rust"),
]

def main():
    if not CSV_FILE.exists():
        raise SystemExit(f"Missing file: {CSV_FILE}")

    data = {}

    with CSV_FILE.open(newline="", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            if row["status"] != "OK":
                continue

            try:
                median = float(row["median_ms"])
            except (ValueError, TypeError):
                continue

            if median <= 0:
                continue

            key = (row["group"], row["case"])
            data.setdefault(key, {})[row["lang"]] = median

    lines = [
        "# NerW Benchmark Comparison",
        "",
        "Median runtime in milliseconds. Lower is better.",
        "",
        "| Group | Workload | NerW | Python | C | Rust | Fastest |",
        "|---|---|---:|---:|---:|---:|---|",
    ]

    for (group, case), results in data.items():
        values = {
            name: results.get(key)
            for key, name in LANGUAGES
        }

        available = {
            name: value
            for name, value in values.items()
            if value is not None
        }

        fastest = (
            min(available, key=available.get)
            if available else "—"
        )

        cells = [
            f"{values[name]:.3f}" if values[name] is not None else "—"
            for _, name in LANGUAGES
        ]

        lines.append(
            f"| {group} | {case} | "
            + " | ".join(cells)
            + f" | {fastest} |"
        )

    lines += [
        "",
        "## Competitor speed relative to NerW",
        "",
        "Ratios use median runtime. Values above 1x mean the competitor "
        "is faster; below 1x mean it is slower.",
        "",
        "| Workload | Python | C | Rust |",
        "|---|---:|---:|---:|",
    ]

    for (group, case), results in data.items():
        nerw = results.get("nerw")
        if nerw is None:
            continue

        ratios = []
        for lang in ("python3", "c_gcc", "rust_rustc"):
            value = results.get(lang)
            if value is None:
                ratios.append("—")
            else:
                ratio = nerw / value
                ratios.append(f"{ratio:.2f}x")

        lines.append(
            f"| {case} | " + " | ".join(ratios) + " |"
        )

    lines += [
        "",
        "## Methodology",
        "",
        "- Source: `results.csv`",
        "- Metric: median wall-clock runtime",
        "- Startup: included",
        "- Compilation: excluded",
        "- Invalid or failed measurements: excluded",
        "- Units: milliseconds (ms)",
        "",
        "Results are specific to the tested machine and environment.",
        "Short workloads may be affected by process startup and timer noise.",
        "",
    ]

    OUTPUT.write_text("\n".join(lines), encoding="utf-8")
    print(f"Generated: {OUTPUT}")
    print(f"Valid workloads: {len(data)}")

if __name__ == "__main__":
    main()
