#include "sort_engine.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <utility>


namespace vs {

// ---------------------------------------------------------------------------
// Recorder
// ---------------------------------------------------------------------------

Recorder::Recorder(std::vector<int>& data, int rangeL, int rangeR,
                   std::vector<Step>& steps, std::size_t maxSteps)
    : data_(data), rangeL_(rangeL), rangeR_(rangeR), steps_(steps), maxSteps_(maxSteps) {
    if (rangeL_ < 0 || rangeR_ < rangeL_ || rangeR_ >= static_cast<int>(data_.size())) {
        throw SortError("非法的排序范围");
    }
    length_ = rangeR_ - rangeL_ + 1;
}

int Recorder::ToGlobal(int index) const {
    return rangeL_ + index;
}

void Recorder::CheckIndex(int index) const {
    if (index < 0 || index >= length_) {
        throw SortError("下标越界");
    }
}

void Recorder::Push(const Step& step) {
    if (steps_.size() >= maxSteps_) {
        throw StepLimitError(maxSteps_);
    }
    steps_.push_back(step);
}

namespace {
std::uint16_t StepIndex(int index) {
    return static_cast<std::uint16_t>(index);
}
std::uint16_t StepValue(int value) {
    return static_cast<std::uint16_t>(value);
}
}  // namespace

int Recorder::get(int index) {
    CheckIndex(index);
    const int g = ToGlobal(index);
    Push(Step{StepType::Access, StepIndex(g), kNoStepIndex, 0, 0, 0.0});
    return data_[static_cast<std::size_t>(g)];
}

void Recorder::set(int index, int value) {
    CheckIndex(index);
    if (value < 0 || value > kMaxStepValue) {
        throw SortError("记录的数值超出 uint16_t 范围 (0..65535)");
    }
    const int g = ToGlobal(index);
    Push(Step{StepType::Assign, StepIndex(g), kNoStepIndex, StepValue(value), 0, 0.0});
    data_[static_cast<std::size_t>(g)] = value;
}

int Recorder::compare(int a, int b) {
    CheckIndex(a);
    CheckIndex(b);
    const int ga = ToGlobal(a);
    const int gb = ToGlobal(b);
    Push(Step{StepType::Compare, StepIndex(ga), StepIndex(gb), 0, 0, 0.0});
    const int va = data_[static_cast<std::size_t>(ga)];
    const int vb = data_[static_cast<std::size_t>(gb)];
    return (va > vb) - (va < vb);
}

int Recorder::compareValue(int index, double value) {
    CheckIndex(index);
    const int g = ToGlobal(index);
    Push(Step{StepType::CompareValue, StepIndex(g), kNoStepIndex, 0, 0, value});
    const double lhs = static_cast<double>(data_[static_cast<std::size_t>(g)]);
    return (lhs > value) - (lhs < value);
}

void Recorder::swap(int a, int b) {
    CheckIndex(a);
    CheckIndex(b);
    const int ga = ToGlobal(a);
    const int gb = ToGlobal(b);
    Push(Step{StepType::Swap, StepIndex(ga), StepIndex(gb), 0, 0, 0.0});
    if (ga != gb) {
        std::swap(data_[static_cast<std::size_t>(ga)], data_[static_cast<std::size_t>(gb)]);
    }
}

void Recorder::markSorted(int index) {
    CheckIndex(index);
    Push(Step{StepType::MarkSorted, StepIndex(ToGlobal(index)), kNoStepIndex, 0, 0, 0.0});
}

int Recorder::compareValues(int lhs, int rhs) {
    if (lhs < 0 || lhs > kMaxStepValue || rhs < 0 || rhs > kMaxStepValue) {
        throw SortError("比较的临时数值超出 uint16_t 范围 (0..65535)");
    }
    Push(Step{StepType::CompareValues, kNoStepIndex, kNoStepIndex, StepValue(lhs), StepValue(rhs), 0.0});
    return (lhs > rhs) - (lhs < rhs);
}

// ---------------------------------------------------------------------------
// Replay / statistics
// ---------------------------------------------------------------------------

void ApplyStep(const Step& step, std::vector<int>& data, std::vector<unsigned char>* sortedMarks,
               SortStats& stats) {
    const int n = static_cast<int>(data.size());
    auto valid = [n](int idx) { return idx >= 0 && idx < n; };

    switch (step.type) {
        case StepType::Compare:
            stats.compares += 1;
            stats.accesses += 2;
            break;

        case StepType::CompareValues:
            stats.compares += 1;
            break;

        case StepType::CompareValue:
            stats.compares += 1;
            stats.accesses += 1;
            break;

        case StepType::Access:
            stats.accesses += 1;
            break;

        case StepType::Assign:
            stats.assignments += 1;
            if (valid(step.i)) {
                data[static_cast<std::size_t>(step.i)] = step.value;
                if (sortedMarks && static_cast<std::size_t>(step.i) < sortedMarks->size()) {
                    (*sortedMarks)[static_cast<std::size_t>(step.i)] = 0;
                }
            }
            break;

        case StepType::Swap:
            stats.swaps += 1;
            stats.accesses += 2;
            stats.assignments += 2;
            if (valid(step.i) && valid(step.j) && step.i != step.j) {
                std::swap(data[static_cast<std::size_t>(step.i)],
                          data[static_cast<std::size_t>(step.j)]);
                if (sortedMarks) {
                    if (static_cast<std::size_t>(step.i) < sortedMarks->size())
                        (*sortedMarks)[static_cast<std::size_t>(step.i)] = 0;
                    if (static_cast<std::size_t>(step.j) < sortedMarks->size())
                        (*sortedMarks)[static_cast<std::size_t>(step.j)] = 0;
                }
            }
            break;

        case StepType::MarkSorted:
            if (sortedMarks && valid(step.i) &&
                static_cast<std::size_t>(step.i) < sortedMarks->size()) {
                (*sortedMarks)[static_cast<std::size_t>(step.i)] = 1;
            }
            break;
    }
}

bool IsRangeSorted(const std::vector<int>& data, int rangeL, int rangeR) {
    if (rangeL < 0 || rangeR < rangeL || rangeR >= static_cast<int>(data.size())) return false;
    for (int i = rangeL + 1; i <= rangeR; ++i) {
        if (data[static_cast<std::size_t>(i - 1)] > data[static_cast<std::size_t>(i)]) {
            return false;
        }
    }
    return true;
}

std::vector<unsigned char> FindMisplacedIndices(const std::vector<int>& data,
                                                const std::vector<int>& reference,
                                                int rangeL, int rangeR) {
    std::vector<unsigned char> misplaced(data.size(), 0);
    if (rangeL < 0 || rangeR < rangeL || rangeR >= static_cast<int>(data.size()) ||
        rangeR >= static_cast<int>(reference.size())) {
        return misplaced;
    }
    std::vector<int> expected(reference.begin() + rangeL, reference.begin() + rangeR + 1);
    std::sort(expected.begin(), expected.end());
    for (int i = rangeL; i <= rangeR; ++i) {
        if (data[static_cast<std::size_t>(i)] != expected[static_cast<std::size_t>(i - rangeL)]) {
            misplaced[static_cast<std::size_t>(i)] = 1;
        }
    }
    return misplaced;
}

// ---------------------------------------------------------------------------
// Built-in algorithms (all operate on local indices 0 .. a.length()-1)
// ---------------------------------------------------------------------------

namespace {

void SortBubble(Recorder& a) {
    const int n = a.length();
    for (int end = n - 1; end > 0; --end) {
        bool swapped = false;
        for (int j = 0; j < end; ++j) {
            if (a.compare(j, j + 1) > 0) {
                a.swap(j, j + 1);
                swapped = true;
            }
        }
        a.markSorted(end);
        if (!swapped) break;
    }
}

void SortSelection(Recorder& a) {
    const int n = a.length();
    for (int i = 0; i + 1 < n; ++i) {
        int best = i;
        for (int j = i + 1; j < n; ++j) {
            if (a.compare(j, best) < 0) best = j;
        }
        if (best != i) a.swap(i, best);
        a.markSorted(i);
    }
}

void SortInsertion(Recorder& a) {
    const int n = a.length();
    for (int i = 1; i < n; ++i) {
        int j = i;
        while (j > 0 && a.compare(j - 1, j) > 0) {
            a.swap(j - 1, j);
            --j;
        }
    }
}

void SortShell(Recorder& a) {
    const int n = a.length();
    for (int gap = n / 2; gap > 0; gap /= 2) {
        for (int i = gap; i < n; ++i) {
            int j = i;
            while (j >= gap && a.compare(j - gap, j) > 0) {
                a.swap(j - gap, j);
                j -= gap;
            }
        }
    }
}

void SortMerge(Recorder& a) {
    const int n = a.length();
    if (n <= 1) return;
    std::vector<int> buffer(static_cast<std::size_t>(n), 0);

    std::function<void(int, int)> mergeSort = [&](int lo, int hi) {
        if (lo >= hi) return;
        const int mid = lo + (hi - lo) / 2;
        mergeSort(lo, mid);
        mergeSort(mid + 1, hi);

        // Copy the two runs into the temporary buffer (each read is an access).
        for (int k = lo; k <= hi; ++k) {
            buffer[static_cast<std::size_t>(k)] = a.get(k);
        }

        int left = lo;
        int right = mid + 1;
        int out = lo;
        while (left <= mid && right <= hi) {
            const int lv = buffer[static_cast<std::size_t>(left)];
            const int rv = buffer[static_cast<std::size_t>(right)];
            if (a.compareValues(lv, rv) <= 0) {
                a.set(out++, lv);
                ++left;
            } else {
                a.set(out++, rv);
                ++right;
            }
        }
        while (left <= mid) a.set(out++, buffer[static_cast<std::size_t>(left++)]);
        while (right <= hi) a.set(out++, buffer[static_cast<std::size_t>(right++)]);
    };

    mergeSort(0, n - 1);
}

void SortQuick(Recorder& a) {
    const int n = a.length();
    if (n <= 1) return;

    std::function<void(int, int)> quick = [&](int lo, int hi) {
        if (lo > hi) return;
        if (lo == hi) {
            a.markSorted(lo);
            return;
        }
        int store = lo;
        for (int j = lo; j < hi; ++j) {
            if (a.compare(j, hi) <= 0) {
                if (j != store) a.swap(j, store);
                ++store;
            }
        }
        if (store != hi) a.swap(store, hi);
        a.markSorted(store);
        quick(lo, store - 1);
        quick(store + 1, hi);
    };

    quick(0, n - 1);
}

void SortHeap(Recorder& a) {
    const int n = a.length();
    if (n <= 1) return;

    auto siftDown = [&](int root, int end) {
        while (2 * root + 1 <= end) {
            int child = 2 * root + 1;
            int largest = root;
            if (a.compare(largest, child) < 0) largest = child;
            if (child + 1 <= end && a.compare(largest, child + 1) < 0) largest = child + 1;
            if (largest == root) return;
            a.swap(root, largest);
            root = largest;
        }
    };

    for (int start = n / 2 - 1; start >= 0; --start) {
        siftDown(start, n - 1);
    }
    for (int end = n - 1; end > 0; --end) {
        a.swap(0, end);
        a.markSorted(end);
        siftDown(0, end - 1);
    }
}

void SortCounting(Recorder& a) {
    const int n = a.length();
    if (n <= 1) return;

    int minIdx = 0;
    int maxIdx = 0;
    for (int i = 1; i < n; ++i) {
        if (a.compare(i, minIdx) < 0) minIdx = i;
        if (a.compare(i, maxIdx) > 0) maxIdx = i;
    }
    const int minimum = a.get(minIdx);
    const int maximum = a.get(maxIdx);

    // Built-in data is guaranteed to stay well inside the 1..999 value range.
    const std::size_t buckets = static_cast<std::size_t>(maximum - minimum + 1);
    std::vector<int> counts(buckets, 0);
    for (int i = 0; i < n; ++i) {
        const int v = a.get(i);
        ++counts[static_cast<std::size_t>(v - minimum)];
    }

    int out = 0;
    for (int value = minimum; value <= maximum; ++value) {
        int& count = counts[static_cast<std::size_t>(value - minimum)];
        while (count > 0) {
            a.set(out, value);
            a.markSorted(out);
            ++out;
            --count;
        }
    }
}

}  // namespace

RunResult RunBuiltin(BuiltinAlgorithm algorithm, const std::vector<int>& initialData,
                     int rangeL, int rangeR, std::size_t maxSteps) {
    RunResult result;
    try {
        std::vector<int> data = initialData;
        std::vector<Step> steps;
        Recorder recorder(data, rangeL, rangeR, steps, maxSteps);

        switch (algorithm) {
            case BuiltinAlgorithm::Bubble:    SortBubble(recorder); break;
            case BuiltinAlgorithm::Selection: SortSelection(recorder); break;
            case BuiltinAlgorithm::Insertion: SortInsertion(recorder); break;
            case BuiltinAlgorithm::Shell:     SortShell(recorder); break;
            case BuiltinAlgorithm::Merge:     SortMerge(recorder); break;
            case BuiltinAlgorithm::Quick:     SortQuick(recorder); break;
            case BuiltinAlgorithm::Heap:      SortHeap(recorder); break;
            case BuiltinAlgorithm::Counting:  SortCounting(recorder); break;
            default:
                throw SortError("未知的内置算法");
        }

        result.ok = true;
        result.steps = std::move(steps);
        result.finalData = std::move(data);
    } catch (const StepLimitError& e) {
        result.ok = false;
        result.limitHit = true;
        result.error = e.what();
    } catch (const std::exception& e) {
        result.ok = false;
        result.error = e.what();
    }
    return result;
}

}  // namespace vs
