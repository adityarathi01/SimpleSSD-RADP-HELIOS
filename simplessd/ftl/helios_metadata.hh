/*
 * HELIOS — Heterogeneity- and Locality-aware, death-time-Informed
 *          Online Segmentation.
 *
 * Metadata / tunable constants for the HELIOS methodology built on top of
 * the RADP lifetime predictor.
 *
 * HELIOS adds two mechanisms on top of RADP's region-granularity lifetime
 * prediction:
 *   1. Death-time-aware placement: within a predicted lifetime class, host
 *      writes fill one physical block to completion before rolling to the
 *      next (sequential fill). Because co-located pages are written in a
 *      narrow time window AND share a lifetime class, they die in a narrow
 *      time window -> victim blocks invalidate together -> lower WA.
 *   2. Segment-aware cost-benefit GC: victim selection uses a cost-benefit
 *      score that is aware of each block's lifetime segment, so cheap
 *      low-valid hot blocks are recycled preferentially while expensive
 *      high-valid cold blocks are deferred until free space is tight.
 *
 * This is a standalone header; it does not modify any existing file.
 */

#ifndef __FTL_HELIOS_METADATA_HH__
#define __FTL_HELIOS_METADATA_HH__

#include <cstdint>

namespace SimpleSSD {
namespace FTL {

// ---------------------------------------------------------------------------
// GC-aware (passive) cold learning
// ---------------------------------------------------------------------------

// Number of times the GC must physically relocate an LPN before HELIOS
// reinforces the "coldest" label for its region. One relocation may be
// coincidental; two proves the page has survived multiple GC passes without
// a host overwrite -> it is genuinely long-lived. Mirrors RADP_GC_THRESHOLD.
static constexpr uint32_t HELIOS_GC_COLD_THRESHOLD = 2;

// ---------------------------------------------------------------------------
// Segment-aware cost-benefit GC
// ---------------------------------------------------------------------------

// Strength of cold-pool protection in the victim score. Larger values defer
// cold (long-lived) blocks more aggressively while free space is comfortable.
// The protection is automatically relaxed as free space approaches the
// critical floor below, so cold pools can still be reclaimed under pressure.
static constexpr double HELIOS_COLD_PROTECT = 4.0;

// Free-block ratio below which cold-pool protection is fully lifted (relief
// valve). Above this, protection scales with how much free space remains.
static constexpr double HELIOS_FREE_CRITICAL = 0.05;

}  // namespace FTL
}  // namespace SimpleSSD

#endif  // __FTL_HELIOS_METADATA_HH__
