#include "ftl/region_ml_manager.hh"
#include "icl/global_point.hh"
#include <algorithm>

namespace SimpleSSD {
namespace FTL {

RegionMLManager::RegionMLManager() {}
RegionMLManager::~RegionMLManager() {}

uint32_t RegionMLManager::mapInvalidationTimeToSegment(uint64_t invalidationTime) {
    if (invalidationTime == (uint64_t)-1) return ::numLogSegments - 1;

    uint32_t seg = 0;
    uint64_t threshold = 4;
    while (seg < ::numLogSegments - 2 && invalidationTime > threshold) {
        threshold *= 4;
        seg++;
    }
    return seg;
}

double RegionMLManager::calculateVariance(const std::vector<uint64_t> &times) {
    if (times.size() < 2) return 0.0;
    double mean = 0.0;
    for (auto t : times) mean += t;
    mean /= times.size();
    double variance = 0.0;
    for (auto t : times) {
        double diff = (double)t - mean;
        variance += diff * diff;
    }
    variance /= times.size();
    return std::sqrt(variance);
}

uint32_t RegionMLManager::predict(uint64_t lpn, uint64_t tick, bool useHistory) {
    if (useHistory) {
        return predictSegmentWithMigration(lpn, tick);
    }

    uint64_t region = (lpn >> ::regionShiftBit);
    RegionStats &rs = regionStats[region];
    
    // Initialize model if it doesn't exist
    if (regionModel.find(region) == regionModel.end()) {
        regionModel.emplace(std::piecewise_construct,
                           std::forward_as_tuple(region),
                           std::forward_as_tuple(::numLogSegments));
    }
    DynamicSoftmax &model = regionModel.at(region);

    if (rs.mean_dt <= 0) rs.mean_dt = 1.0;
    if (rs.var_dt < 0) rs.var_dt = 0.1;

    uint64_t delta_t = (rs.lastWriteTick == 0) ? 1000 : (::myIoCount - rs.lastWriteTick);
    delta_t = std::min(delta_t, (uint64_t)1000000);

    double x[6] = {0};
    x[0] = 1.0;
    x[1] = 1.0 / std::log1p(delta_t);
    x[2] = std::log1p(rs.writeCount);
    x[3] = std::log1p(rs.invalidCount);
    x[4] = (rs.writeCount > 1) ? 1.0 / std::log1p(rs.mean_dt) : 0.5;
    x[5] = (rs.writeCount > 1) ? std::log1p(rs.var_dt) : 0.0;

    std::vector<double> probs(::numLogSegments, 0.0);
    model.predict(x, probs);

    uint32_t mlSegment = 0;
    double best = probs[0];
    for (uint32_t s = 1; s < ::numLogSegments; s++) {
        if (probs[s] > best) {
            best = probs[s];
            mlSegment = s;
        }
    }

    if (best < 0.25) {
        uint64_t lpn_dt = (lpnLastWriteTick[lpn] == 0) ? 1000 : (::myIoCount - lpnLastWriteTick[lpn]);
        if (lpn_dt < 1000) mlSegment = 0; // < 1k writes
        else if (lpn_dt < 100000) mlSegment = std::min(::numLogSegments - 2, (uint32_t)2); // < 100k
        else if (lpn_dt < 1000000) mlSegment = std::min(::numLogSegments - 2, (uint32_t)5); // < 1M
        else mlSegment = ::numLogSegments - 2;
    }

    // ⭐ GC Override: If page has been moved by GC many times, it's definitely COLD
    if (lpnHistory.count(lpn) && lpnHistory[lpn].gcCount >= LPNHistory::GC_THRESHOLD) {
        return ::numLogSegments - 1; // ✅ UPDATED: Force Coldest segment
    }

    return mlSegment;
}

void RegionMLManager::update(uint64_t lpn, uint64_t tick, bool hadExistingMapping, bool useHistory) {
    (void)tick; // Ignore picoseconds
    uint64_t region = (lpn >> ::regionShiftBit);
    RegionStats &rs = regionStats[region];
    
    // Initialize model if it doesn't exist
    if (regionModel.find(region) == regionModel.end()) {
        regionModel.emplace(std::piecewise_construct,
                           std::forward_as_tuple(region),
                           std::forward_as_tuple(::numLogSegments));
    }
    DynamicSoftmax &model = regionModel.at(region);

    // Prepare features for update (same as predict but based on state BEFORE this write's effect)
    uint64_t delta_t = (rs.lastWriteTick == 0) ? 1000 : (::myIoCount - rs.lastWriteTick);
    delta_t = std::min(delta_t, (uint64_t)1000000); // Caps at 1 million requests

    double x[6] = {0};
    x[0] = 1.0;
    x[1] = 1.0 / std::log1p(delta_t);
    x[2] = std::log1p(rs.writeCount);
    x[3] = std::log1p(rs.invalidCount);
    x[4] = (rs.writeCount > 1) ? 1.0 / std::log1p(rs.mean_dt) : 0.5;
    x[5] = (rs.writeCount > 1) ? std::log1p(rs.var_dt) : 0.0;

    // Classification label based on real LPN temporal lifetime
    int label;
    uint64_t lpnLastWrite = lpnLastWriteTick[lpn];
    if (lpnLastWrite == 0) {
        label = ::numLogSegments - 2; // Default cold for first write (finite-colder)
    } else {
        uint64_t dt = ::myIoCount - lpnLastWrite;
        label = (int)mapInvalidationTimeToSegment(dt);
    }

    model.update(x, label);

    // Update stats post-write
    double alpha = 0.1;
    if (rs.lastWriteTick != 0) {
        uint64_t dt = ::myIoCount - rs.lastWriteTick;
        double diff = (double)dt - rs.mean_dt;
        rs.mean_dt = alpha * (double)dt + (1.0 - alpha) * rs.mean_dt;
        rs.var_dt = (1.0 - alpha) * (rs.var_dt + alpha * diff * diff);
    }
    rs.lastWriteTick = ::myIoCount;
    rs.writeCount++;
    if (hadExistingMapping) rs.invalidCount++;

    lpnLastWriteTick[lpn] = ::myIoCount;

    // Reset GC count on host write (fresh start)
    if (lpnHistory.count(lpn)) {
        lpnHistory[lpn].gcCount = 0;
    }

    if (useHistory) {
        auto &hist = lpnHistory[lpn];
        hist.lastWriteTick = ::myIoCount;
        hist.writeCount++;
    }
}

void RegionMLManager::notifyGCMigration(uint64_t lpn) {
    lpnHistory[lpn].gcCount++;
}

uint32_t RegionMLManager::predictSegmentWithMigration(uint64_t lpn, uint64_t tick) {
    (void)tick; // Ignore picoseconds
    auto it = lpnHistory.find(lpn);
    if (it == lpnHistory.end()) return ::numLogSegments / 2; // ✅ UPDATED: Medium segment fallback

    LPNHistory &history = it->second;
    if (history.writeCount == 1) {
        uint64_t firstInvalidationTime = ::myIoCount - history.lastWriteTick;
        history.ewmaInvalidationTime = firstInvalidationTime;
        history.invalidationTimes.push_back(firstInvalidationTime);
        uint32_t newSegment = mapInvalidationTimeToSegment(firstInvalidationTime);
        history.currentSegment = newSegment;
        history.stableCount = 1;
        return newSegment;
    }

    uint64_t actualInvalidationTime = ::myIoCount - history.lastWriteTick;
    history.invalidationTimes.push_back(actualInvalidationTime);
    if (history.invalidationTimes.size() > LPNHistory::HISTORY_SIZE) {
        history.invalidationTimes.erase(history.invalidationTimes.begin());
    }

    double alpha = 0.3;
    history.ewmaInvalidationTime = alpha * actualInvalidationTime + (1.0 - alpha) * history.ewmaInvalidationTime;
    history.variance = calculateVariance(history.invalidationTimes);

    uint32_t predictedSegment = mapInvalidationTimeToSegment(history.ewmaInvalidationTime);
    return decideSegmentWithMigration(history, predictedSegment, actualInvalidationTime);
}

uint32_t RegionMLManager::decideSegmentWithMigration(LPNHistory &history, uint32_t predictedSegment, uint64_t actualInvalidationTime) {
    (void)actualInvalidationTime;
    uint32_t currentSegment = history.currentSegment;
    if (history.migrationStable) {
        if (history.variance < history.ewmaInvalidationTime * 0.3 && std::abs((int)predictedSegment - (int)currentSegment) <= 1) {
            history.stableCount++;
            return currentSegment;
        }
        if (std::abs((int)predictedSegment - (int)currentSegment) > 2) {
            history.migrationStable = false;
            history.stableCount = 0;
        }
    }

    int segmentDelta = (int)predictedSegment - (int)currentSegment;
    uint32_t targetSegment;
    if (std::abs(segmentDelta) <= 1) {
        targetSegment = predictedSegment;
        if (targetSegment == currentSegment) {
            history.stableCount++;
            if (history.stableCount >= LPNHistory::STABLE_THRESHOLD) history.migrationStable = true;
        } else {
            history.stableCount = 0;
        }
    } else if (segmentDelta > 1) {
        targetSegment = (history.variance < history.ewmaInvalidationTime * 0.5) ? currentSegment + 2 : currentSegment + 1;
        targetSegment = std::min(targetSegment, predictedSegment);
        history.stableCount = 0;
    } else {
        targetSegment = (history.variance < history.ewmaInvalidationTime * 0.5) ? currentSegment - 2 : currentSegment - 1;
        targetSegment = std::max(targetSegment, predictedSegment);
        history.stableCount = 0;
    }
    history.currentSegment = targetSegment;
    return targetSegment;
}

} // namespace FTL
} // namespace SimpleSSD
