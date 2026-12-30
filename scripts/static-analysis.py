"""Run clang-tidy with CMake flags and annotate failing checks on GitHub."""
import argparse
import concurrent.futures
import json
import os
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
PROJECT = {"client", "engine", "server", "shared", "tests"}
BUILD = ROOT / "build/release"
DIAGNOSTIC = re.compile(r"^(.+?):(\d+):(\d+): (?:fatal error|error|warning): (.*)$")


def project_path(name):
    path = (ROOT / name).resolve()
    if path != ROOT and path.is_relative_to(ROOT) and path.relative_to(ROOT).parts[0] in PROJECT:
        return path.relative_to(ROOT).as_posix()
    return None


def annotate(output, seen):
    for line in output.splitlines():
        match = DIAGNOSTIC.match(line)
        if not match or line in seen:
            continue
        filename, row, col, message = match.groups()
        path = project_path(filename)
        if path:
            seen.add(line)
            path = path.replace("%", "%25").replace(",", "%2C").replace(":", "%3A")
            print(f"::error file={path},line={row},col={col}::{message.replace('%', '%25')}")


def scan(tidy, jobs):
    subprocess.run([tidy, "--verify-config"], cwd=ROOT, check=True)
    entries = json.loads((BUILD / "compile_commands.json").read_text(encoding="utf-8"))
    sources = sorted({name for entry in entries
                      if (name := project_path(Path(entry["directory"]) / entry["file"]))
                      and name.endswith((".cpp", ".cxx", ".cc"))})
    if not sources:
        raise RuntimeError("No project sources in compile_commands.json")
    print(f"Checking {len(sources)} C++ files using {jobs} workers", flush=True)

    def check(source):
        result = subprocess.run([tidy, "--quiet", "-p", str(BUILD), source], cwd=ROOT,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                encoding="utf-8", errors="replace")
        return source, result

    failed = 0
    seen = set()
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
        for index, (source, result) in enumerate(pool.map(check, sources), 1):
            if result.returncode:
                failed += 1
                print(f"clang-tidy failed on {source} (exit {result.returncode})")
                for line in result.stdout.splitlines():
                    print("  | " + line)
                if os.environ.get("GITHUB_ACTIONS") == "true":
                    annotate(result.stdout, seen)
            if index % 10 == 0:
                print(f"Checked {index}/{len(sources)}", flush=True)
    print(f"Checked {len(sources)} files, {failed} failed")
    return int(failed != 0)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tidy", required=True)
    parser.add_argument("--jobs", type=int, required=True)
    args = parser.parse_args()
    sys.exit(scan(args.tidy, args.jobs))
