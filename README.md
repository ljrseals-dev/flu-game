# FLU-GAME — CiderMem foundation

FLU-GAME hosts **CiderMem**, a fixed-byte persistent-memory kernel. Apple Cider
is the separate agent-orchestration layer; it is not the memory store.

## Phase status

- **P0:** configuration contract and deterministic five-zone byte calculator.
- **P1 layout scaffold:** two-level U/T/A/R/M and record-pool byte accounting; merged through PR #2.
- **P1-02:** initial C11 fixed-capacity store, transaction API, CRC-protected write-ahead journal, and committed-only recovery are implemented on the current P1 branch. This phase is awaiting a clean CI run and recovery review; it is not yet accepted.
- **Not implemented:** SHA-256 verification, trust-monotonicity enforcement, consolidation/parent journaling, byte-layout-backed runtime allocation, mmap, and the 10,000-operation adversarial suite.

Do not interpret the P1-02 branch as a completed P1 gate or production-ready persistent-memory kernel.

## Zone allocation

The outer ratios are U=20%, T=25%, A=15%, R=25%, M=15%. They total 100%.
Capacities use KiB (1 KiB = 1024 bytes). Integer allocation uses the
largest-remainder method; ties follow U/T/A/R/M order.

## Python layout tools

Run from a clean checkout with Python 3.10 or newer:

```sh
python -m pip install .
cider layout --all
python -m unittest discover -s tests -v
```

For a single layout: `cider layout --capacity-kb 128`.

## C11 store and journal gate

The P1-02 branch adds a POSIX C11 implementation and CMake test target:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure
sh scripts/gate.sh
```

The journal uses explicit little-endian wire encoding, a bounded record size,
CRC32 validation, transaction IDs, a single-writer advisory lock, durable
BEGIN/COMMIT markers, and replay of committed transactions only. A partial
tail or dangling transaction is truncated to the end of the last complete
transaction. A failed COMMIT fsync returns an indeterminate status and poisons
the handle; callers must reopen to resolve the durable outcome.

The public C ABI is declared in `include/cider_mem.h`. The journal and store
implementation are in `cpp/`. No third-party runtime dependency is required.
