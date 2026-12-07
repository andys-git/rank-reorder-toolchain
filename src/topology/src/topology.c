#include "discovery.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <unistd.h>

static json_object *get(json_object *o, const char *k)
{
    json_object *v = NULL;
    json_object_object_get_ex(o, k, &v);
    return v;
}

static long long num(json_object *o, const char *k)
{
    return json_object_get_int64(get(o, k));
}

static void putnum(json_object *o, const char *k, long long n)
{
    json_object_object_add(o, k, json_object_new_int64(n));
}

static void copy(json_object *dst, json_object *src, const char *k)
{
    json_object_object_add(dst, k, json_object_get(get(src, k)));
}

int topology_add_node(json_object *nodes, const char *dir, const char *key, const char *expected, long requested)
{
    char path[PATH_MAX];

    if (node_path(path, sizeof path, dir, key, "json"))
        return -1;

    json_object *node = json_object_from_file(path);

    if (!node)
        return -1;

    if (expected)
    {
        const char *actual = json_object_get_string(get(node, "slurm_node"));
        const char *job = json_object_get_string(get(node, "slurm_job_id"));
        long long pus = num(node, "eligible_pu_count"), cores = num(node, "eligible_core_count");

        if (!actual || strcmp(actual, expected) || !job || strcmp(job, getenv("SLURM_JOB_ID")) || (pus != requested && cores != requested))
        {
            fprintf(stderr, "Slurm identity or CPU-count mismatch for %s (requested %ld, observed %lld PUs / %lld cores). Refusing to infer allocation.\n", expected, requested, pus, cores);
            json_object_put(node);
            return -1;
        }

        putnum(node, "slurm_requested_cpu_count", requested);
    }

    json_object_object_add(node, "artifact_key", json_object_new_string(key));
    json_object_array_add(nodes, node);

    return 0;
}

int topology_write(const char *dir, const char *provider, json_object *nodes)
{
    json_object
        *root = json_object_new_object(),
        *slots = json_object_new_array();

    putnum(root, "schema_version", 1);
    json_object_object_add(root, "provider", json_object_new_string(provider));
    json_object_object_add(root, "allocation_basis", json_object_new_string(!strcmp(provider, "slurm") ? "site-confirmed step affinity (user assertion)" : "initial process affinity intersected with hwloc allowed CPUs"));
    json_object_object_add(root, "nodes", json_object_get(nodes));
    json_object_object_add(root, "slots", slots);

    size_t n = json_object_array_length(nodes);
    long long slot = 0;
    for (size_t i = 0; i < n; i++)
    {
        json_object
            *node = json_object_array_get_idx(nodes, i),
            *cores = get(node, "cores");

        putnum(node, "node_id", (long long)i);

        for (size_t j = 0; j < json_object_array_length(cores); j++)
        {
            json_object *c = json_object_array_get_idx(cores, j);
            long long pu = num(c, "selected_pu_os_index");
            if (pu < 0)
                continue;
            json_object *s = json_object_new_object();
            putnum(s, "id", slot++);
            putnum(s, "node_id", (long long)i);
            copy(s, c, "core_logical_index");
            copy(s, c, "package_logical_index");
            copy(s, c, "l3_logical_index");
            copy(s, c, "numa_logical_indexes");
            putnum(s, "pu_os_index", pu);
            json_object_array_add(slots, s);
        }
    }

    putnum(root, "num_slots", slot);
    putnum(root, "num_nodes", (long long)n);

    char path[PATH_MAX], tmp[PATH_MAX];
    int rc = -1;
    if (slot > 0 && !path_join(path, sizeof path, dir, "topology.json") && !path_join(tmp, sizeof tmp, dir, "topology.json.tmp") && !write_json(tmp, root))
    {
        if (!rename(tmp, path))
        {
            printf("Discovered %zu nodes, %lld physical-core slots: %s\n", n, slot, path);
            rc = 0;
        }
        else
            perror("rename topology");
    }

    json_object_put(root);

    return rc;
}
