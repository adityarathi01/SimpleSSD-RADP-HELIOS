/*
 * HELIOS Manager — Header
 *
 * HeliosManager is the self-contained brain of the HELIOS methodology. It
 * OWNS its own RADPPredictor instance (HELIOS is "self-contained": flipping
 * the single ::enableHELIOS knob is enough — it does not require ::enableRADP).
 *
 * Responsibilities:
 *   - Lifetime prediction for host writes and GC migrations (via the owned
 *     RADPPredictor).
 *   - Write-only Δ tracking (rewrite distance measured in host WRITE events,
 *     not total I/O — see radpWriteSeq discussion in the .md).
 *   - Passive, GC-derived coldness reinforcement (bounded by a per-LPN GC
 *     move counter owned here).
 *   - Segment-aware cost-benefit victim scoring for garbage collection.
 *
 * The physical block plumbing (which NAND block a segment write lands in, and
 * the sequential "death-time" fill) lives in PageMapping::getHeliosSegmentBlock
 * because it needs PageMapping's private block pools. This class only makes
 * the policy decisions.
 *
 * No existing files are modified by this translation unit.
 */

#ifndef __FTL_HELIOS_MANAGER_HH__
#define __FTL_HELIOS_MANAGER_HH__

#include <cstdint>
#include <unordered_map>

#include "ftl/helios_metadata.hh"
#include "ftl/radp_predictor.hh"

namespace SimpleSSD {
namespace FTL {

class HeliosManager {
 public:
  HeliosManager();
  ~HeliosManager();

  // -------------------------------------------------------------------------
  // Placement
  // -------------------------------------------------------------------------

  /** Predicted lifetime segment for an incoming host write (0..K-1). */
  uint32_t predictSegment(uint64_t lpn);

  /** Read-only lifetime segment for a GC-migrated page (no RST churn). */
  uint32_t peekSegment(uint64_t lpn) const;

  // -------------------------------------------------------------------------
  // Online learning
  // -------------------------------------------------------------------------

  /**
   * @brief Update the model after a host write.
   *        Advances the write-only sequence counter and, on an overwrite,
   *        computes Δ (write distance), scores the prediction that was made
   *        for the now-dying version, and feeds the region model.
   * @param lpn            The written LPN.
   * @param hadOverwrite   True if this write invalidated a previous version.
   * @param predictedSeg   The segment this write was actually placed into
   *                       (from predictSegment) — used for accuracy scoring at
   *                       the NEXT overwrite of this LPN.
   */
  void onHostWrite(uint64_t lpn, bool hadOverwrite, uint32_t predictedSeg);

  /**
   * @brief Notify that the GC has physically relocated a valid page.
   *        After HELIOS_GC_COLD_THRESHOLD relocations, passively reinforces
   *        the coldest label for the page's region (no RST insertion).
   */
  void onGcMove(uint64_t lpn);

  // -------------------------------------------------------------------------
  // Segment-aware cost-benefit GC
  // -------------------------------------------------------------------------

  /**
   * @brief Victim desirability score for a full block. Higher = better victim.
   *
   * Base score is the classic cost-benefit ratio (1-u)*age / (2u), which
   * already favours low-valid, old blocks. On top of that, cold (long-lived)
   * segments are protected while free space is comfortable, and the
   * protection is relaxed as free space approaches the critical floor.
   *
   * @param validRaw      Raw valid page count of the block.
   * @param pagesInBlock  Pages per physical block.
   * @param age           tick - block.getLastAccessedTime()  (>= 1).
   * @param segment       Lifetime segment of the block (0 = hottest).
   * @param numSegments   Total number of segments K.
   * @param freeRatio     Current free-block ratio.
   */
  double victimScore(uint32_t validRaw, uint32_t pagesInBlock, double age,
                     uint32_t segment, uint32_t numSegments,
                     double freeRatio) const;

  // -------------------------------------------------------------------------
  // Statistics
  // -------------------------------------------------------------------------

  uint64_t hostWrites() const { return hostWrites_; }
  uint64_t overwrites() const { return overwrites_; }
  uint64_t gcMoves() const { return gcMoves_; }
  uint64_t coldReinforcements() const { return coldReinforcements_; }
  uint32_t rstSize() const { return radp_ ? radp_->RSTSize() : 0; }
  uint64_t rstEvictions() const { return radp_ ? radp_->EvictionCount() : 0; }
  uint64_t rstHits() const { return radp_ ? radp_->RSTHitCount() : 0; }
  uint64_t rstMisses() const { return radp_ ? radp_->RSTMissCount() : 0; }

  // Prediction quality (segment predicted at placement vs. realized lifetime
  // segment at the next overwrite).
  uint64_t predScored() const { return predTotal_; }
  uint64_t predExact() const { return predExact_; }
  uint64_t predWithin1() const { return predWithin1_; }
  double   predMeanAbsErr() const {
    return predTotal_ ? static_cast<double>(predAbsErrSum_) / predTotal_ : 0.0;
  }

  // Measurement-only per-LPN table sizes (report to be honest about metadata:
  // these tables — like the write-index and GC-count maps — scale with the
  // working set and are NOT part of the fixed RST budget).
  uint64_t writeIdxEntries() const { return lastWriteIdx_.size(); }
  uint64_t gcCountEntries() const { return gcMoveCount_.size(); }
  uint64_t predMapEntries() const { return prevPred_.size(); }

  RADPPredictor *predictor() { return radp_; }

 private:
  RADPPredictor *radp_;  // owned lifetime predictor

  // Write-only rewrite-distance state (Δ in host WRITE events, not total I/O).
  uint64_t writeSeq_;
  std::unordered_map<uint64_t, uint64_t> lastWriteIdx_;  // LPN -> writeSeq

  // Per-LPN GC relocation counter for passive cold learning.
  std::unordered_map<uint64_t, uint32_t> gcMoveCount_;

  // Measurement-only: segment each live LPN was last placed into, used to
  // score prediction accuracy at the next overwrite. Not device metadata.
  std::unordered_map<uint64_t, uint8_t> prevPred_;

  // Diagnostics.
  uint64_t hostWrites_;
  uint64_t overwrites_;
  uint64_t gcMoves_;
  uint64_t coldReinforcements_;

  // Prediction-accuracy accumulators.
  uint64_t predTotal_;
  uint64_t predExact_;
  uint64_t predWithin1_;
  uint64_t predAbsErrSum_;
};

}  // namespace FTL
}  // namespace SimpleSSD

#endif  // __FTL_HELIOS_MANAGER_HH__
