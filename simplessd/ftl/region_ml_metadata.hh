#ifndef __FTL_REGION_ML_METADATA__
#define __FTL_REGION_ML_METADATA__

#include <cstdint>
#include <cstddef>
#include <vector>

namespace SimpleSSD {
namespace FTL {

struct RegionStats {
    uint64_t writeCount = 0;
    uint64_t invalidCount = 0;
    uint64_t lastWriteTick = 0;
    double mean_dt = 0.0;
    double var_dt = 0.0;

    // optional: moving average of inter-arrival times
    double avgInterArrival = 0;
    int sampleCount = 0;
};

struct LPNHistory {
    std::vector<uint64_t> invalidationTimes;  // Keep last N invalidation deltas
    double ewmaInvalidationTime = 0.0;        // Running average
    double variance = 0.0;                    // Confidence in prediction
    uint64_t lastWriteTick = 0;
    uint32_t writeCount = 0;
    uint32_t currentSegment = 4;              // Track which segment we're using
    
    // GC Migration tracking
    uint32_t gcCount = 0;                     // How many times migrated by GC?
    static const uint32_t GC_THRESHOLD = 3;   // If moved 3 times, it's definitely COLD
    
    // Migration tracking
    bool migrationStable = false;             // Has segment stabilized?
    uint32_t stableCount = 0;                 // How many writes in same segment?
    
    static const size_t HISTORY_SIZE = 5;     // Keep last 5 invalidations
    static const uint32_t STABLE_THRESHOLD = 3; // Need 3 consistent writes to stabilize
};

} // namespace FTL
} // namespace SimpleSSD

#endif
