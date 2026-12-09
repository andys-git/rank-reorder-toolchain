# Hardware calibration starter

Merge these new files into the rank-reorder-toolchain repository. This module uses the existing `include/topology_reader.h` and `src/common/topology_reader.c` from the distance extension. Linux, MPI and json-c are required. It does not replace discovery, distance generation or binding verification.

```sh
cmake -S src/calibration -B build/calibration -DCMAKE_BUILD_TYPE=Release
cmake --build build/calibration
```

CLI arguments: `topology.json mapping.json core|pu config.json static.csv output-directory`.

Launch with an explicit, verified MPI mapping. The mapping JSON is a permutation of all global slot IDs, one per rank. The starter requires 2–512 slots and the same number of ranks. Example for a four-slot machine with Open MPI 5, after constructing a matching rankfile:

```sh
mpirun -np 4 --map-by rankfile:file=calibration.rankfile --report-bindings \
  ./build/calibration/rank-reorder-toolchain-calibration \
  src/topology/discovery-local/topology.json mapping.json core \
  config/calibration.json distance-local.csv calibration-local
```

Or for  Open MPI 4: 

```sh
mpirun -np 8 \
  --rankfile config/calibration.rankfile \
  --report-bindings \
  ./build/calibration/rank-reorder-toolchain-calibration \
  src/topology/discovery-local/topology.json \
  config/mapping.json \
  core \
  config/calibration.json \
  distance-local.csv \
  calibration-local
```

The output directory must not exist. Use an absolute path or a shared working directory on a cluster. Run within a valid Slurm allocation; the program does not request resources. It checks each rank's hostname, exact CPU affinity, and Slurm job ID if the topology provider is Slurm. It does not establish scheduler ownership independently or verify all threads. Use the same MPI stack and binding mode as the applications. The current topology selects one slot per physical core; testing every SMT sibling requires a different discovery slot policy.

## Tests

- Pairwise blocking ping-pong, serial across unordered rank pairs. Each batch has warmup and timed iterations; one-way estimate = RTT/2. Other ranks wait in MPI, potentially polling. Effective bytes/s is payload divided by estimated one-way time, not streaming bandwidth. No directional asymmetry is inferred.
- Compute: four independent scalar floating-point recurrence chains, timed per rank with a checksum; concurrent and approximately isolated modes. Compile Release and keep compiler flags constant. This is not a universal capacity score. Waiting ranks can poll.
- Collectives: barrier, broadcast (all roots), allreduce (double sum), alltoall (bytes per peer). Per-rank batch averages, not synchronized timestamps. Collective sizes must be multiples of sizeof(double). Group max of local batch averages is a useful proxy, not exact global completion time.

## Outputs

`pairs.csv` contains raw batch averages; `pairs-summary.csv` includes min, median, mean, max and effective bytes/s. `compute.csv` and `collectives.csv` contain per-rank batch records. `metadata.json` contains configuration, mapping, MPI version and root timer resolution. `calibrated.csv` has the original global slot order, zero diagonal and no header. Disabled tests omit their files. No calibration matrix is written when point-to-point is disabled.

Calibration uses the median one-way time at reference_bytes. Multiply measured times by median(static off-diagonal)/median(measured off-diagonal), then blend with the static matrix: (1-blend)*static + blend*normalized_measured. This is dimensionless, not a latency/bandwidth fit. Requires positive off-diagonal static costs and measured times. The static CSV must be from the same topology (not independently verified by hash). Choose blend=0 for the static model or 1 for measured-only. Compute and collective data do not alter the matrix.

The implementation serially measures all pairs and sizes; runtime grows quadratically. Start with small configurations. No built-in walltime limit or adaptive sampling, no random ordering, no streaming bandwidth measurement, no subgroup collective tests. Failed runs may leave partial output: discard them. Only use output after successful exit. No actual MPI build or execution was possible in the authoring environment; C syntax was checked with temporary MPI declarations, and the standalone matrix calculation was tested with a synthetic matrix.
