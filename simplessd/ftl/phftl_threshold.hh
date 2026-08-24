/**
 * PHFTL Adaptive Threshold - Header
 * Implements Algorithm 1 from the paper
 */

#ifndef __FTL_PHFTL_THRESHOLD_HH__
#define __FTL_PHFTL_THRESHOLD_HH__

#include <vector>
#include <cstdint>

namespace SimpleSSD {
namespace FTL {

class ThresholdAdjuster {
private:
    uint32_t current_threshold;
    int step;  // Adjustment step size
    
    std::vector<uint32_t> lifetime_samples;
    uint64_t write_window_size;
    uint64_t pages_written_in_window;
    
    // Track adjustment history
    bool adjusted_prev_window;
    int prev_adjustment_direction;  // -1, 0, 1
    
    // Helper functions
    uint32_t findInflectionPoint(const std::vector<uint32_t> &sorted_lifetimes);
    double percentileOfValue(const std::vector<uint32_t> &sorted_lifetimes, uint32_t value);
    uint32_t valueAtPercentile(const std::vector<uint32_t> &sorted_lifetimes, double percentile);
    double evaluateThreshold(uint32_t threshold, const std::vector<uint32_t> &lifetimes);
    void adjustStep(bool adjusted_this_window, int direction);
    
public:
    ThresholdAdjuster(uint64_t ssd_capacity);
    
    // Add lifetime sample
    void addLifetimeSample(uint32_t lifetime) {
        lifetime_samples.push_back(lifetime);
    }
    
    // Adjust threshold (called at end of window)
    uint32_t adjustThreshold();
    
    // Increment page counter
    void incrementPageCounter() {
        pages_written_in_window++;
    }
    
    // Check if window is complete
    bool isWindowComplete() const {
        return pages_written_in_window >= write_window_size;
    }
    
    // Reset window
    void resetWindow() {
        lifetime_samples.clear();
        pages_written_in_window = 0;
    }
    
    // Getters
    uint32_t getCurrentThreshold() const { return current_threshold; }
    int getStep() const { return step; }
};

} // namespace FTL
} // namespace SimpleSSD

#endif // __FTL_PHFTL_THRESHOLD_HH__
