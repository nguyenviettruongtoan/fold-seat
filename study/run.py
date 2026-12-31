"""Reproduce the comparison on paired held-out unfolding seeds."""

import csv
import statistics as stats
import subprocess
from pathlib import Path

from models import prepare

METHODS = ["exact", "uniform", "single", "greedy", "flat"]


def trial(solid, variant, path, seed):
    row = dict(solid=solid, variant=variant, seed=seed)
    raw = subprocess.check_output(
        ["build/foldseat", path, str(seed)], text=True
    ).strip()
    if raw == "overlap":
        return dict(row, status="overlap")
    status, seams, *fields = raw.split(",")
    if status != "net" or len(fields) != 13:
        raise ValueError(raw)
    row.update(status=status, seams=int(seams))
    for method in METHODS:
        row[method] = int(fields.pop(0))
        row[method + "_area"] = float(fields.pop(0))
    row.update(valid=int(fields[0]), nodes=int(fields[1]), microseconds=int(fields[2]))

    def score(m):
        return row[m], row[m + "_area"]

    if max(map(score, ["uniform", "single", "greedy"])) > score("exact") or score(
        "flat"
    ) < score("exact"):
        raise AssertionError(row)
    if row["flat"] and row["valid"] and score("flat") != score("exact"):
        raise AssertionError(row)
    return row


def summary(rows):
    valid = [r for r in rows if r["status"] == "net"]
    solved = [r for r in valid if r["exact"]]
    flat = [r for r in valid if r["flat"]]
    print("attempts", len(rows), "clear", len(valid), "solved", len(solved))
    print(
        "flat",
        len(flat),
        "invalid",
        sum(not r["valid"] for r in flat),
        "strict gap",
        sum((r["flat"], r["flat_area"]) > (r["exact"], r["exact_area"]) for r in flat),
    )
    for m in ["uniform", "single", "greedy"]:
        common = [r for r in solved if r[m]]
        same = [r for r in common if r[m] == r["exact"]]
        gains = [100 * (r["exact_area"] / r[m + "_area"] - 1) for r in same]
        print(
            m,
            "complete",
            len(common),
            "same depth",
            len(same),
            "strict area wins",
            sum(g > 0 for g in gains),
            "mean gain",
            round(stats.mean(gains), 3) if gains else None,
            "area losses across depths",
            sum(r["exact_area"] < r[m + "_area"] for r in common),
        )
    if valid:
        us = [r["microseconds"] for r in valid]
        print(
            "median us",
            stats.median(us),
            "max us",
            max(us),
            "max nodes",
            max(r["nodes"] for r in valid),
        )


def main():
    rows = [
        trial(solid, variant, path, seed)
        for solid, variant, path in prepare()
        for seed in range(100, 140)
    ]
    Path("out").mkdir(exist_ok=True)
    with open("out/trials.csv", "w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=max(rows, key=len), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)
    summary(rows)
    for group in ("regular", "pressed", "tall"):
        print(group)
        summary([r for r in rows if r["variant"] == group])


if __name__ == "__main__":
    main()
