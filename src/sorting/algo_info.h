#pragma once

#include "sorting/sort_types.h"

namespace vs {

struct AlgoInfo {
    const wchar_t* name;
    const wchar_t* best;
    const wchar_t* average;
    const wchar_t* worst;
    const wchar_t* space;
    bool stable;
    const wchar_t* summary;
};

const AlgoInfo& GetAlgoInfo(BuiltinAlgorithm algorithm);

}  // namespace vs
