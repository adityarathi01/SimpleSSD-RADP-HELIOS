#include "ftl/motivation_tracker.hh"

namespace SimpleSSD {
namespace FTL {

MotivationTracker::MotivationTracker() : globalWriteIdx(0), totalMigratedPages(0) {
    migrationCount.resize(12, 0);
}

MotivationTracker::~MotivationTracker() {
    // printStats() will be called manually at the end of the simulation.
}

int MotivationTracker::getLifetimeBucket(uint64_t lifetime) const {
    uint32_t bucket = 0;
    uint64_t threshold = 4;
    while (bucket < 10 && lifetime >= threshold) {
        threshold *= 4;
        bucket++;
    }
    if (lifetime >= threshold) {
        return 11;
    }
    return bucket;
}

void MotivationTracker::performWrite(uint64_t lpn) {
    globalWriteIdx++;
    lastWriteIdx[lpn] = globalWriteIdx;
}

void MotivationTracker::observeValidPageMigration(uint64_t lpn) {
    uint64_t lifetime = 0;
    
    auto writeIt = lastWriteIdx.find(lpn);
    // Exact age between physical placement and background migration
    if (writeIt != lastWriteIdx.end()) {
        lifetime = globalWriteIdx - writeIt->second;
    } else {
        // If we haven't tracked the write (e.g. from a state before tracker start), ignore it
        return;
    }
    
    int bucket = getLifetimeBucket(lifetime);
    migrationCount[bucket]++;
    totalMigratedPages++;
}

void MotivationTracker::printStats() const {
    std::cout << "\n======================================================\n";
    std::cout << "          GC-Aware Motivation Tracker Stats             \n";
    std::cout << "======================================================\n";
    std::cout << std::left << std::setw(15) << "Bucket"
              << std::setw(20) << "Migrated Pages" 
              << std::setw(15) << "Percentage (%)" << "\n";
    std::cout << "------------------------------------------------------\n";

    const char* bucketLabels[] = {
        "0-3",
        "4-15",
        "16-63",
        "64-255",
        "256-1023",
        "1024-4095",
        "4096-16383",
        "16384-65535",
        "65536-262143",
        "262144-1M",
        "1M-4M",
        "4M+"
    };

    for (int i = 0; i < 12; ++i) {
        double percentage = 0.0;
        if (totalMigratedPages > 0) {
            percentage = (static_cast<double>(migrationCount[i]) / totalMigratedPages) * 100.0;
        }
        
        std::cout << std::left << std::setw(15) << bucketLabels[i]
                  << std::setw(20) << migrationCount[i]
                  << std::fixed << std::setprecision(2) << percentage << "%\n";
    }
    
    std::cout << "------------------------------------------------------\n";
    std::cout << "Total Valid Pages Migrated: " << totalMigratedPages << "\n";
    std::cout << "======================================================\n\n";
}

} // namespace FTL
} // namespace SimpleSSD
