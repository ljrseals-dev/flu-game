# Changelog

## P0 — CiderMem layout skeleton

- Added a strict versioned JSON configuration schema and four named capacity
  presets.
- Added deterministic largest-remainder allocation for the five fixed zones.
- Added the `cider layout` command and unit tests for exact totals, known
  allocation, invalid capacities, and tiny capacities.
- Kept the implementation limited to layout accounting; persistent storage
  and trust enforcement remain gated future work.
