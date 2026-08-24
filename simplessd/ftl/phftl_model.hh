/**
 * PHFTL GRU Model - Header
 * Implements GRU-based page lifetime prediction
 */

#ifndef __FTL_PHFTL_MODEL_HH__
#define __FTL_PHFTL_MODEL_HH__

#include <cstdint>
#include <cstring>
#include <cmath>
#include <vector>

namespace SimpleSSD {
namespace FTL {

// Feature vector for GRU input
struct FeatureVector {
    float prev_lifetime;   // Previous lifetime of this page
    float io_len;          // Current I/O request size
    float is_seq;          // Sequential access flag (0 or 1)
    float chunk_write;     // Recent writes to chunk
    float chunk_read;      // Recent reads to chunk
    float rw_ratio;        // Global read/write ratio
    float bias;            // Bias term (always 1.0)
    
    FeatureVector() : prev_lifetime(0), io_len(0), is_seq(0),
                      chunk_write(0), chunk_read(0), rw_ratio(0), bias(1.0) {}
    
    // Convert to array for matrix operations
    void toArray(float output[7]) const {
        output[0] = bias;
        output[1] = prev_lifetime;
        output[2] = io_len;
        output[3] = is_seq;
        output[4] = chunk_write;
        output[5] = chunk_read;
        output[6] = rw_ratio;
    }
};

// GRU Model for page lifetime prediction
class GRUModel {
private:
    static constexpr int HIDDEN_SIZE = 32;
    static constexpr int INPUT_SIZE = 7;
    static constexpr int OUTPUT_SIZE = 2;
    
    // GRU parameters
    float W_z[HIDDEN_SIZE][INPUT_SIZE];   // Update gate weights
    float W_r[HIDDEN_SIZE][INPUT_SIZE];   // Reset gate weights
    float W_h[HIDDEN_SIZE][INPUT_SIZE];   // Candidate hidden weights
    
    float U_z[HIDDEN_SIZE][HIDDEN_SIZE];  // Update gate recurrent
    float U_r[HIDDEN_SIZE][HIDDEN_SIZE];  // Reset gate recurrent
    float U_h[HIDDEN_SIZE][HIDDEN_SIZE];  // Candidate recurrent
    
    float b_z[HIDDEN_SIZE];                // Update gate bias
    float b_r[HIDDEN_SIZE];                // Reset gate bias
    float b_h[HIDDEN_SIZE];                // Candidate bias
    
    // Output layer
    float W_out[OUTPUT_SIZE][HIDDEN_SIZE]; // Output weights
    float b_out[OUTPUT_SIZE];              // Output bias
    
    // Helper functions
    float sigmoid(float x) const;
    float tanh_activation(float x) const;
    void matmul(const float *input, const float weights[][INPUT_SIZE], 
                const float *bias, float *output, int out_size) const;
    void matmul_recurrent(const float *hidden, const float weights[][HIDDEN_SIZE],
                          float *output, int out_size) const;
    
public:
    GRUModel();
    
    // Initialize with random weights
    void initializeRandom();
    
    // Forward pass - returns prediction (true = short-living)
    bool predict(float hidden_state[HIDDEN_SIZE], const float features[INPUT_SIZE]);
    
    // Detailed forward pass for training - returns logits and updates hidden_state
    void forward_pass(const float features[INPUT_SIZE], float hidden_state[HIDDEN_SIZE], float logits[OUTPUT_SIZE]);
    
    // Get model parameters for training
    void getWeights(std::vector<float*> &weights);
    
    // Update weights (used during training)
    void updateWeights(const std::vector<float> &gradients, float learning_rate);
};

} // namespace FTL
} // namespace SimpleSSD

#endif // __FTL_PHFTL_MODEL_HH__
