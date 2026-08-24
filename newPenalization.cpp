#include <iostream>
#include <fstream>
#include <unordered_map>
#include <unordered_set>
#include <deque>
#include <vector>
#include <list>
#include <string>
#include <iomanip>
#include <algorithm>

constexpr int REGION_BITS = 15;
constexpr float CONFIDENCE_THRESHOLD = 0.6f;
constexpr float DECAY_FACTOR = 0.8f;
constexpr float REWARD_FACTOR = 0.05f;

constexpr int VICTIM_BUFFER_SIZE = 10000;
constexpr int REACTIVATION_THRESHOLD = 3;
constexpr float REACTIVATION_CONFIDENCE = 0.5f;

constexpr int NUM_SETS = 128;
constexpr int NUM_WAYS = 128;

constexpr int MIN_REQUIRED_PREDICTIONS = 5;
constexpr float MAX_ALLOWED_MISPREDICTION_RATE = 0.05f;

struct RegionStats {
    float confidenceScore = 1.0f;
    int misPredictionCount = 0;
    int correctDeadPredictionCount = 0;
    int totalPredictions = 0;
    int wrongLivePredictions = 0;
    int reactivationCandidates = 0;
    bool isLiveRegion = false;

    float confidence() const {
        return confidenceScore;
    }

    // Temporarily disable warm-up check for debugging
    bool canPredict() const {
        return !isLiveRegion && confidenceScore > CONFIDENCE_THRESHOLD;
        // return !isLiveRegion && confidenceScore > CONFIDENCE_THRESHOLD && warmUpComplete();
    }

    void penalize(uint64_t regionId, std::unordered_set<uint64_t>& liveRegions) {
        totalPredictions++;
        if (!isLiveRegion) {
            confidenceScore *= DECAY_FACTOR;
            misPredictionCount++;

            float misRate = static_cast<float>(misPredictionCount) / totalPredictions;
            if (totalPredictions >= MIN_REQUIRED_PREDICTIONS && misRate > MAX_ALLOWED_MISPREDICTION_RATE) {
                isLiveRegion = true;
                liveRegions.insert(regionId);
                std::cout << "Region " << regionId << " declared LIVE after misRate = " << misRate << "\n";
            }
        } else {
            wrongLivePredictions++;
            if (wrongLivePredictions >= REACTIVATION_THRESHOLD) {
                isLiveRegion = false;
                confidenceScore = REACTIVATION_CONFIDENCE;
                misPredictionCount = 0;
                correctDeadPredictionCount = 0;
                totalPredictions = 0;
                wrongLivePredictions = 0;
                std::cout << "Region " << regionId << " REACTIVATED from LIVE mode.\n";
            }
        }
    }

    void reward(bool fromLiveRegion = false) {
        totalPredictions++;
        if (!isLiveRegion) {
            confidenceScore = std::min(1.0f, confidenceScore + REWARD_FACTOR);
            correctDeadPredictionCount++;
        }

        if (fromLiveRegion) {
            reactivationCandidates++;
            if (reactivationCandidates >= REACTIVATION_THRESHOLD) {
                isLiveRegion = false;
                confidenceScore = REACTIVATION_CONFIDENCE;
                reactivationCandidates = 0;
                misPredictionCount = 0;
                correctDeadPredictionCount = 0;
                totalPredictions = 0;
                wrongLivePredictions = 0;
                std::cout << "Region reactivated via reward logic.\n";
            }
        }
    }
};

class SetAssociativeCache {
public:
    SetAssociativeCache(int numSets, int numWays)
        : sets(numSets), ways(numWays), hitCount(0), missCount(0), cacheInsertions(0) {}

    bool contains(uint64_t address) {
        int setIdx = address % sets.size();
        auto& wayList = sets[setIdx];
        for (auto it = wayList.begin(); it != wayList.end(); ++it) {
            if (*it == address) {
                wayList.erase(it);
                wayList.push_front(address);
                hitCount++;
                return true;
            }
        }
        missCount++;
        return false;
    }

    void insert(uint64_t address) {
        cacheInsertions++;
        int setIdx = address % sets.size();
        auto& wayList = sets[setIdx];
        for (auto it = wayList.begin(); it != wayList.end(); ++it) {
            if (*it == address) {
                wayList.erase(it);
                wayList.push_front(address);
                return;
            }
        }
        if (wayList.size() >= ways) {
            wayList.pop_back();
        }
        wayList.push_front(address);
    }

    int getHitCount() const { return hitCount; }
    int getMissCount() const { return missCount; }
    int getCacheInsertions() const { return cacheInsertions; }

private:
    std::vector<std::list<uint64_t>> sets;
    int ways;
    int hitCount;
    int missCount;
    int cacheInsertions;
};

int main() {
    std::string inputFile = "/home/waqar/MLCache/ESL/trainingFiles/AccessCountOfFileAtICL/stg_0.txt";
    std::ifstream file(inputFile);
    if (!file.is_open()) {
        std::cerr << "Error opening file: " << inputFile << std::endl;
        return 1;
    }

    std::unordered_map<uint64_t, RegionStats> regionStats;
    std::unordered_map<uint64_t, std::unordered_set<uint64_t>> victimCacheOffsets;
    std::unordered_set<uint64_t> liveRegions;

    SetAssociativeCache cache(NUM_SETS, NUM_WAYS);

    std::string line;
    int totalRequests = 0;
    int deadPredictions = 0;
    int livePredictions = 0;
    int misPredictions = 0;
    int totalPredictions = 0;

    while (std::getline(file, line)) {
        if (line.empty()) continue;

        uint64_t address = std::stoull(line);
        totalRequests++;

        if (cache.contains(address)) continue;

        totalPredictions++;

        uint64_t regionID = address >> REGION_BITS;
        uint64_t offset = address & ((1ULL << REGION_BITS) - 1);
        RegionStats& stats = regionStats[regionID];

        if (stats.isLiveRegion) {
            if (!victimCacheOffsets[regionID].count(offset)) {
                stats.penalize(regionID, liveRegions);
            }
            cache.insert(address);
            livePredictions++;
            continue;
        }

        if (!stats.canPredict()) {
            cache.insert(address);
            continue;
        }

        // Prediction path
        auto& offsetSet = victimCacheOffsets[regionID];
        if (offsetSet.count(offset)) {
            stats.penalize(regionID, liveRegions);
            offsetSet.erase(offset);
            misPredictions++;
            cache.insert(address);
            std::cout << "[MIS] Addr: " << address << " Region: " << regionID << " Offset: " << offset << "\n";
        } else {
            offsetSet.insert(offset);
            stats.totalPredictions++;  // helps warm-up
            deadPredictions++;
            std::cout << "[PREDICT DEAD] Addr: " << address << " Region: " << regionID << " Offset: " << offset << "\n";

            if (offsetSet.size() > VICTIM_BUFFER_SIZE) {
                auto it = offsetSet.begin();
                stats.reward(stats.isLiveRegion);
                offsetSet.erase(it);
            }
        }
    }

    std::cout << "\n--- Final Evaluation ---\n";
    std::cout << "Total Requests: " << totalRequests << "\n";
    std::cout << "Total Predictions Attempted: " << totalPredictions << "\n";
    std::cout << "Dead Predictions: " << deadPredictions << "\n";
    std::cout << "Live Predictions (Skipped Regions): " << livePredictions << "\n";
    std::cout << "Mis-Predictions (False Positives): " << misPredictions << "\n";
    std::cout << "Cache Insertions: " << cache.getCacheInsertions() << "\n";
    std::cout << "Cache Hits: " << cache.getHitCount() << ", Cache Misses: " << cache.getMissCount() << "\n";
    std::cout << "Regions Declared LIVE: " << liveRegions.size() << "\n";

    int stillDead = 0;
    for (const auto& [_, stat] : regionStats) {
        if (!stat.isLiveRegion) stillDead++;
    }
    std::cout << "Regions Still Treated as DEAD: " << stillDead << "\n";

    return 0;
}
