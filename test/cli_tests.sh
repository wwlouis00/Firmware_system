#!/bin/sh
set -eu

if [ "$#" -ne 1 ]; then
    echo "Usage: $0 /path/to/ModuleTest" >&2
    exit 2
fi

binary=$(realpath "$1")
tmpdir=$(mktemp -d)
trap 'rm -rf "$tmpdir"' EXIT HUP INT TERM

"$binary" --help >"$tmpdir/help.txt"
grep -q -- '--suite <name>' "$tmpdir/help.txt"
grep -q -- '--config <path>' "$tmpdir/help.txt"

"$binary" --suite smoke --json >"$tmpdir/smoke.json"
python3 - "$tmpdir/smoke.json" <<'PY'
import json
import sys

with open(sys.argv[1], encoding="utf-8") as report_file:
    report = json.load(report_file)

assert report["suite"] == "smoke"
assert report["result"] in {"pass", "pass_with_skips", "fail"}
assert report["hostname"]
assert report["app_version"]
assert report["generated_at"].endswith("Z")
assert report["summary"]["passed"] + report["summary"]["failed"] \
    + report["summary"]["skipped"] == len(report["tests"])
assert all(isinstance(test["duration_ms"], int) for test in report["tests"])
assert "cpu_memory_stress" not in {test["name"] for test in report["tests"]}
PY

printf '%s\n' 'smoke=system_identity' >"$tmpdir/smoke.cfg"
"$binary" --suite smoke --config "$tmpdir/smoke.cfg" --json \
    >"$tmpdir/configured.json"
python3 - "$tmpdir/configured.json" <<'PY'
import json
import sys

with open(sys.argv[1], encoding="utf-8") as report_file:
    report = json.load(report_file)

assert [test["name"] for test in report["tests"]] == ["system_identity"]
PY

printf '%s\n' 'smoke=unknown_test' >"$tmpdir/invalid.cfg"
set +e
"$binary" --suite smoke --config "$tmpdir/invalid.cfg" \
    >"$tmpdir/invalid.out" 2>&1
status=$?
set -e
[ "$status" -eq 2 ]
grep -q "unknown test" "$tmpdir/invalid.out"

set +e
"$binary" --suite unknown >"$tmpdir/unknown.out" 2>&1
status=$?
set -e
[ "$status" -eq 2 ]

cat >"$tmpdir/safety.cfg" <<'EOF'
stress_max_cpu_workers=1
stress_max_memory_percent=25
stress_max_memory_mb=64
stress_default_memory_mb=32
EOF
printf '.STRESS 1 2 32\n.EXIT\n' \
    | FIRMWARE_TEST_CONFIG="$tmpdir/safety.cfg" "$binary" \
        >"$tmpdir/safety.out" 2>&1
grep -q 'Unsafe stress request' "$tmpdir/safety.out"
grep -q 'CPU workers must be' "$tmpdir/safety.out"
printf '.STRESS 1 1 128\n.EXIT\n' \
    | FIRMWARE_TEST_CONFIG="$tmpdir/safety.cfg" "$binary" \
        >"$tmpdir/memory-safety.out" 2>&1
grep -q 'Unsafe stress request' "$tmpdir/memory-safety.out"
grep -Eq 'memory request exceeds safe limit|only [0-9]+ MB available' \
    "$tmpdir/memory-safety.out"

echo "CLI regression tests passed"
