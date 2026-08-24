/**
 * PHFTL GRU Model - Implementation
 */

#include "ftl/phftl_model.hh"
#include <random>
#include <algorithm>

namespace SimpleSSD {
namespace FTL {

GRUModel::GRUModel() {
    initializeRandom();
}

void GRUModel::initializeRandom() {
    std::random_device rd;
    std::mt19937 gen(42);  // Fixed seed for reproducibility
    std::normal_distribution<float> dist(0.0f, 0.1f);
    
    // Initialize all weights with small random values
    for (int i = 0; i < HIDDEN_SIZE; i++) {
        for (int j = 0; j < INPUT_SIZE; j++) {
            W_z[i][j] = dist(gen);
            W_r[i][j] = dist(gen);
            W_h[i][j] = dist(gen);
        }
        for (int j = 0; j < HIDDEN_SIZE; j++) {
            U_z[i][j] = dist(gen);
            U_r[i][j] = dist(gen);
            U_h[i][j] = dist(gen);
        }
        b_z[i] = 0.0f;
        b_r[i] = 0.0f;
        b_h[i] = 0.0f;
    }
    
    for (int i = 0; i < OUTPUT_SIZE; i++) {
        for (int j = 0; j < HIDDEN_SIZE; j++) {
            W_out[i][j] = dist(gen);
        }
        b_out[i] = 0.0f;
    }
}

float GRUModel::sigmoid(float x) const {
    return 1.0f / (1.0f + std::exp(-x));
}

float GRUModel::tanh_activation(float x) const {
    return std::tanh(x);
}

void GRUModel::matmul(const float *input, const float weights[][INPUT_SIZE],
                      const float *bias, float *output, int out_size) const {
    for (int i = 0; i < out_size; i++) {
        output[i] = bias[i];
        for (int j = 0; j < INPUT_SIZE; j++) {
            output[i] += weights[i][j] * input[j];
        }
    }
}

void GRUModel::matmul_recurrent(const float *hidden, const float weights[][HIDDEN_SIZE],
                                float *output, int out_size) const {
    for (int i = 0; i < out_size; i++) {
        for (int j = 0; j < HIDDEN_SIZE; j++) {
            output[i] += weights[i][j] * hidden[j];
        }
    }
}

bool GRUModel::predict(float hidden_state[HIDDEN_SIZE], const float features[INPUT_SIZE]) {
    float logits[OUTPUT_SIZE];
    forward_pass(features, hidden_state, logits);
    return logits[1] > logits[0];  // True if short-living
}

void GRUModel::forward_pass(const float features[INPUT_SIZE], float hidden_state[HIDDEN_SIZE], float logits[OUTPUT_SIZE]) {
    float z[HIDDEN_SIZE];      // Update gate
    float r[HIDDEN_SIZE];      // Reset gate
    float h_tilde[HIDDEN_SIZE]; // Candidate hidden state
    float h_new[HIDDEN_SIZE];   // New hidden state
    
    // Update gate: z = sigmoid(W_z * x + U_z * h + b_z)
    matmul(features, W_z, b_z, z, HIDDEN_SIZE);
    matmul_recurrent(hidden_state, U_z, z, HIDDEN_SIZE);
    for (int i = 0; i < HIDDEN_SIZE; i++) {
        z[i] = sigmoid(z[i]);
    }
    
    // Reset gate: r = sigmoid(W_r * x + U_r * h + b_r)
    matmul(features, W_r, b_r, r, HIDDEN_SIZE);
    matmul_recurrent(hidden_state, U_r, r, HIDDEN_SIZE);
    for (int i = 0; i < HIDDEN_SIZE; i++) {
        r[i] = sigmoid(r[i]);
    }
    
    // Candidate hidden state: h_tilde = tanh(W_h * x + U_h * (r ⊙ h) + b_h)
    float r_h[HIDDEN_SIZE];
    for (int i = 0; i < HIDDEN_SIZE; i++) {
        r_h[i] = r[i] * hidden_state[i];
    }
    matmul(features, W_h, b_h, h_tilde, HIDDEN_SIZE);
    matmul_recurrent(r_h, U_h, h_tilde, HIDDEN_SIZE);
    for (int i = 0; i < HIDDEN_SIZE; i++) {
        h_tilde[i] = tanh_activation(h_tilde[i]);
    }
    
    // New hidden state: h_new = (1 - z) ⊙ h + z ⊙ h_tilde
    for (int i = 0; i < HIDDEN_SIZE; i++) {
        h_new[i] = (1.0f - z[i]) * hidden_state[i] + z[i] * h_tilde[i];
    }
    
    // Output layer: y = W_out * h_new + b_out
    for (int i = 0; i < OUTPUT_SIZE; i++) {
        logits[i] = b_out[i];
        for (int j = 0; j < HIDDEN_SIZE; j++) {
            logits[i] += W_out[i][j] * h_new[j];
        }
    }
    
    // Update hidden state for next prediction (CRITICAL!)
    std::memcpy(hidden_state, h_new, sizeof(h_new));
}

void GRUModel::getWeights(std::vector<float*> &weights) {
    // Collect all weight pointers for training
    weights.clear();
    
    for (int i = 0; i < HIDDEN_SIZE; i++) {
        for (int j = 0; j < INPUT_SIZE; j++) {
            weights.push_back(&W_z[i][j]);
            weights.push_back(&W_r[i][j]);
            weights.push_back(&W_h[i][j]);
        }
        for (int j = 0; j < HIDDEN_SIZE; j++) {
            weights.push_back(&U_z[i][j]);
            weights.push_back(&U_r[i][j]);
            weights.push_back(&U_h[i][j]);
        }
        weights.push_back(&b_z[i]);
        weights.push_back(&b_r[i]);
        weights.push_back(&b_h[i]);
    }
    
    for (int i = 0; i < OUTPUT_SIZE; i++) {
        for (int j = 0; j < HIDDEN_SIZE; j++) {
            weights.push_back(&W_out[i][j]);
        }
        weights.push_back(&b_out[i]);
    }
}

void GRUModel::updateWeights(const std::vector<float> &gradients, float learning_rate) {
    std::vector<float*> weights;
    getWeights(weights);
    
    if (gradients.size() != weights.size()) {
        return;  // Safety check
    }
    
    // Simple SGD update: w = w - lr * grad
    for (size_t i = 0; i < weights.size(); i++) {
        *weights[i] -= learning_rate * gradients[i];
    }
}

} // namespace FTL
} // namespace SimpleSSD
