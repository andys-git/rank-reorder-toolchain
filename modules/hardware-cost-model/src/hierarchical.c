#include "distance.h"
#include <math.h>
#include <stdio.h>

const char *const relation_names[REL_COUNT] = {
    "same_slot",
    "shared_l3",
    "shared_numa",
    "same_package",
    "same_node",
    "different_node",
    "unknown"};

hardware_relation_t classify_pair(const hardware_slot *a, const hardware_slot *b)
{
    if (a->id == b->id)
        return REL_SAME_SLOT;

    if (a->node != b->node)
        return REL_DIFFERENT_NODE;

    if (a->l3 >= 0 && a->l3 == b->l3)
        return REL_SHARED_L3;

    /* Multiple NUMA associations do not establish a unique local memory domain. */
    if (json_object_array_length(a->numa) == 1 &&
        json_object_array_length(b->numa) == 1 &&
        json_object_get_int64(json_object_array_get_idx(a->numa, 0)) == json_object_get_int64(json_object_array_get_idx(b->numa, 0)))
        return REL_SHARED_NUMA;

    if (a->package >= 0 && a->package == b->package)
        return REL_SAME_PACKAGE;

    if (a->package < 0 || b->package < 0)
        return REL_UNKNOWN;

    return REL_SAME_NODE;
}

double hierarchical_cost(const pair_features *p, const void *context)
{
    const double *w = context;
    return w[p->relation];
}

int load_weights(const char *path, double w[REL_COUNT])
{
    json_object *root = json_object_from_file(path);
    if (!root)
        return -1;

    int rc = -1;
    for (int i = 0; i < REL_COUNT; i++)
    {
        json_object *v = field(root, relation_names[i]);
        if (!v || (!json_object_is_type(v, json_type_double) && !json_object_is_type(v, json_type_int)))
            goto done;

        w[i] = json_object_get_double(v);
        if (!isfinite(w[i]) || (i == REL_SAME_SLOT ? w[i] != 0 : w[i] <= 0))
            goto done;
    }
    rc = 0;

done:
    json_object_put(root);
    if (rc)
        fprintf(stderr, "Invalid weights: %s\n", path);

    return rc;
}
