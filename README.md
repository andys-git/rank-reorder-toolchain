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
