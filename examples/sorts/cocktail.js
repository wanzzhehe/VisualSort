// 外部排序脚本示例：鸡尾酒排序（双向冒泡）
// 在“JS 排序”标签页点击“导入”选择本文件，或直接把文件拖入窗口。
// 其中使用 CompareValue(idx, value) 将 a[idx] 与暂存值 key 比较。
function sort(a) {
  let lo = 0;
  let hi = a.length - 1;

  while (lo < hi) {
    let lastSwap = lo;
    for (let j = lo; j < hi; j++) {
      if (a.compare(j, j + 1) > 0) {
        a.swap(j, j + 1);
        lastSwap = j;
      }
    }
    hi = lastSwap;

    if (lo >= hi) break;

    lastSwap = hi;
    for (let j = hi; j > lo; j--) {
      if (a.compare(j - 1, j) > 0) {
        a.swap(j - 1, j);
        lastSwap = j;
      }
    }
    lo = lastSwap;
  }

  // 用 CompareValue 演示：确认区间端点不小于哨兵值 0
  if (lo === hi) {
    a.CompareValue(lo, 0);
  }
}
