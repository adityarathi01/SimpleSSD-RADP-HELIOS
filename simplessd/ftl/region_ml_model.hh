#ifndef __FTL_REGION_ML_MODEL__
#define __FTL_REGION_ML_MODEL__

#include <cstdint>
#include <vector>
#include <cmath>
#include <algorithm>

namespace SimpleSSD {
namespace FTL {

struct Softmax10 {
    static constexpr int K = 10;
    double W[K][6];
    double lr = 0.005;
    uint64_t updateCount = 0;

    Softmax10();
    void predict(const double x[6], double p[K]) const;
    void update(const double x[6], int label);
};

struct DynamicSoftmax {
    uint32_t K;
    std::vector<std::vector<double>> W;
    double lr = 0.005;
    uint64_t updateCount = 0;

    DynamicSoftmax(uint32_t segments);
    void predict(const double x[6], std::vector<double> &p) const;
    void update(const double x[6], int label);
};

struct Softmax3 {
    static constexpr int K = 3;
    double W[K][6];
    double lr = 0.01;
    uint64_t updateCount = 0;

    Softmax3();
    void predict(const double x[6], double p[K]) const;
    void update(const double x[6], int label);
};

struct OnlineLR {
    double w1 = 0, w2 = 0, w3 = 0, bias = 0;
    double lr = 0.01;

    double predict(double x1, double x2, double x3) const;
    void update(double x1, double x2, double x3, int label);
};

struct RegionModel {
    double w0 = 0.0, w1 = 0.0, w2 = 0.0, w3 = 0.0, w4 = 0.0, w5 = 0.0;
    double lr = 0.05;
};

} // namespace FTL
} // namespace SimpleSSD

#endif
