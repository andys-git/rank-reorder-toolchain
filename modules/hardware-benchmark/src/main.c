#define _GNU_SOURCE
#include <mpi.h>
#include <sched.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "topology_reader.h"

#include "calibration.h"
#include <math.h>
#include <limits.h>
#include <sys/stat.h>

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

static void die(const char *s)
{
    fprintf(stderr, "calibration: %s\n", s);
    MPI_Abort(MPI_COMM_WORLD, 1);

    exit(1);
}

static int flag(json_object *o, const char *k)
{
    json_object *v = field(o, k);
    if (!json_object_is_type(v, json_type_boolean))
        die(k);

    return json_object_get_boolean(v);
}

static int num(json_object *o, const char *k, int min, int max)
{
    int x;
    if (integer_field(o, k, &x) || x < min || x > max)
        die(k);

    return x;
}

static int *sizes(json_object *o, const char *k, int *n)
{
    json_object *a = field(o, k);
    if (!json_object_is_type(a, json_type_array) || !json_object_array_length(a) || json_object_array_length(a) > 128)
        die(k);

    *n = (int)json_object_array_length(a);
    int *p = calloc((size_t)*n, sizeof *p);
    if (!p)
        die("allocation");

    for (int i = 0; i < *n; i++)
    {
        json_object *v = json_object_array_get_idx(a, i);
        int64_t x = json_object_get_int64(v);
        if (!json_object_is_type(v, json_type_int) || x < 0 || x > 16777216)
            die(k);
        p[i] = (int)x;
        for (int j = 0; j < i; j++)
            if (p[j] == p[i])
                die("duplicate size");
    }

    return p;
}

static FILE *output(const char *dir, const char *name)
{
    char p[4096];
    if (snprintf(p, sizeof p, "%s/%s", dir, name) >= (int)sizeof p)
        die("path too long");

    FILE *f = fopen(p, "wx");
    if (!f)
        die(p);

    return f;
}

static void close_output(FILE *f)
{
    if (ferror(f) || fclose(f))
        die("output write failed");
}

int main(int argc, char **argv)
{
    MPI_Init(&argc, &argv);
    int rank, n;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &n);

    if (argc != 7)
        die("usage: calibration topology.json mapping.json core|pu config.json static.csv output-directory");

    if (strcmp(argv[3], "core") && strcmp(argv[3], "pu"))
        die("binding mode");

    hardware_topology t = {0};
    if (topology_load(argv[1], &t))
        die("topology");
    if (n < 2 || t.count != (size_t)n || n > 512)
        die("requires all topology slots, 2–512 ranks");

    json_object *map = json_object_from_file(argv[2]);
    if (!json_object_is_type(map, json_type_array) || json_object_array_length(map) != (size_t)n)
        die("mapping length");

    int *ids = calloc(n, sizeof *ids), *seen = calloc(n, sizeof *seen);
    if (!ids || !seen)
        die("allocation");

    for (int i = 0; i < n; i++)
    {
        json_object *v = json_object_array_get_idx(map, i);
        int64_t x = json_object_get_int64(v);
        if (!json_object_is_type(v, json_type_int) || x < 0 || x >= n || seen[x]++)
            die("mapping is not a permutation");
        ids[i] = (int)x;
    }

    const hardware_slot *s = &t.slots[ids[rank]];
    char host[256] = {0};
    if (gethostname(host, sizeof host - 1) || strcmp(host, json_object_get_string(field(s->node_record, "hostname"))))
        die("hostname mismatch");

    const char *provider = json_object_get_string(field(t.root, "provider"));
    if (provider && !strcmp(provider, "slurm"))
    {
        const char *job = getenv("SLURM_JOB_ID"), *ej = json_object_get_string(field(s->node_record, "slurm_job_id"));
        if (!job || !ej || strcmp(job, ej))
            die("Slurm job mismatch");
    }

    size_t maskbytes = 0;
    int cap = 0;
    cpu_set_t *actual = current_mask(&maskbytes, &cap), *expected = actual ? CPU_ALLOC(cap) : NULL;

    if (!actual || !expected || expected_mask(s, !strcmp(argv[3], "core"), expected, maskbytes, cap) || !CPU_EQUAL_S(maskbytes, actual, expected))
        die("binding mismatch");

    CPU_FREE(actual);
    CPU_FREE(expected);

    json_object *cfg = json_object_from_file(argv[4]);
    if (!cfg)
        die("config");

    calibration_config c = {0};
    c.warmup = num(cfg, "warmup", 0, 1000000);
    c.iterations = num(cfg, "iterations", 1, 1000000);
    c.batches = num(cfg, "batches", 1, 10000);
    c.compute_iterations = num(cfg, "compute_iterations", 1, INT_MAX);
    c.reference_bytes = num(cfg, "reference_bytes", 0, 16777216);
    c.p2p = flag(cfg, "point_to_point");
    c.compute = flag(cfg, "compute");
    c.collectives = flag(cfg, "collectives");
    c.sizes = sizes(cfg, "message_sizes", &c.nsizes);
    c.collective_sizes = sizes(cfg, "collective_sizes", &c.ncollective);
    json_object *blend = field(cfg, "blend");

    if (!json_object_is_type(blend, json_type_double) && !json_object_is_type(blend, json_type_int))
        die("blend");
    c.blend = json_object_get_double(blend);
    if (!isfinite(c.blend) || c.blend < 0 || c.blend > 1)
        die("blend range");

    int max = 1, ref = 0;
    for (int i = 0; i < c.nsizes; i++)
    {
        if (c.sizes[i] > max)
            max = c.sizes[i];
        if (c.sizes[i] == c.reference_bytes)
            ref = 1;
    }

    if (c.p2p && !ref)
        die("reference size missing");

    size_t buffer = (size_t)max;
    for (int i = 0; i < c.ncollective; i++)
    {
        int x = c.collective_sizes[i];
        if (x % sizeof(double))
            die("collective sizes must be multiples of sizeof(double)");
        if (c.collectives && (size_t)x * n > buffer)
            buffer = (size_t)x * n;
    }

    if (buffer > 268435456)
        die("buffer cap exceeded");

    unsigned char *send = calloc(buffer, 1), *recv = calloc(buffer, 1);
    double *samples = malloc((size_t)c.batches * sizeof *samples), *all = rank == 0 ? malloc((size_t)n * (c.batches > 2 ? c.batches : 2) * sizeof *all) : NULL, *m = rank == 0 ? calloc((size_t)n * n, sizeof *m) : NULL;

    if (!send || !recv || !samples || (rank == 0 && (!all || !m)))
        die("allocation");

    for (size_t i = 0; i < buffer; i += 4096)
    {
        ((volatile unsigned char *)send)[i] = 0;
        ((volatile unsigned char *)recv)[i] = 0;
    }

    FILE *p = NULL, *q = NULL, *r = NULL, *summary = NULL;

    if (rank == 0)
    {
        if (mkdir(argv[6], 0755))
            die("output directory must be new");

        if (c.p2p)
        {
            p = output(argv[6], "pairs.csv");
            fprintf(p, "slot_a,slot_b,bytes,batch,seconds_one_way\n");
            summary = output(argv[6], "pairs-summary.csv");
            fprintf(summary, "slot_a,slot_b,bytes,min_seconds,median_seconds,mean_seconds,max_seconds,effective_bytes_per_second\n");
        }

        if (c.compute)
        {
            q = output(argv[6], "compute.csv");
            fprintf(q, "mode,slot,batch,iterations,seconds,checksum\n");
        }

        if (c.collectives)
        {
            r = output(argv[6], "collectives.csv");
            fprintf(r, "operation,root_slot,bytes_per_rank_or_peer,slot,batch,seconds\n");
        }

        FILE *meta = output(argv[6], "metadata.json");
        json_object *md = json_object_new_object();

        char version[MPI_MAX_LIBRARY_VERSION_STRING];
        int len;
        MPI_Get_library_version(version, &len);

        json_object_object_add(md, "mpi_library", json_object_new_string_len(version, len));
        json_object_object_add(md, "timer_resolution_seconds", json_object_new_double(MPI_Wtick()));
        json_object_object_add(md, "config", json_object_get(cfg));
        json_object_object_add(md, "mapping", json_object_get(map));
        json_object_object_add(md, "binding", json_object_new_string(argv[3]));
        fprintf(meta, "%s\n", json_object_to_json_string_ext(md, JSON_C_TO_STRING_PRETTY));

        json_object_put(md);
        close_output(meta);
    }

    MPI_Barrier(MPI_COMM_WORLD);

    if (c.p2p)
        for (int a = 0; a < n; a++)
            for (int b = a + 1; b < n; b++)
                for (int z = 0; z < c.nsizes; z++)
                {
                    int bytes = c.sizes[z];
                    pingpong(rank, a, b, send, bytes, &c, samples);
                    if (rank == 0)
                    {
                        for (int k = 0; k < c.batches; k++)
                            fprintf(p, "%d,%d,%d,%d,%.17g\n", ids[a], ids[b], bytes, k, samples[k]);
                        statistics st = summarize(samples, c.batches);
                        fprintf(summary, "%d,%d,%d,%.17g,%.17g,%.17g,%.17g,%.17g\n", ids[a], ids[b], bytes, st.min, st.median, st.mean, st.max, st.median > 0 ? bytes / st.median : 0);
                        if (bytes == c.reference_bytes)
                            m[(size_t)ids[a] * n + ids[b]] = m[(size_t)ids[b] * n + ids[a]] = st.median;
                    }
                }

    if (c.compute)
        for (int mode = 0; mode < 2; mode++)
            for (int active = 0; active < (mode ? n : 1); active++)
            {
                for (int b = 0; b < c.batches; b++)
                {
                    double v[2] = {0, 0};
                    MPI_Barrier(MPI_COMM_WORLD);
                    if (!mode || rank == active)
                    {
                        double checksum;
                        compute_kernel(c.compute_iterations / 10 + 1, &checksum);
                        volatile double warm = checksum;
                        (void)warm;
                        v[0] = compute_kernel(c.compute_iterations, &v[1]);
                    }
                    MPI_Gather(v, 2, MPI_DOUBLE, all, 2, MPI_DOUBLE, 0, MPI_COMM_WORLD);
                    if (rank == 0)
                        for (int i = 0; i < n; i++)
                            if (!mode || i == active)
                                fprintf(q, "%s,%d,%d,%d,%.17g,%.17g\n", mode ? "isolated_approx" : "concurrent", ids[i], b, c.compute_iterations, all[2 * i], all[2 * i + 1]);
                }
            }

    if (c.collectives)
    {
        const char *names[] = {"barrier", "bcast", "allreduce", "alltoall"};
        for (int op = 0; op < 4; op++)
            for (int z = 0; z < (op ? c.ncollective : 1); z++)
                for (int root = 0; root < (op == 1 ? n : 1); root++)
                {
                    int bytes = op ? c.collective_sizes[z] : 0;
                    collective_batch(op, root, rank, n, bytes, send, recv, &c, samples);
                    MPI_Gather(samples, c.batches, MPI_DOUBLE, all, c.batches, MPI_DOUBLE, 0, MPI_COMM_WORLD);
                    if (rank == 0)
                        for (int i = 0; i < n; i++)
                            for (int b = 0; b < c.batches; b++)
                                fprintf(r, "%s,%d,%d,%d,%d,%.17g\n", names[op], op == 1 ? ids[root] : -1, bytes, ids[i], b, all[(size_t)i * c.batches + b]);
                }
    }

    if (rank == 0)
    {
        if (p)
            close_output(p);
        if (summary)
            close_output(summary);
        if (q)
            close_output(q);
        if (r)
            close_output(r);
        if (c.p2p)
        {
            char path[4096];
            if (snprintf(path, sizeof path, "%s/calibrated.csv", argv[6]) >= (int)sizeof path || calibrate_matrix(argv[5], path, m, n, c.blend))
                die("matrix calibration failed; check static CSV and positive timings");
        }
        puts("Calibration complete");
    }

    free(send);
    free(recv);
    free(samples);
    free(all);
    free(m);
    free(ids);
    free(seen);
    free(c.sizes);
    free(c.collective_sizes);

    json_object_put(cfg);
    json_object_put(map);
    topology_free(&t);

    MPI_Finalize();

    return 0;
}
