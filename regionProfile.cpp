#include <iostream>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <map>
#include <vector>
#include <string>
#include <iomanip>
#include <filesystem>
constexpr int REGION_BITS = 5;  // Changeable: controls region size
//namespace fs = std::filesystem;
int main() {
    std::string inputFile = "/home/waqar/MLCache/ESL/trainingFiles/AccessCountOfFileAtICL/stg_0.txt";
     
  std::ifstream file(inputFile);
    if (!file.is_open()) {
        std::cerr << "Error opening file: " << inputFile << "\n";
        return 1;
    }

 
  
    // Map: regionID -> (offset -> access count)
    std::unordered_map<uint64_t, std::unordered_map<uint64_t, int>> regionOffsetAccess;
std::unordered_map<uint64_t,uint32_t> numOfRegions;
    std::string line;
    int totalLines = 0;

    while (std::getline(file, line)) {
        if (line.empty()) continue;
        uint64_t address = std::stoull(line);

        uint64_t regionID = address >> REGION_BITS;
        uint64_t offset = address & ((1ULL << REGION_BITS) - 1);
        numOfRegions[regionID]++;
        regionOffsetAccess[regionID][offset]++;
        totalLines++;
    }

    file.close();

    // Counters
    int totalRegions = regionOffsetAccess.size();
    int fullyDead = 0, fullyLive = 0, mixed = 0;
    double totalDeadRatio = 0.0;

    // CSV output (optional)
    std::ofstream csvOut("region_profile.csv");
    csvOut << "RegionID,TotalOffsets,DeadOffsets,DeadRatio,Classification\n";

    for (const auto& [regionID, offsetMap] : regionOffsetAccess) {
        int totalOffsets = offsetMap.size();
        int deadOffsets = 0;

        for (const auto& [offset, count] : offsetMap) {
            if (count == 1) deadOffsets++;
        }

        double deadRatio = totalOffsets > 0 ? static_cast<double>(deadOffsets) / totalOffsets : 0.0;
        std::string classification;

        if (deadRatio >= 0.9) {
            classification = "FullyDead";
            fullyDead++;
        } else if (deadRatio <= 0.1) {
            classification = "FullyLive";
            fullyLive++;
        } else {
            classification = "Mixed";
            mixed++;
        }

        totalDeadRatio += deadRatio;

        csvOut << regionID << "," << totalOffsets << "," << deadOffsets << ","
               << std::fixed << std::setprecision(3) << deadRatio << "," << classification << "\n";
    }

    csvOut.close();

    std::cout << "\n--- Region-wise Profile Report ---\n";
    std::cout << "Total Regions: " << numOfRegions.size() << "\n";
    std::cout << "Total Address Accesses: " << totalLines << "\n";
    std::cout << "Total Regions: " << totalRegions << "\n";
    std::cout << "  Fully Dead Regions   : " << fullyDead << "\n";
    std::cout << "  Fully Live Regions   : " << fullyLive << "\n";
    std::cout << "  Mixed Regions        : " << mixed << "\n";
    std::cout << "Average Dead Ratio     : " << std::fixed << std::setprecision(3)
              << (totalRegions > 0 ? totalDeadRatio / totalRegions : 0.0) << "\n";
    std::cout << "Region-wise CSV saved as: region_profile.csv\n";
    
    return 0;
}
