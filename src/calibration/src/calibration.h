#ifndef CALIBRATION_H
#define CALIBRATION_H
#include <mpi.h>
#include <stdio.h>
#include <stddef.h>

typedef struct
{
    int warmup, iterations, batches, compute_iterations, reference_bytes;
    int p2p, compute, collectives;
    double blend;
    int *sizes, nsizes, *collective_sizes, ncollective;
} calibration_config;

typedef struct
{
    double min, median, mean, max;
} statistics;

statistics summarize(double *samples, int n);
void pingpong(int rank, int a, int b, unsigned char *buf, int bytes, const calibration_config *c, double *samples);
double compute_kernel(int iterations, double *checksum);
void collective_batch(int op, int root, int rank, int n, int bytes, unsigned char *send, unsigned char *recv, const calibration_config *c, double *samples);
int calibrate_matrix(const char *static_path, const char *out_path, const double *measured, size_t n, double blend);

#endif
