#include "discovery.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <errno.h>
#include <limits.h>

/* Expand Slurm's count syntax, e.g. 32(x2),16. */
static int counts(const char *s, long *out, size_t n)
{
    size_t i = 0;
    if (!s || !*s)
        return -1;

    while (*s)
    {
        char *end;
        errno = 0;
        long v = strtol(s, &end, 10);

        if (errno || end == s || v <= 0 || v > INT_MAX)
            return -1;

        s = end;
        long repeat = 1;

        if (!strncmp(s, "(x", 2))
        {
            s += 2;
            errno = 0;
            repeat = strtol(s, &end, 10);
            if (errno || end == s || repeat <= 0 || *end != ')')
                return -1;
            s = end + 1;
        }

        if ((unsigned long)repeat > n - i)
            return -1;

        while (repeat--)
            out[i++] = v;

        if (!*s)
            break;

        if (*s++ != ',' || !*s)
            return -1;
    }

    return i == n ? 0 : -1;
}

static int wait_ok(pid_t pid)
{
    int status;
    pid_t r;

    do
    {
        r = waitpid(pid, &status, 0);
    } while (r < 0 && errno == EINTR);

    return r == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : -1;
}

static int launch(char *const argv[])
{
    pid_t p = fork();

    if (p < 0)
        return -1;

    if (!p)
    {
        execvp(argv[0], argv);
        perror(argv[0]);
        _exit(127);
    }

    return wait_ok(p);
}

static int hostnames(const char *list, char **hosts, size_t n)
{
    int fd[2];
    if (pipe(fd) < 0)
        return -1;

    pid_t p = fork();

    if (p < 0)
    {
        close(fd[0]);
        close(fd[1]);
        return -1;
    }

    if (!p)
    {
        close(fd[0]);
        if (dup2(fd[1], STDOUT_FILENO) < 0)
            _exit(127);
        close(fd[1]);
        execlp("scontrol", "scontrol", "show", "hostnames", list, (char *)NULL);
        _exit(127);
    }

    close(fd[1]);

    FILE *f = fdopen(fd[0], "r");
    if (!f)
    {
        close(fd[0]);
        wait_ok(p);
        return -1;
    }

    char *line = NULL;
    size_t cap = 0, i = 0;
    int bad = 0;
    while (getline(&line, &cap, f) >= 0)
    {
        line[strcspn(line, "\r\n")] = 0;

        if (i >= n || !valid_key(line))
        {
            bad = 1;
            continue;
        }

        for (size_t j = 0; j < i; j++)
            if (!strcmp(hosts[j], line))
                bad = 1;
        hosts[i] = strdup(line);

        if (!hosts[i])
        {
            bad = 1;
            break;
        }

        ++i;
    }

    if (ferror(f))
        bad = 1;

    free(line);
    fclose(f);

    return wait_ok(p) || bad || i != n ? -1 : 0;
}

int slurm_discover(const discovery_config *cfg, const char *self, json_object *nodes)
{
    const char
        *list = getenv("SLURM_JOB_NODELIST"),
        *ns = getenv("SLURM_JOB_NUM_NODES");

    if (!list || !ns)
        return -1;

    char *end;
    long n = strtol(ns, &end, 10);
    if (*end || n <= 0 || n > 100000)
        return -1;

    char **hosts = calloc((size_t)n, sizeof *hosts);
    long *cpu = calloc((size_t)n, sizeof *cpu);
    int rc = -1;
    if (!hosts || !cpu || counts(getenv("SLURM_JOB_CPUS_PER_NODE"), cpu, (size_t)n) || hostnames(list, hosts, (size_t)n))
    {
        fprintf(stderr, "Cannot resolve Slurm allocation\n");
        goto done;
    }

    for (long i = 0; i < n; i++)
    {
        char c[64], h[512];
        snprintf(c, sizeof c, "--cpus-per-task=%ld", cpu[i]);
        if (snprintf(h, sizeof h, "--nodelist=%s", hosts[i]) >= (int)sizeof h)
            goto done;
        char *argv[] = {"srun", "--nodes=1", "--ntasks=1", "--exact", "--cpu-bind=none", h, c, (char *)self, "--probe", (char *)cfg->output, hosts[i], cfg->verify ? "--verify" : NULL, NULL};
        fprintf(stderr, "Probing %s (%ld Slurm CPUs)\n", hosts[i], cpu[i]);
        if (launch(argv) || topology_add_node(nodes, cfg->output, hosts[i], hosts[i], cpu[i]))
            goto done;
    }

    rc = 0;

done:
    if (hosts)
        for (long i = 0; i < n; i++)
            free(hosts[i]);

    free(hosts);
    free(cpu);

    return rc;
}
