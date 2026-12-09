#include "discovery.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>
#include <limits.h>

int valid_key(const char *s)
{
    if (!s || !*s || !strcmp(s, ".") || !strcmp(s, ".."))
        return 0;
    for (; *s; ++s)
        if (!isalnum((unsigned char)*s) && *s != '-' && *s != '_' && *s != '.')
            return 0;

    return 1;
}

int path_join(char *b, size_t n, const char *d, const char *f)
{
    int r = snprintf(b, n, "%s/%s", d, f);

    return r < 0 || (size_t)r >= n ? -1 : 0;
}

int node_path(char *b, size_t n, const char *d, const char *k, const char *ext)
{
    if (!valid_key(k))
        return -1;

    int r = snprintf(b, n, "%s/%s.%s", d, k, ext);

    return r < 0 || (size_t)r >= n ? -1 : 0;
}

int write_json(const char *path, json_object *obj)
{
    if (json_object_to_file_ext(path, obj, JSON_C_TO_STRING_PRETTY) < 0)
    {
        fprintf(stderr, "Cannot write %s\n", path);
        return -1;
    }

    return 0;
}

int discover(const discovery_config *cfg, const char *self)
{
    const char *p = cfg->provider;
    if (!strcmp(p, "auto"))
        p = getenv("SLURM_JOB_ID") ? "slurm" : "local";

    if (!strcmp(p, "slurm") && (!getenv("SLURM_JOB_ID") || !cfg->trust_slurm))
    {
        fprintf(stderr, "Slurm requires an existing allocation and --trust-slurm-affinity after checking site CPU confinement.\n");
        return -1;
    }

    if (mkdir(cfg->output, 0700) < 0)
    {
        perror("create new output directory");
        return -1;
    }

    char absolute[PATH_MAX];

    if (!realpath(cfg->output, absolute))
    {
        perror("realpath");
        return -1;
    }

    discovery_config run = *cfg;
    run.output = absolute;
    json_object *nodes = json_object_new_array();
    int rc;

    if (!strcmp(p, "slurm"))
        rc = slurm_discover(&run, self, nodes);
    else
    {
        rc = hwloc_probe(absolute, "local", cfg->verify);
        if (!rc)
            rc = topology_add_node(nodes, absolute, "local", NULL, 0);
    }

    if (!rc)
        rc = topology_write(absolute, p, nodes);

    json_object_put(nodes);

    if (rc)
        fprintf(stderr, "Discovery failed; raw diagnostics may remain in %s\n", absolute);

    return rc;
}
