# P0 gate report

## Scope

Configuration schema, fixed-ratio byte-budget calculator, and `cider layout`
printer for the 32/128/512/1024 KiB acceptance presets.

## Byte impact

P0 introduces no persistent memory arena or runtime allocation. The table is
an accounting plan only; P1 must account for allocator, journal, and metadata
overhead inside the physical budget rather than adding it outside the arena.

| Capacity | U (20%) | T (25%) | A (15%) | R (25%) | M (15%) | Total |
|---:|---:|---:|---:|---:|---:|---:|
| 32 KiB | 6,554 | 8,192 | 4,915 | 8,192 | 4,915 | 32,768 |
| 128 KiB | 26,214 | 32,768 | 19,661 | 32,768 | 19,661 | 131,072 |
| 512 KiB | 104,858 | 131,072 | 78,643 | 131,072 | 78,643 | 524,288 |
| 1024 KiB | 209,715 | 262,144 | 157,287 | 262,144 | 157,286 | 1,048,576 |

## Gate commands

```sh
python -m unittest discover -s tests -v
python -m cidermem.cli layout --all
```

Expected result: 5 unit tests pass; each layout totals exactly its capacity.
The actual run output is recorded in the phase completion report, not
predicted here.

## Explicitly not covered

P1–P7 and S1–S5 are not implemented or claimed by P0. In particular, no
atomic persistence, trust API, audit chain, model validation, or crash test
exists yet.
