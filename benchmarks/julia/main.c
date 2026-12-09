/* Julia escape-time image, with optional real nearest-neighbour smoothing. */
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <limits.h>
#include <math.h>

static int integer(const char *s, int min, int max)
{
    char *e;
    long v = strtol(s, &e, 10);
    return e == s || *e || v < min || v > max ? -1 : (int)v;
}

int main(int argc, char **argv)
{
    MPI_Init(&argc, &argv);

    int rank, n;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &n);

    if (argc != 7)
    {
        if (!rank)
            fprintf(stderr, "usage: julia width height max_iterations frames smoothing_steps rank_stride\n");
        MPI_Finalize();
        return 2;
    }

    int w = integer(argv[1], 1, 1000000);
    int h = integer(argv[2], n, 1000000);
    int maxit = integer(argv[3], 1, 1000000);
    int frames = integer(argv[4], 1, 1000000);
    int smooth = integer(argv[5], 0, 1000000);
    int stride = integer(argv[6], 1, n);

    if (w < 0 || h < 0 || maxit < 0 || frames < 0 || smooth < 0 || stride < 0 || h % n)
    {
        if (!rank)
            fprintf(stderr, "invalid parameters; height divisible by ranks\n");
        MPI_Finalize();
        return 2;
    }

    int tile = -1;
    for (int i = 0; i < n; i++)
        if ((int)((int64_t)i * stride % n) == rank)
        {
            tile = i;
            break;
        }

    int valid = tile >= 0, all;
    MPI_Allreduce(&valid, &all, 1, MPI_INT, MPI_MIN, MPI_COMM_WORLD);
    if (!all)
    {
        if (!rank)
            fprintf(stderr, "stride must be coprime to rank count\n");
        MPI_Finalize();
        return 2;
    }

    int rows = h / n;
    size_t cells = (size_t)(rows + 2) * w;
    if (cells > SIZE_MAX / sizeof(double) || cells > 100000000)
    {
        MPI_Abort(MPI_COMM_WORLD, 1);
        return 1;
    }

    double *a = calloc(cells, sizeof *a), *b = calloc(cells, sizeof *b);
    if (!a || !b)
    {
        MPI_Abort(MPI_COMM_WORLD, 1);
        return 1;
    }

    int prev = tile ? (int)((int64_t)(tile - 1) * stride % n) : MPI_PROC_NULL, next = tile < n - 1 ? (int)((int64_t)(tile + 1) * stride % n) : MPI_PROC_NULL;

    MPI_Barrier(MPI_COMM_WORLD);

    double start = MPI_Wtime(), checksum = 0;
    for (int f = 0; f < frames; f++)
    {
        for (int y = 1; y <= rows; y++)
            for (int x = 0; x < w; x++)
            {
                double zr = 3.0 * (x + .5) / w - 1.5, zi = 3.0 * (tile * rows + y - .5) / h - 1.5;
                int k = 0;
                double cr = -.8 + .0001 * sin(f), ci = .156;
                while (k < maxit && zr * zr + zi * zi <= 4)
                {
                    double t = zr * zr - zi * zi + cr;
                    zi = 2 * zr * zi + ci;
                    zr = t;
                    k++;
                }
                a[(size_t)y * w + x] = (double)k / maxit;
            }

        for (int s = 0; s < smooth; s++)
        {
            if (prev == MPI_PROC_NULL)
                for (int x = 0; x < w; x++)
                    a[x] = a[w + x];
            if (next == MPI_PROC_NULL)
                for (int x = 0; x < w; x++)
                    a[(size_t)(rows + 1) * w + x] = a[(size_t)rows * w + x];

            MPI_Sendrecv(a + w, w, MPI_DOUBLE, prev, 1, a + (size_t)(rows + 1) * w, w, MPI_DOUBLE, next, 1, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            MPI_Sendrecv(a + (size_t)rows * w, w, MPI_DOUBLE, next, 2, a, w, MPI_DOUBLE, prev, 2, MPI_COMM_WORLD, MPI_STATUS_IGNORE);

            for (int y = 1; y <= rows; y++)
                for (int x = 0; x < w; x++)
                {
                    size_t p = (size_t)y * w + x;
                    b[p] = (a[p - w] + 2 * a[p] + a[p + w]) * .25;
                }

            double *tmp = a;
            a = b;
            b = tmp;
        }

        for (size_t i = (size_t)w; i < (size_t)(rows + 1) * w; i++)
            checksum += a[i];
    }

    double elapsed = MPI_Wtime() - start, total = 0, slowest = 0;

    MPI_Reduce(&checksum, &total, 1, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Reduce(&elapsed, &slowest, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);

    if (!rank)
        printf("julia width=%d height=%d frames=%d smoothing=%d checksum=%.17g runtime_seconds=%.9g\n", w, h, frames, smooth, total, slowest);

    free(a);
    free(b);

    MPI_Finalize();

    return 0;
}
