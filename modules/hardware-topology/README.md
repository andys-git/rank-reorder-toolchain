# rank-reorder-toolchain-topology

Standalone Linux/C17 discovery prototype. No MPI dependency yet. hwloc >= 2.0 and json-c are required. 

## TODO

Replace json-c with cJSON.

## Build and local test

```sh
sudo apt install build-essential cmake pkg-config libhwloc-dev hwloc libjson-c-dev
sudo apt install jq
cmake -S . -B build
cmake --build build
./build/rank-reorder-toolchain-topology --out discovery-local --verify
jq '.num_slots, .slots' discovery-local/topology.json
```

`jq` is optional. Output directory must not exist. Use a new directory for every run. `--verify` is optional; without it slots are candidates, not tested. `--provider local` forces local scope even inside Slurm (not recommended for cluster-wide discovery).

## Slurm (experimental)

Run the controller once inside an existing allocation, from the batch shell, not once per MPI rank. Use exclusive CPU nodes initially. Both executable and output directory must be on a shared filesystem with identical absolute paths on every node. Check with your site that CPU confinement is enforced and that the requested step has access to exactly the job CPUs on each node. The flag below is an explicit assertion of that prerequisite; the tool does not independently prove it.

```sh
# From an existing allocation after loading your site's hwloc modules:
./build/rank-reorder-toolchain-topology --provider slurm --trust-slurm-affinity --out discovery-cluster --verify
```

The Slurm adapter expands SLURM_JOB_NODELIST using scontrol, parses SLURM_JOB_CPUS_PER_NODE, and starts a separate synchronous srun step per host requesting that host's reported CPU count. This simplifies differing node capacities. It checks the reported Slurm node/job identity and observed PU/core counts. Counts may use different units depending on the Slurm configuration; equality is only a sanity check, not proof of ownership. Some sites or SMT configurations may reject this step shape or expose different affinity masks; do not bypass failures by widening CPU affinity. Adapt the launcher after inspecting local site policy. Do not use concurrent job steps or partial-node allocations until validated. No scheduler submission or cancellation is performed.

## Artifacts

- `<node>.xml`: raw hwloc XML, with disallowed CPUs and I/O discovery requested. OS and hwloc build limitations apply.
- `<node>.json`: complete/topology/allowed/initial/eligible CPU masks, per-core metadata, PUs, affinity test outcomes and selected PU per core. CPU masks are OS-index list strings.
- `topology.json`: schema version 1, node records and globally numbered slots, one selected eligible PU per physical core. Node-local hwloc logical indexes are not globally unique. `-1` means unavailable for scalar indexes. NUMA associations are arrays, not assumed unique. Slot IDs are only stable within a discovery artifact.

Eligibility = topology cpuset intersect allowed cpuset intersect initial process affinity. Verification never deliberately widens this mask. Failed PUs are excluded from slot selection. A core with multiple eligible SMT siblings gets one selected PU (lowest OS index among eligible/passing PUs). The initial mask is restored after testing. This does not test MPI placement, memory binding, performance, or Slurm ownership. CPU kind heterogeneity, NIC routing and network topology are not interpreted; raw XML retains information discoverable by hwloc. No hardware cost matrix is produced in this module.

`topology.json` is written only after every probe passes the required checks; failures may leave raw diagnostics. Inspect per-node records before downstream use. Open MPI rankfile indexes must be verified separately and must not be assumed identical to PU OS indexes.

## Validation status

Non-hwloc C translation units were checked with GCC `-fsyntax-only -Wall -Wextra -Wpedantic` against json-c. The environment lacked hwloc headers/library and Slurm, so the hwloc translation unit, full build, real affinity checks and cluster integration remain untested. This is a starter implementation, not a production-ready allocator. JSON allocation failures and subprocess timeouts are not comprehensively handled yet.
