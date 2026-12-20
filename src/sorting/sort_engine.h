#pragma once

#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

#include "sorting/sort_types.h"

namespace vs {

class SortError : public std::runtime_error {
public:
    explicit SortError(const std::string& message) : std::runtime_error(message) {}
};

class StepLimitError : public SortError {
public:
    explicit StepLimitError(std::size_t limit)
        : SortError("操作步数超过上限 (" + std::to_string(limit) + " 步)，已中止执行") {}
};

// Every read / write / comparison / swap on the array goes through this
// recorder. It records a Step for the visualiser and mirrors the mutation
// on a private copy so tests can verify the algorithm's final state.
// All indices accepted by the public methods are relative to the sorting
// range (0 .. length-1); steps store absolute indices into the whole array.
class Recorder {
public:
    Recorder(std::vector<int>& data, int rangeL, int rangeR,
             std::vector<Step>& steps, std::size_t maxSteps);

    int length() const { return length_; }
    int rangeL() const { return rangeL_; }
    int rangeR() const { return rangeR_; }
    std::size_t stepCount() const { return steps_.size(); }
    std::size_t maxSteps() const { return maxSteps_; }

    int get(int index);
    void set(int index, int value);
    // Returns a negative value, zero or a positive value like strcmp/memcmp.
    int compare(int a, int b);
    // Compares the element at `index` with an arbitrary scalar value.
    // Counts one comparison and one access (only a[index] is read).
    int compareValue(int index, double value);
    void swap(int a, int b);
    // Records a Debug.Pause() playback pause marker without touching the array
    // or any counter; still counts towards the step limit.
    void debugPause();
    // Compares two temporary (non-array) values and counts one comparison.
    int compareValues(int lhs, int rhs);

private:
    int ToGlobal(int index) const;
    void CheckIndex(int index) const;
    void Push(const Step& step);

    std::vector<int>& data_;
    int rangeL_ = 0;
    int rangeR_ = 0;
    int length_ = 0;
    std::vector<Step>& steps_;
    std::size_t maxSteps_ = 0;
};

struct RunResult {
    bool ok = false;
    std::vector<Step> steps;
    std::vector<int> finalData;   // state after applying all steps
    std::string error;            // human-readable (UTF-8) failure description
    bool limitHit = false;
    bool timedOut = false;
    std::string debugOutput;  // captured JS Debug.Print / Println stream
};

RunResult RunBuiltin(BuiltinAlgorithm algorithm, const std::vector<int>& initialData,
                     int rangeL, int rangeR, std::size_t maxSteps = kDefaultMaxSteps);

// Applies one recorded step to `data`, updating cumulative statistics.
void ApplyStep(const Step& step, std::vector<int>& data, SortStats& stats);

bool IsRangeSorted(const std::vector<int>& data, int rangeL, int rangeR);

// Program-side verification: marks indices in [rangeL, rangeR] whose value
// differs from the corresponding position in the sorted copy of the ORIGINAL
// range from `reference`. This checks both ordering and that array members were
// not modified/lost compared with the input data. Returned vector has the same
// size as `data` (1 = misplaced/wrong value, 0 = correct or outside the range).
std::vector<unsigned char> FindMisplacedIndices(const std::vector<int>& data,
                                                const std::vector<int>& reference,
                                                int rangeL, int rangeR);

}  // namespace vs
