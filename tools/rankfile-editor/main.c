#include <json-c/json.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <stdint.h>

static json_object *get(json_object *o, const char *k)
{
    json_object *v = NULL;
    if (o)
        json_object_object_get_ex(o, k, &v);
    return v;
}

static int integer(json_object *o, int64_t *x)
{
    if (!json_object_is_type(o, json_type_int))
        return -1;
    *x = json_object_get_int64(o);
    return 0;
}

static int safe_host(const char *s)
{
    if (!s || !*s)
        return 0;
    for (; *s; s++)
        if (!isalnum((unsigned char)*s) && *s != '-' && *s != '_' && *s != '.')
            return 0;
    return 1;
}

int main(int argc, char **argv)
{
    if (argc != 4)
    {
        fprintf(stderr, "usage: rankfile topology.json mapping.json output.rankfile\n");
        return 2;
    }
    json_object *t = json_object_from_file(argv[1]), *m = json_object_from_file(argv[2]), *slots = get(t, "slots"), *nodes = get(t, "nodes");
    int rc = 1;
    FILE *f = NULL;
    unsigned char *seen = NULL;
    int64_t version;
    if (integer(get(t, "schema_version"), &version) || version != 1 || !json_object_is_type(m, json_type_array) || !json_object_is_type(slots, json_type_array) || !json_object_is_type(nodes, json_type_array))
        goto done;
    size_t n = json_object_array_length(m), ns = json_object_array_length(slots);
    if (!n || n > ns || !(seen = calloc(ns, 1)))
        goto done;
    if (!(f = fopen(argv[3], "wx")))
        goto done;
    for (size_t i = 0; i < n; i++)
    {
        int64_t id, node, core, sid;
        if (integer(json_object_array_get_idx(m, i), &id) || id < 0 || (uint64_t)id >= ns || seen[id]++)
            goto done;
        json_object *s = json_object_array_get_idx(slots, id);
        if (integer(get(s, "id"), &sid) || sid != id || integer(get(s, "node_id"), &node) || node < 0 || (uint64_t)node >= json_object_array_length(nodes) || integer(get(s, "core_logical_index"), &core) || core < 0)
            goto done;
        json_object *nd = json_object_array_get_idx(nodes, node);
        const char *host = json_object_get_string(get(nd, "slurm_node"));
        if (!host || !*host)
            host = json_object_get_string(get(nd, "hostname"));
        if (!safe_host(host) || fprintf(f, "rank %zu=%s slot=%lld\n", i, host, (long long)core) < 0)
            goto done;
    }
    rc = 0;

done:
    if (f)
    {
        if (fclose(f))
            rc = 1;
        if (rc)
            remove(argv[3]);
    }
    free(seen);
    if (t)
        json_object_put(t);
    if (m)
        json_object_put(m);
    if (rc)
        fprintf(stderr, "rankfile export failed\n");

    return rc;
}
