#include "distance.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* Stream rows instead of allocating a second O(N^2) array. Output directory/prefix must be fresh. */
int write_distance(const hardware_topology *t, const distance_model *m, const char *prefix)
{
    size_t len = strlen(prefix) + 32;
    char *a = malloc(len), *b = malloc(len);
    if (!a || !b)
    {
        free(a);
        free(b);
        return -1;
    }

    snprintf(a, len, "%s.csv", prefix);
    snprintf(b, len, "%s.relations.csv", prefix);
    FILE *f = fopen(a, "wx"), *r = NULL;
    int rc = -1;
    if (!f)
    {
        perror(a);
        goto done;
    }

    r = fopen(b, "wx");
    if (!r)
    {
        perror(b);
        goto done;
    }

    for (size_t i = 0; i < t->count; i++)
        for (size_t j = 0; j < t->count; j++)
        {
            pair_features p = {classify_pair(&t->slots[i], &t->slots[j]), &t->slots[i], &t->slots[j]};
            double v = m->evaluate(&p, m->context);
            char sep = j + 1 == t->count ? '\n' : ',';
            if (!isfinite(v) || v < 0 || fprintf(f, "%.17g%c", v, sep) < 0 || fprintf(r, "%s%c", relation_names[p.relation], sep) < 0)
                goto done;
        }
    rc = 0;

done:
    if (r && fclose(r))
        rc = -1;

    if (f && fclose(f))
        rc = -1;

    if (rc)
    {
        if (f)
            remove(a);
        if (r)
            remove(b);
    }

    free(a);
    free(b);

    return rc;
}
