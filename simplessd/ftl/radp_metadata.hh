/*
 * RADP (Region-Aware Destination Prediction) — Metadata Structures
 *
 * Defines the Region Segment Table (RST) entry and all compile-time
 * constants used by the RADP predictor.
 *
 * No existing files are modified. This is a standalone header.
 */

#ifndef __FTL_RADP_METADATA_HH__
#define __FTL_RADP_METADATA_HH__

#include <cstdint>
#include <cstring>

namespace SimpleSSD {
namespace FTL {

// -----------------------------------------------------------------------
// Constants
// -----------------------------------------------------------------------

// Number of lifetime segments (K). Must match numLogSegments at runtime.
// Used as the compile-time array size for histograms.
static constexpr uint32_t RADP_NUM_SEGMENTS = 12;

// Geometric base for segment boundary computation (B = 4).
// Boundary of segment s  =  B^(s+1)  (write-count units).
static constexpr uint64_t RADP_GEO_BASE = 4;

// Maximum number of region entries kept in the RST (LRU eviction).
// Memory ≈ 2048 × ~32 bytes ≈ 64 KB.
static constexpr uint32_t RADP_RST_CAPACITY = 2048;

// Capacity for the lightweight Evicted Region Summary Table (ERST).
// Summaries are 2 bytes, so 32,768 entries ≈ 64 KB.
static constexpr uint32_t RADP_ERST_CAPACITY = 32768;

// Number of GC moves after which a page is considered definitely Cold (Seg 11).
static constexpr uint32_t RADP_GC_THRESHOLD = 2;

// Confidence value assigned after a mode switch.
static constexpr int8_t RADP_CONFIDENCE_RESET = 0;

// Minimum confidence to trust dominant_segment without recomputing argmax.
// Below this threshold the predictor falls back to argmax(histogram).
static constexpr int8_t RADP_LOW_CONFIDENCE_THRESHOLD = 2;

// Maximum value the confidence counter can reach (prevents overflow).
static constexpr int8_t RADP_CONFIDENCE_MAX = 64;

// -----------------------------------------------------------------------
// Data Structures
// -----------------------------------------------------------------------

/**
 * @brief Lightweight summary of an evicted region.
 * Stores only enough state to bootstrap a new RST entry if the region
 * becomes active again.
 */
struct RadpRegionSummary {
    uint8_t dominant_segment;
    int8_t confidence;
};

/**
 * @brief Per-region state stored in the RST.
 *
 * Memory layout (per entry):
 *   histogram : 12 × 2 bytes  = 24 bytes
 *   metadata  :               ~  8 bytes
 *   ──────────────────────────── 32 bytes  (approximate)
 */
struct RadpRegionEntry {
    // Logical region identifier  (= LPN >> regionShiftBit).
    uint32_t region_id;

    // Currently predicted lifetime segment for this region.
    // Updated lazily on confidence sign flip.
    uint8_t dominant_segment;

    // Stability counter.
    //   > 0  → dominant_segment is stable (matches recent labels)
    //   < 0  → mode switch pending
    //   = 0  → neutral / just reset
    int8_t confidence;

    // Per-segment write-event counts observed for this region.
    // Index 0 = hottest (Δ ≤ 4^1), index K-1 = coldest (write-once).
    uint16_t histogram[RADP_NUM_SEGMENTS];

    // myIoCount value at the last access — used for LRU eviction.
    uint64_t last_access;

    // ----------------------------------------------------------------
    // Constructor — initialise to cold segment, zero histogram
    // ----------------------------------------------------------------
    RadpRegionEntry()
        : region_id(0),
          dominant_segment(RADP_NUM_SEGMENTS - 1), // Default to Coldest
          confidence(RADP_CONFIDENCE_RESET),
          last_access(0) {
        std::memset(histogram, 0, sizeof(histogram));
    }

    explicit RadpRegionEntry(uint32_t rid, uint64_t access_tick)
        : region_id(rid),
          dominant_segment(RADP_NUM_SEGMENTS - 1),
          confidence(RADP_CONFIDENCE_RESET),
          last_access(access_tick) {
        std::memset(histogram, 0, sizeof(histogram));
    }

    // ----------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------

    /**
     * @brief Return the segment with the highest observation count.
     *        Tie-break: lower segment index wins (prefers hotter).
     */
    uint8_t argmaxSegment(uint32_t numSegments) const {
        uint8_t best = 0;
        uint16_t bestCount = histogram[0];
        for (uint32_t s = 1; s < numSegments && s < RADP_NUM_SEGMENTS; ++s) {
            if (histogram[s] > bestCount) {
                bestCount = histogram[s];
                best = static_cast<uint8_t>(s);
            }
        }
        return best;
    }
};

}  // namespace FTL
}  // namespace SimpleSSD

#endif  // __FTL_RADP_METADATA_HH__
