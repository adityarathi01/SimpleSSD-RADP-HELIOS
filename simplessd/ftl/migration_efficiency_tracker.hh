#ifndef MIGRATION_EFFICIENCY_TRACKER_HH
#define MIGRATION_EFFICIENCY_TRACKER_HH

#include <cstdint>
#include <unordered_map>
#include <vector>
#include <iostream>
#include <iomanip>

namespace SimpleSSD {
namespace FTL {

class MigrationEfficiencyTracker {
public:
    MigrationEfficiencyTracker();
    ~MigrationEfficiencyTracker();

    // Called on every host write.
    // Handles invalidation of existing LPN data and starts tracking new data.
    void performWrite(uint64_t lpn);

    // Called during GC whenever a valid page is migrated.
    void observeMigration(uint64_t lpn);

    // Prints the final results table.
    void printResults() const;

private:
    uint64_t globalWriteIdx;
    
    // Per-LPN state for currently active data
    std::unordered_map<uint64_t, uint64_t> lastWriteIdx;     // Birth timestamp
    std::unordered_map<uint64_t, uint32_t> migrationCount;  // Current migration count

    // Aggregate statistics bucketed by lifetime (rewrite distance)
    // Using 12 geometric buckets (base 4) same as before
    std::vector<uint64_t> bucketTotalMigrations;
    std::vector<uint64_t> bucketPageDeathes;

    int getLifetimeBucket(uint64_t lifetime) const;
};

} // namespace FTL
} // namespace SimpleSSD

#endif // MIGRATION_EFFICIENCY_TRACKER_HH
