#!/usr/bin/env bash
# Runs one libFuzzer target with fixed limits. FUZZ_SEED repeats the seed of an earlier run.
set -euo pipefail

if [ "$#" -ne 5 ]; then
    echo "usage: $0 <binary> <corpus folder> <dictionary> <seconds> <artifact folder>" >&2
    exit 2
fi
binary=$1
corpus=$2
dictionary=$3
seconds=$4
artifacts=$5

# libFuzzer reads a total time of 0 as no limit.
if ! [[ "$seconds" =~ ^[1-9][0-9]*$ ]]; then
    echo "the time must be a positive number of seconds: '$seconds'" >&2
    exit 2
fi
seeds=$(find "$corpus" -type f | wc -l)
if [ "$seeds" -eq 0 ]; then
    echo "the corpus folder $corpus holds no input" >&2
    exit 2
fi

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
# libFuzzer writes every new input into the first folder it is given.
cp -R "$corpus" "$work/corpus"
mkdir -p "$artifacts"

# libFuzzer reads a seed of 0 as a request to choose one.
seed=${FUZZ_SEED:-$((((RANDOM << 15) | RANDOM) + 1))}
echo "fuzz seed: $seed"

# An XML document near the size limit takes seconds to load and emit without a defect, and more on a busy host.
input_seconds=2
if [ "$(basename "$binary")" = xml_document_fuzz ]; then
    input_seconds=30
fi

# The default quarantine of 256 MB alone comes near the memory limit.
status=0
ASAN_OPTIONS=quarantine_size_mb=64 "$binary" \
    -seed="$seed" -max_total_time="$seconds" -timeout="$input_seconds" -rss_limit_mb=512 -max_len=65536 \
    -print_final_stats=1 -dict="$dictionary" -artifact_prefix="$artifacts/" "$work/corpus" 2>&1 |
    tee "$work/log" || status=$?
if [ "$status" -ne 0 ]; then
    echo "the fuzz target failed with exit code $status; any failing input is in $artifacts" >&2
    exit "$status"
fi

# libFuzzer runs an empty input and every seed before it generates one.
executed=$(sed -n 's/^stat::number_of_executed_units: *//p' "$work/log")
if ! [[ "$executed" =~ ^[0-9]+$ ]] || [ "$executed" -le $((seeds + 1)) ]; then
    echo "the fuzz target executed '$executed' inputs, so it tried none beyond its $seeds seeds" >&2
    exit 1
fi
echo "executed $executed inputs from $seeds seeds"
