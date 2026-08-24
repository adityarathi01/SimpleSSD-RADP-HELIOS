#include <iostream>
#include <fstream>
#include <unordered_map>
#include <unordered_set>
#include <list>
#include <vector>
#include <string>
#include <filesystem>
#include <sstream>
#include <iomanip>
#include <algorithm>

namespace fs = std::filesystem;

// === Configurable Constants ===
constexpr float CONFIDENCE_THRESHOLD = 0.3f;
constexpr float DECAY_FACTOR = 0.9f;
constexpr float REWARD_FACTOR = 0.07f;
constexpr int MAX_ACTIVE_REGIONS = 4096;
constexpr int NUM_SETS = 128;
constexpr int NUM_WAYS = 128;
constexpr int MIN_REQUIRED_PREDICTIONS = 8;
constexpr float MAX_ALLOWED_MISPREDICTION_RATE = 0.1f;
constexpr int REGION_BITS = 7;

// std::string trace_folder = "/home/waqar/MLCache/ESL/trainingFiles/AccessCountOfFileAtICL/";
 std::string oracle_folder = "/home/waqar/MLCache/ESL/trainingFiles/AccessCountOfFileAtICLUnique/";
//std::string oracle_folder = "/home/waqar/MLCache/ESL/trainingFiles/AccountCountOracleTest/";
//std::string trace_folder = "/home/waqar/MLCache/ESL/trainingFiles/testAccessFile/";
std::string trace_folder = "/home/waqar/MLCache/ESL/trainingFiles/AtGenericCacheWitheOperation/";
std::string output_csv = "DeadWritesIntoCache.csv";
int globalCachehite =0;
int globalCacheRequests =0;
int globalCacheInsertion =0;
int globalCacheEviction =0;
struct RegionStats {
    float confidenceScore = 1.0f;
    int misPredictionCount = 0;
    int correctDeadPredictionCount = 0;
    bool isLiveRegion = false;
    int totalLiveRegions =0;
     
    float confidence() const { return confidenceScore; }

    void penalize() {
        if (!isLiveRegion) {
            confidenceScore *= DECAY_FACTOR;
            misPredictionCount++;
            int total = misPredictionCount + correctDeadPredictionCount;
            float misRate = total ? (float)misPredictionCount / total : 0.0f;
            if (total >= MIN_REQUIRED_PREDICTIONS && misRate > MAX_ALLOWED_MISPREDICTION_RATE) {
                isLiveRegion = true;
                totalLiveRegions++;
               
            }
        }
    }

    void reward() {
        if (!isLiveRegion)
            confidenceScore = std::min(1.0f, confidenceScore + REWARD_FACTOR);
        correctDeadPredictionCount++;
    }

    bool canPredict() const {
        return !isLiveRegion && confidenceScore > CONFIDENCE_THRESHOLD;
    }
};

class SetAssociativeCache {
public:
    SetAssociativeCache(int numSets, int numWays) : sets(numSets), ways(numWays) {}

    bool contains(uint64_t address) {
        globalCacheRequests++;
        int setIdx = address % sets.size();
        auto& wayList = sets[setIdx];
        for (auto it = wayList.begin(); it != wayList.end(); ++it) {
            if (*it == address) {
                wayList.erase(it);
                wayList.push_front(address);
                 globalCachehite++;
                return true;
            }
        }
        return false;
    }

    void insert(uint64_t address) {
        int setIdx = address % sets.size();
        auto& wayList = sets[setIdx];
        globalCacheInsertion++;
        for (auto it = wayList.begin(); it != wayList.end(); ++it) {
            if (*it == address) {
                wayList.erase(it);
                wayList.push_front(address);
            // global variable  == 0;
           
                return;  /// cache hit
            }
        }
        if (wayList.size() >= ways)  // if set is full
        {
            wayList.pop_back();   // evict LRU
            globalCacheEviction++;
        }
        wayList.push_front(address);  // insert at MRU
    }

private:
    std::vector<std::list<uint64_t>> sets;
    int ways;
};

std::unordered_set<uint64_t> loadOracleDead(const std::string& file) {
    std::unordered_set<uint64_t> dead;
    std::ifstream in(file);
    std::string line;
    while (std::getline(in, line)) {
        auto comma = line.find(',');
        if (comma == std::string::npos) continue;
        try {
            uint64_t addr = std::stoull(line.substr(0, comma));
            int val = std::stoi(line.substr(comma + 1));
            if (val == 1) dead.insert(addr);
        } catch (...) { continue; }
    }
    return dead;
}

int main() {
    std::ofstream csvOut(output_csv);
    csvOut << "Trace,TotalReq,OracleDead,PredDead,TP,FP,FN,Precision,Recall,F1Score,DeadPred_Accuracy\n";
    
    for (const auto& entry : fs::directory_iterator(trace_folder)) {
        std::string fileName = entry.path().filename().string();
        std::ifstream file(trace_folder + "/" + fileName);
        if (!file.is_open()) continue;

        std::unordered_set<uint64_t> oracleDead = loadOracleDead(oracle_folder + "/" + fileName);
        std::unordered_map<uint64_t, std::pair<RegionStats, std::list<uint64_t>::iterator>> regionMap;
        std::unordered_map<uint64_t, std::unordered_set<uint64_t>> victimOffsets;
        std::list<uint64_t> lruList;
        std::unordered_set<uint64_t> predictedDead;

        SetAssociativeCache cache(NUM_SETS, NUM_WAYS);
            uint32_t regionERases =0;
        std::string line;
        int totalRequests = 0;
        const size_t victimCapacity = (1ULL << REGION_BITS);

        /*while (std::getline(file, line)) {
            if (line.empty()) continue;
            uint64_t address = std::stoull(line);
            totalRequests++;
                 if (cache.contains(address)) {
                    continue;  // Cache hit: no need to predict or insert
                }

            uint64_t regionID = address >> REGION_BITS;
            uint64_t offset = address & ((1ULL << REGION_BITS) - 1);

            // Manage LRU eviction of region
            if (regionMap.find(regionID) == regionMap.end()) {
                if (regionMap.size() >= MAX_ACTIVE_REGIONS) {
                    uint64_t evictID = lruList.back();
                    lruList.pop_back();
                    regionMap.erase(evictID);
                   
                    victimOffsets.erase(evictID);
                }
                lruList.push_front(regionID);
                regionMap[regionID].second = lruList.begin();
            } else {
                lruList.erase(regionMap[regionID].second);
                lruList.push_front(regionID);
                regionMap[regionID].second = lruList.begin();
            }

            RegionStats& stats = regionMap[regionID].first;
            auto& offsetSet = victimOffsets[regionID];

            if (stats.canPredict()) {  // if it is live and it has the confidence more than threshold
                 
                if (offsetSet.count(offset)) {
                    //  Mis-prediction: was predicted dead, accessed again
                    stats.penalize();
                    offsetSet.erase(offset);
                    cache.insert(address); // Insert only after second access
                    regionERases++;
                } else {
                    //  Predict dead (first time)
                    offsetSet.insert(offset);
                    predictedDead.insert(address);
                    stats.reward(); //  Option 2: reward on prediction
                       // std::cout<<"address "<<address<<" Region "<<regionID<<" OffsetSize "<<offsetSet.size()<<"\n";
                    if (offsetSet.size() > victimCapacity) {
                        offsetSet.erase(offsetSet.begin()); // Evict oldest offset
                    }
                }
            } else if (offsetSet.count(offset)) {
                // Region cannot predict but offset was in victim
                stats.penalize();
                offsetSet.erase(offset);
                cache.insert(address); // Cache after second access
            } else {
                cache.insert(address); // Insert normally if nothing else
            }
        }*/
while (std::getline(file, line)) {
    if (line.empty()) continue;

    std::istringstream iss(line);
    uint64_t address;
    bool isWrite;

    iss >> address >> isWrite;  // assumes space-separated values: <address> <isWrite>
    totalRequests++;

    if (cache.contains(address)) {
        continue;  // Cache hit: skip prediction/insertion
    }

    uint64_t regionID = address >> REGION_BITS;
    uint64_t offset = address & ((1ULL << REGION_BITS) - 1);

    // Manage LRU eviction of region
    if (regionMap.find(regionID) == regionMap.end()) {
        if (regionMap.size() >= MAX_ACTIVE_REGIONS) {
            uint64_t evictID = lruList.back();
            lruList.pop_back();
            regionMap.erase(evictID);
            victimOffsets.erase(evictID);
        }
        lruList.push_front(regionID);
        regionMap[regionID].second = lruList.begin();
    } else {
        lruList.erase(regionMap[regionID].second);
        lruList.push_front(regionID);
        regionMap[regionID].second = lruList.begin();
    }

    RegionStats& stats = regionMap[regionID].first;
    auto& offsetSet = victimOffsets[regionID];

    if (stats.canPredict()) {
        if (offsetSet.count(offset)) {
            // Mis-prediction
            stats.penalize();
            offsetSet.erase(offset);
            cache.insert(address);
            regionERases++;
        } else {
            // Predict dead (first time)
            offsetSet.insert(offset);
            predictedDead.insert(address);
            stats.reward();

            if (isWrite) {
                cache.insert(address);  // insert into cache only if it's a write
            }

            if (offsetSet.size() > victimCapacity) {
                offsetSet.erase(offsetSet.begin());
            }
        }
    } else if (offsetSet.count(offset)) {
        // Region can't predict but offset seen before
        stats.penalize();
        offsetSet.erase(offset);
        cache.insert(address);
    } else {
        // Normal insertion if not predicted dead
        cache.insert(address);
    }
}
        // Metrics
        int TP = 0, FP = 0, FN = 0;
        for (auto addr : predictedDead) {
            if (oracleDead.count(addr)) TP++;
            else FP++;
        }
        for (auto addr : oracleDead) {
            if (!predictedDead.count(addr)) FN++;
        }

        float precision = (TP + FP) ? (float)TP / (TP + FP) : 0;
        float recall = (TP + FN) ? (float)TP / (TP + FN) : 0;
        float f1 = (precision + recall) ? 2 * precision * recall / (precision + recall) : 0;

        csvOut << fileName << "," << totalRequests << "," << oracleDead.size() << ","
               << predictedDead.size() << "," << TP << "," << FP << "," << FN << ","
               << std::fixed << std::setprecision(4)
               << precision << "," << recall << "," << f1 << "," << precision << "\n";
               std::cout << "regiionErases " << regionERases << "\n";
    }

    csvOut.close();
    std::cout<<"CacheRequests "<<globalCacheRequests<< " CacheHits "<<globalCachehite<<" Hitrate "<<((float)globalCachehite/globalCacheRequests)*100<<"\n";
    std::cout<<"CacheInsertions "<<globalCacheInsertion<< " CacheEviction "<<globalCacheEviction<<"\n";

    std::cout << "✅ Done. Output saved to " << output_csv << "\n";
      
    return 0;
}