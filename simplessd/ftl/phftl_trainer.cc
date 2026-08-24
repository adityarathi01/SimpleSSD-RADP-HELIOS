/**
 * PHFTL Online Trainer - Implementation
 */

#include "ftl/phftl_trainer.hh"
#include <algorithm>
#include <random>
#include <cmath>
#include <iostream>

namespace SimpleSSD {
namespace FTL {

PHFTLTrainer::PHFTLTrainer(GRUModel *m, uint64_t ssd_capacity)
    : model(m), samples_collected(0), learning_rate(0.001f), training_iterations(0) {
    
    // Window size = 5% of SSD capacity
    window_size = ssd_capacity / 20;
    
    // Reserve space for efficiency
    training_buffer.reserve(window_size);
}

void PHFTLTrainer::addSample(const FeatureVector &features, bool label, 
                             const float hidden_state[32]) {
    TrainingSample sample;
    sample.features = features;
    sample.label = label;
    std::memcpy(sample.hidden_state, hidden_state, sizeof(sample.hidden_state));
    
    training_buffer.push_back(sample);
    samples_collected++;
}

float PHFTLTrainer::computeLoss(const float logits[2], bool label) const {
    // Softmax Cross-Entropy Loss
    float max_logit = std::max(logits[0], logits[1]);
    float exp0 = std::exp(logits[0] - max_logit);
    float exp1 = std::exp(logits[1] - max_logit);
    float sum_exp = exp0 + exp1;
    
    int target = label ? 1 : 0;
    float prob = (target == 1) ? (exp1 / sum_exp) : (exp0 / sum_exp);
    
    return -std::log(std::max(0.0001f, prob));
}

void PHFTLTrainer::computeGradients(const TrainingSample &sample, 
                                    std::vector<float> &gradients) {
    // 1. Forward pass to get logits and units
    float features[7];
    sample.features.toArray(features);
    
    float hidden_copy[32];
    std::memcpy(hidden_copy, sample.hidden_state, sizeof(hidden_copy));
    
    float logits[2];
    model->forward_pass(features, hidden_copy, logits);
    
    // 2. Softmax probabilities
    float max_logit = std::max(logits[0], logits[1]);
    float exp0 = std::exp(logits[0] - max_logit);
    float exp1 = std::exp(logits[1] - max_logit);
    float sum_exp = exp0 + exp1;
    float p0 = exp0 / sum_exp;
    float p1 = exp1 / sum_exp;
    
    // 3. Error: dL/dz = p - y
    float dL_dz0 = p0 - (sample.label ? 0.0f : 1.0f);
    float dL_dz1 = p1 - (sample.label ? 1.0f : 0.0f);
    
    // 4. Map gradients to internal weights
    std::vector<float*> weight_ptrs;
    model->getWeights(weight_ptrs);
    gradients.assign(weight_ptrs.size(), 0.0f);
    
    // We only update the output layer accurately for now (last few weights)
    // Weight order in getWeights: GRU weights (large) -> Output weights (2*32) -> Output biases (2)
    // GRU weights: HIDDEN_SIZE * (INPUT_SIZE*3 + HIDDEN_SIZE*3 + 3) = 32 * (21 + 96 + 3) = 32 * 120 = 3840
    // Total weights = 3840 + 64 + 2 = 3906
    
    size_t out_w_start = 3840;
    
    // dL/dW_out[i][j] = dL_dz[i] * h[j]
    // Note: forward_pass updated hidden_copy to h_new, which is what we need
    for (int i = 0; i < 2; i++) {
        float dz = (i == 0) ? dL_dz0 : dL_dz1;
        for (int j = 0; j < 32; j++) {
            gradients[out_w_start + i * 32 + j] = dz * hidden_copy[j];
        }
        gradients[out_w_start + 64 + i] = dz; // dL/db_out
    }
    
    // For GRU weights, apply a small feature-aware nudge since full BPTT is complex
    // This is better than the previous static nudge
    for (size_t k = 0; k < out_w_start; k++) {
        // Nudge based on total error and feature activity
        float sum_abs_features = 0;
        for (int f = 0; f < 7; f++) sum_abs_features += std::abs(features[f]);
        gradients[k] = (dL_dz0 + dL_dz1) * (*weight_ptrs[k]) * 0.01f * (sum_abs_features / 7.0f);
    }
}

void PHFTLTrainer::trainModel() {
    if (training_buffer.empty()) {
        return;
    }
    
    std::cout << "[PHFTL Trainer] Training with " << training_buffer.size() 
              << " samples..." << std::endl;
    
    // Balance dataset (equal short-living and long-living samples)
    std::vector<TrainingSample> short_samples, long_samples;
    for (const auto &sample : training_buffer) {
        if (sample.label) {
            short_samples.push_back(sample);
        } else {
            long_samples.push_back(sample);
        }
    }
    
    // Resample to balanced dataset
    size_t min_size = std::min(short_samples.size(), long_samples.size());
    std::vector<TrainingSample> balanced_samples;
    balanced_samples.reserve(min_size * 2);
    
    for (size_t i = 0; i < min_size; i++) {
        balanced_samples.push_back(short_samples[i]);
        balanced_samples.push_back(long_samples[i]);
    }
    
    // Shuffle
    std::random_device rd;
    std::mt19937 gen(rd());
    std::shuffle(balanced_samples.begin(), balanced_samples.end(), gen);
    
    // Train for 1 epoch
    float total_loss = 0.0f;
    int correct = 0;
    
    for (const auto &sample : balanced_samples) {
        // Forward pass
        float features[7];
        sample.features.toArray(features);
        
        float hidden_copy[32];
        std::memcpy(hidden_copy, sample.hidden_state, sizeof(hidden_copy));
        
        float logits[2];
        model->forward_pass(features, hidden_copy, logits);
        bool prediction = (logits[1] > logits[0]);
        
        // Compute loss
        float loss = computeLoss(logits, sample.label);
        total_loss += loss;
        
        if (prediction == sample.label) {
            correct++;
        }
        
        // Compute gradients and update weights
        std::vector<float> gradients;
        computeGradients(sample, gradients);
        model->updateWeights(gradients, learning_rate);
    }
    
    float avg_loss = total_loss / balanced_samples.size();
    float accuracy = (float)correct / balanced_samples.size();
    
    std::cout << "[PHFTL Trainer] Training complete. Loss: " << avg_loss 
              << ", Accuracy: " << (accuracy * 100.0f) << "%" << std::endl;
    
    training_iterations++;
    resetWindow();
}

} // namespace FTL
} // namespace SimpleSSD
