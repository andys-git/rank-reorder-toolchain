#include "distance.h"
#include <stdio.h>

int main(int argc, char **argv)
{
    if (argc != 4)
    {
        fprintf(stderr, "Usage: %s topology.json weights.json output-prefix\n", argv[0]);
        return 2;
    }

    hardware_topology t;
    double weights[REL_COUNT];
    if (topology_load(argv[1], &t))
        return 1;

    if (load_weights(argv[2], weights))
    {
        topology_free(&t);
        return 1;
    }

    distance_model model = {"hierarchical", hierarchical_cost, weights};

    int rc = write_distance(&t, &model, argv[3]);
    if (!rc)
        printf("Wrote %zu x %zu distance and relation matrices\n", t.count, t.count);

    topology_free(&t);

    return rc ? 1 : 0;
}
