#include "discovery.h"
#include <hwloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <limits.h>
#include <errno.h>
#include <string.h>

static void str(json_object *o, const char *k, const char *v)
{
    json_object_object_add(o, k, v ? json_object_new_string(v) : NULL);
}

static void num(json_object *o, const char *k, long long v)
{
    json_object_object_add(o, k, json_object_new_int64(v));
}

static void bitmap(json_object *o, const char *k, hwloc_const_bitmap_t b)
{
    char *s = NULL;
    if (b)
        hwloc_bitmap_list_asprintf(&s, b);
    str(o, k, s);
    free(s);
}

static long index_of(hwloc_obj_t o)
{
    return o ? (long)o->logical_index : -1;
}

static json_object *numa_for(hwloc_topology_t t, hwloc_const_bitmap_t cpus)
{
    json_object *a = json_object_new_array();
    hwloc_obj_t n = NULL;
    while ((n = hwloc_get_next_obj_by_type(t, HWLOC_OBJ_NUMANODE, n)))
        if (n->cpuset && hwloc_bitmap_intersects(n->cpuset, cpus))
            json_object_array_add(a, json_object_new_int64(n->logical_index));
    return a;
}

/* Never widen the original mask: it may be a task or container restriction. */
static int verify_pu(hwloc_topology_t t, hwloc_const_bitmap_t target, hwloc_bitmap_t actual)
{
    if (hwloc_set_cpubind(t, target, HWLOC_CPUBIND_PROCESS | HWLOC_CPUBIND_STRICT) < 0)
        return -1;
    if (hwloc_get_cpubind(t, actual, HWLOC_CPUBIND_PROCESS) < 0 || !hwloc_bitmap_isequal(target, actual))
        return -1;
    volatile unsigned x = 1;
    x = x + 1;
    (void)x;
    if (hwloc_get_last_cpu_location(t, actual, HWLOC_CPUBIND_PROCESS) < 0 || !hwloc_bitmap_isequal(target, actual))
        return -1;
    return 0;
}

int hwloc_probe(const char *dir, const char *key, bool verify)
{
    hwloc_topology_t t;
    int rc = -1;

    if (hwloc_topology_init(&t) < 0)
    {
        perror("hwloc init");
        return -1;
    }

    hwloc_bitmap_t
        original = hwloc_bitmap_alloc(),
        eligible = hwloc_bitmap_alloc(),
        actual = hwloc_bitmap_alloc(),
        usable = hwloc_bitmap_alloc();

    json_object
        *root = json_object_new_object(),
        *cores = json_object_new_array();

    json_object_object_add(root, "cores", cores);

    if (!original || !eligible || !actual || !usable)
        goto done;

    if (hwloc_topology_set_flags(t, HWLOC_TOPOLOGY_FLAG_INCLUDE_DISALLOWED) < 0 ||
        hwloc_topology_set_io_types_filter(t, HWLOC_TYPE_FILTER_KEEP_ALL) < 0 || hwloc_topology_load(t) < 0)
    {
        perror("hwloc load");
        goto done;
    }

    char hostname[256] = {0}, path[PATH_MAX];

    if (gethostname(hostname, sizeof hostname - 1) < 0)
        goto done;

    str(root, "hostname", hostname);
    str(root, "slurm_node", getenv("SLURMD_NODENAME"));
    str(root, "slurm_job_id", getenv("SLURM_JOB_ID"));
    str(root, "slurm_step_id", getenv("SLURM_STEP_ID"));
    num(root, "hwloc_api_version", hwloc_get_api_version());

    if (hwloc_get_cpubind(t, original, HWLOC_CPUBIND_PROCESS) < 0)
    {
        perror("get affinity");
        goto done;
    }

    hwloc_bitmap_and(eligible, original, hwloc_topology_get_allowed_cpuset(t));
    hwloc_bitmap_and(eligible, eligible, hwloc_topology_get_topology_cpuset(t));

    bitmap(root, "complete_cpuset", hwloc_topology_get_complete_cpuset(t));
    bitmap(root, "topology_cpuset", hwloc_topology_get_topology_cpuset(t));
    bitmap(root, "allowed_cpuset", hwloc_topology_get_allowed_cpuset(t));
    bitmap(root, "initial_affinity", original);
    bitmap(root, "eligible_cpuset", eligible);

    num(root, "eligible_pu_count", hwloc_bitmap_weight(eligible));

    json_object_object_add(root, "affinity_test_requested", json_object_new_boolean(verify));

    if (node_path(path, sizeof path, dir, key, "xml") || hwloc_topology_export_xml(t, path, 0) < 0)
    {
        perror("XML export");
        goto done;
    }

    hwloc_obj_t core = NULL;
    long eligible_cores = 0;
    while ((core = hwloc_get_next_obj_by_type(t, HWLOC_OBJ_CORE, core)))
    {
        json_object
            *c = json_object_new_object(),
            *pus = json_object_new_array();

        json_object_array_add(cores, c);
        json_object_object_add(c, "pus", pus);

        num(c, "core_logical_index", core->logical_index);
        num(c, "core_os_index", core->os_index == HWLOC_UNKNOWN_INDEX ? -1 : (long)core->os_index);
        num(c, "package_logical_index", index_of(hwloc_get_ancestor_obj_by_type(t, HWLOC_OBJ_PACKAGE, core)));
        num(c, "l3_logical_index", index_of(hwloc_get_ancestor_obj_by_type(t, HWLOC_OBJ_L3CACHE, core)));

        bitmap(c, "cpuset", core->cpuset);

        json_object_object_add(c, "numa_logical_indexes", numa_for(t, core->cpuset));

        long selected = -1;
        bool has_eligible = false;
        hwloc_obj_t pu = NULL;
        while ((pu = hwloc_get_next_obj_inside_cpuset_by_type(t, core->cpuset, HWLOC_OBJ_PU, pu)))
        {
            json_object *p = json_object_new_object();
            json_object_array_add(pus, p);

            num(p, "os_index", pu->os_index);
            num(p, "logical_index", pu->logical_index);

            bool ok = hwloc_bitmap_isincluded(pu->cpuset, eligible);

            json_object_object_add(p, "eligible", json_object_new_boolean(ok));

            const char *status = "outside_affinity";
            if (ok)
            {
                has_eligible = true;
                if (!verify)
                    status = "not_tested";
                else if (verify_pu(t, pu->cpuset, actual) == 0)
                    status = "passed";
                else
                    status = "failed";
                if ((!verify || !strcmp(status, "passed")) && (selected < 0 || (long)pu->os_index < selected))
                    selected = pu->os_index;
            }
            str(p, "verification", status);
        }

        if (has_eligible)
            ++eligible_cores;

        num(c, "selected_pu_os_index", selected);

        if (selected >= 0)
            hwloc_bitmap_set(usable, (unsigned)selected);
    }

    if (verify && hwloc_set_cpubind(t, original, HWLOC_CPUBIND_PROCESS | HWLOC_CPUBIND_STRICT) < 0)
    {
        perror("restore affinity");
        goto done;
    }

    num(root, "eligible_core_count", eligible_cores);
    bitmap(root, "selected_pu_cpuset", usable);

    if (node_path(path, sizeof path, dir, key, "json") || write_json(path, root))
        goto done;

    if (hwloc_bitmap_iszero(usable))
    {
        fprintf(stderr, "No usable cores on %s\n", hostname);
        goto done;
    }

    rc = 0;

done:
    if (original)
        hwloc_bitmap_free(original);
    if (eligible)
        hwloc_bitmap_free(eligible);
    if (actual)
        hwloc_bitmap_free(actual);
    if (usable)
        hwloc_bitmap_free(usable);
    json_object_put(root);
    hwloc_topology_destroy(t);
    return rc;
}
