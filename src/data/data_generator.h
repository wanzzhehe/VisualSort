#pragma once

#include <random>
#include <vector>

#include "sorting/sort_types.h"

namespace vs {

struct DataConfig {
    int size = 48;
    int valueMin = 1;
    int valueMax = 999;
    Distribution distribution = Distribution::Random;
};

const wchar_t* DistributionName(Distribution d);
std::vector<int> GenerateData(const DataConfig& cfg, std::mt19937& rng);

}  // namespace vs
