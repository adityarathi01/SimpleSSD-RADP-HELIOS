#include <iostream>
#include <fstream>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <sstream>
#include <vector>
#include <iomanip>

constexpr int REGION_BITS = 20; // 1MB region
constexpr float CONFIDENCE_THRESHOLD = 0.6f;
constexpr float DEAD_RATIO_THRESHOLD = 0.85f;

struct RegionStats {
    int totalPredictions = 0;
    int correctPredictions = 0;
    int totalAddresses = 0;
    int deadAddresses = 0;

    float doaProbability() const {
        return totalAddresses > 0 ? (float)deadAddresses / totalAddresses : 0.0f;
    }

    float confidence() const {
        return totalPredictions > 0 ? (float)correctPredictions / totalPredictions : 1.0f;
    }
};

int main() {
    std::string inputFile = "/home/waqar/MLCache/ESL/trainingFiles/AccessCountOfFileAtICL/2016021615-LUN0.csv.txt";
    std::ifstream file(inputFile);
    if (!file.is_open()) {
        std::cerr << "Error opening file: " << inputFile << std::endl;
        return 1;
    }

    std::unordered_map<uint64_t, std::unordered_set<uint64_t>> regionOffsetHistory;
    std::unordered_map<uint64_t, RegionStats> regionStats;

    int TP = 0, FP = 0, TN = 0, FN = 0;

    std::string line;
    while (std::getline(file, line)) {
        std::stringstream ss(line);
        std::string addrStr, countStr;
        std::getline(ss, addrStr, ',');
        std::getline(ss, countStr);

        uint64_t address = std::stoull(addrStr);
        int count = std::stoi(countStr);
        bool actualIsDead = (count == 1);

        uint64_t regionID = address >> REGION_BITS;
        uint64_t offset = address & ((1ULL << REGION_BITS) - 1);

        RegionStats& stats = regionStats[regionID];
        bool offsetSeenBefore = regionOffsetHistory[regionID].count(offset);
       if (!offsetSeenBefore) {
    std::cout << "Address: " << address 
            << " ,[NEW] RegionID: " << regionID 
              << ", Offset: " << offset << "\n";
} else {
    std::cout << "[REPEAT] RegionID: " << regionID 
              << ", Offset: " << offset << "\n";
}
        // Enhanced prediction logic
        bool useConfidence = stats.confidence() > CONFIDENCE_THRESHOLD;
        bool useDeadRatio = stats.doaProbability() > DEAD_RATIO_THRESHOLD;
        bool predictedDead = (!offsetSeenBefore && (useConfidence || useDeadRatio));
         
            // std::cout << "Address: " << address 
            //   << " | RegionID: " << regionID 
            //   << " | offset: " << offset 
            //   << " | offsetSeenBefore: " << offsetSeenBefore 
            //   << " | useConfidence: " << useConfidence 
            //   << " | useDeadRatio: " << useDeadRatio
            //   //<< " | stats.totalAddresses: " << stats.totalAddresses
            //   << " | predictedDead: " << predictedDead
            //   << "\n";

        // Evaluation
        stats.totalPredictions++;
        if ((predictedDead && actualIsDead) || (!predictedDead && !actualIsDead)) {
            stats.correctPredictions++;
        }

        if (predictedDead && actualIsDead) TP++;
        else if (predictedDead && !actualIsDead) FP++;
        else if (!predictedDead && !actualIsDead) TN++;
        else if (!predictedDead && actualIsDead) FN++;

        // Update region stats
        stats.totalAddresses++;
        if (actualIsDead) stats.deadAddresses++;

        // Track offset
        regionOffsetHistory[regionID].insert(offset);
    }

    // Output metrics
    int total = TP + FP + TN + FN;
    float accuracy = (float)(TP + TN) / total;
    float precision = TP + FP > 0 ? (float)TP / (TP + FP) : 0;
    float recall = TP + FN > 0 ? (float)TP / (TP + FN) : 0;
    float f1 = (precision + recall > 0) ? 2 * precision * recall / (precision + recall) : 0;

    std::cout << "\n--- Global Evaluation ---\n";
    std::cout << "TP: " << TP << "  FP: " << FP << "  TN: " << TN << "  FN: " << FN << "\n";
    std::cout << std::fixed << std::setprecision(4);
    std::cout << "Accuracy:  " << accuracy << "\n";
    std::cout << "Precision: " << precision << "\n";
    std::cout << "Recall:    " << recall << "\n";
    std::cout << "F1 Score:  " << f1 << "\n";

    std::cout << "\n--- Region Summary (Top 10) ---\n";
    int count = 0;
    for (const auto& entry : regionStats) {
        if (++count > 100) break;
        std::cout << "RegionID: " << entry.first
                  << " | DeadRatio: " << entry.second.doaProbability()
                  << " | Confidence: " << entry.second.confidence()
                  << " | Pages: " << entry.second.totalAddresses << "\n";
    }

    return 0;
}
