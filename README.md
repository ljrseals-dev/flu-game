# FLU-GAME — CiderMem foundation

FLU-GAME hosts **CiderMem**, a fixed-byte persistent-memory kernel. Apple Cider
is the separate agent-orchestration layer; it is not the memory store.

## P0 scope

P0 establishes the configuration contract and deterministic five-zone byte
calculator. It does not yet implement persistence, trust enforcement,
provenance records, retrieval, consolidation, inference, or orchestration.
Those are later gated phases.

## Zone allocation

The initial proposed ratios are fixed at U=20%, T=25%, A=15%, R=25%, M=15%.
They total 100%. Capacities use KiB (1 KiB = 1024 bytes). Integer allocation
uses the largest-remainder method; ties follow U/T/A/R/M order, and the zone
allocations always sum exactly to the requested arena capacity.

Run from a clean checkout with Python 3.10 or newer:

```sh
python -m pip install .
cider layout --all
python -m unittest discover -s tests -v
```

For a single layout: `cider layout --capacity-kb 128`.

The schema is `config/cidermem.schema.json`; the default preset is
`config/cidermem.json`. No third-party runtime dependency is required.
