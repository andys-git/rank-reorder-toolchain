#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <inttypes.h>
#include <math.h>

int main(int argc, char **argv)
{
    if (argc != 4)
    {
        fprintf(stderr, "usage: aggregate profile-directory ranks output-prefix\n");
        return 2;
    }

    char *end;
    long n = strtol(argv[2], &end, 10);
    if (*end || n < 1 || n > 10000)
        return 2;

    char p[4096];
    const char *suffix[] = {"messages.csv", "bytes.csv", "ranks.csv"};
    FILE *out[3] = {0};
    int ok = 0;

    for (int k = 0; k < 3; k++)
    {
        if (snprintf(p, sizeof p, "%s.%s", argv[3], suffix[k]) >= (int)sizeof p || !(out[k] = fopen(p, "wx")))
            goto done;
    }

    fprintf(out[2], "rank,observed_wall_s,process_cpu_s,wrapped_mpi_wall_s,wrapped_mpi_cpu_s,outside_wrapped_mpi_cpu_s,wrapped_calls,wrapped_collectives,skipped_sends\n");

    for (int i = 0; i < n; i++)
    {
        if (snprintf(p, sizeof p, "%s/rank-%d.csv", argv[1], i) >= (int)sizeof p)
            goto done;
        FILE *f = fopen(p, "r");
        if (!f)
            goto done;
        int rank, size;
        double w, c, mw, mc;
        uint64_t calls, coll, skip;
        if (fscanf(f, "%d,%d,%lf,%lf,%lf,%lf,%" SCNu64 ",%" SCNu64 ",%" SCNu64, &rank, &size, &w, &c, &mw, &mc, &calls, &coll, &skip) != 9 || rank != i || size != n || !isfinite(w) || !isfinite(c) || !isfinite(mw) || !isfinite(mc) || w < 0 || c < 0 || mw < 0 || mc < 0)
        {
            fclose(f);
            goto done;
        }
        fprintf(out[2], "%d,%.17g,%.17g,%.17g,%.17g,%.17g,%" PRIu64 ",%" PRIu64 ",%" PRIu64 "\n", i, w, c, mw, mc, c > mc ? c - mc : 0, calls, coll, skip);
        for (int j = 0; j < n; j++)
        {
            int d;
            uint64_t count, b;
            if (fscanf(f, "%d,%" SCNu64 ",%" SCNu64, &d, &count, &b) != 3 || d != j)
            {
                fclose(f);
                goto done;
            }
            fprintf(out[0], "%" PRIu64 "%c", count, j + 1 == n ? '\n' : ',');
            fprintf(out[1], "%" PRIu64 "%c", b, j + 1 == n ? '\n' : ',');
        }
        int ch;
        do
        {
            ch = fgetc(f);
        } while (ch == '\n' || ch == '\r' || ch == ' ' || ch == '\t');
        fclose(f);
        if (ch != EOF)
            goto done;
    }
    ok = 1;

done:
    for (int k = 0; k < 3; k++)
        if (out[k])
        {
            if (ferror(out[k]))
                ok = 0;
            if (fclose(out[k]))
                ok = 0;
        }

    if (!ok)
    {
        fprintf(stderr, "Aggregation failed; discard partial output\n");
    }

    return ok ? 0 : 1;
}
