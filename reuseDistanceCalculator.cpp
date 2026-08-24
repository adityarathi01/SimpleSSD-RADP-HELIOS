#include <iostream>
#include <unordered_map>
#include <vector>
#include <fstream>
#include <sstream>
#include <string>

#define PAGE_SIZE 4096  // 4KB page size
#define MAX_WRITES 1000000 // Stop after 1M write requests

class ICL {
private:
    std::unordered_map<uint64_t, uint64_t> lastAccess; // Stores last access sequence number
    std::unordered_map<uint64_t, uint32_t> ReuseDistanceMap; // Stores reuse distances count
    uint32_t readCount = 0, writeCount = 0;
    uint64_t sequenceNumber = 0;

public:
    void processTraceFile(const std::string& filename);
    void computeCDF();
};

void ICL::processTraceFile(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "[ERROR] Could not open file: " << filename << std::endl;
        return;
    }

    std::string line;
    std::cout << "[INFO] Processing file: " << filename << std::endl;

    while (std::getline(file, line)) {
        std::istringstream ss(line);
        std::string operation, token;
        uint64_t byteAddress, requestSize;
        std::vector<std::string> tokens;
        
        while (ss >> token) {
            tokens.push_back(token);
        }

        if (tokens.size() < 9) continue;
        operation = tokens[6];
        byteAddress = std::stoull(tokens[7]);
        requestSize = std::stoull(tokens[9]);

        uint64_t startPage = byteAddress / PAGE_SIZE;
        uint64_t endPage = (byteAddress + requestSize - 1) / PAGE_SIZE;
            long long int myreuse = -1;
        for (uint64_t page = startPage; page <= endPage; page++) {
            sequenceNumber++;
            auto it = lastAccess.find(page);
            if (it != lastAccess.end()) {
                uint64_t reuseDistance = sequenceNumber - it->second -1;
                myreuse = reuseDistance;
                std::cout << "insider Page "<<page<<" LastAccess  "<<it->second<<" CurrentSeq "<<sequenceNumber<<" \n";
                ReuseDistanceMap[reuseDistance]++;
            }
            lastAccess[page] = sequenceNumber; // Update last access
            std::cout << "Page "<<page<<" ReUse "<<myreuse<<" \n";
            if (operation == "Write") {
                writeCount++;
                if (writeCount >= MAX_WRITES) {
                    std::cout << "[INFO] 1M Writes Reached! Stopping Processing.\n";
                    file.close();
                    return;
                }
            } else {
                readCount++;
            }
        }
        //sequenceNumber++;
    }
    file.close();
    printf("Total Reads: %u, Writes: %u\n", readCount, writeCount);
}

void ICL::computeCDF() {
    uint64_t totalReusedAccesses = 0, oneTimeReuse = 0;
    std::vector<uint64_t> binRanges = {10, 20, 50, 100, 200, 500, 2000, 10000, 20000, 50000, 100000};
    std::unordered_map<uint64_t, uint64_t> reuseBins;

    for (const auto& entry : ReuseDistanceMap) {
        totalReusedAccesses += entry.second;
        for (uint64_t bin : binRanges) {
            if (entry.first <= bin) {
                reuseBins[bin] += entry.second;
                break;
            }
        }
    }

    std::cout << "\n=== CDF of Reuse Distances ===\n";
    uint64_t cumulativeSum = 0;
    for (uint64_t bin : binRanges) {
        cumulativeSum += reuseBins[bin];
        double cdf = (totalReusedAccesses > 0) ? (double)cumulativeSum / totalReusedAccesses : 0;
        std::cout << "[CDF] Reuse Distance ≤ " << bin << " -> CDF: " << cdf << std::endl;
    }
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "[USAGE] " << argv[0] << " <trace_file_path>" << std::endl;
        return 1;
    }

    ICL icl;
    icl.processTraceFile(argv[1]);
    icl.computeCDF();
    return 0;
}
