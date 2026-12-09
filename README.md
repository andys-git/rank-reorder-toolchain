# rank-reorder-toolchain
Exploratory project for optimizing ways to achieve improved rank-to-hardware mapping. 


rankopt/
├── CMakeLists.txt
├── README.md
├── include/
│   └── rankopt/
├── src/
│   ├── main.c
│   ├── config/
│   ├── experiment/
│   ├── resources/
│   │   ├── local.c
│   │   └── slurm.c
│   ├── topology/
│   │   ├── discovery.c
│   │   └── cost_model.c
│   ├── profiling/
│   │   ├── profile.c
│   │   ├── sampling.c
│   │   └── aggregation.c
│   ├── mapping/
│   │   ├── mapping.c
│   │   └── greedy_swap.c
│   ├── placement/
│   │   └── rankfile.c
│   ├── execution/
│   │   ├── process.c
│   │   └── openmpi.c
│   └── results/
├── profiler/
│   ├── wrappers.c
│   ├── communicator.c
│   ├── recorder.c
│   └── output.c
├── tools/
│   ├── topology_probe.c
│   └── binding_probe.c
├── benchmarks/
│   └── synthetic/
├── configs/
│   ├── local.json
│   └── cluster.json
├── scripts/
│   └── experiment.sbatch
├── tests/
├── results/
└── docs/

## Libary and package requirements
- `cmake`
- `pkg-config`
- `libhwloc-dev`
- `hwloc`
- `libjson-c-dev`
- `build-essential`
- `json-c`
- `openmpi-bin`
- `libopenmpi-dev`

## VSCode configuration

```json
{
    "configurations": [
        {
            "name": "Linux",
            "includePath": [
                "${workspaceFolder}/**",
                "/usr/lib/x86_64-linux-gnu/openmpi/include",
                "/usr/lib/x86_64-linux-gnu/openmpi/include/openmpi"
            ],
            "defines": [],
            "compilerPath": "/usr/bin/gcc",
            "cStandard": "gnu17",
            "cppStandard": "gnu++17",
            "intelliSenseMode": "linux-gcc-x64"
        }
    ],
    "version": 4
}
```

## Run example

*Open MPI version 4.1.4*

```sh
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

JULIA_ARGS=(1024 512 100 10 100 3)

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

for repetition in $(seq 1 10); do

    while IFS= read -r rankfile; do

        variant=$(basename "$rankfile" .rankfile)

        mkdir -p "$BENCH_DIR/$variant"

        echo "Running $variant, repetition $repetition"

        mpirun -np "$N" \
            --rankfile "$rankfile" \
            "$BIN/rank-reorder-julia" \
            "${JULIA_ARGS[@]}" \
            2>&1 | tee \
            "$BENCH_DIR/$variant/run-${repetition}.log" \

    done < <(printf '%s\n' "$RANK_DIR"/*.rankfile | shuf)

done

```
