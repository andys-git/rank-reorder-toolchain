// cc -std=c17 probe-test.c $(pkg-config --cflags --libs hwloc)-o probe-test
// cc -std=c17 probe-test.c $(pkg-config --cflags --libs hwloc)-o probe-test && ./probe-test

#include <hwloc.h>
#include <stdio.h>

int main(void)
{
    hwloc_topology_t topology;

    if (hwloc_topology_init(&topology) != 0)
        return 1;

    if (hwloc_topology_load(topology) != 0)
    {
        hwloc_topology_destroy(topology);
        return 1;
    }

    hwloc_topology_export_xml(topology, "topology.xml", 0);

    int cores = hwloc_get_nbobjs_by_type(topology, HWLOC_OBJ_CORE);
    int packages = hwloc_get_nbobjs_by_type(topology, HWLOC_OBJ_PACKAGE);
    int pus = hwloc_get_nbobjs_by_type(topology, HWLOC_OBJ_PU);

    printf("Packages: %d\n", packages);
    printf("Cores:    %d\n", cores);
    printf("PUs:      %d\n", pus);

    hwloc_topology_destroy(topology);

    return 0;
}