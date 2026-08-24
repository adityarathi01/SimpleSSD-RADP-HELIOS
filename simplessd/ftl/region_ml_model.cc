#include "ftl/region_ml_model.hh"
#include <cstdlib>

namespace SimpleSSD {
namespace FTL {

Softmax10::Softmax10() {
    for (int k = 0; k < K; k++) {
        W[k][0] = 2.0 * (k - 4.5) / 4.5;
        for (int i = 1; i < 6; i++) {
            W[k][i] = 0.01 * ((rand() % 100) / 50.0 - 1.0);
        }
    }
}

void Softmax10::predict(const double x[6], double p[K]) const {
    double z[K], sum = 0;
    for (int k = 0; k < K; k++) {
        z[k] = 0;
        for (int i = 0; i < 6; i++)
            z[k] += W[k][i] * x[i];
        z[k] = exp(z[k]);
        sum += z[k];
    }
    for (int k = 0; k < K; k++)
        p[k] = z[k] / sum;
}

void Softmax10::update(const double x[6], int label) {
    double p[K];
    predict(x, p);
    double adaptive_lr = lr / (1.0 + 0.00001 * updateCount);
    for (int k = 0; k < K; k++) {
        double grad = ((k == label) ? 1.0 : 0.0) - p[k];
        for (int i = 0; i < 6; i++)
            W[k][i] += adaptive_lr * grad * x[i];
    }
    updateCount++;
}

DynamicSoftmax::DynamicSoftmax(uint32_t segments) : K(segments) {
    W.resize(K, std::vector<double>(6, 0.0));
    for (uint32_t k = 0; k < K; k++) {
        W[k][0] = 2.0 * ((double)k - (double)(K - 1) / 2.0) / ((double)(K - 1) / 2.0 + 0.5);
        for (int i = 1; i < 6; i++) {
            W[k][i] = 0.01 * ((rand() % 100) / 50.0 - 1.0);
        }
    }
}

void DynamicSoftmax::predict(const double x[6], std::vector<double> &p) const {
    p.assign(K, 0.0);
    std::vector<double> z(K, 0.0);
    double sum = 0;
    for (uint32_t k = 0; k < K; k++) {
        for (int i = 0; i < 6; i++)
            z[k] += W[k][i] * x[i];
        z[k] = exp(z[k]);
        sum += z[k];
    }
    for (uint32_t k = 0; k < K; k++)
        p[k] = z[k] / sum;
}

void DynamicSoftmax::update(const double x[6], int label) {
    std::vector<double> p(K);
    predict(x, p);
    double adaptive_lr = lr / (1.0 + 0.00001 * updateCount);
    for (uint32_t k = 0; k < K; k++) {
        double grad = ((k == (uint32_t)label) ? 1.0 : 0.0) - p[k];

        for (int i = 0; i < 6; i++)
            W[k][i] += adaptive_lr * grad * x[i];
    }
    updateCount++;
}

Softmax3::Softmax3() {
    W[0][0] = -1.0;
    W[1][0] = 0.0;
    W[2][0] = 1.0;
    for (int k = 0; k < K; k++) {
        for (int i = 1; i < 6; i++) {
            W[k][i] = 0.01 * ((rand() % 100) / 50.0 - 1.0);
        }
    }
}

void Softmax3::predict(const double x[6], double p[K]) const {
    double z[K], sum = 0;
    for (int k = 0; k < K; k++) {
        z[k] = 0;
        for (int i = 0; i < 6; i++)
            z[k] += W[k][i] * x[i];
        z[k] = exp(z[k]);
        sum += z[k];
    }
    for (int k = 0; k < K; k++)
        p[k] = z[k] / sum;
}

void Softmax3::update(const double x[6], int label) {
    double p[K];
    predict(x, p);
    for (int k = 0; k < K; k++) {
        double grad = ((k == label) ? 1.0 : 0.0) - p[k];
        for (int i = 0; i < 6; i++)
            W[k][i] += lr * grad * x[i];
    }
    updateCount++;
}

double OnlineLR::predict(double x1, double x2, double x3) const {
    double z = bias + w1*x1 + w2*x2 + w3*x3;
    return 1.0 / (1.0 + std::exp(-z));
}

void OnlineLR::update(double x1, double x2, double x3, int label) {
    double pred = predict(x1, x2, x3);
    double err = label - pred;
    bias += lr * err;
    w1 += lr * err * x1;
    w2 += lr * err * x2;
    w3 += lr * err * x3;
}

} // namespace FTL
} // namespace SimpleSSD
