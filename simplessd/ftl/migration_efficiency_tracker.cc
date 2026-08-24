#include "ftl/migration_efficiency_tracker.hh"

namespace SimpleSSD {
namespace FTL {

MigrationEfficiencyTracker::MigrationEfficiencyTracker() : globalWriteIdx(0) {
    bucketTotalMigrations.resize(12, 0);
    bucketPageDeathes.resize(12, 0);
}

MigrationEfficiencyTracker::~MigrationEfficiencyTracker() {}

int MigrationEfficiencyTracker::getLifetimeBucket(uint64_t lifetime) const {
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

void MigrationEfficiencyTracker::performWrite(uint64_t lpn) {
    globalWriteIdx++;

    // 1. Handle Invalidation: If LPN was already active, record its "life story"
    auto itBirth = lastWriteIdx.find(lpn);
    if (itBirth != lastWriteIdx.end()) {
        uint64_t birthTime = itBirth->second;
        uint64_t lifetime = globalWriteIdx - birthTime;
        int bucket = getLifetimeBucket(lifetime);

        uint32_t migrations = 0;
        auto itMig = migrationCount.find(lpn);
        if (itMig != migrationCount.end()) {
            migrations = itMig->second;
        }

        bucketTotalMigrations[bucket] += migrations;
        bucketPageDeathes[bucket]++;
    }

    // 2. Start tracking new data for this LPN
    lastWriteIdx[lpn] = globalWriteIdx;
    migrationCount[lpn] = 0;
}

void MigrationEfficiencyTracker::observeMigration(uint64_t lpn) {
    // Current valid data at this LPN survives a GC cycle
    migrationCount[lpn]++;
}

void MigrationEfficiencyTracker::printResults() const {
    // 0. Final Sweep: Capture all trace-persistent pages (write-once)
    // We treat these as the longest living pages (last bucket)
    // Use a non-const copy of buckets for final aggregation if needed, 
    // or just include them in the print loop.
    // NOTE: Since this is const, we need to cast or use a temporary.
    // To keep it simple and clean, let's just aggregate into locals.
    
    std::vector<uint64_t> finalTotalMigrations = bucketTotalMigrations;
    std::vector<uint64_t> finalPageDeathes = bucketPageDeathes;

    for (auto const& it : lastWriteIdx) {
        uint64_t lpn = it.first;
        uint32_t migrations = 0;
        auto itMig = migrationCount.find(lpn);
        if (itMig != migrationCount.end()) {
            migrations = itMig->second;
        }
        
        finalTotalMigrations[11] += migrations; // Add to 4M+ bucket
        finalPageDeathes[11]++;
    }

    std::cout << "\n======================================================\n";
    std::cout << "      Migration Efficiency Motivation Tracker           \n";
    std::cout << "======================================================\n";
    std::cout << std::left << std::setw(15) << "Lifetime Bucket"
              << std::setw(20) << "Pages Tracked"
              << std::setw(20) << "Total GC Migrations"
              << std::setw(15) << "Avg. Mig/Death" << "\n";
    std::cout << "------------------------------------------------------\n";

    const char* bucketLabels[] = {
        "0-3", "4-15", "16-63", "64-255", "256-1023", "1024-4095",
        "4096-16383", "16384-65535", "65536-262143", "262144-1M", "1M-4M", "4M+"
    };

    for (int i = 0; i < 12; ++i) {
        double avg = 0.0;
        if (finalPageDeathes[i] > 0) {
            avg = static_cast<double>(finalTotalMigrations[i]) / finalPageDeathes[i];
        }

        std::cout << std::left << std::setw(15) << bucketLabels[i]
                  << std::setw(20) << finalPageDeathes[i]
                  << std::setw(20) << finalTotalMigrations[i]
                  << std::fixed << std::setprecision(2) << avg << "\n";
    }

    std::cout << "------------------------------------------------------\n";
    std::cout << "Note: Average Migrations > 1.0 indicates 'Relocation Multiplier'\n";
    std::cout << "======================================================\n\n";
}

} // namespace FTL
} // namespace SimpleSSD
