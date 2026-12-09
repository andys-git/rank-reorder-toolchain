#ifndef DISTANCE_H
#define DISTANCE_H
#include "topology_reader.h"

/*
Future structure?
src/distance/src/
├── distance.c
├── hierarchical.c
├── measured_latency.c
├── measured_bandwidth.c
├── network_topology.c
└── hybrid_model.c
*/

typedef enum
{
    REL_SAME_SLOT,
    REL_SHARED_L3,
    REL_SHARED_NUMA,
    REL_SAME_PACKAGE,
    REL_SAME_NODE,
    REL_DIFFERENT_NODE,
    REL_UNKNOWN,
    REL_COUNT
} hardware_relation_t;

typedef struct
{
    hardware_relation_t relation;
    const hardware_slot *source;
    const *destination;
} pair_features;

typedef double (*cost_evaluator)(const pair_features *, const void *);
typedef struct
{
    const char *name;
    cost_evaluator evaluate;
    const void *context;
} distance_model;

extern const char *const relation_names[REL_COUNT];

hardware_relation_t classify_pair(const hardware_slot *a, const hardware_slot *b);
double hierarchical_cost(const pair_features *p, const void *context);
int load_weights(const char *path, double weights[REL_COUNT]);
int write_distance(const hardware_topology *t, const distance_model *m, const char *prefix);

#endif
