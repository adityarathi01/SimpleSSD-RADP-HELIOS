# HELIOS
## Heterogeneity- and Locality-aware, death-time-Informed Online Segmentation

HELIOS is a write-amplification-reduction methodology built **on top of RADP**.
It keeps RADP's region-granularity online lifetime predictor unchanged and adds
two new mechanisms that attack the residual sources of write amplification (WA)
that pure lifetime-bucketing leaves on the table:

1. **Death-time-aware placement** — group pages that *die at the same time*, not
   merely pages that *have the same lifetime*.
2. **Segment-aware cost-benefit GC** — reclaim blocks in a way that actually
   exploits the lifetime separation, instead of a segment-blind global-greedy
   victim policy.

HELIOS is **self-contained**: it owns its own RADP lifetime engine, so enabling
the single `enableHELIOS` knob is sufficient. You do **not** enable `enableRADP`.

---

## 1. Why death-time, not lifetime?

WA falls only when a GC victim block holds **few valid pages**, i.e. when the
pages in a block are invalidated close together in time. RADP groups writes by
**lifetime** (rewrite distance Δ) as a proxy for that. But two pages with the
*same* lifetime that are *written* far apart still *die* far apart:

```
page A: written at t=1000, lifetime 200  ->  dies at 1200
page B: written at t=5000, lifetime 200  ->  dies at 5200
```

Both map to the same lifetime segment, yet if they share a block that block
does not empty out cleanly. The quantity that actually matters is the
**death time** = `write_time + lifetime`. HELIOS therefore makes co-located
pages agree on *both* lifetime class *and* write epoch, so their death times
cluster tightly.

Because `death − now = predicted_remaining_lifetime`, the **segment (pool)** a
write goes to is still chosen by the RADP lifetime class. The death-time
refinement is delivered by **how blocks within that pool are filled**:

- **RADP / default (`getLogSegmentBlock`)** round-robins writes across *all*
  blocks in a segment pool. Every block slowly accumulates writes spread over
  the whole trace → wide death-time spread inside each block.
- **HELIOS (`getHeliosSegmentBlock`)** fills **one active block to completion**
  before rolling to the next (sequential fill). Each sealed block holds a
  contiguous run of writes from a narrow time window. Combined with the
  lifetime-class separation, the pages in a block share a narrow death-time
  window → the block invalidates together → fewer valid-page migrations → lower
  WA.

The rolling to a fresh block on "full" is the **death-time epoch boundary**.

---

## 2. Why segment-aware GC?

The baseline/RADP GC selects victims by **global greedy** least-valid-page count
over *all* blocks (`getgreedyVictimBlock`), ignoring the segments entirely — so
the separation HELIOS pays metadata for is not used at reclaim time.

HELIOS replaces this (only when the knob is on) with a **cost-benefit** victim
score that is **segment-aware**:

```
u  = valid_pages / pages_in_block          (valid fraction)
cb = (1 - u) * age / (2 * u)               (classic cost-benefit; higher = better victim)
```

On top of `cb`, cold (long-lived) segments are **protected while free space is
comfortable**, and the protection is **relaxed as free space approaches a
critical floor** (a relief valve so cold pools can still be reclaimed under
pressure):

```
coldness   = segment / (K - 1)                    in [0,1]   (0 = hottest, 1 = coldest)
protection = 1 + HELIOS_COLD_PROTECT * coldness * freeRatio   (freeRatio > HELIOS_FREE_CRITICAL)
score      = cb / protection
```

Effect: cheap low-valid hot blocks are recycled preferentially and often; cold
blocks (naturally high-valid, expensive to move) are deferred until space is
tight, at which point protection lifts and the coldest/oldest victims are taken.
This also makes per-pool erase behaviour reportable — directly addressing the
reviewer concern about per-pool wear/free-space imbalance.

---

## 3. Files

Everything HELIOS-specific lives in **new** files; existing files receive only
knob-wiring edits.

| File | Role |
|---|---|
| `simplessd/ftl/helios_metadata.hh` | Tunable constants (GC cold threshold, cold-protection strength, free-space floor). |
| `simplessd/ftl/helios_manager.hh` | `HeliosManager` interface. |
| `simplessd/ftl/helios_manager.cc` | `HeliosManager` implementation. Owns a `RADPPredictor`. |
| `HELIOS_Implementation_Details.md` | This document. |

**Edits to existing files (knob wiring only):**

| File | Change |
|---|---|
| `icl/global_point.{hh,cc}` | `enableHELIOS` + 3 ablation knobs (`enableHeliosDeathTime`, `enableHeliosSegAwareGC`, `enableHeliosGCLearn`). |
| `ftl/page_mapping.hh` | Include + `HeliosManager *heliosManager` member + `getHeliosSegmentBlock` / `dumpHeliosStats` decls. |
| `ftl/page_mapping.cc` | Init/destruct, `Mode::HELIOS` (enum + mutual-exclusion + ladder), lazy pool init, placement, host-write update, GC victim override, GC-destination routing, GC cold-move accounting, `getHeliosSegmentBlock`, `dumpHeliosStats`. |
| `ftl/radp_predictor.{hh,cc}` | **Additive only:** `ReinforceColdPassive(region)` (passive cold reinforcement) + RST hit/miss counters. Changes **no** existing RADP behaviour. |
| `CMakeLists.txt` | Register `ftl/helios_manager.cc`. |

### The single RADP touch: `ReinforceColdPassive`

HELIOS wants RADP's **passive** GC-aware learning (reinforce the coldest label
for a region *only if it is already in the RST* — never insert, so background GC
can't flood the table). RADP's existing `NotifyGCMove` implements exactly this,
but it is gated behind the global `enableRADP`/`enableRADPGCAware` knobs and owns
its own per-LPN counter. To keep HELIOS self-contained without flipping RADP
globals, we added a tiny **additive** helper that exposes the passive-update core
directly; HELIOS owns the per-LPN GC counter and the threshold. It is a pure
addition and does not alter RADP-only runs.

---

## 4. `HeliosManager` API

```cpp
uint32_t predictSegment(uint64_t lpn);     // host write -> lifetime segment (mutates model)
uint32_t peekSegment(uint64_t lpn) const;  // GC migration -> read-only lifetime segment
void     onHostWrite(uint64_t lpn, bool hadOverwrite);  // advance Δ counter, feed model
void     onGcMove(uint64_t lpn);                        // GC survival -> passive cold learning
double   victimScore(validRaw, pagesInBlock, age, segment, K, freeRatio) const;  // higher = better victim
```

### 4.1 Write-only Δ (correctness fix carried into HELIOS)

`onHostWrite` measures the rewrite distance Δ in **host WRITE events**, using an
internal `writeSeq_` counter that advances **once per host write**. It does *not*
use the global `myIoCount`, which increments on reads too and would inflate Δ on
read-heavy traces. (This is the same issue fixed in the RADP path.)

```
onHostWrite(lpn, hadOverwrite):
    ++writeSeq_
    if hadOverwrite and lpn seen before:
        Δ     = writeSeq_ - lastWriteIdx_[lpn]
        label = radp_->MapDistanceToSegment(Δ)
        radp_->UpdateRegion(lpn >> regionShiftBit, label)
    lastWriteIdx_[lpn] = writeSeq_
```

### 4.2 Passive GC-aware cold learning

```
onGcMove(lpn):
    if ++gcMoveCount_[lpn] >= HELIOS_GC_COLD_THRESHOLD:
        radp_->ReinforceColdPassive(lpn >> regionShiftBit)   // no RST insert
```

---

## 5. Data flow

```
HOST WRITE (lpn)
│
├─ segment = heliosManager->predictSegment(lpn)         // RADP lifetime class
├─ block   = getHeliosSegmentBlock(segment, iomap)      // sequential death-time fill
├─ (physical write)
└─ heliosManager->onHostWrite(lpn, hadExistingMapping)  // write-only Δ update

GC TRIGGER (freeBlockRatio < FTL_GC_THRESHOLD_RATIO)
│
├─ selectVictimBlock:                                   // HELIOS override
│     score = victimScore(validRaw, pagesInBlock, age, segment, K, freeRatio)
│     pick highest-score blocks
│
└─ per migrated valid page (lpn):
      segment = heliosManager->peekSegment(lpn)         // read-only, no churn
      block   = getHeliosSegmentBlock(segment, iomap)   // sequential fill
      (physical relocation write)
      heliosManager->onGcMove(lpn)                       // passive cold learning
```

---

## 6. Configuration

### Knob

`enableHELIOS` (global, `icl/global_point.*`), default `false`. Enable it the
same way you enable `enableRADP` in your run setup. When on, HELIOS:

- registers `Mode::HELIOS` (checked first, and mutually exclusive with all other
  modes — the sim panics if you enable HELIOS together with any other mode);
- reuses the existing `numLogSegments` (K) weighted log-segment pools and
  `regionShiftBit` (region size) globals;
- enables the RADP predictor's workload-level cold-start prior
  (`enableRADPGlobalConsensus`) for its **own** engine only.

### Tunables (`ftl/helios_metadata.hh`)

| Constant | Default | Meaning |
|---|---|---|
| `HELIOS_GC_COLD_THRESHOLD` | 2 | GC relocations before a region's cold label is reinforced. |
| `HELIOS_COLD_PROTECT` | 4.0 | Strength of cold-pool GC protection. |
| `HELIOS_FREE_CRITICAL` | 0.05 | Free-block ratio below which cold protection is fully lifted. |

### Ablation knobs (`icl/global_point.*`, default ON)

These isolate each HELIOS mechanism for the ablation table the reviewers asked
for. They are only meaningful when `enableHELIOS` is on.

| Knob | Off-behaviour |
|---|---|
| `enableHeliosDeathTime` | Placement falls back to RADP round-robin `getLogSegmentBlock` (isolates the death-time contribution). |
| `enableHeliosSegAwareGC` | GC falls back to the default global-greedy victim policy (isolates the GC contribution). |
| `enableHeliosGCLearn` | Passive GC-derived coldness reinforcement is disabled. |

Segment count is `numLogSegments` (run 4 / 8 / 12 for the "fewer segments"
ablation); region size is `regionShiftBit` (sweep 6/7/8/9 for R=64/128/256/512).

Segment count (K), geometric base, region size, RST capacity, and confidence
behaviour are inherited from the RADP configuration (`ftl/radp_metadata.hh`,
`numLogSegments`, `regionShiftBit`).

---

## 7. Diagnostics (built to answer the reviewers)

No per-write logging is emitted (unlike the RADP `[RADP_PREDICT]` line, which
spams stdout every write). Instead, `dumpHeliosStats()` runs once at
stat-collection time (`FTL::getStatValues` → `printFtlStats`) and prints an
aggregate `HELIOS STATS` block. A short `[HELIOS_SUMMARY]` also prints at
teardown as a fallback.

The `HELIOS STATS` block reports, mapped to the specific reviewer asks:

- **Prediction accuracy** — exact-segment %, within-±1-segment %, and mean
  absolute segment error, computed by comparing the segment each page was
  *placed* into against the lifetime segment it *actually* realised at its next
  overwrite (R3, R4 "fraction of writes assigned to the correct segment").
- **RST behaviour** — size, hits, misses, hit rate, evictions (R4).
- **Per-segment occupancy** — host writes, GC-in moves, resident blocks, valid
  pages per segment, plus the coldest-segment host-write share as an explicit
  "skew-collapse" check (R2a).
- **Wear imbalance** — per-block erase min / max / mean / stdev / CoV and
  max/min ratio, plus per-segment erase totals (R2c wear-leveling).
- **Metadata footprint** — the fixed RST budget alongside the *measured* live
  sizes of the per-LPN `writeIdx` and `gcCount` maps, in MB, so the real
  metadata cost can be reported honestly instead of only the 76 KB RST (R4's
  central objection). The measurement-only `predMap` is labelled as such.

Existing FTL stats (`segmentWrites`, `gcSegmentMoves`, `victimSegmentCounts`,
`migrationMatrix`) are populated for HELIOS exactly as for RADP, so the
source→target GC migration matrix is also available.

> **Note on the accuracy table's `predMap`:** scoring accuracy needs a per-LPN
> "what segment did we place this in" table (`prevPred_`). This is
> *instrumentation*, not part of the proposed device metadata — it exists only
> to produce the accuracy numbers and is reported separately so it is never
> conflated with HELIOS's real footprint.

---

## 8. Relationship to the ICCD reviewer feedback

| Reviewer concern | HELIOS response |
|---|---|
| "Method is just temperature-aware GC; no fundamental novelty" | Death-time (not lifetime) grouping via sequential epoch-fill is a distinct mechanism targeting co-invalidation directly. |
| Global-greedy GC interacts poorly with skewed multi-pool placement; wants per-pool wear/free-space analysis | Segment-aware cost-benefit victim selection with cold-pool protection + relief valve; per-segment erase counts + wear CoV emitted. |
| Read-contaminated / mis-defined rewrite-distance unit | Δ measured in host-write events via an internal write-only counter. |
| Report segment prediction accuracy, not just WA (R3, R4) | `dumpHeliosStats` emits exact / ±1 / mean-abs-error accuracy from placed-vs-realized segments. |
| RST hit / eviction rates (R4) | Additive RST hit/miss counters; hit rate + evictions reported. |
| Uncounted per-LPN metadata is 3 orders of magnitude over the 76 KB claim (R4) | Measured live sizes of the per-LPN maps reported in MB alongside the fixed RST budget. |
| Skew-collapse to the coldest pool on long-lived-skewed traces (R2a) | Per-segment occupancy table + explicit coldest-segment write-share metric. |
| Missing ablations / why this predictor (R2d, R4) | `enableHeliosDeathTime` / `enableHeliosSegAwareGC` / `enableHeliosGCLearn` knobs isolate each mechanism; `numLogSegments` and `regionShiftBit` sweeps for segment-count and region-size sensitivity. |

---

## 9. Design choices and future work

**v1 (implemented).** Death-time cohesion is realised by **sequential block
fill** — the physical block size *is* the epoch. This is simple, bounded, and
composes with the existing pools without new physical-allocation machinery.

**Future variants (not implemented):**

- **Explicit death-time bins with time-budgeted sealing** — seal a segment's
  open block after a per-segment write budget (scaled by the segment's lifetime),
  so hot segments seal faster than one full block and cold segments can span a
  controlled window. Tighter control of death-time spread than block-size epochs.
- **Adaptive quantile segment boundaries** — replace fixed geometric base-4
  boundaries with data-driven equal-frequency bins from the global histogram, so
  segments carry similar write volume on skewed workloads.
- **GC-survival cold escalation** — push a page one or more segments colder at
  migration time based on its GC survival count, instead of routing by the
  region's dominant segment alone.
- **Low-confidence probation segment** — route uncertain writes to a dedicated
  pool and re-sort them on their first GC pass.
