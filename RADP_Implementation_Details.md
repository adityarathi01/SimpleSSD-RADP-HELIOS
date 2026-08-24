# Region-Aware Destination Prediction (RADP)
## Complete End-to-End Implementation Details

---

## 1. Motivation and Core Concept

Modern SSDs using fixed hot/cold data separation suffer from **Write Amplification (WA)** because data temperature is not static — cold data gets co-located with hot data over time, forcing the GC to repeatedly move cold pages. Existing FTL predictors either:
- Track individual LPNs (too much memory), or
- Use coarse rules like "last segment if GC moved it" (too inaccurate).

**RADP** takes a middle ground: it groups LPNs into **Regions** (contiguous logical page ranges), learns the write-frequency behavior of each Region through self-supervised online learning, and predicts the exact **Destination Segment Block** for every incoming host write. Segment 0 holds the hottest (frequently rewritten) pages; Segment K−1 holds the coldest (write-once) pages.

The key insight is that **spatial locality applies to write temperatures**: pages from the same logical region (e.g., a single file or data structure) almost always share the same access pattern. This means per-region tracking is both sufficient and memory-efficient.

---

## 2. Terminology

| Term | Definition |
|---|---|
| **LPN** | Logical Page Number — the host-visible address of a page |
| **Region** | Group of $2^{regionShiftBit}$ consecutive LPNs (default: $2^7 = 128$ LPNs/region) |
| **Region ID** | `LPN >> regionShiftBit` — the integer index of the region |
| **Segment** | A dedicated pool of physical NAND blocks for one temperature tier |
| **K** | Total number of segments (configured at runtime via `numLogSegments`, default 12) |
| **Write Distance (Δ)** | Number of host write events between two successive writes to the same LPN |
| **RST** | Region Segment Table — the bounded, LRU-managed metadata cache |
| **Histogram** | Per-region array of $K$ counters tracking how often writes to this region belonged to each segment |
| **Dominant Segment** | The argmax of the histogram — the single predicted segment for all pages in this region |
| **Confidence** | Integer stability counter governing how confidently the predictor trusts the dominant segment |
| **GC Displacement** | Number of times the GC has physically moved a page without a host overwrite — a proxy for coldness |

---

## 3. System Configuration Constants

These constants are defined in `ftl/radp_metadata.hh`:

| Constant | Value | Description |
|---|---|---|
| `RADP_NUM_SEGMENTS` | 12 | Number of lifetime segments K (compile-time array size) |
| `RADP_GEO_BASE` | 4 | Geometric base B for segment boundary computation |
| `RADP_RST_CAPACITY` | 2,048 | Maximum RST entries (hard LRU capacity limit) |
| `RADP_GC_THRESHOLD` | 2 | GC displacements before a page is declared Cold |
| `RADP_CONFIDENCE_RESET` | 0 | Confidence value assigned immediately after a mode switch |
| `RADP_LOW_CONFIDENCE_THRESHOLD` | 2 | Below this value, predictor recomputes argmax instead of trusting dominant_segment |
| `RADP_CONFIDENCE_MAX` | 64 | Upper cap for the confidence counter |

---

## 4. Segment Boundary Definition

RADP maps write distances to segments using a **geometric scale** with base $B = 4$. The boundary of segment $s$ is:

$$\text{boundary}(s) = B^{s+1} = 4^{s+1}$$

Concretely for K=12:

| Segment | Write Distance Range | Interpretation |
|---|---|---|
| 0 | Δ ≤ 4 | Ultra-hot: rewritten after every 4 host writes |
| 1 | 4 < Δ ≤ 16 | Hot |
| 2 | 16 < Δ ≤ 64 | Warm-hot |
| 3 | 64 < Δ ≤ 256 | Warm |
| 4 | 256 < Δ ≤ 1,024 | Warm-cool |
| 5 | 1,024 < Δ ≤ 4,096 | Cool |
| 6 | 4,096 < Δ ≤ 16,384 | Cool-cold |
| 7 | 16,384 < Δ ≤ 65,536 | Cold |
| 8 | 65,536 < Δ ≤ 262,144 | Cold |
| 9 | 262,144 < Δ ≤ 1,048,576 | Very cold |
| 10 | 1M < Δ ≤ 4M | Near write-once |
| 11 | Δ > 4M or first write | **Write-once / coldest** |

The label for a write is computed by `MapDistanceToSegment(delta)`, which iterates through the boundaries and returns the first matching segment.

---

## 5. Per-Region Metadata: The `RadpRegionEntry` Structure

This is the data stored for every active region inside the RST.

```
struct RadpRegionEntry {
    uint32_t region_id;                       // 4 bytes
    uint8_t  dominant_segment;                // 1 byte  — predicted segment (argmax)
    int8_t   confidence;                      // 1 byte  — stability counter (-128 to +64)
    uint16_t histogram[RADP_NUM_SEGMENTS];    // 24 bytes — 12 x 2-byte counters
    uint64_t last_access;                     // 8 bytes  — myIoCount at last touch (LRU key)
};
```

**Total per-entry memory**: 4 + 1 + 1 + 24 + 8 = **38 bytes** (hardware estimate; excludes software LRU list pointer overhead).

### 5.1 The Histogram
The histogram `uint16_t histogram[12]` is the core learning structure. Each slot `histogram[s]` counts how many times a write in this region produced a label of segment `s`.

- `histogram[0]` = number of hot writes observed (small Δ)
- `histogram[11]` = number of cold or write-once observations (large Δ)
- The histogram is **decay-halved** when its total exceeds 1,024 to prevent stale history from dominating.

### 5.2 The `dominant_segment` Field
This is the **current prediction** for the region. It is the precomputed argmax of the histogram. It is NOT recomputed on every access — it is updated lazily via the confidence mechanism to avoid unnecessary computation on the critical write path.

### 5.3 The Confidence Counter (Detailed)
The confidence counter is a **signed integer** (`int8_t`) that acts as a **hysteresis filter** to prevent the predictor from oscillating when noise is present.

**Range**: The counter is bounded to `[0, RADP_CONFIDENCE_MAX=64]` on the positive side. It can go negative (down to −1 before triggering a switch).

**How it changes**:
- When a new label **agrees** with `dominant_segment`: `confidence++` (capped at 64)
- When a new label **disagrees** with `dominant_segment`: `confidence--`
- When `confidence < 0` (i.e., goes to −1): the `dominant_segment` switches to the new argmax and `confidence` is reset to `RADP_CONFIDENCE_RESET = 0`

**Concrete example**:

Suppose a region currently has `dominant_segment = 3` and `confidence = 2`. This means:
- The region has received 2 more reinforcing observations for Segment 3 than contradicting ones since the last switch.
- The predictor will continue predicting Segment 3.
- If 3 more contradicting writes arrive (confidence goes 2 → 1 → 0 → −1), the dominant segment will switch to the new argmax.
- If 62 more agreeing writes arrive, confidence will reach 64 (the cap) and the prediction is rock-solid.

**Why `RADP_LOW_CONFIDENCE_THRESHOLD = 2`**:
When confidence is below 2 (values 0 or 1), the region is considered **unstable**. On the prediction path, instead of trusting `dominant_segment`, the predictor recomputes `argmax(histogram)` directly. This catches the situation where the `dominant_segment` field might be slightly out of date even though the histogram already reflects a newer truth.

**Why this matters**: Without hysteresis, a single stray write would flip the entire region's prediction, causing the FTL to immediately mis-route the next write. With confidence = 64 maximum, even a burst of 64 contradicting writes can't switch the prediction instantaneously — the model needs sustained, consistent evidence to change its mind.

---

## 6. The Region Segment Table (RST): LRU Cache Management

The RST is implemented as a hash map + doubly-linked LRU list:

```
std::unordered_map<uint32_t, LRUEntry<RadpRegionEntry>> rst_;
std::list<uint32_t> lruList_;   // Front = MRU (most recently used)
```

### 6.1 LRU Hit (Region is in RST)
1. The region's list node is moved to `lruList_.front()` (MRU position).
2. `last_access` is updated to `myIoCount`.
3. The `RadpRegionEntry` is returned for prediction/update.

### 6.2 LRU Miss (Region is NOT in RST)
1. If `rst_.size() >= 2048`, the **LRU entry** (at `lruList_.back()`) is evicted. `evictionCount_++`.
2. A new entry is inserted at the front of the LRU list.
3. The new entry is initialized with `dominant_segment = K−1` (coldest) and `confidence = 0`.

### 6.3 `touchRegion(regionID)` — Internal Helper
Every RST access goes through `touchRegion`. This single function handles both hit and miss paths, including:
- LRU promotion on hit
- Eviction on miss when at capacity
- Initialization of a new entry
- Global Consensus initialization for new entries

---

## 7. The Active Learning Pipeline (Host Writes)

When the host issues a write to `LPN`, the FTL performs these operations in order:

### Step 1: Region Identification
```
regionID = LPN >> regionShiftBit
```
For `regionShiftBit = 7`, every 128 consecutive LPNs form one region.

### Step 2: Segment Prediction — `PredictSegment(LPN)`
Called by the FTL **before** physical allocation to determine which segment block to write to.

```
entry = touchRegion(regionID)       // LRU lookup or insert

if entry.confidence >= 2:
    return entry.dominant_segment   // Fast path: trust the model
else:
    return argmax(entry.histogram)  // Slow path: recompute from data
```

If the region is brand new (histogram all zeros), the default `dominant_segment` (initialized to either K−1 or `globalDominantSegment_` if Global Consensus is enabled) is returned.

### Step 3: Physical Write
The FTL allocates a physical page from the block pool dedicated to the predicted segment and writes the data.

### Step 4: Overwrite Detection and Label Generation — `UpdateRegion`
Called **only if** the write is an overwrite (the old valid version of this LPN is being invalidated).

The FTL computes the write distance: `Δ = myIoCount − lastWriteSeq[LPN]`

Then calls `UpdateRegion(regionID, MapDistanceToSegment(Δ))`:

```
entry = touchRegion(regionID)

// Histogram Decay
total = sum(entry.histogram)
if total >= 1024:
    entry.histogram[] >>= 1    // Divide all bins by 2

// Increment label
entry.histogram[label]++

// Recompute argmax
new_mode = argmax(entry.histogram)

// Update confidence
if new_mode == entry.dominant_segment:
    entry.confidence = min(confidence + 1, 64)   // Reinforce
else:
    entry.confidence--                            // Contradict

// Mode switch with hysteresis
if entry.confidence < 0:
    entry.dominant_segment = new_mode
    entry.confidence = 0                         // Reset on switch
```

---

## 8. Passive GC-Aware Learning

The core limitation of write-distance learning is that **write-once pages generate no overwrite signal**. A page written once and never touched again will always appear as an RST miss, and will be placed in the default segment (often too warm) until the GC is forced to move it. This causes unnecessary GC pressure.

RADP solves this with **Passive GC-Aware Learning**, which extracts a "free coldness label" from the physical data movement performed by the GC.

### 8.1 Displacement Counter: `lpnGcCount_[LPN]`
An auxiliary hash map counts how many times the GC has physically relocated each LPN.

```
std::unordered_map<uint64_t, uint32_t> lpnGcCount_;
```

Every time the GC prepares to migrate a valid page, it calls `NotifyGCMove(LPN)`.

### 8.2 `NotifyGCMove(LPN)` — Passive Update Logic

```
lpnGcCount_[LPN]++
count = lpnGcCount_[LPN]

if count >= RADP_GC_THRESHOLD (= 2):
    regionID = LPN >> regionShiftBit
    coldLabel = K - 1

    // PASSIVE UPDATE RULE:
    if regionID is in RST:
        rst[regionID].histogram[coldLabel]++
        new_mode = argmax(histogram)
        if new_mode != dominant_segment:
            dominant_segment = new_mode
            confidence = RADP_CONFIDENCE_RESET
    // If NOT in RST: do NOTHING — no insert, no eviction
```

**The "Passive" design principle**: `NotifyGCMove` never inserts a new entry into the RST. It only updates the histogram if the region is already tracked. This prevents the GC from "flooding" the limited 2,048-entry table with cold background regions and displacing the active host-write regions.

This is the critical correctness property: **GC learning never causes RST evictions**. Only host writes manage the RST occupancy.

### 8.3 `PeekSegment(LPN)` — Read-Only GC Routing

When the GC physically writes a migrated page, it must choose a destination segment block. Unlike host writes, which call `PredictSegment` (which modifies the RST via `touchRegion`), the GC calls `PeekSegment` — a purely read-only lookup.

```
uint32_t PeekSegment(LPN):
    regionID = LPN >> regionShiftBit
    if regionID in RST:
        return rst[regionID].dominant_segment   // RST hit, no LRU update
    return K - 1                                // Default cold, NO INSERT
```

`PeekSegment` guarantees:
- **No RST insertion** on a miss
- **No LRU list modification** on a hit (no "disturbance" of the host-write LRU order)
- **No eviction** under any circumstance

### 8.4 GC Threshold Semantics

`RADP_GC_THRESHOLD = 2` means: a page must be relocated by the GC **at least twice** before RADP declares it Cold. One GC move could be coincidental (a nearly-full block was cleaned for other reasons). Two moves means the page has definitively survived multiple GC passes without the host overwriting it — it is cold by definition.

---

## 9. Global Consensus (Dynamic Default Segment)

When a region enters the RST for the first time (cold start), there is no history to guide the initial prediction. Using a static default (e.g., Segment 11) is wrong for hot workloads; using Segment 0 is wrong for cold workloads.

RADP tracks a **global workload-level histogram** (`globalHistogram_[K]`) that aggregates all labels seen across all regions. The dominant segment of this global histogram — `globalDominantSegment_` — represents the "average temperature" of the current workload.

New regions initialize their `dominant_segment` to `globalDominantSegment_` instead of a fixed value. As more writes arrive and the global histogram stabilizes, new regions start with a more accurate prior than a fixed cold default.

---

## 10. Metadata and Memory Overhead

### 10.1 RST — Fixed Overhead

| Field | Size per Entry |
|---|---|
| `region_id` (uint32_t) | 4 bytes |
| `dominant_segment` (uint8_t) | 1 byte |
| `confidence` (int8_t) | 1 byte |
| `histogram[12]` (uint16_t[12]) | 24 bytes |
| `last_access` (uint64_t) | 8 bytes |
| **Total per entry** | **38 bytes** |
| **RST Total (2,048 entries × 38B)** | **~76 KB** |

> **Hardware Note**: In a real SSD controller, the LRU list pointer overhead (16 bytes/entry in software) is replaced by a pseudo-LRU counter (~4 bits/entry), reducing the per-entry cost to ~33 bytes. Total hardware RST ≈ **66 KB**.

### 10.2 GC Displacement Counter — Per-LPN Overhead

`lpnGcCount_[LPN]` stores one `uint32_t` per unique LPN that the GC has moved. In steady state, this is proportional to the number of cold LPNs that have been relocated at least once. This is bounded by the number of valid physical pages on the SSD.

For a 512 GB SSD with 4 KB pages: 128M pages × 4 bytes = **512 MB worst case** (if implemented naively as a dense array). In practice, a sparse hash map is used and only a fraction of all LPNs are GC-moved in any given simulation window.

For a hardware implementation, this counter could be stored as a 2-bit saturating counter (counts 0, 1, 2+) per physical page, consuming only **32 MB** for a 128M-page drive.

### 10.3 Global Histogram — Fixed

`globalHistogram_[12]` is 12 × 4 bytes = **48 bytes** (negligible).

### 10.4 Critical Path Compute Cost

| Operation | Compute Cost |
|---|---|
| `PredictSegment` | O(1): bit shift + hash lookup + single array read |
| `PeekSegment` | O(1): bit shift + hash lookup |
| `MapDistanceToSegment` | O(K) = O(12): 12-iteration integer loop |
| `UpdateRegion` (histogram update) | O(K) = O(12): 12-element scan for argmax |
| `NotifyGCMove` | O(1): counter increment + optional O(K) argmax |

There are **no floating-point operations** and **no neural network inference** on any critical path. All operations are integer arithmetic and array indexing.

---

## 11. End-to-End Data Flow Summary

```
HOST WRITE (LPN)
│
├── 1. Region Identification
│       regionID = LPN >> 7
│
├── 2. PredictSegment(LPN)
│       ├─ [RST Hit, confidence ≥ 2]  → return dominant_segment
│       ├─ [RST Hit, confidence < 2]  → return argmax(histogram)
│       └─ [RST Miss]                 → insert new entry, return default segment
│
├── 3. FTL allocates page from Segment block
│
└── 4. UpdateRegion(regionID, MapDistanceToSegment(Δ))  [only on overwrite]
        ├─ Decay histogram if total ≥ 1024
        ├─ Increment histogram[label]
        ├─ new_mode = argmax(histogram)
        ├─ [new_mode == dominant_segment] → confidence++
        ├─ [new_mode != dominant_segment] → confidence--
        └─ [confidence < 0]             → switch dominant_segment, reset confidence = 0

GC MIGRATION (LPN)
│
├── 1. PeekSegment(LPN)  [read-only routing, no RST modification]
│       ├─ [RST Hit] → return dominant_segment
│       └─ [RST Miss] → return K-1 (cold default)
│
├── 2. FTL allocates GC page from Segment block
│
└── 3. NotifyGCMove(LPN)  [only if enableRADPGCAware = true]
        ├─ lpnGcCount_[LPN]++
        └─ [count ≥ 2 AND region in RST] → histogram[K-1]++, recompute dominant_segment
```

---

## 12. Key Design Decisions

| Decision | Rationale |
|---|---|
| Region-level tracking (not LPN-level) | Reduces metadata by 128× while exploiting spatial locality of access patterns |
| Geometric segment boundaries (base 4) | Matches the exponential distribution of real-world write distances |
| Confidence hysteresis before switching | Prevents oscillation on noisy or transitioning workloads |
| Histogram decay at 1,024 total counts | Ensures the model adapts to long-term workload phase changes |
| Passive GC feedback (no RST insert on GC miss) | Prevents GC background activity from displacing host-write regions and causing RST churn |
| `PeekSegment` for GC routing | Ensures GC physical writes never pollute the LRU order or insert into the RST |
| 2,048-entry RST (LRU) | Sub-100 KB footprint — implementable in on-chip SRAM of a real SSD controller |
