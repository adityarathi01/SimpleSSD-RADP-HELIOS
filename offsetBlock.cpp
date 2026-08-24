#include <iostream>
#include <fstream>
#include <unordered_map>
#include <unordered_set>
#include <deque>
#include <vector>
#include <string>
#include <iomanip>
#include <algorithm>

constexpr int REGION_BITS = 15;         // Each region = 1MB
constexpr float CONFIDENCE_THRESHOLD = 0.6f;
constexpr float DECAY_FACTOR = 0.9f;
constexpr float REWARD_FACTOR = 0.05f;
constexpr int VICTIM_BUFFER_SIZE = 10000;

struct RegionStats {
    float confidenceScore = 1.0f;
    int misPredictionCount = 0;
    int correctDeadPredictionCount = 0;
    bool isLiveRegion = false;

    float confidence() const {
        return confidenceScore;
    }

    void penalize(uint64_t regionId, std::unordered_set<uint64_t>& liveRegions) {
        std::cout << "  Region " << regionId << " Alivd or Dead "<<isLiveRegion<<" .\n";
        if (isLiveRegion) return;
        confidenceScore *= DECAY_FACTOR;
        misPredictionCount++;
        std::cout << "   >> Penalizing Region: " << regionId << " new confidence = " << confidenceScore
                  << ", misPredCount = " << misPredictionCount << "\n";

       if (confidenceScore <= 0.1 || misPredictionCount >= 10) {
            isLiveRegion = true;
            liveRegions.insert(regionId);
            std::cout << "   >>> Region " << regionId << " declared LIVE due to low confidence.\n";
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

struct VictimEntry {
    uint64_t regionID;
    uint64_t offset;

    std::string key() const {
        return std::to_string(regionID) + ":" + std::to_string(offset);
    }
};

int main() {
    std::string inputFile = "/home/waqar/MLCache/ESL/trainingFiles/AccessCountOfFileAtICL/2016021615-LUN0.csv.txt";
    std::ifstream file(inputFile);
    if (!file.is_open()) {
        std::cerr << "Error opening file: " << inputFile << std::endl;
        return 1;
    }

    std::unordered_map<uint64_t, RegionStats> regionStats;
    std::unordered_map<uint64_t, std::unordered_set<uint64_t>> victimCacheOffsets;
    std::deque<VictimEntry> victimBuffer;
    std::unordered_map<std::string, int> victimLookup;
    std::unordered_set<uint64_t> liveRegions;

    std::string line;
    int totalRequests = 0;
    int deadPredictions = 0;
    int livePredictions = 0;
    int misPredictions = 0;

    while (std::getline(file, line)) {
        if (line.empty()) continue;
        uint64_t address = std::stoull(line);
        totalRequests++;

        uint64_t regionID = address >> REGION_BITS;
        uint64_t offset = address & ((1ULL << REGION_BITS) - 1);
        std::string key = std::to_string(regionID) + ":" + std::to_string(offset);

        RegionStats& stats = regionStats[regionID];

        if (stats.isLiveRegion) {
            livePredictions++;
            continue;
        }

        // === MIS-PREDICTION ===
        if (victimLookup.count(key)) {
            std::cout << "MIS-PREDICTION: Address " << address << " reused. Region: " << regionID << ", Offset: " << offset << "\n";
            stats.penalize(regionID, liveRegions);
            //victimLookup[key]++;
            victimLookup.erase(key);
                victimCacheOffsets[regionID].erase(offset);

                // Optionally: remove it from victimBuffer as well
                auto it = std::find_if(victimBuffer.begin(), victimBuffer.end(), [&](const VictimEntry& ve) {
                    return ve.regionID == regionID && ve.offset == offset;
                });
                if (it != victimBuffer.end()) {
                    victimBuffer.erase(it);
                }
                misPredictions++;
            continue;
        }

        // === DEAD PREDICTION ===
        if (victimCacheOffsets[regionID].count(offset) == 0 && stats.canPredict()) {
            std::cout << "PREDICT DEAD: Address " << address << " Region: " << regionID << ", Offset: " << offset << ", Conf: " << stats.confidence() << "\n";

            victimCacheOffsets[regionID].insert(offset);
            victimBuffer.push_back({regionID, offset});
            victimLookup[key] = 0;
            deadPredictions++;

            if (victimBuffer.size() > VICTIM_BUFFER_SIZE) {
                VictimEntry old = victimBuffer.front();
                victimBuffer.pop_front();
                std::string oldKey = old.key();

                if (victimLookup[oldKey] == 0) {
                    std::cout << "   >> TRUE DEAD: Region " << old.regionID << ", Offset " << old.offset << "\n";
                    regionStats[old.regionID].reward();
                }
                victimLookup.erase(oldKey);
                victimCacheOffsets[old.regionID].erase(old.offset);
            }
        }
    }

    // === Final Stats ===
    std::cout << "\n--- Final Evaluation ---\n";
    std::cout << "Total Requests: " << totalRequests << "\n";
    std::cout << "Dead Predictions Attempted: " << deadPredictions << "\n";
    std::cout << "Live Region Predictions Skipped: " << livePredictions << "\n";
    std::cout << "Total Mis-Predictions (Reused entries): " << misPredictions << "\n";
    std::cout << "Total Regions Declared LIVE: " << liveRegions.size() << "\n";

    int stillDead = 0;
    for (const auto& [regionID, stat] : regionStats) {
        if (!stat.isLiveRegion) stillDead++;
    }
    std::cout << "Regions Still Treated as DEAD: " << stillDead << "\n";
    std::cout << "Final Victim Buffer Size: " << victimBuffer.size() << "\n";
    return 0;
}
