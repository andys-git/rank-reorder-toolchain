#define _GNU_SOURCE
#include <mpi.h>
#include <sched.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "topology_reader.h"

/* Dynamic masks support Linux CPU IDs beyond CPU_SETSIZE. */
static cpu_set_t *current_mask(size_t *size, int *capacity)
{
    for (int n = 128; n <= 1048576; n *= 2)
    {
        size_t bytes = CPU_ALLOC_SIZE(n);
        cpu_set_t *p = CPU_ALLOC(n);

        if (!p)
            return NULL;

        CPU_ZERO_S(bytes, p);

        if (!sched_getaffinity(0, bytes, p))
        {
            *size = bytes;
            *capacity = n;
            return p;
        }

        int e = errno;
        CPU_FREE(p);
        if (e != EINVAL)
            return NULL;
    }
    return NULL;
}

static int expected_mask(const hardware_slot *s, int core, cpu_set_t *mask, size_t bytes, int cap)
{
    CPU_ZERO_S(bytes, mask);

    if (s->pu >= cap)
        return -1;

    if (!core)
    {
        CPU_SET_S(s->pu, bytes, mask);
        return 0;
    }

    json_object *pus = field(s->core_record, "pus");
    if (!json_object_is_type(pus, json_type_array))
        return -1;

    for (size_t i = 0; i < json_object_array_length(pus); i++)
    {
        json_object *p = json_object_array_get_idx(pus, i), *eligible = field(p, "eligible");
        int id;
        if (integer_field(p, "os_index", &id) || id < 0 || !json_object_is_type(eligible, json_type_boolean))
            return -1;
        if (json_object_get_boolean(eligible))
        {
            if (id >= cap)
                return -1;
            CPU_SET_S(id, bytes, mask);
        }
    }

    return CPU_ISSET_S(s->pu, bytes, mask) ? 0 : -1;
}

static void print_mask(const cpu_set_t *m, size_t bytes, int cap)
{
    int first = 1;
    for (int i = 0; i < cap; i++)
        if (CPU_ISSET_S(i, bytes, m))
        {
            printf("%s%d", first ? "" : ",", i);
            first = 0;
        }

    if (first)
        printf("empty");
}

int main(int argc, char **argv)
{
    MPI_Init(&argc, &argv);

    int rank, n;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &n);

    hardware_topology t = {0};
    json_object *mapping = NULL;

    int ok = 1;
    int slot = -1;
    int core = 0;
    int observed = -1;
    int cap = 0;

    size_t bytes = 0;
    cpu_set_t *actual = NULL;
    cpu_set_t *expected = NULL;

    char host[256] = {0};
    const char *reason = "ok";

    if (argc != 4 || (strcmp(argv[3], "pu") && strcmp(argv[3], "core")))
    {
        reason = "usage: binding topology.json mapping.json pu|core";
        ok = 0;
        goto report;
    }

    core = !strcmp(argv[3], "core");
    if (topology_load(argv[1], &t))
    {
        reason = "topology load failed";
        ok = 0;
        goto report;
    }

    mapping = json_object_from_file(argv[2]);
    if (!json_object_is_type(mapping, json_type_array) || json_object_array_length(mapping) != (size_t)n)
    {
        reason = "mapping length must equal MPI size";
        ok = 0;
        goto report;
    }

    unsigned char *seen = calloc(t.count, 1);
    if (!seen)
    {
        reason = "allocation failed";
        ok = 0;
        goto report;
    }

    for (int i = 0; i < n; i++)
    {
        json_object *v = json_object_array_get_idx(mapping, i);
        int64_t x = json_object_get_int64(v);
        if (!json_object_is_type(v, json_type_int) || x < 0 || (uint64_t)x >= t.count || seen[x])
        {
            ok = 0;
            break;
        }

        seen[x] = 1;
        if (i == rank)
            slot = (int)x;
    }

    free(seen);

    if (!ok)
    {
        reason = "invalid or duplicate slot";
        goto report;
    }

    const hardware_slot *s = &t.slots[slot];
    if (gethostname(host, sizeof host - 1))
    {
        reason = "hostname failed";
        ok = 0;
        goto report;
    }

    const char *name = json_object_get_string(field(s->node_record, "hostname"));
    const char *provider = json_object_get_string(field(t.root, "provider"));

    if (!name || strcmp(name, host))
    {
        reason = "hostname mismatch";
        ok = 0;
        goto report;
    }

    if (provider && !strcmp(provider, "slurm"))
    {
        const char *job = getenv("SLURM_JOB_ID"), *node = getenv("SLURMD_NODENAME"), *ej = json_object_get_string(field(s->node_record, "slurm_job_id")), *en = json_object_get_string(field(s->node_record, "slurm_node"));
        if (!job || !ej || strcmp(job, ej) || (node && (!en || strcmp(node, en))))
        {
            reason = "Slurm job or node mismatch";
            ok = 0;
            goto report;
        }
    }

    actual = current_mask(&bytes, &cap);
    if (!actual || (expected = CPU_ALLOC(cap)) == NULL)
    {
        reason = "affinity query failed";
        ok = 0;
        goto report;
    }

    if (expected_mask(s, core, expected, bytes, cap))
    {
        CPU_FREE(expected);
        expected = NULL;
        reason = "invalid expected mask";
        ok = 0;
        goto report;
    }

    observed = sched_getcpu();
    if (!CPU_EQUAL_S(bytes, actual, expected) || observed < 0 || observed >= cap || !CPU_ISSET_S(observed, bytes, expected))
    {
        reason = "affinity or current CPU mismatch";
        ok = 0;
    }

report:
    /* Serialize output for readable diagnostics; all ranks participate even on error. */
    for (int i = 0; i < n; i++)
    {
        MPI_Barrier(MPI_COMM_WORLD);
        if (i == rank)
        {
            printf("rank=%d slot=%d host=%s cpu=%d expected=", rank, slot, host, observed);
            if (expected)
                print_mask(expected, bytes, cap);
            else
                printf("unknown");
            printf(" actual=");
            if (actual)
                print_mask(actual, bytes, cap);
            else
                printf("unknown");
            printf(" status=%s (%s)\n", ok ? "PASS" : "FAIL", reason);
            fflush(stdout);
        }
    }

    int all = 0;
    MPI_Allreduce(&ok, &all, 1, MPI_INT, MPI_MIN, MPI_COMM_WORLD);
    if (rank == 0)
        printf("Binding verification: %s\n", all ? "PASS" : "FAIL");
    if (actual)
        CPU_FREE(actual);
    if (expected)
        CPU_FREE(expected);
    if (mapping)
        json_object_put(mapping);

    topology_free(&t);

    MPI_Finalize();

    return all ? 0 : 1;
}
