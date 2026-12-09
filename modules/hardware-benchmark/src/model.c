#include "calibration.h"
#include <math.h>
#include <stdlib.h>
#include <stdint.h>

/* Match the median scale of the static matrix before blending. */
int calibrate_matrix(const char *static_path, const char *out_path, const double *m, size_t n, double blend)
{
    if (n < 2 || n > SIZE_MAX / n || n * n > SIZE_MAX / sizeof(double))
        return -1;

    double *s = malloc(n * n * sizeof *s), *ms = malloc(n * n * sizeof *ms), *ss = malloc(n * n * sizeof *ss);

    FILE *f = NULL, *o = NULL;
    int rc = -1;
    size_t k = 0;
    if (!s || !ms || !ss || !(f = fopen(static_path, "r")))
        goto end;

    for (size_t i = 0; i < n; i++)
        for (size_t j = 0; j < n; j++)
        {
            size_t x = i * n + j;
            char sep;

            if (fscanf(f, "%lf%c", &s[x], &sep) != 2 || sep != (j + 1 == n ? '\n' : ',') || !isfinite(s[x]) || s[x] < 0 || (i == j && s[x] != 0))
                goto end;

            if (i != j)
            {
                if (!isfinite(m[x]) || m[x] <= 0 || s[x] <= 0)
                    goto end;
                ms[k] = m[x];
                ss[k++] = s[x];
            }
        }

    if (fgetc(f) != EOF)
        goto end;

    if (k > 2147483647U)
        goto end;

    double scale = summarize(ss, (int)k).median / summarize(ms, (int)k).median;

    if (!(o = fopen(out_path, "wx")))
        goto end;

    for (size_t i = 0; i < n; i++)
        for (size_t j = 0; j < n; j++)
        {
            size_t x = i * n + j;
            double v = i == j ? 0 : (1 - blend) * s[x] + blend * m[x] * scale;
            if (fprintf(o, "%.17g%c", v, j + 1 == n ? '\n' : ',') < 0)
                goto end;
        }
    rc = 0;

end:
    if (f)
        fclose(f);
    if (o && fclose(o))
        rc = -1;
    if (o && rc)
        remove(out_path);

    free(s);
    free(ms);
    free(ss);

    return rc;
}
