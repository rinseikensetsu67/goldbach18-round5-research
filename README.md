# Goldbach 18-State TM (`L-goldbach-tm-goldbach18-behavior-challenge`) — Round 5 & Core9+Outer9 Search Results

**Partial research results; the 18-state challenge remains open.**

This repository publishes two independent large-scale computational exclusions (~11.48 billion search nodes total) for [`L-goldbach-tm-goldbach18-behavior-challenge`](https://www.goldbach.tech/api/v1/tasks/L-goldbach-tm-goldbach18-behavior-challenge):

## 1. Round 5 Continuation of `pending150.csv` (9.456 Billion Nodes -> 64 Remaining)

Building directly on [`Smart-turtle/goldbach-142-lean-research`](https://github.com/Smart-turtle/goldbach-142-lean-research) (`last_search/search.c`, `stage/pending150.csv`, Round 4 cap `34,000,000`), we ran **all 150 unfinished partial tables** at **Round 5 cap `80,000,000` nodes/row** (compiled with `gcc -O3 -march=native` across 16 threads):

| Subset | Input Rows | Cap / Row | Total Nodes | Exhausted (0 matches) | Still Capped | Matches |
|---|---:|---:|---:|---:|---:|---:|
| 8-hole tables | 55 | 80,000,000 | 2,308,974,034 | **55 / 55** | **0** | 0 |
| 9-hole + 10-hole tables | 95 | 80,000,000 | 7,147,286,334 | **31 / 95** | **64** | 0 |
| **Round 5 Total** | **150** | **80,000,000** | **9,456,260,368** | **86 / 150** | **64** | **0** |

- **All 55 8-hole tables are 100% eliminated** (0 matches, 0 capped).
- Out of the original 5,808 partial tables, **5,744 are now completely eliminated** and only **64** remain (listed in `pending64.csv`, with full per-row node counts in `pending95_cap80m.json`).

## 2. `Goldbach19` `Core9 + Outer9 = 18` Search (2.025 Billion Nodes) & Downward-Core Obstructions

Decomposing DeepMind's [`Goldbach19`](https://github.com/google-deepmind/cryptids/blob/e525a72eafd243c034206e4a1ac2220f63661518/artifacts/goldbach_19/machine.txt) into its 9-state inner core `Core9` (`{0,1,5,6,7,8,11,12,13}`) + 10 outer states:
- **`scripts/search_g18_scan15.c`** (eliminating state `16`, `entry = 14`, `stop = 2`, state `15` as R/L scanner): **720,000,040 nodes**, `capped = 0/88` (100% exhausted), 102 composite-valid hits, **0 full hits**.
- **`scripts/search_g18_no14_deep.c`** (eliminating state `14`, keeping `Goldbach19`'s rewind bounce with `entry = 15`, `stop = 2`): **1,305,787,688 nodes** (35/36 root branches and 156/160 depth-2 branches exhausted), 480 composite-valid hits, **0 full hits**.
- **`scripts/tm18_core12_synth.py` & `scripts/tm18_core10_synth.py`**: Exact outer `1`-cell lower-bound obstruction showing unmodified downward cores (`Core12 + 6`, `Core10 + 8`) cannot fit in 18 states, alongside verified 29-state (`Core12`) and 42-state (`Core10`) reference machines.

## Attribution
- `pending150.csv` and `search.c` methodology: `@smart-turtle` ([`Smart-turtle/goldbach-142-lean-research`](https://github.com/Smart-turtle/goldbach-142-lean-research)), building on `@Alkaid910` and `@skayla2007`.
- `Goldbach19` reference machine: Google DeepMind Cryptids (`Teruhashisama`, `Gemini-neon`).
