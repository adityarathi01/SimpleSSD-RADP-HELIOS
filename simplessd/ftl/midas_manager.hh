#ifndef MIDAS_MANAGER_HH
#define MIDAS_MANAGER_HH

#include <vector>
#include <unordered_map>
#include <deque>
#include <cstdint>
#include <cmath>

namespace SimpleSSD {
namespace FTL {

// Update Interval Distribution (UID) Model
class UIDModel {
public:
    UIDModel(uint64_t totalPages);
    void reportUpdate(uint64_t lpn, uint64_t currentTick);
    double getProbability(uint64_t start, uint64_t end) const;
    void reset();
    void build();

private:
    uint64_t totalPages;
    uint32_t samplingRate = 100; // 1/100 as per paper
    uint32_t intervalUnit = 16384; // 16K blocks granularity
    std::unordered_map<uint64_t, uint64_t> timestampTable;
    std::vector<uint64_t> intervalCountTable;
    std::vector<double> pdf;
    uint64_t totalSamples = 0;
};

// Markov-Chain-based Analytical Model (MCAM)
class MCAMModel {
public:
    struct Configuration {
        uint32_t hotSize;
        std::vector<uint32_t> coldSizes;
    };

    double predictWAF(const Configuration& config, const UIDModel& uid, double p_user, uint32_t pagesPerBlock);
    double getAverageInterval(const UIDModel& uid);
};

// MiDAS Group representation
struct MiDASGroup {
    uint32_t id;
    uint32_t size; // in segments
    std::deque<uint32_t> segments;
    bool isHotGroup;

    MiDASGroup(uint32_t id, bool isHot) : id(id), size(0), isHotGroup(isHot) {}
};

class MiDASManager {
public:
    MiDASManager(uint64_t totalPages, uint32_t pagesPerBlock);
    
    // Core Logic
    uint32_t getTargetGroup(uint64_t lpn, uint64_t currentTick);
    uint32_t getNextMigrationGroup(uint32_t currentGroupId);
    
    // Lifecycle
    void onUserWrite(uint64_t lpn, uint64_t tick);
    void checkEpoch(uint64_t totalWrites);
    
private:
    uint64_t totalPages;
    uint32_t pagesPerBlock;
    uint32_t epochThreshold; // 4x storage capacity
    uint64_t writesSinceEpoch;

    // Components
    UIDModel uidModel;
    MCAMModel mcamModel;
    
    // Groups: groups[0] is HOT, groups[1...N] are cold groups (G1...GN)
    std::vector<MiDASGroup> groups;
    
    // Hot filter: 2-bit counter with time-based reset
    struct FilterEntry {
        uint8_t count;
        uint64_t lastTick;
    };
    std::unordered_map<uint64_t, FilterEntry> hotFilter; 
    uint64_t thresholdTime; 

    void reconfigure(uint32_t numLogSegments);
    void findBestConfig(uint32_t numLogSegments);
};

} // namespace FTL
} // namespace SimpleSSD

#endif
