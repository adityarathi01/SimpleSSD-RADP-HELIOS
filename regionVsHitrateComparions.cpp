// All includes and constants remain the same...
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
// std::string oracle_folder = "/home/waqar/MLCache/ESL/trainingFiles/AccessCountOfFileAtICLUnique/";
// std::string output_csv = "region7cacheinsertion_reward_on_prediction_lru.csv";
// std::string trace_folder = "/home/waqar/MLCache/ESL/trainingFiles/AccessCountOfFileAtICL/";
std::string oracle_folder = "/home/waqar/MLCache/ESL/trainingFiles/AccessCountOfFileAtICLUnique/";
//std::string oracle_folder = "/home/waqar/MLCache/ESL/trainingFiles/AccountCountOracleTest/";
//std::string trace_folder = "/home/waqar/MLCache/ESL/trainingFiles/AtGenericCacheWitheOperationTest/";
std::string trace_folder = "/home/waqar/MLCache/ESL/trainingFiles/AtGenericCacheWitheOperation/";
std::string output_csv = "DeadWritesIntoCacheVsBaselineLRU.csv";
int cacheIntersertions = 0;
int cacheEvictions = 0;
int cacheRequests  =0;
int cacheHit = 0;
int cacheBypass = 0;
 int cacheMisses = 0;
 int totalWriteRequests = 0;
 int totalReadRequests = 0;
 int insertPoints[4]= {0};
 int hits[2]= {0};
 int misses[2] = {0};
// std::string oracle_folder = "/home/waqar/MLCache/ESL/trainingFiles/AccountCountOracleTest/";
// std::string trace_folder = "/home/waqar/MLCache/ESL/trainingFiles/testAccessFile/";
// std::string output_csv = "region7cacheinsertion_reward_on_prediction_lru.csv";
struct RegionStats {
    float confidenceScore = 1.0f;
    int misPredictionCount = 0;
    int correctDeadPredictionCount = 0;
    bool isLiveRegion = false;

    float confidence() const { return confidenceScore; }

    void penalize() {
        if (!isLiveRegion) {
            confidenceScore *= DECAY_FACTOR;
            misPredictionCount++;
            int total = misPredictionCount + correctDeadPredictionCount;
            float misRate = total ? (float)misPredictionCount / total : 0.0f;
            if (total >= MIN_REQUIRED_PREDICTIONS && misRate > MAX_ALLOWED_MISPREDICTION_RATE) {
                isLiveRegion = true;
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
        cacheRequests++;

        int setIdx = address % sets.size();
        auto& wayList = sets[setIdx];
        for (auto it = wayList.begin(); it != wayList.end(); ++it) {
            if (*it == address) {
                wayList.erase(it);
                wayList.push_front(address);
                return true;
            }
        }
        return false;
    }

    void insert(uint64_t address) {
        cacheIntersertions++;
        int setIdx = address % sets.size();
        auto& wayList = sets[setIdx];
        for (auto it = wayList.begin(); it != wayList.end(); ++it) {
            if (*it == address) {
                wayList.erase(it);
                wayList.push_front(address);
               
                return;
            }
        }
        if (wayList.size() >= ways)
        {
                wayList.pop_back();
                cacheEvictions++;
        }
            
        wayList.push_front(address);
    }

private:
    std::vector<std::list<uint64_t>> sets;
    int ways;
};
void resetValues()
{
    cacheEvictions = cacheHit = cacheIntersertions = cacheRequests =cacheBypass = cacheMisses = 0;
    insertPoints[3] ={0};
    totalWriteRequests = 0;
    totalReadRequests  = 0;
    hits[2] ={0};
    misses[2]=  {0};
}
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
    csvOut << "Trace,Mode,TotalReq,OracleDead,PredDead,TP,FP,FN,Precision,Recall,F1Score,DeadPred_Accuracy,writeHits,readHits,writeMiss,ReadMiss,CacheHits,CacheHitRate\n";

    for (const auto& entry : fs::directory_iterator(trace_folder)) {
        std::string fileName = entry.path().filename().string();

        for (bool enablePrediction : {false,true}) { //false,
            std::ifstream file(trace_folder + "/" + fileName);
            if (!file.is_open()) continue;

            std::unordered_set<uint64_t> oracleDead = loadOracleDead(oracle_folder + "/" + fileName);
            std::unordered_map<uint64_t, std::pair<RegionStats, std::list<uint64_t>::iterator>> regionMap;
            std::unordered_map<uint64_t, std::unordered_set<uint64_t>> victimOffsets;
            std::list<uint64_t> lruList;
            std::unordered_set<uint64_t> predictedDead;

            SetAssociativeCache cache(NUM_SETS, NUM_WAYS);

            std::string line;
            int totalRequests = 0;
            int cacheHits = 0;
            const size_t victimCapacity = (1ULL << REGION_BITS);

            while (std::getline(file, line)) {
                if (line.empty()) continue;
                 std::stringstream ss(line);
                std::string addrStr, writeFlagStr;

                if (!std::getline(ss, addrStr, ',')) continue;
                if (!std::getline(ss, writeFlagStr, ',')) continue;

                uint64_t address = std::stoull(addrStr);
                bool isWrite = (writeFlagStr == "true" || writeFlagStr == "1");
                //std::cout<<"Address "<< address <<" bool "<<isWrite<<"\n";
                totalRequests++;
                
                // if(totalRequests > 100000)
                // {
                //     break;
                // }

                if (cache.contains(address)) {
                    cacheHits++;
                    cacheHit++;
                    if(isWrite)
                    {
                        hits[0]++;
                    }
                    else{
                        hits[1]++;
                    }
                    continue;
                }
                    cacheMisses++;
                    if(isWrite)
                    {
                        misses[0]++;
                    }
                    else{
                        misses[1]++;
                    }
                    
                    if(isWrite)
                {
                    totalWriteRequests++;
                }
                else{
                    totalReadRequests++;
                }
                if (!enablePrediction) {
                    // Baseline LRU cache: insert everything
                    cache.insert(address);

                    continue;
                }
                //cacheBypass++;
                uint64_t regionID = address >> REGION_BITS;
                uint64_t offset = address & ((1ULL << REGION_BITS) - 1);

                // Manage region LRU eviction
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

                if (stats.canPredict()) {  // if it is dead
                    if (offsetSet.count(offset)) { // miss prediction
                        stats.penalize();
                        offsetSet.erase(offset);
                        cache.insert(address);
                        insertPoints[0]++;
                    } else {  /// corect prediction
                        offsetSet.insert(offset);
                        predictedDead.insert(address);
                        stats.reward();
                        
                                if (isWrite) {
                        cache.insert(address);
                        insertPoints[3]++;  // insert into cache only if it's a write
                    }
                        if (offsetSet.size() > victimCapacity)
                            offsetSet.erase(offsetSet.begin());
                    }
                } else if (offsetSet.count(offset)) {  // region is live 
                    stats.penalize();
                    offsetSet.erase(offset);
                    cache.insert(address);
                   if( stats.isLiveRegion)
                    insertPoints[1]++;
                } else {  // region is live and the offset is not in it
                    insertPoints[2]++;
                    cache.insert(address);
                }
            }

            // Prediction Metrics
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
            float hitRate = (totalRequests > 0) ? (float)cacheHits / totalRequests : 0;
            //float bypass
            csvOut << fileName << "," << (enablePrediction ? "WithPrediction" : "WithoutPrediction") << ","
                   << totalRequests << "," << oracleDead.size() << "," << predictedDead.size() << ","
                   << TP << "," << FP << "," << FN << ","
                   << std::fixed << std::setprecision(4)
                   << precision << "," << recall << "," << f1 << "," << precision << ","<<hits[0]<<","<<hits[1]<<","<<misses[0]<<","<<misses[1]<<","
                   << cacheHits << "," << hitRate << "\n";
        std::cout<<fileName << " cacheRequests "<<cacheRequests<< " cacheMisses "<<cacheMisses<<" CacheInsertions "<<cacheIntersertions<<" CacheEvictions "<<cacheEvictions<<" Hitrate"<< hitRate<<"\n";
        std::cout<< fileName <<" missprediction "<<insertPoints[0]<< " regionLiveAndOffset "<<insertPoints[1]<<" regionLive "<<insertPoints[2]<<  " bypasses "<<insertPoints[3]<< " TWR "<<totalWriteRequests <<" TRR "<<totalReadRequests<<"\n";
        std::cout<< fileName <<" Writehits "<<hits[0]<< " readhits "<<hits[1]<<" WriteMiss "<<misses[0]<<  " ReadMisses "<<misses[1]<< "\n";

        resetValues();
        }
    }
    csvOut.close();
    std::cout << "✅ Done. Results written to: " << output_csv << "\n";
    return 0;
}
