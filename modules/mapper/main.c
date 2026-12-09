#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#include <inttypes.h>

#define MAX 10
static int n, p[MAX], best[MAX], used[MAX];
static long double c[MAX][MAX], d[MAX][MAX], best_cost;
static uint64_t leaves, pruned;

static int read_matrix(const char *path, long double a[MAX][MAX])
{
    FILE *f = fopen(path, "r");
    if (!f)
        return -1;
    int ok = 1;
    for (int i = 0; i < n && ok; i++)
        for (int j = 0; j < n; j++)
        {
            char sep;
            if (fscanf(f, "%Lf%c", &a[i][j], &sep) != 2 || sep != (j == n - 1 ? '\n' : ',') || !isfinite(a[i][j]) || a[i][j] < 0)
            {
                ok = 0;
                break;
            }
        }
    if (fgetc(f) != EOF)
        ok = 0;
    fclose(f);
    return ok ? 0 : -1;
}

static long double score(const int *m)
{
    long double x = 0;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            x += c[i][j] * d[m[i]][m[j]];
    return x;
}

static void search(int k, long double cost)
{
    if (k == n)
    {
        leaves++;
        if (cost < best_cost)
        {
            best_cost = cost;
            for (int i = 0; i < n; i++)
                best[i] = p[i];
        }
        return;
    }
    if (cost >= best_cost)
    {
        pruned++;
        return;
    }
    for (int s = 0; s < n; s++)
        if (!used[s])
        {
            long double inc = c[k][k] * d[s][s];
            for (int i = 0; i < k; i++)
                inc += c[k][i] * d[s][p[i]] + c[i][k] * d[p[i]][s];
            p[k] = s;
            used[s] = 1;
            search(k + 1, cost + inc);
            used[s] = 0;
        }
}

int main(int argc, char **argv)
{
    if (argc != 6)
    {
        fprintf(stderr, "usage: map ranks communication.csv distance.csv baseline.json output.json\n");
        return 2;
    }
    char *end;
    long x = strtol(argv[1], &end, 10);
    if (*end || x < 1 || x > MAX)
    {
        fprintf(stderr, "exact mapper supports 1–10 slots\n");
        return 2;
    }
    n = (int)x;
    if (read_matrix(argv[2], c) || read_matrix(argv[3], d))
    {
        fprintf(stderr, "invalid matrix\n");
        return 1;
    }
    long double sum = 0, maximum = 0;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
        {
            sum += c[i][j];
            if (d[i][j] > maximum)
                maximum = d[i][j];
        }
    if (!isfinite(sum) || !isfinite(sum * maximum))
    {
        fprintf(stderr, "objective overflow\n");
        return 1;
    }
    FILE *f = fopen(argv[4], "r");
    if (!f)
        return 1;
    char ch;
    if (fscanf(f, " %c", &ch) != 1 || ch != '[')
    {
        fclose(f);
        return 1;
    }
    for (int i = 0; i < n; i++)
    {
        int s;
        if (fscanf(f, " %d %c", &s, &ch) != 2 || s < 0 || s >= n || used[s] || ch != (i == n - 1 ? ']' : ','))
        {
            fclose(f);
            return 1;
        }
        used[s] = 1;
        best[i] = s;
    }
    if (fscanf(f, " %c", &ch) != EOF)
    {
        fclose(f);
        return 1;
    }
    fclose(f);
    for (int i = 0; i < n; i++)
        used[i] = 0;
    long double baseline = score(best);
    if (!isfinite(baseline))
    {
        fprintf(stderr, "objective overflow\n");
        return 1;
    }
    best_cost = baseline;
    search(0, 0);
    f = fopen(argv[5], "wx");
    if (!f)
        return 1;
    fputc('[', f);
    for (int i = 0; i < n; i++)
        fprintf(f, "%s%d", i ? ", " : "", best[i]);
    fputs("]\n", f);
    if (fclose(f))
        return 1;
    printf("baseline=%.12Lg optimized=%.12Lg reduction=%.6Lg%% leaves=%" PRIu64 " pruned=%" PRIu64 "\n", baseline, best_cost, baseline > 0 ? 100 * (baseline - best_cost) / baseline : 0, leaves, pruned);
    return 0;
}
