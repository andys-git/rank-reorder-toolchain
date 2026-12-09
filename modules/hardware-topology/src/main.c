#include "discovery.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>

static void usage(const char *name)
{
    fprintf(stderr, "Usage: %s --out NEW_DIRECTORY [--provider auto|local|slurm] [--verify] [--trust-slurm-affinity]\n", name);
}

int main(int argc, char **argv)
{
    if (argc >= 2 && !strcmp(argv[1], "--probe"))
    {
        if (argc != 4 && argc != 5)
            return 2;

        if (!valid_key(argv[3]) || (argc == 5 && strcmp(argv[4], "--verify")))
            return 2;

        return hwloc_probe(argv[2], argv[3], argc == 5) ? 1 : 0;
    }

    discovery_config cfg = {.provider = "auto"};
    for (int i = 1; i < argc; ++i)
    {
        if (!strcmp(argv[i], "--out") && i + 1 < argc)
            cfg.output = argv[++i];
        else if (!strcmp(argv[i], "--provider") && i + 1 < argc)
            cfg.provider = argv[++i];
        else if (!strcmp(argv[i], "--verify"))
            cfg.verify = true;
        else if (!strcmp(argv[i], "--trust-slurm-affinity"))
            cfg.trust_slurm = true;
        else
        {
            usage(argv[0]);
            return 2;
        }
    }

    if (!cfg.output || (strcmp(cfg.provider, "auto") && strcmp(cfg.provider, "local") && strcmp(cfg.provider, "slurm")))
    {
        usage(argv[0]);
        return 2;
    }

    char self[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1);
    if (n < 0 || (size_t)n >= sizeof self - 1)
    {
        perror("/proc/self/exe");
        return 1;
    }

    self[n] = '\0';

    return discover(&cfg, self) ? 1 : 0;
}
