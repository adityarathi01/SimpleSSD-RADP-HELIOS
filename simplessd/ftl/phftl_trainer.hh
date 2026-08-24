/**
 * PHFTL Online Trainer - Header
 * Handles online training of GRU model during simulation
 */

#ifndef __FTL_PHFTL_TRAINER_HH__
#define __FTL_PHFTL_TRAINER_HH__

#include "ftl/phftl_model.hh"
#include <vector>
#include <cstdint>

namespace SimpleSSD {
namespace FTL {

// Training sample
struct TrainingSample {
    FeatureVector features;
    bool label;  // 0 = long-living, 1 = short-living
    float hidden_state[32];  // Hidden state at time of prediction
    
    TrainingSample() : label(false) {
        std::memset(hidden_state, 0, sizeof(hidden_state));
    }
};

// Online trainer for PHFTL
class PHFTLTrainer {
private:
    GRUModel *model;  // Pointer to model being trained
    
    std::vector<TrainingSample> training_buffer;
    uint64_t samples_collected;
    uint64_t window_size;  // Training window (5% of SSD capacity)
    
    float learning_rate;
    uint64_t training_iterations;
    
    // Compute loss and gradients
    float computeLoss(const float logits[2], bool label) const;
    void computeGradients(const TrainingSample &sample, std::vector<float> &gradients);
    
public:
    PHFTLTrainer(GRUModel *m, uint64_t ssd_capacity);
    
    // Add training sample
    void addSample(const FeatureVector &features, bool label, const float hidden_state[32]);
    
    // Train model (called when window is full)
    void trainModel();
    
    // Check if training should be triggered
    bool shouldTrain() const {
        return samples_collected >= window_size;
    }
    
    // Reset for next window
    void resetWindow() {
        training_buffer.clear();
        samples_collected = 0;
    }
    
    // Get statistics
    uint64_t getSamplesCollected() const { return samples_collected; }
    uint64_t getTrainingIterations() const { return training_iterations; }
};

} // namespace FTL
} // namespace SimpleSSD

#endif // __FTL_PHFTL_TRAINER_HH__
