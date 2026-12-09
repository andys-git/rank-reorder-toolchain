#include "calibration.h"
#include <stdlib.h>

static int cmp(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

statistics summarize(double *s, int n)
{
    double sum = 0;
    for (int i = 0; i < n; i++)
        sum += s[i];

    qsort(s, (size_t)n, sizeof *s, cmp);

    return (statistics){s[0], (s[(n - 1) / 2] + s[n / 2]) / 2, sum / n, s[n - 1]};
}

void pingpong(int rank, int a, int b, unsigned char *buf, int bytes, const calibration_config *c, double *samples)
{
    for (int batch = 0; batch < c->batches; batch++)
    {
        MPI_Barrier(MPI_COMM_WORLD);
        for (int phase = 0; phase < 2; phase++)
        {
            int loops = phase ? c->iterations : c->warmup;
            double t = MPI_Wtime();
            for (int k = 0; k < loops; k++)
            {
                if (rank == a)
                {
                    MPI_Send(buf, bytes, MPI_BYTE, b, 1, MPI_COMM_WORLD);
                    MPI_Recv(buf, bytes, MPI_BYTE, b, 2, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
                }
                if (rank == b)
                {
                    MPI_Recv(buf, bytes, MPI_BYTE, a, 1, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
                    MPI_Send(buf, bytes, MPI_BYTE, a, 2, MPI_COMM_WORLD);
                }
            }
            if (phase && rank == a)
                samples[batch] = (MPI_Wtime() - t) / (2.0 * loops);
        }
        MPI_Barrier(MPI_COMM_WORLD);
    }
    MPI_Bcast(samples, c->batches, MPI_DOUBLE, a, MPI_COMM_WORLD);
}

double compute_kernel(int iterations, double *checksum)
{
    double a = .1, b = .2, c = .3, d = .4;
    double t = MPI_Wtime();

    for (int i = 0; i < iterations; i++)
    {
        a = a * .999999 + 0.000001;
        b = b * .999998 + 0.000002;
        c = c * .999997 + 0.000003;
        d = d * .999996 + 0.000004;
    }

    double elapsed = MPI_Wtime() - t;
    *checksum = a + b + c + d;

    return elapsed;
}

static void collective(int op, int root, int bytes, unsigned char *send, unsigned char *recv)
{
    switch (op)
    {
    case 0:
        MPI_Barrier(MPI_COMM_WORLD);
        break;
    case 1:
        MPI_Bcast(send, bytes, MPI_BYTE, root, MPI_COMM_WORLD);
        break;
    case 2:
        MPI_Allreduce(send, recv, bytes / (int)sizeof(double), MPI_DOUBLE, MPI_SUM, MPI_COMM_WORLD);
        break;
    case 3:
        MPI_Alltoall(send, bytes, MPI_BYTE, recv, bytes, MPI_BYTE, MPI_COMM_WORLD);
        break;
    }
}

void collective_batch(int op, int root, int rank, int n, int bytes, unsigned char *send, unsigned char *recv, const calibration_config *c, double *samples)
{
    (void)rank;
    (void)n;

    for (int b = 0; b < c->batches; b++)
    {
        for (int i = 0; i < c->warmup; i++)
            collective(op, root, bytes, send, recv);

        MPI_Barrier(MPI_COMM_WORLD);
        double t = MPI_Wtime();

        for (int i = 0; i < c->iterations; i++)
            collective(op, root, bytes, send, recv);

        samples[b] = (MPI_Wtime() - t) / c->iterations;
    }
}
