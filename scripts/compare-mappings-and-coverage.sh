#!/usr/bin/env bash

set -euo pipefail

RUN="${1:?Usage: $0 <experiment-directory>}"

echo "=== Mappings ==="

for mapping in "$RUN"/mapper/*.json; do
    printf '%-40s ' "$(basename "$mapping")"
    jq -c '.' "$mapping"
done

echo
echo "=== Communication coverage ==="

for profile in "$RUN"/application-profiler/*/; do
    printf '%-20s ' "$(basename "$profile")"

    awk -F, '
        {
            for (i = 1; i <= NF; i++) {
                total += $i
                if ($i > 0) edges++
            }
        }
        END {
            printf "Edges: %2d | Bytes: %.0f\n", edges, total
        }
    ' "$profile/communication.bytes.csv"
done