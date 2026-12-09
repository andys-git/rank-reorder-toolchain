## Running the distance module

*From project root:*

```sh
cmake -S src/distance -B build/distance

cmake --build build/distance
```

Then with a discovery output, for instance `src/topology/discovery-local/topology.json`:

```sh
./build/distance/rank-reorder-toolchain-distance \
    src/topology/discovery-local/topology.json \
    config/distance-model.json \
    results/distance-local
```

The three arguments are
- hardware inventory and execution slots (`topology.json`)
- configured relationship weights (`distance-model.json`)
- prefix for generated files (`distance-local`)