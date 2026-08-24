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
constexpr float DECAY_FACTOR = 0.9f;
constexpr float REWARD_FACTOR = 0.05f;
constexpr int VICTIM_BUFFER_SIZE = 10000;
constexpr int REACTIVATION_THRESHOLD = 5;
constexpr float REACTIVATION_CONFIDENCE = 0.5f;
constexpr int NUM_SETS = 128;
constexpr int NUM_WAYS = 128;
constexpr int MIN_REQUIRED_PREDICTIONS = 10;
constexpr float MAX_ALLOWED_MISPREDICTION_RATE = 0.1f;

struct RegionStats {
    float confidenceScore = 1.0f;
    int misPredictionCount = 0;
    int correctDeadPredictionCount = 0;
    bool isLiveRegion = false;
    int reactivationCandidates = 0;
    int wrongLivePredictions = 0;
    

    float confidence() const {
        return confidenceScore;
    }

    void penalize(uint64_t regionId, std::unordered_set<uint64_t>& liveRegions) {
        if (!isLiveRegion) {
            confidenceScore *= DECAY_FACTOR;
            misPredictionCount++;
            int total = misPredictionCount + correctDeadPredictionCount;
            
            float misRate = total > 0 ? static_cast<float>(misPredictionCount) / total : 0.0f;
            // std::cout << "   >> Penalizing Region: " << regionId << ", new confidence = " << confidenceScore
            //           << ", misPredCount = " << misPredictionCount << ", misRate = " << misRate << "\n";

            if (total >= MIN_REQUIRED_PREDICTIONS && misRate > MAX_ALLOWED_MISPREDICTION_RATE) {
                isLiveRegion = true;
                liveRegions.insert(regionId);
                //std::cout << "   >>> Region " << regionId << " declared LIVE due to high misprediction rate.\n";
            }
        } else {
            wrongLivePredictions++;
            if (wrongLivePredictions >= REACTIVATION_THRESHOLD) {
                isLiveRegion = false;
                confidenceScore = REACTIVATION_CONFIDENCE;
                wrongLivePredictions = 0;
                misPredictionCount = 0;
                correctDeadPredictionCount = 0;
                //std::cout << "   >>> Region " << regionId << " switched back to DEAD prediction mode.\n";
            }
        }
    }

    void reward(bool fromLiveRegion = false) {
        if (!isLiveRegion) {
            confidenceScore = std::min(1.0f, confidenceScore + REWARD_FACTOR);
        }
        correctDeadPredictionCount++;

        if (fromLiveRegion) {
            reactivationCandidates++;
            if (reactivationCandidates >= REACTIVATION_THRESHOLD) {
                isLiveRegion = false;
                confidenceScore = REACTIVATION_CONFIDENCE;
                reactivationCandidates = 0;
                //std::cout << "   >>> Region reactivated for prediction.\n";
            }
        }
    }

    bool canPredict() const {
        return !isLiveRegion && confidenceScore > CONFIDENCE_THRESHOLD;
    }
};

class SetAssociativeCache {
public:
    SetAssociativeCache(int numSets, int numWays)
        : sets(numSets), ways(numWays), hitCount(0), missCount(0),cacheInsertions(0) {}

    bool contains(uint64_t address) {
        int setIdx = address % sets.size();
       // std::cout<<" setId "<<setIdx<<" Address " <<address<<"\n";
        auto& wayList = sets[setIdx];
        int count =0;
        for (auto it = wayList.begin(); it != wayList.end(); ++it) {
            count++;
            if (*it == address) {
                wayList.erase(it);
                wayList.push_front(address);
                hitCount++;
                //std::cout<<" Hit Way "<<count<<" Address "<<address<< "\n";
                return true;
            }
        }
        missCount++;
        return false;
    }

    void insert(uint64_t address) {
        cacheInsertions++;
      // std::cout<<" Address Inserted "<<address<< "\n";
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
void printOccupancyStats() const {
    int filledSets = 0;
    int totalUsedLines = 0;
    for (size_t i = 0; i < sets.size(); ++i) {
        int usedLines = sets[i].size();
        if (usedLines > 0) filledSets++;
        totalUsedLines += usedLines;
        std::cout << "Set " << i << ": " << usedLines << "/" << ways << " lines used\n";
    }
    std::cout << "Total filled sets: " << filledSets << "/" << sets.size() << "\n";
    std::cout << "Total used lines across all sets: " << totalUsedLines
              << "/" << (sets.size() * ways) << "\n";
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

int main() { //2016021615-LUN0.csv.txt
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
    int totalPredictionsTomake =0;
    

    while (std::getline(file, line)) {
        if (line.empty()) continue;
        uint64_t address = std::stoull(line);
        totalRequests++;
        //std::cout<<" incoming Address "<<address<< " RequestCount "<<totalRequests<<"\n";
        if (cache.contains(address)) { // hits 
            //std::cout<<" Cache hit For "<<address<< "\n";
            continue;
        }
        //std::cout<<" Cache miss For "<<address<< "\n";
     totalPredictionsTomake++;

        uint64_t regionID = address >> REGION_BITS;
        uint64_t offset = address & ((1ULL << REGION_BITS) - 1);
        RegionStats& stats = regionStats[regionID];

        if (stats.isLiveRegion) {
            if (victimCacheOffsets[regionID].count(offset) == 0) {  // not present in the history
                stats.penalize(regionID, liveRegions); // 
            }
            cache.insert(address);
            livePredictions++;
            continue;
        }

        auto regionIt = victimCacheOffsets.find(regionID);
        if (regionIt != victimCacheOffsets.end()) {
            if (regionIt->second.count(offset)) {
                //std::cout << "MIS-PREDICTION: Address " << address << " reused. Region: " << regionID << ", Offset: " << offset << "\n";
                stats.penalize(regionID, liveRegions);
                regionIt->second.erase(offset);
                misPredictions++;
                cache.insert(address);
                continue;
            } else {
                //std::cout << "PREDICT DEAD (new offset): Address " << address << " Region: " << regionID << ", Offset: " << offset << ", Conf: " << stats.confidence() << "\n";
                victimCacheOffsets[regionID].insert(offset);
                deadPredictions++;
            }
        } else {
            //std::cout << "PREDICT DEAD (new region): Address " << address << " Region: " << regionID << ", Offset: " << offset << ", Conf: " << stats.confidence() << "\n";
            victimCacheOffsets[regionID].insert(offset);
            deadPredictions++;
        }

        if (victimCacheOffsets[regionID].size() > VICTIM_BUFFER_SIZE) {
            auto it = victimCacheOffsets[regionID].begin();
            uint64_t oldOffset = *it;
            victimCacheOffsets[regionID].erase(it);
            //std::cout << "   >> TRUE DEAD: Region " << regionID << ", Offset " << oldOffset << "\n";
            stats.reward(stats.isLiveRegion);
        }
    }

    std::cout << "\n--- Final Evaluation ---\n";
    std::cout << "Total Requests: " << totalRequests << "\n";
    std::cout << "Total Prediction to Make For Live or dead : " << totalPredictionsTomake << "\n";
    std::cout << "Dead Predictions Attempted: " << deadPredictions << "\n";
    std::cout << "Live Region Predictions Skipped: " << livePredictions << "\n";
    std::cout << "Total Mis-Predictions (Reused entries): " << misPredictions << "\n";
    std::cout << "Cache Insertions: "<<cache.getCacheInsertions()<< " Cache Hits: " << cache.getHitCount() << ", Cache Misses: " << cache.getMissCount() << "\n";
    std::cout << "Total Regions Declared LIVE: " << liveRegions.size() << "\n";
// for(auto iter : victimCacheOffsets)
// {
//     std::cout<<" RegionId "<< iter.first<<" OffsetSize "<< iter.second.size()<<"\n";
// }
    int stillDead = 0;
    for (const auto& [regionID, stat] : regionStats) {
        if (!stat.isLiveRegion) stillDead++;
    }
    std::cout << "Regions Still Treated as DEAD: " << stillDead << "\n";
    //cache.printOccupancyStats();
    return 0;
}
