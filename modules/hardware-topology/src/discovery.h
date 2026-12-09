#ifndef RANKOPT_DISCOVERY_H
#define RANKOPT_DISCOVERY_H

#include <stdbool.h>
#include <stddef.h>
#include <json-c/json.h>

typedef struct
{
    const char *output;
    const char *provider;
    bool verify;
    bool trust_slurm;
} discovery_config;

int discover(const discovery_config *cfg, const char *self);
int hwloc_probe(const char *dir, const char *key, bool verify);
int slurm_discover(const discovery_config *cfg, const char *self, json_object *nodes);
int topology_add_node(json_object *nodes, const char *dir, const char *key, const char *expected_slurm_node, long requested_cpus);
int topology_write(const char *dir, const char *provider, json_object *nodes);
int path_join(char *buf, size_t n, const char *dir, const char *name);
int node_path(char *buf, size_t n, const char *dir, const char *key, const char *ext);
int write_json(const char *path, json_object *obj);
int valid_key(const char *key);

#endif
