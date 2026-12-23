# 04 Row-major vs. column-major matrix traversal

## What it runs

`bin/matrix MODE N [--thp]` sums an N × N matrix of `int64` stored row-major (`m[i][j]` at `m + i*N + j`).

| MODE | Loop order | Stride between consecutive loads | Instructions per element |
|---|---|---|---|
| `row` | `for i, for j` | 8 B | 4 (`add (mem)`, `add`, `cmp`, `jne`) |
| `col` | `for j, for i` | 8 × N bytes | 5 (`add`, `add (mem)`, `add` stride, `cmp`, `jne`) |

The elements are integers on purpose. A `double` sum without `-ffast-math` is one serial `addsd` chain at 4 cycles per add, which would hide most of the memory effect in `row`.

Sizes:

| N | Matrix | Column stride | Why |
|---|---|---|---|
| 1024 | 8 MiB | 8 KiB | Fits the 8 MiB L3 only just, stride is a power of two |
| 4096 | 128 MiB | 32 KiB | DRAM, every load in `col` is on a new page, power-of-two stride |
| 4104 | 128 MiB | 32,832 B | Same size, stride padded by one line |

## Depends on

- Counting (`check.sh`: "cycles and instructions"). `--thp` needs "transparent huge pages".

## Predict first

Givens: the [machine table](../README.md#this-machine-wsl2-on-an-i7-8565u-whiskey-lake-skylake-core). L1D 32 KiB 8-way 64 sets (4 KiB per way), L2 256 KiB 4-way 1024 sets (64 KiB per way), L3 8 MiB 16-way with 2048 sets in each of 4 slices, 4 KiB pages, STLB 1536 entries.

1. `row` at any N: line fills per element, cycles per element, IPC.
2. `col` with N = 1024: consecutive loads are 8 KiB apart. Into how many L1 sets do the 1024 lines of one column fall? How many L2 sets? Is anything reused when the loop moves to column j + 1 (the next 8 B of each line)?
3. `col` with N = 4096: how many distinct pages does one column touch, and does that fit the STLB? The caches below L1 are indexed by *physical* address. Which address bits are the same for every element of a column, whatever physical pages the OS chose? How many L3 sets can the column's lines reach?
4. `col` with N = 4104: what changes compared with 4096, and what does not?
5. What does `--thp` do for `col 4096` in WSL2 (see [01](../01_traversal/README.md))?

## Run

```
cd perf-lab
E=cycles,instructions,l1d.replacement,mem_load_retired.l2_miss,mem_load_retired.l3_miss,dtlb_load_misses.walk_completed
for n in 1024 4096 4104; do
  ./roi.sh perf stat -e $E -- bin/matrix row $n
  ./roi.sh perf stat -e $E -- bin/matrix col $n
done
./roi.sh perf stat -e $E,dtlb_load_misses.walk_active -- bin/matrix col 4096 --thp
```

Divide by the `element` count the benchmark prints (N² per pass).

## Reading the output

1. **`row`** looks like `seq` in 01: 0.125 line fills per element, prefetchers keep up.
2. **Line fills per element above 1** in `col` means extra lines are being fetched for page walks, not for data.
3. **`l3_miss` per element** separates "the column's lines did not survive in L3 until the next column came back" (set conflicts) from "they did, but each access still needs a TLB walk".
4. **Walks per element of 1.0** means every load starts on a page whose translation is not cached. Compare walk counts and cycles between 4096 and 4104: the padding fixes the cache, not the TLB.

## Expected values and why

<details>
<summary>Open after you have written your predictions</summary>

Reasoning, per element:

1. **`row`:** 0.125 line fills, about 1.5–2 cycles, IPC around 2.
2. **`col` 1024:** the L1 set index is address bits 6–11, which lie inside the page and are the same for every element of a column (the stride, 8 KiB, is a multiple of 4 KiB). All 1024 lines of a column map to **1** L1 set of 8 ways: every load misses L1. The L2 set index is bits 6–15. Bits 6–11 are fixed and bits 12–15 depend on the physical pages, so the column reaches at most 16 L2 sets × 4 ways = 64 lines: every load misses L2. The column (64 KiB of lines, 1024 lines) does fit in the 8 MiB L3, so column j + 1 hits L3. The loads are independent, so the L3 hits overlap. About 10 cycles per element.
3. **`col` 4096:** each load is on a new page (32 KiB stride = 8 pages), 4096 pages per column, beyond the 1536-entry STLB: 1 walk per element. The L3 set index is bits 6–16. Bits 6–11 are the page offset, fixed for the whole column, so at most 2^5 = 32 sets per slice are reachable: 32 sets × 4 slices × 16 ways = 2048 lines, fewer than the column's 4096. Most lines are evicted before column j + 1 comes back, so most loads miss L3 too.
4. **`col` 4104:** the extra 64 B per row walks the lines through all sets, so the column fits in L3 and L3 misses nearly vanish. The page walks do not change. Faster, but still far slower than `row`.
5. **`--thp`:** shorter walks, same walk count (host 4 KiB pages).

Measured here (i7-8565U, WSL2, `roi.sh`, per element):

| Run | Cycles | IPC | L1 fills | L2 miss | L3 miss | Walks |
|---|---|---|---|---|---|---|
| row 1024 | 2.4 | 1.68 | 0.128 | 0.009 | 0.008 | 0.002 |
| col 1024 | 9.1 | 0.55 | 1.02 | 0.98 | 0.11 | 0.006 |
| row 4096 | 2.1 | 1.91 | 0.126 | 0.011 | 0.010 | 0.002 |
| col 4096 | 56.6 | 0.09 | 3.18 | 0.97 | 0.83 | 1.00 |
| col 4104 | 49.4 | 0.10 | 3.20 | 1.00 | 0.087 | 1.00 |
| col 4096 `--thp` | 35.2 | 0.14 | 2.02 | 0.95 | 0.95 | 1.00 |

1. **`col 4104` vs. `col 4096`:** L3 misses fell 10× (0.83 to 0.087), cycles only 13% (57 to 49). The page walks, 1 per element with about 2 extra lines fetched each, are now the bottleneck.
2. **`--thp`** cut cycles to 35 without reducing walks: the guest walk got one level shorter, as in 01. L3 misses went *up* (0.83 to 0.95). A likely cause, not verified: inside a 2 MiB page the low 21 address bits are the same virtually and physically (at least in the guest), so bits 12–16 are no longer scattered by page allocation and the column falls into even fewer L3 sets. Try `col 4104 --thp` to test it.

</details>

## If something is unavailable

| Missing | Use instead |
|---|---|
| `mem_load_retired.*` | `L1-dcache-load-misses` and `cache-misses` |
| `dtlb_load_misses.walk_completed` | `dTLB-load-misses` |

## Follow-ups

1. Make `col` fast without changing the loop order: process 8 columns at a time (loop tiling, one line per row at a time). Compare with problem [26](../../problems/performance/26_matmul/README.md).
2. Sweep N from 1000 to 1100 for `col`. Which N are slow, and what do they have in common?
3. Switch the element type to `double`. How much slower is `row`, and does `col` care?
