#!/usr/bin/env bash

# run example: 
# ./scripts/print-test.sh data/experiments/local-20261209-074219/benchmarks/julia

set -euo pipefail
shopt -s nullglob

if [[ $# -ne 1 || ! -d "$1" ]]; then
    echo "Usage: $0 <benchmark-directory>" >&2
    exit 1
fi

for config in "$1"/*/; do
    echo
    echo "=== $(basename "$config") ==="

    for log in "$config"*.log; do
        while IFS= read -r line; do
            printf '%-15s %s\n' "$(basename "$log")" "$line"
        done < "$log"
    done
done