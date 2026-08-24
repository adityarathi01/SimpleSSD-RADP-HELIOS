#include "ftl/heterogeneity_tracker.hh"

namespace SimpleSSD {
namespace FTL {

HeterogeneityTracker::HeterogeneityTracker() : globalWriteIdx(0), totalGCBlocks(0) {
    spanRatioHistogram.resize(6, 0);
}

HeterogeneityTracker::~HeterogeneityTracker() {}

void HeterogeneityTracker::performWrite(uint64_t lpn) {
    globalWriteIdx++;
    lastWriteIdx[lpn] = globalWriteIdx;
}

int HeterogeneityTracker::getSpanBucket(double ratio) const {
    if (ratio < 10.0) return 0;
    if (ratio < 100.0) return 1;
    if (ratio < 1000.0) return 2;
    if (ratio < 10000.0) return 3;
    if (ratio < 100000.0) return 4;
    return 5;
}

void HeterogeneityTracker::observeVictimBlockSpan(const std::vector<uint64_t>& validLpns) {
    if (validLpns.empty()) return;

    uint64_t minAge = UINT64_MAX;
    uint64_t maxAge = 0;
    bool foundAges = false;

    for (uint64_t lpn : validLpns) {
        auto it = lastWriteIdx.find(lpn);
        if (it != lastWriteIdx.end()) {
            uint64_t age = globalWriteIdx - it->second;
            if (age < minAge) minAge = age;
            if (age > maxAge) maxAge = age;
            foundAges = true;
        }
    }

    if (foundAges) {
        double spanRatio = (double)maxAge / (double)std::max((uint64_t)1, minAge);
        int bucket = getSpanBucket(spanRatio);
        spanRatioHistogram[bucket]++;
        totalGCBlocks++;
    }
}

void HeterogeneityTracker::printResults() const {
    std::cout << "\n======================================================\n";
    std::cout << "      Heterogeneity (SpanRatio) Experiment Stats         \n";
    std::cout << "======================================================\n";
    std::cout << std::left << std::setw(20) << "Span Ratio"
              << std::setw(15) << "Block Count"
              << std::setw(15) << "Percentage (%)" << "\n";
    std::cout << "------------------------------------------------------\n";

    const char* labels[] = {
        "1 - 10",
        "10 - 100",
        "100 - 1K",
        "1K - 10K",
        "10K - 100K",
        "> 100K"
    };

    for (int i = 0; i < 6; ++i) {
        double percentage = 0.0;
        if (totalGCBlocks > 0) {
            percentage = (static_cast<double>(spanRatioHistogram[i]) / totalGCBlocks) * 100.0;
        }
        std::cout << std::left << std::setw(20) << labels[i]
                  << std::setw(15) << spanRatioHistogram[i]
                  << std::fixed << std::setprecision(2) << percentage << "%\n";
    }

    std::cout << "------------------------------------------------------\n";
    std::cout << "Total GC Blocks Analyzed: " << totalGCBlocks << "\n";
    std::cout << "======================================================\n\n";
}

} // namespace FTL
} // namespace SimpleSSD
