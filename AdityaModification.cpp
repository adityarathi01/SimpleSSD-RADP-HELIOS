// // Enhanced Dead Address Predictor: Multi-Configuration Logging for Comparative Evaluation
#include <iostream>
#include <fstream>
#include <unordered_map>
#include <unordered_set>
#include <deque>
#include <vector>
#include <string>
#include <iomanip>
#include <algorithm>

// === CONFIGURABLE PARAMETERS ===
struct Config {
    float confidenceThreshold;
    float phtThreshold;
    int victimBufferSize;
    uint64_t reuseDistanceThreshold;
    std::string label;
};

constexpr int REGION_BITS = 15;
constexpr float DECAY_FACTOR = 0.9f;
constexpr float REWARD_FACTOR = 0.05f;
constexpr int HISTORY_WINDOW_SIZE = 32;
constexpr int PHT_SIZE = 1024;

struct RegionStats {
    float confidenceScore = 1.0f;
    int misPredictionCount = 0;
    std::deque<bool> predictionHistory;
    bool isLiveRegion = false;

    float smoothedConfidence() const {
        if (predictionHistory.empty()) return confidenceScore;
        return std::count(predictionHistory.begin(), predictionHistory.end(), true) / static_cast<float>(predictionHistory.size());
    }

    void penalize(uint64_t regionId, std::unordered_set<uint64_t>& liveRegions) {
        if (isLiveRegion) return;
        confidenceScore *= DECAY_FACTOR;
        misPredictionCount++;
        predictionHistory.push_back(false);
        if (predictionHistory.size() > HISTORY_WINDOW_SIZE)
            predictionHistory.pop_front();
        if ((confidenceScore <= 0.1f || misPredictionCount >= 10) && smoothedConfidence() < 0.4f) {
            isLiveRegion = true;
            liveRegions.insert(regionId);
        }
    }

    void reward() {
        if (!isLiveRegion) {
            confidenceScore = std::min(1.0f, confidenceScore + REWARD_FACTOR);
            predictionHistory.push_back(true);
            if (predictionHistory.size() > HISTORY_WINDOW_SIZE)
                predictionHistory.pop_front();
        }
    }

    bool canPredict(float threshold) const {
        return !isLiveRegion && confidenceScore > threshold && smoothedConfidence() > 0.5f;
    }
};

struct VictimEntry {
    uint64_t regionID;
    uint64_t offset;
    uint64_t timestamp;
    std::string key() const {
        return std::to_string(regionID) + ":" + std::to_string(offset);
    }
};

void runExperiment(const std::string& tracePath, const Config& config, std::ofstream& logFile) {
    std::ifstream file(tracePath);
    if (!file.is_open()) {
        std::cerr << "Failed to open: " << tracePath << std::endl;
        return;
    }

    std::unordered_map<uint64_t, int> oracleCount;
    std::vector<uint64_t> trace;
    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty()) {
            uint64_t addr = std::stoull(line);
            oracleCount[addr]++;
            trace.push_back(addr);
        }
    }

    std::unordered_map<uint64_t, RegionStats> regionStats;
    std::unordered_map<std::string, VictimEntry> victimLookup;
    std::unordered_map<uint64_t, std::unordered_set<uint64_t>> victimOffsets;
    std::deque<VictimEntry> buffer;
    std::unordered_set<uint64_t> liveRegions;
    std::vector<float> PHT(PHT_SIZE, 1.0f);

    int total = 0, predictedDead = 0, misPred = 0, liveSkip = 0, tp = 0;
    uint64_t now = 0;

    for (uint64_t addr : trace) {
        total++; now++;
        uint64_t region = addr >> REGION_BITS;
        uint64_t offset = addr & ((1ULL << REGION_BITS) - 1);
        std::string key = std::to_string(region) + ":" + std::to_string(offset);

        RegionStats& stat = regionStats[region];
        int phtIdx = (region ^ (offset >> 6)) & (PHT_SIZE - 1);

        if (stat.isLiveRegion && stat.smoothedConfidence() > 0.6f && stat.misPredictionCount < 2)
            stat.isLiveRegion = false;

        if (stat.isLiveRegion) { liveSkip++; continue; }

        if (victimLookup.count(key)) {
            uint64_t reuseDist = now - victimLookup[key].timestamp;
            if (reuseDist < config.reuseDistanceThreshold)
                stat.penalize(region, liveRegions);
            victimLookup.erase(key);
            victimOffsets[region].erase(offset);
            buffer.erase(std::remove_if(buffer.begin(), buffer.end(), [&](const VictimEntry& e) {
                return e.regionID == region && e.offset == offset;
            }), buffer.end());
            misPred++;
            continue;
        }

        if (victimOffsets[region].count(offset) == 0 && stat.canPredict(config.confidenceThreshold) && PHT[phtIdx] > config.phtThreshold) {
            victimOffsets[region].insert(offset);
            victimLookup[key] = {region, offset, now};
            buffer.push_back({region, offset, now});
            predictedDead++;
            uint64_t fullAddr = (region << REGION_BITS) | offset;
            if (oracleCount[fullAddr] == 1) tp++;
        }

        if ((int)buffer.size() > config.victimBufferSize) {
            VictimEntry evicted = buffer.front(); buffer.pop_front();
            std::string oldKey = evicted.key();
            if (victimLookup[oldKey].timestamp == evicted.timestamp && oracleCount[((evicted.regionID << REGION_BITS) | evicted.offset)] == 1)
                regionStats[evicted.regionID].reward();
            victimLookup.erase(oldKey);
            victimOffsets[evicted.regionID].erase(evicted.offset);
        }
    }

    int fn = 0;
    for (const auto& [addr, count] : oracleCount) if (count == 1) fn++;

    float precision = tp / (float)std::max(predictedDead, 1);
    float recall = tp / (float)std::max(fn, 1);

    logFile << "\n[Run: " << config.label << "]\n";
    logFile << "Total Requests: " << total << "\n";
    logFile << "Oracle Dead Addresses: " << fn << "\n";
    logFile << "Predicted Dead: " << predictedDead << "\n";
    logFile << "True Positives: " << tp << "\n";
    logFile << "Mis-Predictions: " << misPred << "\n";
    logFile << "Recall: " << std::fixed << std::setprecision(4) << recall << ", Precision: " << precision << "\n";
    logFile << "Live Regions: " << liveRegions.size() << ", Buffer Size: " << buffer.size() << "\n";
}

int main() {
    std::string inputPath = "/home/aditya/Desktop/SSD/ESL/2016021615-LUN0.csv.txt";
    std::ofstream resultLog("multi_run_log.txt");

    std::vector<Config> configs = {
        {0.60f, 0.60f, 10000, 1000, "Run1-Base"},
        {0.55f, 0.50f, 15000, 800, "Run2-MoreRecall"},
        {0.65f, 0.70f, 8000, 500, "Run3-MorePrecision"},
        {0.50f, 0.45f, 20000, 2000, "Run4-Aggressive"},
        {0.60f, 0.55f, 12000, 1500, "Run5-Balanced"}
    };

    for (const auto& cfg : configs) {
        runExperiment(inputPath, cfg, resultLog);
    }

    resultLog.close();
    std::cout << "Evaluation complete. Results in multi_run_log.txt\n";
    return 0;
}