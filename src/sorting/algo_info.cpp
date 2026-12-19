#include "sorting/algo_info.h"

#include <array>

namespace vs {

const AlgoInfo& GetAlgoInfo(BuiltinAlgorithm algorithm) {
    static const std::array<AlgoInfo, kBuiltinCount> kInfo = {{
        {L"冒泡排序", L"O(n)", L"O(n²)", L"O(n²)", L"O(1)", true,
         L"相邻元素两两比较，逆序就交换。每一轮都会把当前未排序区间的最大值“冒泡”到末尾；若某一轮没有发生交换，说明已经有序。"},
        {L"选择排序", L"O(n²)", L"O(n²)", L"O(n²)", L"O(1)", false,
         L"每一轮从未排序区间中选出最小元素，与区间首位交换。比较次数固定，交换次数最少，适合观察“选择—交换”的过程。"},
        {L"插入排序", L"O(n)", L"O(n²)", L"O(n²)", L"O(1)", true,
         L"像整理手牌一样，把当前元素插入左侧已有序区间的正确位置。数据越接近有序，需要的比较和交换越少。"},
        {L"希尔排序", L"O(n log n)", L"O(n^1.3)", L"O(n²)", L"O(1)", false,
         L"按递减的增量对数组分组，在每组内做插入排序。较大的增量让元素大步向目标位置靠拢，最后一轮增量为 1 时完成排序。"},
        {L"归并排序", L"O(n log n)", L"O(n log n)", L"O(n log n)", L"O(n)", true,
         L"递归拆分区间，再借助临时缓冲区把两个有序子区间合并写回。读取计入访问，写回计入赋值，临时值的比较同样计入比较次数。"},
        {L"快速排序", L"O(n log n)", L"O(n log n)", L"O(n²)", L"O(log n)", false,
         L"取区间末尾元素作为基准（Lomuto 分区），把小于等于基准的元素移到左侧，基准归位后递归处理左右区间。分区完成后基准位置会被标记为已就位。"},
        {L"堆排序", L"O(n log n)", L"O(n log n)", L"O(n log n)", L"O(1)", false,
         L"先把数组原地调整为大顶堆，再反复把堆顶最大值交换到末尾并重建堆。无需额外数组，适合观察堆顶与末尾元素的交换。"},
        {L"计数排序", L"O(n + k)", L"O(n + k)", L"O(n + k)", L"O(k)", false,
         L"先扫描一遍确定最小值和最大值（计入比较与访问），再统计每个值出现的次数并按值从小到大写回原数组。主体过程不比较元素；数值范围 k 越大，计数数组占用的空间越多。"},
    }};
    const int index = static_cast<int>(algorithm);
    if (index < 0 || index >= kBuiltinCount) return kInfo[static_cast<std::size_t>(BuiltinAlgorithm::Bubble)];
    return kInfo[static_cast<std::size_t>(index)];
}


}  // namespace vs
