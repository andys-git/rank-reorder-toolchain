# MPI binding verification

## Checks

Each MPI rank independently checks the following:

- **MPI world size:** Check that correct number of processes launched.

- **Mapping validity.** Check that every rank references a valid, unique slot.

- **Hostname.** Check that rank is executing on the intended machine. 

- **Slurm job identity.** Check that topology belongs to the current job. 

- **Slurm node identity.** Check that rank is ont he intended scheduler node, when available. 

- **CPU affinity mask.** Check that rank is restricted to the expected CPU set. 

- **Rank is executing within that CPU set.** Check that rank is executing within that CPU set. 

## Format

The expected mapping format is something like this: 

`[0, 3, 1, 2]`

The **index** represents the MPI rank, and the **value** represents the global hardware slot ID from `topology.json`.

## Core binding vs. PU binding

OpenMPI typically treats a physical core as the processor element unless hardware-thread usage is explicitly selected. The verifier therefore supports two policies: 

`core`: exact set of eligible PUs belonging to the selected physical core
`pu`: exact singleton mask containing the selected PU


