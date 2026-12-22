# Changelog

## P1 — Contract and two-level layout scaffold

- Preserved P0 U/T/A/R/M trust-and-function zones as the outer contract.
- Added deterministic inner index/entity/edge/page/meta sub-arena budgets.
- Split meta capacity into explicit provenance and journal pools.
- Added per-pool record capacity and slack accounting.
- Expanded `cider layout` to accept multiple capacities with `--kb`.
- Added layout reconciliation tests and a P1 invariant gate report.
- The P1 transactional store, trust API, persistence, and adversarial suite
  remain NOT IMPLEMENTED; this scaffold is not a P1 pass.

## P0 — CiderMem layout skeleton

- Added a strict versioned JSON configuration schema and four named capacity
  presets.
- Added deterministic largest-remainder allocation for the five fixed zones.
- Added the `cider layout` command and unit tests for exact totals, known
  allocation, invalid capacities, and tiny capacities.
- Kept the implementation limited to layout accounting; persistent storage
  and trust enforcement remain gated future work.
