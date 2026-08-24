#include "ftl/midas_manager.hh"
#include <iostream>
#include <algorithm>
#include <map>

namespace SimpleSSD {
namespace FTL {

UIDModel::UIDModel(uint64_t totalPages) : totalPages(totalPages) {
    // intervalUnit is 16384 (16K blocks)
    // Max intervals could be huge, but let's cap it to something reasonable for simulation
    intervalCountTable.resize(10000, 0); 
}

void UIDModel::reportUpdate(uint64_t lpn, uint64_t currentTick) {
    // Sampling 1/100
    if (lpn % samplingRate != 0) return;

    auto it = timestampTable.find(lpn);
    if (it != timestampTable.end()) {
        uint64_t interval = currentTick - it->second;
        uint64_t bucket = interval / intervalUnit;
        if (bucket < intervalCountTable.size()) {
            intervalCountTable[bucket]++;
            totalSamples++;
        }
        it->second = currentTick;
    } else {
        timestampTable[lpn] = currentTick;
    }
}

void UIDModel::build() {
    pdf.assign(intervalCountTable.size(), 0.0);
    if (totalSamples == 0) return;
    for (size_t i = 0; i < intervalCountTable.size(); ++i) {
        pdf[i] = (double)intervalCountTable[i] / totalSamples;
    }
}

double UIDModel::getProbability(uint64_t start, uint64_t end) const {
    if (pdf.empty()) return 0.0;
    uint64_t startBucket = start / intervalUnit;
    uint64_t endBucket = end / intervalUnit;
    double sum = 0.0;
    for (uint64_t i = startBucket; i <= endBucket && i < pdf.size(); ++i) {
        sum += pdf[i];
    }
    return sum;
}

void UIDModel::reset() {
    std::fill(intervalCountTable.begin(), intervalCountTable.end(), 0);
    totalSamples = 0;
    pdf.clear();
}

double MCAMModel::predictWAF(const Configuration& config, const UIDModel& uid, double p_user, uint32_t pagesPerBlock) {
    // WAF Calculation (Section 3.2 Equation 7 & 10)
    // t_j = t_{j-1} + S_j / (P_user_j + P_migrate_{j-1})
    // P_migrate_j = R(t_j) / R(t_{j-1})
    
    double t_prev = 0;
    double p_migrate_prev = 0; // P_migrate_{j-1}
    double total_migration_prob = 0;

    for (uint32_t sj_blocks : config.coldSizes) {
        double sj_pages = (double)sj_blocks * pagesPerBlock;
        // In steady state, P_user_j is roughly p_user / N
        double p_user_j = p_user / config.coldSizes.size();
        
        double residence_time = sj_pages / (p_user_j + p_migrate_prev);
        double t_j = t_prev + residence_time;
        
        double r_tj = 1.0 - uid.getProbability(0, t_j);
        double r_tprev = 1.0 - uid.getProbability(0, t_prev);
        
        double p_migrate_j = (r_tprev > 0) ? (r_tj / r_tprev) : 0;
        
        total_migration_prob += p_migrate_j;
        
        t_prev = t_j;
        p_migrate_prev = p_migrate_j;
    }
    
    return 1.0 + (total_migration_prob / p_user);
}

double MCAMModel::getAverageInterval(const UIDModel& uid) {
    // Threshold T is the average update interval (Section 4.2)
    double avg = 0;
    // Simplified average from UID model
    for (uint64_t i = 1; i < 10000; ++i) {
        avg += i * 16384 * uid.getProbability(i * 16384, (i+1) * 16384);
    }
    return (avg > 0) ? avg : 100000;
}

MiDASManager::MiDASManager(uint64_t totalPages, uint32_t pagesPerBlock)
    : totalPages(totalPages), pagesPerBlock(pagesPerBlock), uidModel(totalPages) {
    
    epochThreshold = totalPages * 4; // 4x storage capacity
    writesSinceEpoch = 0;
    thresholdTime = 100000; // Initial threshold

    // Initialize with 1 HOT group and 1 Cold Group (G1)
    groups.emplace_back(0, true);  // HOT
    groups.emplace_back(1, false); // G1
}

uint32_t MiDASManager::getTargetGroup(uint64_t lpn, uint64_t currentTick) {
    // Hot Block Separation Logic (Section 4.2)
    // Admission control: 3 updates within thresholdTime
    
    auto it = hotFilter.find(lpn);
    if (it == hotFilter.end()) {
        hotFilter[lpn] = {1, currentTick};
        return 1; // Send to G1
    } else {
        // If the update is too old, reset count
        if (currentTick - it->second.lastTick > thresholdTime) {
            it->second.count = 1;
        } else {
            if (it->second.count < 3) it->second.count++;
        }
        it->second.lastTick = currentTick;
        
        if (it->second.count >= 3) {
            return 0; // HOT Group
        }
        return 1; // G1
    }
}

uint32_t MiDASManager::getNextMigrationGroup(uint32_t currentGroupId) {
    // Migration chain: HOT -> G1 -> G2 -> ... -> GN -> GN
    if (currentGroupId == 0) return 1; // HOT -> G1
    if (currentGroupId < groups.size() - 1) return currentGroupId + 1; // Gi -> Gi+1
    return currentGroupId; // GN -> GN
}

void MiDASManager::onUserWrite(uint64_t lpn, uint64_t tick) {
    uidModel.reportUpdate(lpn, tick);
    writesSinceEpoch++;
    // Use a default log segment count if not explicitly passed
    if (writesSinceEpoch >= epochThreshold) {
        reconfigure(10); 
        writesSinceEpoch = 0;
    }
}

void MiDASManager::checkEpoch(uint64_t writes) {
    (void)writes;
    // logic moved to onUserWrite to simplify
}

void MiDASManager::reconfigure(uint32_t numLogSegments) {
    uidModel.build();
    thresholdTime = (uint64_t)mcamModel.getAverageInterval(uidModel);
    findBestConfig(numLogSegments);
    uidModel.reset();
}

void MiDASManager::findBestConfig(uint32_t numLogSegments) {
    // Implement GCS Algorithm (Section 4.5)
    // Goal: Find optimal (N, {S_hot, S_1, ..., S_n}) to minimize WAF
    
    double min_waf = 100.0;
    MCAMModel::Configuration best_config;
    uint32_t total_blocks = numLogSegments; 

    // Phase 1: Determine optimal number of groups (N)
    for (uint32_t n = 1; n <= 8 && n < total_blocks; ++n) {
        MCAMModel::Configuration current_config;
        current_config.hotSize = 2; // Fixed in phase 1
        current_config.coldSizes.assign(n, (total_blocks - current_config.hotSize) / n);

        double waf = mcamModel.predictWAF(current_config, uidModel, 0.1, pagesPerBlock);
        if (waf < min_waf) {
            min_waf = waf;
            best_config = current_config;
        }
    }

    // Phase 2: Fine-tune group sizes (Greedy hill-climbing)
    // In the paper, this is done by moving blocks between adjacent groups
    bool improved = true;
    while (improved) {
        improved = false;
        for (size_t i = 0; i < best_config.coldSizes.size() - 1; ++i) {
            // Try moving one block from Gi to Gi+1
            if (best_config.coldSizes[i] > 1) {
                best_config.coldSizes[i]--;
                best_config.coldSizes[i+1]++;
                double new_waf = mcamModel.predictWAF(best_config, uidModel, 0.1, pagesPerBlock);
                if (new_waf < min_waf) {
                    min_waf = new_waf;
                    improved = true;
                } else {
                    best_config.coldSizes[i]++;
                    best_config.coldSizes[i+1]--;
                }
            }
        }
    }

    std::cout << "[MiDAS] Epoch complete. Best configuration found: " 
              << "N=" << best_config.coldSizes.size() 
              << ", WAF predicted: " << min_waf << std::endl;

    // Apply configuration
    groups.clear();
    groups.emplace_back(0, true); // HOT
    for (size_t i = 0; i < best_config.coldSizes.size(); ++i) {
        groups.emplace_back(i + 1, false);
    }
}

} // namespace FTL
} // namespace SimpleSSD
