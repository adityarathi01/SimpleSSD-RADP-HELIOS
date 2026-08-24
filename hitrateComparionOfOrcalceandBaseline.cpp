#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <list>
#include <vector>
#include <filesystem>
#include <iomanip>

namespace fs = std::filesystem;

const int NUM_SETS = 128;
const int NUM_WAYS = 128;

std::string trace_folder = "/home/waqar/MLCache/ESL/trainingFiles/AccessCountOfFileAtICL/";
std::string oracle_folder = "/home/waqar/MLCache/ESL/trainingFiles/AccessCountOfFileAtICLUnique/";
std::string output_file = "comparison_resultsofBaselineVsOPtimal.csv";

// --------------------- Cache Class ---------------------
class LRUCache {
public:
    struct Line { uint64_t tag; };

    LRUCache(int sets, int ways) : num_sets(sets), num_ways(ways) {
        cache.resize(num_sets);
    }

    bool contains(uint64_t addr) {
        uint64_t set = addr % num_sets;
        uint64_t tag = addr / num_sets;
        auto& lines = cache[set];
        for (auto it = lines.begin(); it != lines.end(); ++it) {
            if (it->tag == tag) {
                // Move to MRU
                Line hit = *it;
                lines.erase(it);
                lines.push_front(hit);
                return true;
            }
        }
        return false;
    }

    void insert(uint64_t addr) {
        uint64_t set = addr % num_sets;
        uint64_t tag = addr / num_sets;
        auto& lines = cache[set];

        // Prevent duplicates
        for (auto it = lines.begin(); it != lines.end(); ++it) {
            if (it->tag == tag) {
                lines.erase(it);
                lines.push_front({tag});
                return;
            }
        }

        if ((int)lines.size() >= num_ways)
            lines.pop_back(); // Evict LRU
        lines.push_front({tag}); // Insert MRU
    }

private:
    int num_sets, num_ways;
    std::vector<std::list<Line>> cache;
};

// ------------------- Oracle Access Count -------------------
std::unordered_map<uint64_t, int> loadOracle(const std::string& path) {
    std::unordered_map<uint64_t, int> map;
    std::ifstream file(path);
    std::string line;
    while (std::getline(file, line)) {
        size_t comma = line.find(',');
        if (comma == std::string::npos) continue;
        uint64_t addr = std::stoull(line.substr(0, comma));
        int count = std::stoi(line.substr(comma + 1));
        map[addr] = count;
    }
    return map;
}

// --------------------- Main Logic ---------------------
int main() {
    std::ofstream out_csv(output_file);
    out_csv << "File,Total,Hits_Baseline,HitRate_Baseline(%),Hits_Oracle,HitRate_Oracle(%)\n";

    for (const auto& file : fs::directory_iterator(trace_folder)) {
        std::string filename = file.path().filename().string();
        std::ifstream trace(trace_folder + "/" + filename);
        std::unordered_map<uint64_t, int> oracle = loadOracle(oracle_folder + "/" + filename);

        LRUCache baseline_cache(NUM_SETS, NUM_WAYS);
        LRUCache oracle_cache(NUM_SETS, NUM_WAYS);

        int total = 0, baseline_hits = 0, oracle_hits = 0;
        std::string line;

        while (std::getline(trace, line)) {
            if (line.empty()) continue;
            uint64_t addr = std::stoull(line);
            total++;

            // Baseline: always insert on miss
            if (baseline_cache.contains(addr))
                baseline_hits++;
            else
                baseline_cache.insert(addr);

            // Oracle: insert only if access count > 1
            if (oracle_cache.contains(addr))
                oracle_hits++;
            else if (oracle[addr] > 1)
                oracle_cache.insert(addr);
            // else bypass
        }

        float baseline_rate = (total == 0) ? 0.0f : (100.0f * baseline_hits / total);
        float oracle_rate = (total == 0) ? 0.0f : (100.0f * oracle_hits / total);

        out_csv << filename << "," << total << "," << baseline_hits << ","
                << std::fixed << std::setprecision(2) << baseline_rate << ","
                << oracle_hits << "," << oracle_rate << "\n";

        std::cout << "✅ " << filename << " | Total: " << total
                  << " | Baseline Hits: " << baseline_hits << " (" << baseline_rate << "%)"
                  << " | Oracle Hits: " << oracle_hits << " (" << oracle_rate << "%)\n";
    }

    out_csv.close();
    std::cout << "✅ Comparison complete. Results in: " << output_file << "\n";
    return 0;
}