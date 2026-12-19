// 自定义数据生成器：从外部文本文件读取数据
// 用法：在“JS 生成器”标签页点击“导入”选择本文件（或把本文件拖入窗口），
//       再点击“生成”。readFile 的相对路径以本脚本所在目录为基准，
//       因此同目录下的 numbers.txt 会被自动读取。
function generate(n, min, max) {
  const text = readFile("numbers.txt");
  const parts = text.split(/[\s,;]+/);
  const out = [];
  for (let i = 0; i < parts.length; i++) {
    if (parts[i] === "") continue;
    out.push(Number(parts[i]));
    if (out.length >= n) break;
  }
  // 文件中的数字不足 n 个时，重复使用已有数据；文件为空则使用 min。
  const values = [];
  for (let i = 0; i < n; i++) {
    const k = i < out.length ? i : 0;
    values.push(out.length > 0 ? out[k] : min);
  }
  return values;
}
