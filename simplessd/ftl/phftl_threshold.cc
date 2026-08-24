/**
 * PHFTL Adaptive Threshold - Implementation
 */

#include "ftl/phftl_threshold.hh"
#include <algorithm>
#include <cmath>
#include <iostream>

namespace SimpleSSD {
namespace FTL {

ThresholdAdjuster::ThresholdAdjuster(uint64_t ssd_capacity)
    : current_threshold(0), step(5), pages_written_in_window(0),
      adjusted_prev_window(false), prev_adjustment_direction(0) {
    
    // Window size = 5% of SSD capacity
    write_window_size = ssd_capacity / 20;
}

uint32_t ThresholdAdjuster::findInflectionPoint(const std::vector<uint32_t> &sorted_lifetimes) {
    if (sorted_lifetimes.empty()) {
        return 1000;  // Default threshold
    }
    
    size_t n = sorted_lifetimes.size();
    if (n < 3) {
        return sorted_lifetimes[n / 2];  // Return median
    }
    
    // Find point with maximum distance from uniform distribution line
    double max_distance = 0.0;
    size_t max_idx = n / 2;
    
    uint32_t L1 = sorted_lifetimes[0];
    uint32_t Ln = sorted_lifetimes[n - 1];
    
    for (size_t i = 1; i < n - 1; i++) {
        // Expected value on uniform line
        double expected = L1 + (double)(Ln - L1) * i / (n - 1);
        double actual = sorted_lifetimes[i];
        double distance = std::abs(actual - expected);
        
        if (distance > max_distance) {
            max_distance = distance;
            max_idx = i;
        }
    }
    
    return sorted_lifetimes[max_idx];
}

double ThresholdAdjuster::percentileOfValue(const std::vector<uint32_t> &sorted_lifetimes, 
                                            uint32_t value) {
    if (sorted_lifetimes.empty()) {
        return 50.0;
    }
    
    // Find position of value in sorted array
    auto it = std::lower_bound(sorted_lifetimes.begin(), sorted_lifetimes.end(), value);
    size_t pos = std::distance(sorted_lifetimes.begin(), it);
    
    return 100.0 * pos / sorted_lifetimes.size();
}

uint32_t ThresholdAdjuster::valueAtPercentile(const std::vector<uint32_t> &sorted_lifetimes,
                                               double percentile) {
    if (sorted_lifetimes.empty()) {
        return 1000;
    }
    
    percentile = std::max(0.0, std::min(100.0, percentile));
    size_t idx = (size_t)(percentile * sorted_lifetimes.size() / 100.0);
    idx = std::min(idx, sorted_lifetimes.size() - 1);
    
    return sorted_lifetimes[idx];
}

double ThresholdAdjuster::evaluateThreshold(uint32_t threshold,
                                            const std::vector<uint32_t> &lifetimes) {
    if (lifetimes.empty()) {
        return 0.0;
    }
    
    // Simple accuracy estimation: how well does threshold separate data?
    int short_count = 0;
    int long_count = 0;
    
    for (uint32_t lifetime : lifetimes) {
        if (lifetime < threshold) {
            short_count++;
        } else {
            long_count++;
        }
    }
    
    // Good threshold should create balanced split
    int total = lifetimes.size();
    double balance = 1.0 - std::abs((double)short_count - long_count) / total;
    
    return balance;  // Higher is better
}

void ThresholdAdjuster::adjustStep(bool adjusted_this_window, int direction) {
    // Implement step adjustment logic from Algorithm 1
    
    if (!adjusted_prev_window && !adjusted_this_window) {
        // No adjustment in both windows → increase step
        step++;
    } else if (adjusted_prev_window && !adjusted_this_window) {
        // Adjusted before, not now → decrease step (fine-tune)
        step--;
    } else if (prev_adjustment_direction != 0 && direction != 0 &&
               prev_adjustment_direction != direction) {
        // Different directions → fluctuation, decrease step
        step--;
    } else if (prev_adjustment_direction != 0 && direction != 0 &&
               prev_adjustment_direction == direction) {
        // Same direction → increase step to reach optimal faster
        step++;
    }
    
    // Clamp step to [1, 10]
    step = std::max(1, std::min(10, step));
    
    adjusted_prev_window = adjusted_this_window;
    prev_adjustment_direction = direction;
}

uint32_t ThresholdAdjuster::adjustThreshold() {
    if (lifetime_samples.empty()) {
        return current_threshold;
    }
    
    // Sort samples
    std::vector<uint32_t> sorted_samples = lifetime_samples;
    std::sort(sorted_samples.begin(), sorted_samples.end());
    
    // First window: use inflection point
    if (current_threshold == 0) {
        current_threshold = findInflectionPoint(sorted_samples);
        std::cout << "[PHFTL Threshold] Initial threshold: " << current_threshold << std::endl;
        resetWindow();
        return current_threshold;
    }
    
    // Find percentile of previous threshold
    double p = percentileOfValue(sorted_samples, current_threshold);
    
    // Test 3 candidates
    std::vector<uint32_t> candidates(3);
    candidates[0] = valueAtPercentile(sorted_samples, std::max(0.0, p - step));
    candidates[1] = valueAtPercentile(sorted_samples, p);
    candidates[2] = valueAtPercentile(sorted_samples, std::min(100.0, p + step));
    
    // Evaluate each candidate
    double best_score = 0.0;
    uint32_t best_threshold = current_threshold;
    int best_direction = 0;
    
    for (int dir = -1; dir <= 1; dir++) {
        uint32_t t = candidates[dir + 1];
        double score = evaluateThreshold(t, sorted_samples);
        
        if (score > best_score) {
            best_score = score;
            best_threshold = t;
            best_direction = dir;
        }
    }
    
    // Adjust step
    bool adjusted = (best_direction != 0);
    adjustStep(adjusted, best_direction);
    
    current_threshold = best_threshold;
    
    std::cout << "[PHFTL Threshold] Adjusted to: " << current_threshold 
              << " (direction: " << best_direction << ", step: " << step << ")" << std::endl;
    
    resetWindow();
    return current_threshold;
}

} // namespace FTL
} // namespace SimpleSSD
