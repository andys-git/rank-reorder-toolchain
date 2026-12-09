#!/usr/bin/env bash

# run example: 
# bash scripts/run-benchmarks.sh data/experiments/local-xxx

set -euo pipefail

if [[ $# -ne 1 || ! -d "$1" ]]; then
    echo "Usage: $0 <experiment-directory>" >&2
    exit 1
fi

RRT_ROOT="$PWD"
BIN="$RRT_ROOT/build/bin"

RUN=$(realpath "$1")
RANK_DIR="$RUN/rankfile-editor"
BENCH_DIR="$RUN/benchmarks/julia-repeat"

N=$(jq -er '.num_slots' \
    "$RUN/hardware-topology/topology.json")

# width, height, max iterations, frames, smoothing, stride
# longer mixed: 1024 512 100 1000 100 3
# communication-heavy: 4096 32 10 100 1000 3
# compute-heavy: 1024 512 500 1000 0 3
JULIA_ARGS=(1024 512 100 100 100 3)

export OMP_NUM_THREADS=1

mkdir "$BENCH_DIR"

# Benchmark configuration
REPETITIONS=10

shopt -s nullglob
RANKFILES=("$RANK_DIR"/*.rankfile)

NUM_VARIANTS=${#RANKFILES[@]}
TOTAL_RUNS=$((REPETITIONS * NUM_VARIANTS))
COMPLETED=0

if (( NUM_VARIANTS != 7 )); then
    echo "[ERROR] Expected 7 rankfiles, found $NUM_VARIANTS" >&2
    exit 1
fi

echo
echo "[RRT] Benchmark configurations: $NUM_VARIANTS"
echo "[RRT] Repetitions per configuration: $REPETITIONS"
echo "[RRT] Total benchmark executions: $TOTAL_RUNS"

for ((repetition = 1; repetition <= REPETITIONS; repetition++)); do

    # Randomize configuration order for each repetition
    mapfile -t SHUFFLED < <(
        printf '%s\n' "${RANKFILES[@]}" | shuf
    )

    for rankfile in "${SHUFFLED[@]}"; do

        variant=$(basename "$rankfile" .rankfile)

        mkdir -p "$BENCH_DIR/$variant"

        echo
        echo "[RRT] Run $((COMPLETED + 1))/$TOTAL_RUNS"
        echo "[RRT] Configuration: $variant"
        echo "[RRT] Repetition: $repetition/$REPETITIONS"

        mpirun -np "$N" \
            --stdin none \
            --rankfile "$rankfile" \
            "$BIN/rank-reorder-julia" \
            "${JULIA_ARGS[@]}" \
            2>&1 | tee \
            "$BENCH_DIR/$variant/run-${repetition}.log"

        COMPLETED=$((COMPLETED + 1))

    done

done

echo
echo "[RRT] Experiment completed."
echo "[RRT] Completed executions: $COMPLETED/$TOTAL_RUNS"
echo "[RRT] Results directory: $BENCH_DIR"

for rankfile in "${RANKFILES[@]}"; do

    variant=$(basename "$rankfile" .rankfile)
    logs=("$BENCH_DIR/$variant"/run-*.log)

    printf '%-40s %d/%d logs\n' \
        "$variant" "${#logs[@]}" "$REPETITIONS"

    if (( ${#logs[@]} != REPETITIONS )); then
        echo "[ERROR] Incomplete benchmark results" >&2
        exit 1
    fi

done
