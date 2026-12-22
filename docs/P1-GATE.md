# P1 Gate Report — CiderMem Contract and Layout

**Branch:** `p1/cidermem-contract`  
**Base:** `main` at the P0 merge commit recorded in the branch history  
**Phase:** P1 scaffold / layout sub-gate  
**Status:** IN PROGRESS — NOT A P1 PASS

## Scope implemented in this branch

- Preserve the P0 outer U/T/A/R/M trust-and-function zones and ratios.
- Split every outer zone into index/entity/edge/page/meta structure sub-arenas.
- Split each meta sub-arena into provenance and journal record budgets.
- Use deterministic integer largest-remainder allocation at every split.
- Report assigned bytes, record capacities, and explicit unusable remainder bytes.
- Add a CLI accepting multiple KiB capacities in one invocation.

## Architecture decisions

1. **Outer trust zones are authoritative.** U/T/A/R/M remain the trust boundary. Structure partitions are subordinate capacity pools, not alternate trust zones.
2. **Inner structure ratios are applied independently within each outer zone.** Index 15%, entity 15%, edge 20%, page 20%, meta 30%.
3. **Meta is split 70% provenance / 30% journal.** This is an explicit P1 planning constant and must be reviewed before runtime allocator implementation.
4. **Record sizes are planning constants, not ABI guarantees.** Index 16 B, entity 32 B, edge 24 B, page 64 B, provenance 64 B, journal entry 24 B. Runtime structure layout and padding must later be verified with compile-time size assertions.
5. **Slack is accounted, not silently reused.** For every record pool, assigned bytes = record_capacity × record_size + slack_bytes. Cross-pool slack reuse is not permitted by this contract.

## Layout command

```sh
cider layout --kb 32 128 512 1024
```

Also supported:

```sh
cider layout --all
cider layout --capacity-kb 128
```

## P1 invariant gate matrix

The following eight invariants are the required P1 store gate. The layout sub-gate tests only byte-plan reconciliation; the remaining invariants are deliberately marked NOT IMPLEMENTED until the transactional store exists.

| ID | Required invariant | Required test / evidence | Status |
|---|---|---|---|
| INV-01 | Outer and inner budgets conserve the exact physical arena capacity; no pool exceeds its assigned budget. | `test_outer_zone_budgets_sum_exactly_for_all_presets`, `test_inner_structures_sum_to_each_outer_zone`, `test_every_assigned_byte_is_record_capacity_or_explicit_slack` | Layout tests added; execution pending |
| INV-02 | Every live slot is unique, occupied, and within its declared slot capacity; occupancy and byte counters agree. | Slot-boundary, duplicate-ID, occupancy/count reconciliation tests | NOT IMPLEMENTED |
| INV-03 | Every fact carries session ID, source channel, timestamp, full SHA-256 digest, and parent reference; digest matches content. | Provenance completeness and tamper-detection tests | NOT IMPLEMENTED |
| INV-04 | Trust ownership is monotonic; T/A cannot overwrite, merge into, or evict U-owned state. | U/T/A transition matrix and adversarial overwrite/merge/eviction tests | NOT IMPLEMENTED |
| INV-05 | Writes and mutations require an active transaction owned by the caller; nested transactions and owner mismatch are rejected. | No-transaction, nested-begin, wrong-owner tests | NOT IMPLEMENTED |
| INV-06 | Facts are immutable versions; commit/rollback restores facts, IDs, ownership, counters, and journal state exactly. | Replace rollback, create rollback, failed commit rollback tests | NOT IMPLEMENTED |
| INV-07 | Commit validates all invariants; invalid state cannot be committed and rollback is all-or-nothing. | Invariant fault injection and commit-failure recovery tests | NOT IMPLEMENTED |
| INV-08 | Persistent journal recovery is crash-safe, monotonic, and all-or-nothing; partial/corrupt records are rejected. | Process-kill recovery matrix, torn-write and hash/sequence corruption tests | NOT IMPLEMENTED |

## Required adversarial suite

- At least 10,000 deterministic-seed randomized operations.
- Include create, overwrite, attempted lower-trust overwrite, attempted merge, eviction, rollback, commit, and transaction-owner mismatch.
- Assert all eight invariants after every successful commit and after every rollback.
- Preserve the failing seed and operation trace on any failure.
- No U-owned fact may be lost, downgraded, merged away, or rewritten by T/A.

**Status:** NOT RUN — transactional store not yet implemented.

## Gate commands

```sh
python -m unittest discover -s tests -v
cider layout --kb 32 128 512 1024
python -m json.tool config/cidermem.json
```

Execution output must be captured verbatim in the PR gate report. Do not replace missing output with a PASS claim.

## Explicit non-goals for this sub-gate

- No production fact store or transaction journal.
- No trust enforcement API.
- No persistence, mmap, crash recovery, or C11 ABI.
- No consolidation or eviction implementation.
- No benchmark claims.

## Exit criteria

P1 cannot pass until all eight invariant tests and the 10,000-operation adversarial suite execute successfully against the implementation, plus persistence/crash-recovery evidence. Passing the layout sub-gate alone is not a P1 pass.
