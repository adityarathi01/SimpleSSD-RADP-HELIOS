#ifndef __FTL_REGION_ML_MANAGER__
#define __FTL_REGION_ML_MANAGER__

#include <unordered_map>
#include <vector>
#include "ftl/region_ml_metadata.hh"
#include "ftl/region_ml_model.hh"

namespace SimpleSSD {
namespace FTL {

class RegionMLManager {
 private:
    std::unordered_map<uint64_t, RegionStats> regionStats;
    std::unordered_map<uint64_t, DynamicSoftmax> regionModel;
    std::unordered_map<uint64_t, LPNHistory> lpnHistory;
    std::unordered_map<uint64_t, uint64_t> lpnLastWriteTick;
    
    OnlineLR globalOnlineLR;

    // Helper functions
    uint32_t mapInvalidationTimeToSegment(uint64_t invalidationTime);
    double calculateVariance(const std::vector<uint64_t> &times);

 public:
    RegionMLManager();
    ~RegionMLManager();

    // High-level API for PageMapping
    uint32_t predict(uint64_t lpn, uint64_t tick, bool useHistory = false);
    void update(uint64_t lpn, uint64_t tick, bool hadExistingMapping, bool useHistory = false);
    void notifyGCMigration(uint64_t lpn);

    // Migration logic
    uint32_t predictSegmentWithMigration(uint64_t lpn, uint64_t tick);
    uint32_t decideSegmentWithMigration(LPNHistory &history, uint32_t predictedSegment, uint64_t actualInvalidationTime);
};

} // namespace FTL
} // namespace SimpleSSD

#endif
