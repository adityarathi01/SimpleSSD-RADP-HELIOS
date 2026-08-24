#include <iostream>
#include <fstream>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <sstream>
#include <vector>
#include <iomanip>

constexpr int REGION_BITS = 20; // 1MB region
constexpr float DEAD_RATIO_THRESHOLD = 0.8;
constexpr int MIN_SAMPLES_FOR_PREDICTION = 10;

struct RegionStats {
    int totalPredictions = 0;
    int correctPredictions = 0;
    int totalAddresses = 0;
    int deadAddresses = 0;

    float doaProbability() const {
        return totalAddresses > 0 ? static_cast<float>(deadAddresses) / totalAddresses : 0.0f;
    }

    float confidence() const {
        return totalPredictions > 0 ? static_cast<float>(correctPredictions) / totalPredictions : 1.0f;
    }
};

using OffsetFrequencyMap = std::unordered_map<uint64_t, int>;

int main() {
    std::string inputFile = "/home/waqar/MLCache/ESL/trainingFiles/AccessCountOfFileAtICL/2016021615-LUN0.csv.txt";
    std::ifstream file(inputFile);
    if (!file.is_open()) {
        std::cerr << "Error opening file: " << inputFile << std::endl;
        return 1;
    }

    std::unordered_map<uint64_t, std::unordered_set<uint64_t>> regionOffsetHistory;
    std::unordered_map<uint64_t, OffsetFrequencyMap> regionOffsetFreq;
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
        OffsetFrequencyMap& offsetFreq = regionOffsetFreq[regionID];
        std::unordered_set<uint64_t>& offsetSet = regionOffsetHistory[regionID];

        bool seenOffsetBefore = offsetSet.count(offset) > 0;

        // === PREDICTION LOGIC ===
        bool predictedDead = false;
        if (!seenOffsetBefore && stats.totalAddresses >= MIN_SAMPLES_FOR_PREDICTION) {
            if (stats.doaProbability() > DEAD_RATIO_THRESHOLD) {
                predictedDead = true;
            }
        }

        // Accuracy Tracking
        stats.totalPredictions++;
        if ((predictedDead && actualIsDead) || (!predictedDead && !actualIsDead)) {
            stats.correctPredictions++;
        }

        // Confusion Matrix
        if (predictedDead && actualIsDead) TP++;
        else if (predictedDead && !actualIsDead) FP++;
        else if (!predictedDead && !actualIsDead) TN++;
        else if (!predictedDead && actualIsDead) FN++;

        // Update Region Stats
        stats.totalAddresses++;
        if (actualIsDead) stats.deadAddresses++;

        // Update offset history
        offsetSet.insert(offset);
        offsetFreq[offset]++;
    }

    // Final Stats
    int total = TP + FP + TN + FN;
    float accuracy = static_cast<float>(TP + TN) / total;
    float precision = TP + FP > 0 ? static_cast<float>(TP) / (TP + FP) : 0.0f;
    float recall = TP + FN > 0 ? static_cast<float>(TP) / (TP + FN) : 0.0f;
    float f1 = (precision + recall > 0) ? 2 * precision * recall / (precision + recall) : 0.0f;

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
        if (++count > 10) break;
        uint64_t regionID = entry.first;
        const RegionStats& rs = entry.second;
        std::cout << "RegionID: " << regionID
                  << " | DeadRatio: " << rs.doaProbability()
                  << " | Confidence: " << rs.confidence()
                  << " | Pages: " << rs.totalAddresses
                  << "\n";
    }

    return 0;
}
