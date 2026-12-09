#ifndef TOPOLOGY_READER_H
#define TOPOLOGY_READER_H
#include <json-c/json.h>
#include <stddef.h>
#include <stdint.h>

typedef struct
{
    int id, node, core, package, l3, pu;
    json_object *numa, *record, *node_record, *core_record;
} hardware_slot;

typedef struct
{
    json_object *root;
    hardware_slot *slots;
    size_t count;
} hardware_topology;

json_object *field(json_object *o, const char *key);
int integer_field(json_object *o, const char *key, int *out);
int topology_load(const char *path, hardware_topology *t);
void topology_free(hardware_topology *t);

#endif
