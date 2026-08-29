/*
 * HELIOS Manager — Implementation
 *
 * See helios_manager.hh and HELIOS_Implementation_Details.md for the design.
 *
 * Globals consumed (declared in icl/global_point.hh):
 *   extern int regionShiftBit;   — log2(region size) for LPN -> region
 *
 * No existing files are modified by this translation unit.
 */

#include "ftl/helios_manager.hh"

#include <cstdlib>  // std::abs

#include "icl/global_point.hh"  // regionShiftBit, enableHeliosGCLearn

namespace SimpleSSD {
namespace FTL {

HeliosManager::HeliosManager()
    : radp_(new RADPPredictor()),
      writeSeq_(0),
      hostWrites_(0),
      overwrites_(0),
      gcMoves_(0),
      coldReinforcements_(0),
      predTotal_(0),
      predExact_(0),
      predWithin1_(0),
      predAbsErrSum_(0) {}

HeliosManager::~HeliosManager() {
  delete radp_;
  radp_ = nullptr;
}

// ===========================================================================
// Placement
// ===========================================================================

uint32_t HeliosManager::predictSegment(uint64_t lpn) {
  return radp_->PredictSegment(lpn);
}

uint32_t HeliosManager::peekSegment(uint64_t lpn) const {
  return radp_->PeekSegment(lpn);
}

// ===========================================================================
// Online learning
// ===========================================================================

void HeliosManager::onHostWrite(uint64_t lpn, bool hadOverwrite,
                                uint32_t predictedSeg) {
  ++hostWrites_;

  // Advance the write-only sequence counter. Δ (rewrite distance) must be
  // measured in host WRITE events, not total I/O.
  ++writeSeq_;

  if (hadOverwrite) {
    auto it = lastWriteIdx_.find(lpn);
    if (it != lastWriteIdx_.end()) {
      const uint64_t dist = writeSeq_ - it->second;
      const uint32_t label = radp_->MapDistanceToSegment(dist);  // realized segment
      const uint32_t region =
          static_cast<uint32_t>(lpn >> static_cast<uint32_t>(regionShiftBit));

      // Accuracy: score the prediction made for the version that just died
      // against its realized lifetime segment.
      auto pit = prevPred_.find(lpn);
      if (pit != prevPred_.end()) {
        const int diff = static_cast<int>(pit->second) - static_cast<int>(label);
        const int adiff = diff < 0 ? -diff : diff;
        ++predTotal_;
        if (adiff == 0) ++predExact_;
        if (adiff <= 1) ++predWithin1_;
        predAbsErrSum_ += static_cast<uint64_t>(adiff);
      }

      radp_->UpdateRegion(region, label);
      ++overwrites_;
    }
  }

  // Remember the segment this version was placed into, for the next overwrite.
  prevPred_[lpn] = static_cast<uint8_t>(predictedSeg);
  lastWriteIdx_[lpn] = writeSeq_;
}

void HeliosManager::onGcMove(uint64_t lpn) {
  ++gcMoves_;

  if (!::enableHeliosGCLearn) {
    return;  // ablation: passive GC coldness learning disabled
  }

  const uint32_t count = ++gcMoveCount_[lpn];
  if (count >= HELIOS_GC_COLD_THRESHOLD) {
    const uint32_t region =
        static_cast<uint32_t>(lpn >> static_cast<uint32_t>(regionShiftBit));
    // Passive: only reinforces the cold label if the region is already in the
    // RST — never inserts, so background GC cannot flood the table.
    radp_->ReinforceColdPassive(region);
    ++coldReinforcements_;
  }
}

// ===========================================================================
// Segment-aware cost-benefit GC
// ===========================================================================

double HeliosManager::victimScore(uint32_t validRaw, uint32_t pagesInBlock,
                                  double age, uint32_t segment,
                                  uint32_t numSegments, double freeRatio) const {
  if (pagesInBlock == 0) {
    return 0.0;
  }

  double u = static_cast<double>(validRaw) / static_cast<double>(pagesInBlock);

  // Fully invalid block: perfect victim (no valid pages to migrate).
  if (u <= 0.0) {
    return 1e18;
  }
  if (u >= 1.0) {
    u = 0.999;  // avoid division by zero; still a poor victim
  }
  if (age < 1.0) {
    age = 1.0;
  }

  // Classic cost-benefit: higher when the block is mostly invalid and old.
  const double cb = ((1.0 - u) * age) / (2.0 * u);

  // Segment-aware protection. segment 0 = hottest, numSegments-1 = coldest.
  double coldness = 0.0;
  if (numSegments > 1) {
    coldness = static_cast<double>(segment) /
               static_cast<double>(numSegments - 1);  // 0..1
  }

  // Protect cold pools while free space is comfortable; relax the protection
  // as free space approaches the critical floor (relief valve).
  double protection = 1.0;
  if (freeRatio > HELIOS_FREE_CRITICAL) {
    protection = 1.0 + HELIOS_COLD_PROTECT * coldness * freeRatio;
  }

  return cb / protection;
}

}  // namespace FTL
}  // namespace SimpleSSD
