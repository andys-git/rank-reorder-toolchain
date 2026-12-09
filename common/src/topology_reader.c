#include "topology_reader.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

json_object *field(json_object *o, const char *key)
{
    json_object *v = NULL;
    if (o)
        json_object_object_get_ex(o, key, &v);
    return v;
}

int integer_field(json_object *o, const char *key, int *out)
{
    json_object *v = field(o, key);
    if (!v || !json_object_is_type(v, json_type_int))
        return -1;
    int64_t n = json_object_get_int64(v);
    if (n < INT_MIN || n > INT_MAX)
        return -1;
    *out = (int)n;
    return 0;
}

void topology_free(hardware_topology *t)
{
    free(t->slots);
    if (t->root)
        json_object_put(t->root);
    *t = (hardware_topology){0};
}

int topology_load(const char *path, hardware_topology *t)
{
    *t = (hardware_topology){0};
    t->root = json_object_from_file(path);
    int version, n, nn;
    json_object
        *slots = field(t->root, "slots"),
        *nodes = field(t->root, "nodes");

    if (integer_field(t->root, "schema_version", &version) ||
        version != 1 ||
        integer_field(t->root, "num_slots", &n) ||
        n <= 0 ||
        integer_field(t->root, "num_nodes", &nn) ||
        nn <= 0 ||
        !json_object_is_type(slots, json_type_array) ||
        !json_object_is_type(nodes, json_type_array) ||
        json_object_array_length(slots) != (size_t)n ||
        json_object_array_length(nodes) != (size_t)nn)
        goto bad;

    t->count = (size_t)n;
    t->slots = calloc(t->count, sizeof *t->slots);

    if (!t->slots)
        goto bad;

    for (int i = 0; i < nn; i++)
    {
        int id;
        json_object *node = json_object_array_get_idx(nodes, i);

        if (integer_field(node, "node_id", &id) ||
            id != i ||
            !json_object_is_type(field(node, "hostname"), json_type_string))
            goto bad;
    }

    for (int i = 0; i < n; i++)
    {
        hardware_slot *s = &t->slots[i];
        s->record = json_object_array_get_idx(slots, i);

        if (integer_field(s->record, "id", &s->id) ||
            s->id != i ||
            integer_field(s->record, "node_id", &s->node) ||
            s->node < 0 ||
            s->node >= nn ||
            integer_field(s->record, "core_logical_index", &s->core) ||
            s->core < 0 ||
            integer_field(s->record, "package_logical_index", &s->package) ||
            s->package < -1 ||
            integer_field(s->record, "l3_logical_index", &s->l3) ||
            s->l3 < -1 ||
            integer_field(s->record, "pu_os_index", &s->pu) ||
            s->pu < 0)
            goto bad;

        s->numa = field(s->record, "numa_logical_indexes");

        if (!json_object_is_type(s->numa, json_type_array))
            goto bad;

        for (size_t j = 0; j < json_object_array_length(s->numa); j++)
        {
            json_object *v = json_object_array_get_idx(s->numa, j);
            if (!json_object_is_type(v, json_type_int) ||
                json_object_get_int64(v) < 0 ||
                json_object_get_int64(v) > INT_MAX)
                goto bad;
        }

        s->node_record = json_object_array_get_idx(nodes, s->node);
        json_object *cores = field(s->node_record, "cores");

        if (!json_object_is_type(cores, json_type_array))
            goto bad;

        for (size_t j = 0; j < json_object_array_length(cores); j++)
        {
            json_object *c = json_object_array_get_idx(cores, j);
            int id;
            if (!integer_field(c, "core_logical_index", &id) && id == s->core)
            {
                if (s->core_record)
                    goto bad;
                s->core_record = c;
            }
        }

        int selected;
        if (!s->core_record ||
            integer_field(s->core_record, "selected_pu_os_index", &selected) ||
            selected != s->pu)
            goto bad;

        for (int j = 0; j < i; j++)
            if (t->slots[j].node == s->node &&
                (t->slots[j].core == s->core || t->slots[j].pu == s->pu))
                goto bad;
    }

    return 0;

bad:
    fprintf(stderr, "Invalid or unsupported topology: %s\n", path);
    topology_free(t);

    return -1;
}
