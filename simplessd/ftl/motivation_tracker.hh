#ifndef MOTIVATION_TRACKER_HH
#define MOTIVATION_TRACKER_HH

#include <cstdint>
#include <unordered_map>
#include <vector>
#include <iostream>
#include <iomanip>

namespace SimpleSSD {
namespace FTL {

class MotivationTracker {
public:
    MotivationTracker();
    ~MotivationTracker();

    // Called on every host write to track overwrite distance (lifetime)
    void performWrite(uint64_t lpn);

    // Called during GC victim-page migration for valid pages
    void observeValidPageMigration(uint64_t lpn);

    // Prints the final statistics
    void printStats() const;

private:
    uint64_t globalWriteIdx;
    std::unordered_map<uint64_t, uint64_t> lastWriteIdx;

    // Base-4 Geometric buckets up to 12 segments
    std::vector<uint64_t> migrationCount;
    
    // Total valid pages migrated (for percentage calculation)
    uint64_t totalMigratedPages;

    int getLifetimeBucket(uint64_t lifetime) const;
};
} // namespace FTL
} // namespace SimpleSSD

#endif // MOTIVATION_TRACKER_HH
