/*
 * RADP (Region-Aware Destination Prediction) — Predictor Implementation
 *
 * Implements the complete self-supervised learning pipeline described in
 * the RADP methodology:
 *
 *   Host Write
 *    → Region Identification        (LPN >> regionShiftBit)
 *    → Segment Prediction           (dominant_segment / argmax fallback)
 *    → Segment-Aware Allocation     (caller uses returned segment)
 *    → Overwrite Detection          (caller computes Δ, calls UpdateRegion)
 *    → Lifetime Label Generation    (MapDistanceToSegment)
 *    → Region Model Update          (histogram + confidence counter)
 *
 * Globals consumed (declared in icl/global_point.hh):
 *   extern uint64_t  myIoCount;       — global write counter (LRU stamp)
 *   extern uint32_t  numLogSegments;  — runtime K (number of segments)
 *   extern int       regionShiftBit;  — log2(region size) for LPN→region
 *
 * No existing files are modified by this translation unit.
 */

#include "ftl/radp_predictor.hh"
#include "icl/global_point.hh"  // myIoCount, numLogSegments, regionShiftBit

#include <algorithm>   // std::min
#include <cmath>       // std::pow (used only in documentation; integer loop used)
#include <stdexcept>

namespace SimpleSSD {
namespace FTL {

// =========================================================================
// Constructor
// =========================================================================

RADPPredictor::RADPPredictor()
    : evictionCount_(0), erstHitCount_(0), rstHitCount_(0), rstMissCount_(0),
      globalDominantSegment_(RADP_NUM_SEGMENTS - 1) {
    std::memset(globalHistogram_, 0, sizeof(globalHistogram_));
}

// =========================================================================
// Statistics
// =========================================================================

uint32_t RADPPredictor::RSTSize() const {
    return static_cast<uint32_t>(rst_.size());
}

uint32_t RADPPredictor::ERSTSize() const {
    return static_cast<uint32_t>(erst_.size());
}

// =========================================================================
// numSegments() — returns effective K at runtime
// =========================================================================

uint32_t RADPPredictor::numSegments() const {
    // numLogSegments is the runtime-configurable K set by the simulator
    // (e.g. 12 segments for geometric base-4 segmentation).
    // Fall back to compile-time constant if the global is uninitialised (0).
    if (numLogSegments > 0 && numLogSegments <= RADP_NUM_SEGMENTS) {
        return numLogSegments;
    }
    return RADP_NUM_SEGMENTS;
}

// =========================================================================
// MapDistanceToSegment — geometric segmentation (Section 3 & 9)
// =========================================================================

uint32_t RADPPredictor::MapDistanceToSegment(uint64_t delta) const {
    // Δ = ∞ (write-once sentinel) → coldest segment
    if (delta == static_cast<uint64_t>(-1)) {
        return numSegments() - 1;
    }

    // for s = 0 .. K-2:
    //     boundary = B^(s+1)
    //     if Δ ≤ boundary: return s
    // return K-1   (write-once / coldest)
    const uint32_t K = numSegments();
    uint64_t boundary = RADP_GEO_BASE;  // B^1
    for (uint32_t s = 0; s < K - 1; ++s) {
        if (delta <= boundary) {
            return s;
        }
        // Prevent overflow: if boundary is already very large just stop
        if (boundary > (static_cast<uint64_t>(1) << 62)) {
            return K - 1;
        }
        boundary *= RADP_GEO_BASE;  // B^(s+2)
    }
    return K - 1;
}

// =========================================================================
// touchRegion — LRU RST lookup/insert (internal helper)
// =========================================================================

RadpRegionEntry &RADPPredictor::touchRegion(uint32_t region) {
    auto it = rst_.find(region);

    if (it != rst_.end()) {
        // Cache hit: move this region to MRU position
        lruList_.erase(it->second.lruIter);
        lruList_.push_front(region);
        it->second.lruIter = lruList_.begin();
        it->second.data.last_access = myIoCount;
        return it->second.data;
    }

    // Cache miss: Check ERST for a lightweight summary (if enabled)
    RadpRegionSummary summary;
    bool hadSummary = false;
    if (::enableRADPERST) {
        auto erst_it = erst_.find(region);
        if (erst_it != erst_.end()) {
            summary = erst_it->second.data;
            hadSummary = true;
            
            // Remove from ERST (it will now be in RST)
            erstLruList_.erase(erst_it->second.lruIter);
            erst_.erase(erst_it);
            ++erstHitCount_;
        }
    }

    // Evict LRU from RST if at capacity (unless Infinite RST is enabled)
    if (!::enableRADPInfiniteRST && rst_.size() >= RADP_RST_CAPACITY) {
        uint32_t lruRegion = lruList_.back();
        lruList_.pop_back();
        
        // Before erasing, store a summary in ERST (if enabled)
        if (::enableRADPERST) {
            auto &evicting = rst_[lruRegion];
            RadpRegionSummary ev_summary = { evicting.data.dominant_segment, evicting.data.confidence };
            
            // Evict from ERST if it's full
            if (erst_.size() >= RADP_ERST_CAPACITY) {
                uint32_t erstLruRegion = erstLruList_.back();
                erstLruList_.pop_back();
                erst_.erase(erstLruRegion);
            }
            
            erstLruList_.push_front(lruRegion);
            erst_[lruRegion] = { ev_summary, erstLruList_.begin() };
        }

        rst_.erase(lruRegion);
        ++evictionCount_;
    }

    // Insert new entry at MRU (front) of LRU list
    lruList_.push_front(region);
    auto &entry = rst_[region];
    
    if (hadSummary) {
        // Bootstrap from ERST
        entry.data = RadpRegionEntry(region, myIoCount);
        entry.data.dominant_segment = summary.dominant_segment;
        entry.data.confidence       = summary.confidence;
        // Optionally seed histogram
        entry.data.histogram[summary.dominant_segment] = 1;
    } else {
        // Brand new region
        entry.data = RadpRegionEntry(region, myIoCount);
        
        // If Global Consensus is enabled, use the workload-level mode as the initial guess
        if (::enableRADPGlobalConsensus) {
            entry.data.dominant_segment = globalDominantSegment_;
        }
    }
    
    entry.lruIter = lruList_.begin();

    return entry.data;
}

// =========================================================================
// PredictSegment — Section 5: Segment Prediction
// =========================================================================

uint32_t RADPPredictor::PredictSegment(uint64_t lpn) {
    // Step 1: Identify region
    // Uses regionShiftBit from global_point.hh (same as RegionMLManager)
    const uint32_t region = static_cast<uint32_t>(
        lpn >> static_cast<uint32_t>(regionShiftBit));

    // RST hit/miss accounting (measured before touchRegion may insert).
    if (rst_.find(region) != rst_.end()) {
        ++rstHitCount_;
    } else {
        ++rstMissCount_;
    }

    // Step 2: Lookup (or create) region entry and refresh LRU stamp
    RadpRegionEntry &entry = touchRegion(region);

    // Step 3: Predict segment
    //   If confidence is sufficiently high → trust dominant_segment
    //   Otherwise → recompute from histogram (argmax)
    if (entry.confidence >= RADP_LOW_CONFIDENCE_THRESHOLD) {
        return entry.dominant_segment;
    }

    // Low confidence path: argmax over histogram
    // But IF the histogram is still empty (new region), return the default
    const uint32_t K = numSegments();
    bool hasData = false;
    for (uint32_t s = 0; s < K; ++s) {
        if (entry.histogram[s] > 0) {
            hasData = true;
            break;
        }
    }

    if (!hasData) {
        return entry.dominant_segment;
    }

    return entry.argmaxSegment(K);
}

// =========================================================================
// UpdateRegion — Section 10: Online Learning Update
// =========================================================================

void RADPPredictor::UpdateRegion(uint32_t region, uint32_t label) {
    // Guard against out-of-range label (defensive)
    const uint32_t K = numSegments();
    if (label >= K) {
        label = K - 1;
    }

    // Look up entry (touchRegion also refreshes LRU stamp)
    RadpRegionEntry &entry = touchRegion(region);

    // Step 2: Update histogram with Decay
    // If the histogram becomes too heavy, scale it down to prioritize recent history
    uint32_t total = 0;
    for (uint32_t s = 0; s < K; ++s) {
        total += entry.histogram[s];
    }
    if (total >= 1024) { // Decay threshold
        for (uint32_t s = 0; s < K; ++s) {
            entry.histogram[s] >>= 1; // Divide by 2
        }
    }

    // Increment current label
    if (entry.histogram[label] < 0xFFFFu) {
        entry.histogram[label]++;
    }

    // Global Consensus: Update workload-level mode (Dynamic Default)
    if (::enableRADPGlobalConsensus) {
        if (globalHistogram_[label] < 0xFFFFFFFFu) {
            globalHistogram_[label]++;
        }
        // If this segment is now more common than the current global default, switch
        if (globalHistogram_[label] > globalHistogram_[globalDominantSegment_]) {
            globalDominantSegment_ = static_cast<uint8_t>(label);
        }
    }

    // Step 3: Compute new dominant segment (argmax)
    const uint8_t new_mode = entry.argmaxSegment(K);

    // Step 4: Update confidence counter
    if (new_mode == entry.dominant_segment) {
        // Observation reinforces the current prediction — increase confidence
        if (entry.confidence < RADP_CONFIDENCE_MAX) {
            entry.confidence++;
        }
    } else {
        // Observation contradicts current prediction — decrease confidence
        entry.confidence--;
    }

    // Step 5: Mode switch with hysteresis
    // Switch only when confidence becomes strictly negative to prevent
    // oscillation on noisy regions.
    if (entry.confidence < 0) {
        entry.dominant_segment = new_mode;
        entry.confidence       = RADP_CONFIDENCE_RESET;
    }
}

// =========================================================================
// NotifyGCMove — GC-Aware Coldness Detection
// =========================================================================

void RADPPredictor::NotifyGCMove(uint64_t lpn) {
    if (!::enableRADP || !::enableRADPGCAware) return;

    // Increment GC move count for this LPN
    uint32_t count = ++lpnGcCount_[lpn];

    // If a page moves multiple times (e.g. 2+), it is definitely COLD (Seg 11)
    if (count >= RADP_GC_THRESHOLD) {
        const uint32_t region = static_cast<uint32_t>(
            lpn >> static_cast<uint32_t>(regionShiftBit));
        const uint32_t coldLabel = numSegments() - 1;

        // PASSIVE UPDATE: Only update if the region is already in the RST.
        // This prevents GC from inserting new entries and causing RST churn.
        auto it = rst_.find(region);
        if (it != rst_.end()) {
            // Region is already tracked — reinforce its cold label
            uint32_t K = numSegments();
            if (it->second.data.histogram[coldLabel] < 0xFFFFu) {
                it->second.data.histogram[coldLabel]++;
            }
            // Recompute dominant segment inline (avoid touchRegion)
            const uint8_t new_mode = it->second.data.argmaxSegment(K);
            if (new_mode != it->second.data.dominant_segment) {
                it->second.data.dominant_segment = new_mode;
                it->second.data.confidence = RADP_CONFIDENCE_RESET;
            }
        }
        // If NOT in RST, we do nothing — no insert, no eviction.
    }
}

// =========================================================================
// PeekSegment — Read-Only RST Lookup (for GC routing)
// =========================================================================

uint32_t RADPPredictor::PeekSegment(uint64_t lpn) const {
    const uint32_t region = static_cast<uint32_t>(
        lpn >> static_cast<uint32_t>(regionShiftBit));
    
    auto it = rst_.find(region);
    if (it != rst_.end()) {
        // RST hit: return the stored prediction — NO LRU update
        return it->second.data.dominant_segment;
    }
    
    // RST miss: return cold default — NO INSERT, NO EVICT
    return numSegments() - 1;
}

// =========================================================================
// NotifyEndOfTrace — Section 11: Write-Once Page Handling
// =========================================================================

void RADPPredictor::NotifyEndOfTrace(
    const std::unordered_map<uint64_t, uint64_t> &liveWriteIdx) {
    // For every LPN that was never overwritten during the trace,
    // label it as the coldest segment (K-1) and perform a final
    // region model update so the RST reflects write-once pages.
    //
    // liveWriteIdx maps: LPN → myIoCount at last write
    // If an LPN is still present here at end of trace, it was never
    // overwritten → treat as Δ = ∞ → label = K-1.

    const uint32_t coldLabel = numSegments() - 1;

    for (const auto &kv : liveWriteIdx) {
        const uint64_t lpn    = kv.first;
        const uint32_t region = static_cast<uint32_t>(
            lpn >> static_cast<uint32_t>(regionShiftBit));

        UpdateRegion(region, coldLabel);
    }
}

// =========================================================================
// ReinforceColdPassive — HELIOS reuse hook (passive, no insert/evict)
// =========================================================================

void RADPPredictor::ReinforceColdPassive(uint32_t region) {
    const uint32_t K = numSegments();
    const uint32_t coldLabel = K - 1;

    // PASSIVE: only update if the region is already tracked in the RST.
    auto it = rst_.find(region);
    if (it == rst_.end()) {
        return;  // no insert, no eviction
    }

    if (it->second.data.histogram[coldLabel] < 0xFFFFu) {
        it->second.data.histogram[coldLabel]++;
    }

    const uint8_t new_mode = it->second.data.argmaxSegment(K);
    if (new_mode != it->second.data.dominant_segment) {
        it->second.data.dominant_segment = new_mode;
        it->second.data.confidence = RADP_CONFIDENCE_RESET;
    }
}

}  // namespace FTL
}  // namespace SimpleSSD
