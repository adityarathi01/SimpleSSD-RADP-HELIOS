#ifndef __FTL_HETEROGENEITY_TRACKER__
#define __FTL_HETEROGENEITY_TRACKER__

#include <cinttypes>
#include <unordered_map>
#include <vector>
#include <iostream>
#include <iomanip>
#include <algorithm>
#include <cmath>

namespace SimpleSSD {
namespace FTL {

class HeterogeneityTracker {
private:
    uint64_t globalWriteIdx;
    std::unordered_map<uint64_t, uint64_t> lastWriteIdx;

    // Histogram for SpanRatio (MaxAge / MinAge)
    // Bins: 1-10, 10-100, 100-1K, 1K-10K, 10K-100K, >100K
    std::vector<uint64_t> spanRatioHistogram;
    uint64_t totalGCBlocks;

    int getSpanBucket(double ratio) const;

public:
    HeterogeneityTracker();
    ~HeterogeneityTracker();

    void performWrite(uint64_t lpn);
    void observeVictimBlockSpan(const std::vector<uint64_t>& validLpns);
    void printResults() const;
};
} // namespace FTL
} // namespace SimpleSSD

#endif
