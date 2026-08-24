#include <iostream>
#include <fstream>
#include <unordered_map>
#include <string>
#include <sstream>
#include <vector>
#include <iomanip>

constexpr int REGION_BITS = 20; // 1MB region (change as needed)

struct RegionStats {
    int totalAddresses = 0;
    int deadAddresses = 0;
};

uint64_t getRegionID(uint64_t address) {
    return address >> REGION_BITS;
}

int main() {
    std::string inputFile = "/home/waqar/MLCache/ESL/trainingFiles/AccessCountOfFileAtICL/2016021615-LUN0.csv.txt"; // path to your input file
    std::ifstream file(inputFile);

    if (!file.is_open()) {
        std::cerr << "Error opening file: " << inputFile << std::endl;
        return 1;
    }

    std::unordered_map<uint64_t, RegionStats> regionMap;
    std::unordered_map<uint64_t, int> addressSeen;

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

        uint64_t regionID = getRegionID(address);
        RegionStats &stats = regionMap[regionID];
         
        // Prediction: if region has high dead rate (e.g., >80%), assume DoA
        float doaProb = 0.0;
        if (stats.totalAddresses > 0) {
            doaProb = static_cast<float>(stats.deadAddresses) / stats.totalAddresses;
        }
        bool predictedDead = (doaProb > 0.8);
            std::cout << "Address: " << address 
              << " | RegionID: " << regionID 
              << " | AccessCount: " << count 
              << " | doaProb: " << doaProb 
              << " | stats.deadAddresses: " << stats.deadAddresses 
              << " | stats.totalAddresses: " << stats.totalAddresses
              << " | predictedDead: " << predictedDead
              << "\n";
        // Evaluation
        if (predictedDead && actualIsDead) TP++;
        else if (predictedDead && !actualIsDead) FP++;
        else if (!predictedDead && !actualIsDead) TN++;
        else if (!predictedDead && actualIsDead) FN++;

        // Update region stats based on ground truth
        stats.totalAddresses++;
        if (actualIsDead) stats.deadAddresses++;
    }

    // Metrics
    int total = TP + TN + FP + FN;
    float accuracy = static_cast<float>(TP + TN) / total;
    float precision = TP + FP > 0 ? static_cast<float>(TP) / (TP + FP) : 0;
    float recall = TP + FN > 0 ? static_cast<float>(TP) / (TP + FN) : 0;
    float f1 = precision + recall > 0 ? 2 * precision * recall / (precision + recall) : 0;

    std::cout << "Results:\n";
    std::cout << "TP: " << TP << "  FP: " << FP << "  TN: " << TN << "  FN: " << FN << "\n";
    std::cout << std::fixed << std::setprecision(4);
    std::cout << "Accuracy:  " << accuracy << "\n";
    std::cout << "Precision: " << precision << "\n";
    std::cout << "Recall:    " << recall << "\n";
    std::cout << "F1 Score:  " << f1 << "\n";

    return 0;
}
