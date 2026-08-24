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
#include <filesystem>

namespace fs = std::filesystem;

// === Configuration Parameters ===
constexpr int REGION_BITS = 15;
constexpr float CONFIDENCE_THRESHOLD = 0.55f;
constexpr float DECAY_FACTOR = 0.9f;
constexpr float REWARD_FACTOR = 0.07f;
constexpr int VICTIM_BUFFER_SIZE = 5000;
constexpr int REACTIVATION_THRESHOLD = 5;
constexpr float REACTIVATION_CONFIDENCE = 0.5f;
constexpr int NUM_SETS = 128;
constexpr int NUM_WAYS = 128;
constexpr int MIN_REQUIRED_PREDICTIONS = 8;
constexpr float MAX_ALLOWED_MISPREDICTION_RATE = 0.1f;

// === Oracle Loader ===
std::unordered_set<uint64_t> loadOracleDead(const std::string& oracleFilePath) {
    std::unordered_set<uint64_t> oracleDead;
    std::ifstream infile(oracleFilePath);
    std::string line;
    while (std::getline(infile, line)) {
        size_t comma = line.find(',');
        if (comma == std::string::npos) continue;
        try {
            uint64_t addr = std::stoull(line.substr(0, comma));
            int count = std::stoi(line.substr(comma + 1));
            if (count == 1)
                oracleDead.insert(addr);
        } catch (...) { continue; }
    }
    return oracleDead;
}

struct RegionStats {
    float confidenceScore = 1.0f;
    int misPredictionCount = 0;
    int correctDeadPredictionCount = 0;
    bool isLiveRegion = false;
    int reactivationCandidates = 0;
    int wrongLivePredictions = 0;

    float confidence() const { return confidenceScore; }

    void penalize(uint64_t regionId, std::unordered_set<uint64_t>& liveRegions) {
        if (!isLiveRegion) {
            confidenceScore *= DECAY_FACTOR;
            misPredictionCount++;
            int total = misPredictionCount + correctDeadPredictionCount;
            float misRate = total ? static_cast<float>(misPredictionCount) / total : 0.0f;
            if (total >= MIN_REQUIRED_PREDICTIONS && misRate > MAX_ALLOWED_MISPREDICTION_RATE) {
                isLiveRegion = true;
                liveRegions.insert(regionId);
            }
        } else {
            wrongLivePredictions++;
            if (wrongLivePredictions >= REACTIVATION_THRESHOLD) {
                isLiveRegion = false;
                confidenceScore = REACTIVATION_CONFIDENCE;
                wrongLivePredictions = misPredictionCount = correctDeadPredictionCount = 0;
            }
        }
    }

    void reward(bool fromLiveRegion = false) {
        if (!isLiveRegion) confidenceScore = std::min(1.0f, confidenceScore + REWARD_FACTOR);
        correctDeadPredictionCount++;
        if (fromLiveRegion && ++reactivationCandidates >= REACTIVATION_THRESHOLD) {
            isLiveRegion = false;
            confidenceScore = REACTIVATION_CONFIDENCE;
            reactivationCandidates = 0;
        }
    }

    bool canPredict() const { return !isLiveRegion && confidenceScore > CONFIDENCE_THRESHOLD; }
};

class SetAssociativeCache {
public:
    SetAssociativeCache(int numSets, int numWays) : sets(numSets), ways(numWays), hitCount(0), missCount(0) {}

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
        int setIdx = address % sets.size();
        auto& wayList = sets[setIdx];
        for (auto it = wayList.begin(); it != wayList.end(); ++it) {
            if (*it == address) {
                wayList.erase(it);
                wayList.push_front(address);
                return;
            }
        }
        if (wayList.size() >= ways) wayList.pop_back();
        wayList.push_front(address);
    }

    int getHitCount() const { return hitCount; }
    int getMissCount() const { return missCount; }

private:
    std::vector<std::list<uint64_t>> sets;
    int ways;
    int hitCount;
    int missCount;
};

int main() {
    std::string folderPath = "/home/aditya/Desktop/SSD/ESL/new_predictor/incomingreq";
    std::string oracleFolder = "/home/aditya/Desktop/SSD/ESL/new_predictor/updated_oracle";
    std::vector<std::string> inputFiles;

    for (const auto& entry : fs::directory_iterator(folderPath)) {
        if (entry.path().extension() == ".txt") inputFiles.push_back(entry.path().filename().string());
    }

    std::ofstream summaryFile("summary_results.txt");

    for (const auto& fileName : inputFiles) {
        std::ifstream file(folderPath + "/" + fileName);
        if (!file.is_open()) continue;

        std::unordered_set<uint64_t> oracleDead = loadOracleDead(oracleFolder + "/" + fileName);
        std::unordered_map<uint64_t, RegionStats> regionStats;
        std::unordered_map<uint64_t, std::unordered_set<uint64_t>> victimCacheOffsets;
        std::unordered_set<uint64_t> liveRegions;
        std::unordered_set<uint64_t> predictedDead;

        SetAssociativeCache cache(NUM_SETS, NUM_WAYS);

        std::string line;
        int totalRequests = 0, deadPredictions = 0, livePredictions = 0, misPredictions = 0;

        while (std::getline(file, line)) {
            if (line.empty()) continue;
            uint64_t address = std::stoull(line);
            totalRequests++;

            if (cache.contains(address)) continue;

            uint64_t regionID = address >> REGION_BITS;
            uint64_t offset = address & ((1ULL << REGION_BITS) - 1);
            RegionStats& stats = regionStats[regionID];

            if (stats.isLiveRegion) {
                if (!victimCacheOffsets[regionID].count(offset))
                    stats.penalize(regionID, liveRegions);
                livePredictions++;
                cache.insert(address);
                continue;
            }

            auto& offsetSet = victimCacheOffsets[regionID];

            if (offsetSet.count(offset)) {
                stats.penalize(regionID, liveRegions);
                offsetSet.erase(offset);
                misPredictions++;
            } else if (stats.canPredict()) {
                offsetSet.insert(offset);
                predictedDead.insert(address);
                deadPredictions++;
            }

            if (offsetSet.size() > VICTIM_BUFFER_SIZE) {
                offsetSet.erase(offsetSet.begin());
                stats.reward(stats.isLiveRegion);
            }

            cache.insert(address);
        }

        // === Compute Metrics ===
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
        float f1_score = (precision + recall) ? 2 * precision * recall / (precision + recall) : 0;

        // === Output Summary ===
        summaryFile << "Trace: " << fileName << "\n";
        summaryFile << "  Total Requests: " << totalRequests << "\n";
        summaryFile << "  Dead Predictions: " << deadPredictions << ", Live Skipped: " << livePredictions << ", Mis: " << misPredictions << "\n";
        summaryFile << "  Oracle_Dead: " << oracleDead.size() << ", Predicted_Dead: " << predictedDead.size() << "\n";
        summaryFile << "  TP: " << TP << ", FP: " << FP << ", FN: " << FN << "\n";
        summaryFile << "  Precision: " << std::fixed << std::setprecision(4) << precision
                    << ", Recall: " << recall << ", F1_Score: " << f1_score << "\n\n";
    }

    summaryFile.close();
    return 0;
}