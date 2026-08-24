#include <iostream>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <map>
#include <vector>
#include <string>
#include <iomanip>
#include <filesystem>  // C++17

namespace fs = std::filesystem;
constexpr int REGION_BITS = 5;

void profileFile(const std::string& inputFile, std::ofstream& csvOut) {
    std::ifstream file(inputFile);
    if (!file.is_open()) {
        std::cerr << "Error opening file: " << inputFile << "\n";
        return;
    }

    std::unordered_map<uint64_t, std::unordered_map<uint64_t, int>> regionOffsetAccess;
    std::string line;
    int totalLines = 0;

    while (std::getline(file, line)) {
        if (line.empty()) continue;
        uint64_t address = std::stoull(line);
        uint64_t regionID = address >> REGION_BITS;
        uint64_t offset = address & ((1ULL << REGION_BITS) - 1);
        regionOffsetAccess[regionID][offset]++;
        totalLines++;
    }
    file.close();

    std::string filename = fs::path(inputFile).filename().string();

    int fullyDead = 0, fullyLive = 0, mixed = 0;
    double totalDeadRatio = 0.0;

    for (const auto& [regionID, offsetMap] : regionOffsetAccess) {
        int totalOffsets = offsetMap.size();
        int deadOffsets = 0;

        for (const auto& [offset, count] : offsetMap) {
            if (count == 1) deadOffsets++;
        }

        double deadRatio = totalOffsets > 0 ? static_cast<double>(deadOffsets) / totalOffsets : 0.0;
        std::string classification;

        if (deadRatio >= 0.9) classification = "FullyDead", fullyDead++;
        else if (deadRatio <= 0.1) classification = "FullyLive", fullyLive++;
        else classification = "Mixed", mixed++;

        totalDeadRatio += deadRatio;

        csvOut << filename << "," << regionID << "," << totalOffsets << "," << deadOffsets << ","
               << std::fixed << std::setprecision(3) << deadRatio << "," << classification << "\n";
    }

    std::cout << "\n--- Region-wise Profile for " << filename << " ---\n";
    std::cout << "Total Address Accesses: " << totalLines << "\n";
    std::cout << "Total Regions         : " << regionOffsetAccess.size() << "\n";
    std::cout << "  Fully Dead Regions  : " << fullyDead << "\n";
    std::cout << "  Fully Live Regions  : " << fullyLive << "\n";
    std::cout << "  Mixed Regions       : " << mixed << "\n";
    std::cout << "  Avg. Dead Ratio     : " << std::fixed << std::setprecision(3)
              << (regionOffsetAccess.size() > 0 ? totalDeadRatio / regionOffsetAccess.size() : 0.0) << "\n";
}

int main(int argc, char* argv[]) {
    std::string folderPath;

    if (argc == 2) {
        folderPath = argv[1];
    } else {
        std::cerr << "Usage: " << argv[0] << " <folder_path>\n";
        return 1;
    }

    if (!fs::exists(folderPath) || !fs::is_directory(folderPath)) {
        std::cerr << "Invalid folder path: " << folderPath << "\n";
        return 1;
    }

    std::string outputFile = "combined_region_profile.csv";
    std::ofstream csvOut(outputFile);
    csvOut << "SourceFile,RegionID,TotalOffsets,DeadOffsets,DeadRatio,Classification\n";

    for (const auto& entry : fs::directory_iterator(folderPath)) {
        if (entry.is_regular_file()) {
            std::string filePath = entry.path().string();
            profileFile(filePath, csvOut);
        }
    }

    csvOut.close();
    std::cout << "\nCSV data written to: " << outputFile << "\n";

    return 0;
}
