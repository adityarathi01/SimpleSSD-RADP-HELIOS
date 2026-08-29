/*
 * RADP (Region-Aware Destination Prediction) — Predictor Class Header
 *
 * RADPPredictor implements the full four-step RADP methodology:
 *   1. Region identification   (LPN >> regionShiftBit)
 *   2. Segment prediction      (dominant_segment / argmax fallback)
 *   3. Online learning update  (histogram + confidence counter)
 *   4. End-of-trace cold label (write-once pages → segment K-1)
 *
 * Designed as a drop-in component for PageMapping::writeInternal().
 * Uses the existing globals myIoCount, numLogSegments, regionShiftBit
 * from icl/global_point.hh — do NOT re-declare them here.
 *
 * No existing files are modified.
 */

#ifndef __FTL_RADP_PREDICTOR_HH__
#define __FTL_RADP_PREDICTOR_HH__

#include <cstdint>
#include <list>
#include <unordered_map>

#include "ftl/radp_metadata.hh"

namespace SimpleSSD {
namespace FTL {

class RADPPredictor {
 public:
  // ------------------------------------------------------------------
  // Construction / Destruction
  // ------------------------------------------------------------------
  RADPPredictor();
  ~RADPPredictor() = default;

  // ------------------------------------------------------------------
  // Core API — called from writeInternal()
  // ------------------------------------------------------------------

  /**
   * @brief Step 3: Predict segment for the given LPN.
   * @param lpn The logical page number of the incoming write.
   * @return Predicted lifetime segment (0 to K-1).
   */
  uint32_t PredictSegment(uint64_t lpn);

  /**
   * @brief Step 2: Update the region model after an overwrite label is generated.
   * @param region Identifies the region (LPN >> regionShiftBit).
   * @param label The actual lifetime segment observed (ground truth).
   */
  void UpdateRegion(uint32_t region, uint32_t label);

  /**
   * @brief Step 1: Map overwrite distance (Δ) to a lifetime segment label.
   * @param delta The number of total host writes since the last write to this LPN.
   * @return Lifetime segment label (0 to K-1).
   */
  uint32_t MapDistanceToSegment(uint64_t delta) const;

  /**
   * @brief API for Garbage Collection displacement check.
   *        Tracks how many times an LPN has been moved by GC.
   *        If it exceeds a threshold, the model learns that this is Segment 11.
   *
   * @param lpn The logical page number moved by GC.
   */
  void NotifyGCMove(uint64_t lpn);

  /**
   * @brief Read-only segment lookup for GC migration routing.
   *        Unlike PredictSegment, this NEVER inserts into the RST
   *        and NEVER evicts any entry. If the region is not in the
   *        RST, returns the default cold segment (K-1).
   *
   * @param lpn The logical page number being migrated by GC.
   * @return Segment to route this page to (0 to K-1).
   */
  uint32_t PeekSegment(uint64_t lpn) const;

  /**
   * unlabelled.  This improves learning for cold regions.
   *
   * @param liveWriteIdx  Map of LPN → myIoCount at last write
   *                      (i.e. the radpLastWriteIdx table in PageMapping).
   */
  void NotifyEndOfTrace(
      const std::unordered_map<uint64_t, uint64_t> &liveWriteIdx);

  /**
   * @brief Passive cold reinforcement for a region (HELIOS reuse hook).
   *
   *        Additive helper: reinforces the coldest label for @p region ONLY
   *        if the region is already resident in the RST — it never inserts a
   *        new entry and never evicts, exactly like NotifyGCMove's passive
   *        core, but decoupled from the RADP global knobs and the per-LPN GC
   *        counter (the caller owns thresholding). Does not change any
   *        existing RADP behaviour.
   *
   * @param region  Region ID (= LPN >> regionShiftBit).
   */
  void ReinforceColdPassive(uint32_t region);

  // ------------------------------------------------------------------
  // Statistics helpers
  // ------------------------------------------------------------------

  /** Total RST entries currently resident (≤ RADP_RST_CAPACITY). */
  uint32_t RSTSize() const;

  /** Total ERST summaries currently resident (≤ RADP_ERST_CAPACITY). */
  uint32_t ERSTSize() const;

  /** Number of times the RST LRU eviction was triggered. */
  uint64_t EvictionCount() const { return evictionCount_; }

  /** Number of times a returning region was bootstrapped from ERST. */
  uint64_t ERSTHitCount() const { return erstHitCount_; }

  /** PredictSegment calls where the region was resident in the RST. */
  uint64_t RSTHitCount() const { return rstHitCount_; }

  /** PredictSegment calls where the region was NOT resident (cold lookup). */
  uint64_t RSTMissCount() const { return rstMissCount_; }

 private:
  // ------------------------------------------------------------------
  // Internal types
  // ------------------------------------------------------------------

  // LRU list element — holds the region_id so we can find the map key
  // from the list tail without an extra reverse map.
  using LRUList = std::list<uint32_t>;          // front = MRU, back = LRU

  // Map from region_id to {RST entry, iterator into LRU list}
  struct RSTEntry {
    RadpRegionEntry       data;
    LRUList::iterator     lruIter;
  };

  using RSTMap = std::unordered_map<uint32_t, RSTEntry>;

  // ------------------------------------------------------------------
  // Internal state
  // ------------------------------------------------------------------

  RSTMap    rst_;        // Region Segment Table
  LRUList   lruList_;    // MRU → LRU ordering of region_ids

  // ------------------------------------------------------------------
  // Feature: Evicted Region Summary Table (ERST)
  // ------------------------------------------------------------------
  struct ERSTEntry {
    RadpRegionSummary    data;
    LRUList::iterator    lruIter;
  };
  using ERSTMap = std::unordered_map<uint32_t, ERSTEntry>;

  ERSTMap    erst_;        // Summary table for evicted regions
  LRUList   erstLruList_;  // LRU management for ERST

  // ------------------------------------------------------------------
  // Feature: GC-Aware Learning
  // ------------------------------------------------------------------
  std::unordered_map<uint64_t, uint32_t> lpnGcCount_; // Count of GC moves per LPN

  uint64_t  evictionCount_;  // Diagnostic counter
  uint64_t  erstHitCount_;   // Number of bootstraps from ERST
  uint64_t  rstHitCount_;    // PredictSegment RST-resident lookups
  uint64_t  rstMissCount_;   // PredictSegment RST-miss lookups

  // ------------------------------------------------------------------
  // Feature: Global Consensus (Workload-level Default)
  // ------------------------------------------------------------------
  uint32_t globalHistogram_[RADP_NUM_SEGMENTS]; // Sum of all observations
  uint8_t  globalDominantSegment_;               // Mode of globalHistogram_

  // ------------------------------------------------------------------
  // Internal helpers
  // ------------------------------------------------------------------

  /**
   * @brief Look up or insert a region entry, then move it to MRU.
   *        Evicts LRU entry if capacity is exceeded.
   *
   * @param region  Region ID.
   * @return        Reference to the RadpRegionEntry.
   */
  RadpRegionEntry &touchRegion(uint32_t region);

  /**
   * @brief Return the effective K (number of segments).
   *        Prefers numLogSegments global; falls back to RADP_NUM_SEGMENTS.
   */
  uint32_t numSegments() const;
};

}  // namespace FTL
}  // namespace SimpleSSD

#endif  // __FTL_RADP_PREDICTOR_HH__
