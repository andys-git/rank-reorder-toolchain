#!/usr/bin/env bash

set -euo pipefail

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j

export RRT_ROOT="$PWD"
export BIN="$RRT_ROOT/build/bin"
export LIB="$RRT_ROOT/build/lib"
export RUN="$RRT_ROOT/data/experiments/local-$(date +%Y%m%d-%H%M%S)"

mkdir -p "$RRT_ROOT/data/experiments"
mkdir "$RUN"

echo "Experiment directory: $RUN"

export OMP_NUM_THREADS=1

export TOPO_DIR="$RUN/hardware-topology"
export COST_DIR="$RUN/hardware-cost-model"
export HWBENCH_DIR="$RUN/hardware-benchmark"
export PROF_DIR="$RUN/application-profiler"
export MAP_DIR="$RUN/mapper"
export RANK_DIR="$RUN/rankfile-editor"
export BIND_DIR="$RUN/mpi-binding-verifier"
export BENCH_DIR="$RUN/benchmarks/julia"

mkdir -p \
    "$COST_DIR" \
    "$PROF_DIR" \
    "$MAP_DIR" \
    "$RANK_DIR" \
    "$BIND_DIR" \
    "$BENCH_DIR"

"$BIN/rank-reorder-toolchain-topology" \
    --provider local \
    --out "$TOPO_DIR" \
    --verify

export TOPO="$TOPO_DIR/topology.json"
export N=$(jq -r '.num_slots' "$TOPO")

echo "Available slots: $N"

"$BIN/rank-reorder-toolchain-distance" \
    "$TOPO" \
    config/hardware-cost-model.json \
    "$COST_DIR/distance"

export STATIC="$COST_DIR/distance.csv"

cat "$STATIC"

# Generate baseline identity mapping
echo "[RRT] Generating baseline mapping..."

{
    printf '['

    for ((i = 0; i < N; i++)); do
        if ((i > 0)); then
            printf ', '
        fi

        printf '%d' "$i"
    done

    printf ']\n'
} > "$MAP_DIR/baseline.json"

cat "$MAP_DIR/baseline.json"

# Generate baseline rankfile
echo "[RRT] Generating baseline rankfile..."

"$BIN/rank-reorder-toolchain-rankfile" \
    "$TOPO" \
    "$MAP_DIR/baseline.json" \
    "$RANK_DIR/baseline.rankfile"

export BASE="$RANK_DIR/baseline.rankfile"

cat "$BASE"

set -o pipefail

mpirun -np "$N" \
    --rankfile "$BASE" \
    --report-bindings \
    "$BIN/rank-reorder-toolchain-binding" \
    "$TOPO" \
    "$MAP_DIR/baseline.json" \
    core \
    2>&1 | tee "$BIND_DIR/baseline.log"

mpirun -np "$N" \
    --rankfile "$BASE" \
    --report-bindings \
    "$BIN/rank-reorder-toolchain-calibration" \
    "$TOPO" \
    "$MAP_DIR/baseline.json" \
    core \
    config/hardware-benchmark.json \
    "$STATIC" \
    "$HWBENCH_DIR"

export CAL="$HWBENCH_DIR/calibrated.csv"

cat "$CAL"

# width, height, max iterations, frames, smoothing, stride
# longer mixed: 1024 512 100 1000 100 3
# communication-heavy: 4096 32 10 100 1000 3
# compute-heavy: 1024 512 500 1000 0 3
JULIA_ARGS=(1024 512 100 100 100 3) 

mkdir -p "$BENCH_DIR/baseline"

mpirun -np "$N" \
    --rankfile "$BASE" \
    "$BIN/rank-reorder-julia" \
    "${JULIA_ARGS[@]}" \
    2>&1 | tee "$BENCH_DIR/baseline/initial.log"

mkdir -p "$PROF_DIR/full"

export RANKPROF_DIR="$PROF_DIR/full"
export RANKPROF_SECONDS=full

mpirun -np "$N" \
    --rankfile "$BASE" \
    -x LD_PRELOAD="$LIB/librankprof.so" \
    -x RANKPROF_DIR \
    -x RANKPROF_SECONDS \
    "$BIN/rank-reorder-julia" \
    "${JULIA_ARGS[@]}"

"$BIN/rank-reorder-toolchain-aggregate" \
    "$PROF_DIR/full" \
    "$N" \
    "$PROF_DIR/full/communication"

export COMM="$PROF_DIR/full/communication.bytes.csv"

for seconds in 0.01 0.1 0.5 1; do

    export RANKPROF_DIR="$PROF_DIR/partial-${seconds}s"
    export RANKPROF_SECONDS="$seconds"

    mkdir -p "$RANKPROF_DIR"

    mpirun -np "$N" \
        --rankfile "$BASE" \
        -x LD_PRELOAD="$LIB/librankprof.so" \
        -x RANKPROF_DIR \
        -x RANKPROF_SECONDS \
        "$BIN/rank-reorder-julia" \
        "${JULIA_ARGS[@]}"

    "$BIN/rank-reorder-toolchain-aggregate" \
        "$RANKPROF_DIR" \
        "$N" \
        "$RANKPROF_DIR/communication"

done

"$BIN/rank-reorder-toolchain-map" \
    "$N" \
    "$COMM" \
    "$STATIC" \
    "$MAP_DIR/baseline.json" \
    "$MAP_DIR/static-full.json"

"$BIN/rank-reorder-toolchain-map" \
    "$N" \
    "$COMM" \
    "$CAL" \
    "$MAP_DIR/baseline.json" \
    "$MAP_DIR/calibrated-full.json"

for seconds in 0.01 0.1 0.5 1; do

    "$BIN/rank-reorder-toolchain-map" \
        "$N" \
        "$PROF_DIR/partial-${seconds}s/communication.bytes.csv" \
        "$CAL" \
        "$MAP_DIR/baseline.json" \
        "$MAP_DIR/calibrated-partial-${seconds}s.json"

done

for mapping in "$MAP_DIR"/*.json; do

    variant=$(basename "$mapping" .json)

    if [ "$variant" = "baseline" ]; then
        continue
    fi

    "$BIN/rank-reorder-toolchain-rankfile" \
        "$TOPO" \
        "$mapping" \
        "$RANK_DIR/$variant.rankfile"

done

for rankfile in "$RANK_DIR"/*.rankfile; do

    variant=$(basename "$rankfile" .rankfile)

    mpirun -np "$N" \
        --rankfile "$rankfile" \
        --report-bindings \
        "$BIN/rank-reorder-toolchain-binding" \
        "$TOPO" \
        "$MAP_DIR/$variant.json" \
        core \
        2>&1 | tee "$BIND_DIR/$variant.log"

done

unset RANKPROF_DIR
unset RANKPROF_SECONDS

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