#pragma once

#include <algorithm>
#include <random>
#include <vector>

#include "sorting/sort_types.h"

namespace vs {

struct DataConfig {
    int size = std::min(48, kMaxSize);
    int valueMin = 1;
    int valueMax = 999;
    Distribution distribution = Distribution::Random;
};

const wchar_t* DistributionName(Distribution d);
std::vector<int> GenerateData(const DataConfig& cfg, std::mt19937& rng);

}  // namespace vs
