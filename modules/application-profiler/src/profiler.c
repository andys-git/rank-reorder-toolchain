/* Narrow PMPI interposer: single-threaded C MPI programs, intracommunicators. */
#include <mpi.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include <math.h>
#include <errno.h>
#include <string.h>
#include <limits.h>

static int rank, n, ready, enabled;
static uint64_t *messages, *bytes;
static uint64_t skipped, collectives, calls;
static MPI_Group world_group;
static double start, limit = -1, cpu_start, cpu_mpi, wall_mpi, covered_end, cpu_end;
static const char *directory;
static double cpu_now(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts))
        return 0;
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

static void fail(const char *why)
{
    fprintf(stderr, "rankprof rank %d: %s\n", rank, why);
    PMPI_Abort(MPI_COMM_WORLD, 2);
    abort();
}

static void setup(int provided)
{
    PMPI_Comm_rank(MPI_COMM_WORLD, &rank);
    PMPI_Comm_size(MPI_COMM_WORLD, &n);
    directory = getenv("RANKPROF_DIR");
    if (!directory || !*directory)
        return;
    if (provided == MPI_THREAD_MULTIPLE)
        fail("MPI_THREAD_MULTIPLE not supported");
    const char *s = getenv("RANKPROF_SECONDS");
    if (s && strcmp(s, "full"))
    {
        char *e;
        errno = 0;
        limit = strtod(s, &e);
        if (errno || e == s || *e || !isfinite(limit) || limit < 0)
            fail("invalid RANKPROF_SECONDS");
    }
    messages = calloc((size_t)n, sizeof *messages);
    bytes = calloc((size_t)n, sizeof *bytes);
    if (!messages || !bytes)
        fail("allocation failed");
    PMPI_Comm_group(MPI_COMM_WORLD, &world_group);
    ready = enabled = 1;
    start = PMPI_Wtime();
    cpu_start = cpu_now();
    covered_end = start;
    cpu_end = cpu_start;
}

int MPI_Init(int *argc, char ***argv)
{
    int rc = PMPI_Init(argc, argv);
    if (rc == MPI_SUCCESS)
    {
        int p;
        PMPI_Query_thread(&p);
        setup(p);
    }
    return rc;
}

int MPI_Init_thread(int *argc, char ***argv, int required, int *provided)
{
    int rc = PMPI_Init_thread(argc, argv, required, provided);
    if (rc == MPI_SUCCESS)
        setup(*provided);
    return rc;
}

typedef struct
{
    int active;
    double wall, cpu;
} stamp;

static stamp begin(void)
{
    stamp t = {0};
    if (!ready || !enabled)
        return t;
    t.wall = PMPI_Wtime();
    t.cpu = cpu_now();
    if (limit >= 0 && t.wall - start >= limit)
    {
        enabled = 0;
        covered_end = t.wall;
        cpu_end = t.cpu;
        return t;
    }
    t.active = 1;
    calls++;
    return t;
}

static void end(stamp t)
{
    if (!t.active)
        return;
    double w = PMPI_Wtime(), c = cpu_now();
    wall_mpi += w - t.wall;
    cpu_mpi += c - t.cpu;
    covered_end = w;
    cpu_end = c;
    if (limit >= 0 && w - start >= limit)
        enabled = 0;
}

static void record(stamp t, int rc, int count, MPI_Datatype dt, int dest, MPI_Comm comm)
{
    if (!t.active || rc != MPI_SUCCESS || dest == MPI_PROC_NULL)
        return;
    int inter = 0, global = dest;
    MPI_Count size = 0;
    if (PMPI_Comm_test_inter(comm, &inter) != MPI_SUCCESS || inter || count < 0 || PMPI_Type_size_x(dt, &size) != MPI_SUCCESS || size < 0)
    {
        skipped++;
        return;
    }
    if (comm != MPI_COMM_WORLD)
    {
        MPI_Group g;
        if (PMPI_Comm_group(comm, &g) != MPI_SUCCESS)
        {
            skipped++;
            return;
        }
        int x = PMPI_Group_translate_ranks(g, 1, &dest, world_group, &global);
        PMPI_Group_free(&g);
        if (x != MPI_SUCCESS)
        {
            skipped++;
            return;
        }
    }
    if (global < 0 || global >= n)
    {
        skipped++;
        return;
    }
    if ((count && (uint64_t)size > UINT64_MAX / (uint64_t)count) || messages[global] == UINT64_MAX)
        fail("counter overflow");
    uint64_t b = (uint64_t)count * (uint64_t)size;
    if (bytes[global] > UINT64_MAX - b)
        fail("byte counter overflow");
    messages[global]++;
    bytes[global] += b;
}

#define SEND(NAME)                                                                                \
    int MPI_##NAME(const void *buf, int count, MPI_Datatype dt, int dest, int tag, MPI_Comm comm) \
    {                                                                                             \
        stamp t = begin();                                                                        \
        int rc = PMPI_##NAME(buf, count, dt, dest, tag, comm);                                    \
        record(t, rc, count, dt, dest, comm);                                                     \
        end(t);                                                                                   \
        return rc;                                                                                \
    }
#define ISEND(NAME)                                                                                                 \
    int MPI_##NAME(const void *buf, int count, MPI_Datatype dt, int dest, int tag, MPI_Comm comm, MPI_Request *req) \
    {                                                                                                               \
        stamp t = begin();                                                                                          \
        int rc = PMPI_##NAME(buf, count, dt, dest, tag, comm, req);                                                 \
        record(t, rc, count, dt, dest, comm);                                                                       \
        end(t);                                                                                                     \
        return rc;                                                                                                  \
    }

SEND(Send)
SEND(Ssend)
SEND(Bsend)
SEND(Rsend)
ISEND(Isend)
ISEND(Issend)
ISEND(Ibsend)
ISEND(Irsend)

int MPI_Sendrecv(const void *s, int sc, MPI_Datatype st, int d, int tag, void *r, int rcnt, MPI_Datatype rt, int src, int rtag, MPI_Comm comm, MPI_Status *status)
{
    stamp t = begin();
    int rc = PMPI_Sendrecv(s, sc, st, d, tag, r, rcnt, rt, src, rtag, comm, status);
    record(t, rc, sc, st, d, comm);
    end(t);
    return rc;
}

int MPI_Sendrecv_replace(void *b, int count, MPI_Datatype dt, int d, int tag, int src, int rtag, MPI_Comm comm, MPI_Status *status)
{
    stamp t = begin();
    int rc = PMPI_Sendrecv_replace(b, count, dt, d, tag, src, rtag, comm, status);
    record(t, rc, count, dt, d, comm);
    end(t);
    return rc;
}

#define WRAP(NAME, ARGS, PASS, COLL) \
    int MPI_##NAME ARGS              \
    {                                \
        stamp t = begin();           \
        int rc = PMPI_##NAME PASS;   \
        if (t.active && COLL)        \
            collectives++;           \
        end(t);                      \
        return rc;                   \
    }

WRAP(Recv, (void *b, int c, MPI_Datatype d, int s, int tag, MPI_Comm comm, MPI_Status *st), (b, c, d, s, tag, comm, st), 0)
WRAP(Irecv, (void *b, int c, MPI_Datatype d, int s, int tag, MPI_Comm comm, MPI_Request *r), (b, c, d, s, tag, comm, r), 0)
WRAP(Wait, (MPI_Request * r, MPI_Status *s), (r, s), 0)
WRAP(Waitall, (int c, MPI_Request r[], MPI_Status s[]), (c, r, s), 0)
WRAP(Test, (MPI_Request * r, int *f, MPI_Status *s), (r, f, s), 0)
WRAP(Barrier, (MPI_Comm c), (c), 1)
WRAP(Bcast, (void *b, int n, MPI_Datatype d, int r, MPI_Comm c), (b, n, d, r, c), 1)
WRAP(Allreduce, (const void *s, void *r, int n, MPI_Datatype d, MPI_Op op, MPI_Comm c), (s, r, n, d, op, c), 1)
WRAP(Reduce, (const void *s, void *r, int n, MPI_Datatype d, MPI_Op op, int root, MPI_Comm c), (s, r, n, d, op, root, c), 1)
WRAP(Alltoall, (const void *s, int sn, MPI_Datatype sd, void *r, int rn, MPI_Datatype rd, MPI_Comm c), (s, sn, sd, r, rn, rd, c), 1)
WRAP(Allgather, (const void *s, int sn, MPI_Datatype sd, void *r, int rn, MPI_Datatype rd, MPI_Comm c), (s, sn, sd, r, rn, rd, c), 1)

int MPI_Finalize(void)
{
    if (ready)
    {
        if (enabled)
        {
            covered_end = PMPI_Wtime();
            cpu_end = cpu_now();
        }
        char path[4096];
        if (snprintf(path, sizeof path, "%s/rank-%d.csv", directory, rank) >= (int)sizeof path)
            fail("path too long");
        FILE *f = fopen(path, "wx");
        if (!f)
            fail("cannot create rank output (directory must exist and be fresh)");
        fprintf(f, "%d,%d,%.17g,%.17g,%.17g,%.17g,%" PRIu64 ",%" PRIu64 ",%" PRIu64 "\n", rank, n, covered_end - start, cpu_end - cpu_start, wall_mpi, cpu_mpi, calls, collectives, skipped);
        for (int i = 0; i < n; i++)
            fprintf(f, "%d,%" PRIu64 ",%" PRIu64 "\n", i, messages[i], bytes[i]);
        if (ferror(f) || fclose(f))
            fail("output error");
        PMPI_Group_free(&world_group);
        free(messages);
        free(bytes);
        ready = 0;
    }

    return PMPI_Finalize();
}
