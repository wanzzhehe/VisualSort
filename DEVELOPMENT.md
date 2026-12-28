# VisualSort 开发说明与开发记录

本文件集中保存开发相关的变更记录、实现细节、性能优化、工程结构与验证信息；面向用户的功能与使用说明见 [README.md](README.md)。

## 开发记录

### 播放动画面板（ChartPanel）Vulkan 离屏渲染重构（分支 `feature/vulkan-chart-panel`）
- 将播放排序动画的图表面板拆分为“场景构建 + 双后端渲染”：新增 `ui/core/chart_primitives.h` 与 `ui/panels/chart_scene.*`，`BuildChartScene` 只做纯计算，把范围底衬 / 强调条、网格线、柱体（圆角顶 + 高亮帽带 / 细柱小数高度 / 方角柱）、基线、高亮三角标记与刻度线转为卡片局部像素坐标的 `ChartPrimitive` 列表，并输出坐标轴 / 数值 / 下标刻度文字标签；不依赖 Graphics 或设备，便于单元测试复用。
- 新增 `ui/vulkan/chart_renderer.*`：运行时通过 `LoadLibraryW("vulkan-1.dll")` + `VK_NO_PROTOTYPES` 动态加载 Vulkan，无链接依赖。初始化 instance / 选择独立或集成 GPU / 创建逻辑设备、命令池、渲染通道与图形管线；每帧把所有图元写入 host-visible 实例缓冲，以一次实例化绘制（4 顶点 quad + 每图元 `rect / radii / color / capColor`）渲染到 `B8G8R8A8_UNORM` 离屏图像，渲染后拷贝到 staging buffer 读回，再通过预乘 DIB + `AlphaBlend` 合成为卡片内容上的一层。
- 着色器（`ui/vulkan/shaders/chart.{vert,frag}`）在片元阶段用有符号距离场绘制带独立顶部 / 底部圆角的矩形（覆盖圆角柱、细柱小数高度抗锯齿与高亮帽带）及向下的三角标记；预乘输出配合 `ONE / ONE_MINUS_SRC_ALPHA` 混合。SPIR-V 由 `tools/build_shaders.py`（`glslc --target-env=vulkan1.0`）编译并内嵌到 `ui/vulkan/chart_shaders.h`，运行时无需 shader 编译器或外部文件。
- 面板主体（卡片背景、标题、元信息胶囊、图例、徽章、操作条、状态文字与数值 / 坐标文字、圆角 / 方角切换按钮）仍由 GDI+ 绘制；仅排序动画中随帧变化的绘图区交给 Vulkan。初始化失败或运行出错时自动回退到 `RenderSceneGdi`（按同一图元列表用 GDI+ 绘制），并删除旧的 `CornerSprite` 贴图缓存与柱体矩形批处理代码。`VISUALSORT_VULKAN=0` 可强制回退以便对比排查；Vulkan 不可用时初始化会通过 `OutputDebugString` 输出原因。
- 构建系统新增 `cmake/Vulkan.cmake` 与 `VISUALSORT_ENABLE_VULKAN`（默认 `ON`）：`check_include_file_cxx(vulkan/vulkan.h)` 探测头文件（支持 `VULKAN_SDK`），找到时定义 `VISUALSORT_HAS_VULKAN=1`；未找到时编译桩实现并继续使用 GDI+ 回退。`VisualSort.exe` 仍为单文件、静态链接的 MinGW 运行时，不新增 DLL 链接依赖。
- 新增 `tests/ui/test_chart_scene.cpp`（`ui.chart_scene`），覆盖像素坐标换算与标签数量、圆角柱 / 高亮帽带、范围底衬与强调条、活动步骤三角标记与重复下标去重、校验颜色、方角风格、N = 400 密集细柱小数高度以及空数据。验证：MSYS2 UCRT64 构建无警告，测试 4000 / 4000 全部通过；实机（RTX 4070 SUPER，`vulkan-1.dll` + `nvoglv64.dll` 已加载）截图确认初始 / 播放中 / 校验完成状态、圆角与方角、N = 1000 细柱渲染正常，`VISUALSORT_VULKAN=0` 回退路径截图一致。

### 收紧界面左右与底部外边距
- `AppLayout::Compute` 中外边距 `margin` 由 `18` 缩小为 `10` 逻辑像素：统计卡片 / 图表 / 播放条 / 侧栏卡片距窗口左、右、下边界更紧凑，主列与侧栏相应增宽。
- 顶栏同步对齐：`HeaderPanel` 的 Logo 左移至 `x = 10`、标题与副标题同步左移 8 像素，底部分割线延伸为 `x = 10 .. viewWidth - 10`；顶栏右侧控件与窗口按钮位置不受影响。
- 验证：截图确认左 / 右 / 下边界间距明显收紧且卡片对齐一致，无裁切或重叠；构建无警告，测试全部通过。

### 按参考样式重绘右上角窗口控制按钮图标
- `WindowButtonWidget` 图标改为参考图样式：圆角细描边（1.35 逻辑像素，圆头线帽 / 圆角连接）；最小化为与方框等宽的短横线；最大化为单一圆角方框（`BuildRoundedRectPath`，圆角 1.8）；还原为两个错位叠加的圆角方框（前框在左下、后框在右上，使用 `CombineModeExclude` 裁剪掉被前框遮挡的部分，仅露出顶部 / 右侧边角）；关闭为等宽 X。保留原有悬停 / 按下圆角高亮与关闭按钮红色悬停。验证：放大截图确认普通与最大化（还原图标）两种状态均与参考图一致。

### 恢复自定义标题栏的最小化 / 最大化 / 还原平滑动画
- 原因：DWM 与 Shell 依据窗口样式位决定窗口是否属于“标准带标题栏的顶层窗口”。此前的无边框实现使用 `WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU`（缺少 `WS_CAPTION`），系统将其视为弹出窗口，从而跳过最小化 / 最大化 / 还原的 DWM 动画与部分贴靠行为。
- 参考 Electron / OpenCode Desktop 等自定义标题栏（`titleBarStyle: 'hidden'` / frameless）的做法：保留标准窗口样式位（Electron 在 frameless 下仍显式保留 `WS_CAPTION | WS_OVERLAPPED | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX`），仅通过 `WM_NCCALCSIZE` 与客户区自绘把标题栏“视觉上隐藏”，窗口动画、阴影、Snap 与任务栏过渡仍由系统原生处理。
- 修改：`kWindowStyle` 改为 `WS_OVERLAPPEDWINDOW`（包含 `WS_CAPTION / WS_SYSMENU / WS_THICKFRAME / 最小化 / 最大化`），`CreateWindowExW` 不再附加 `WS_EX_APPWINDOW`；创建后调用 `SetWindowPos(..., SWP_FRAMECHANGED)` 触发 `WM_NCCALCSIZE`，避免初始显示原生标题栏；非最大化时 `WM_NCCALCSIZE` 返回 0 保持全客户区无边框，最大化时把客户区钳制到显示器工作区（保留系统按标准窗口计算的最大化矩形，避免超出屏幕裁切）；`WM_GETMINMAXINFO` 仅保留最小尺寸约束。
- 验证：实际屏幕截图确认无原生标题栏、无白边且四角圆角正常；最大化客户区精确等于工作区（2560×1528 @150% DPI，原点 0,0）、还原与关闭正常；构建无警告，测试全部通过。

### 修复音量条滑出即消失无法拖动
- 原因：标题栏合并后 `kTitleBarHeight = 64` 覆盖整个顶栏行；音效开关与下方音量浮层之间的连接区域及浮层顶部（逻辑 y < 64）在 `WM_NCHITTEST` 中只有 `HeaderPanel` 的按钮（最小化 / 最大化 / 关闭 / 音效）返回 `HTCLIENT`，其余返回 `HTCAPTION`。鼠标离开音效开关移向音量浮层时进入 `HTCAPTION` 区域，客户区鼠标跟踪结束并触发 `WM_MOUSELEAVE`，`OnMouseLeave` 立即关闭浮层，导致无法移到音量条上拖动。
- 修复：新增 `App::IsTitleBarClientArea`：除顶栏按钮外，当音量浮层处于展开状态且指针位于音效开关纵向范围至浮层底部、浮层横向范围（包含开关与浮层之间的连接走廊和浮层主体）时也返回 `HTCLIENT`；`WM_NCHITTEST` 改用该判定。窗口其他区域（顶栏空白等）仍返回 `HTCAPTION`。
- 验证：DPI 感知探测 `WM_NCHITTEST`：浮层关闭时顶栏空白与开关下方间隙返回 `HTCAPTION (2)`；通过音效开关打开浮层后，音效开关、间隙、浮层顶部与浮层主体均返回 `HTCLIENT (1)`，顶栏空白仍为 `HTCAPTION`。屏幕截图确认点击音效后音量浮层正常显示，滑杆拖动逻辑可用；构建无警告，测试全部通过。

### 窗口圆角（DWM 圆角过渡）
- 无边框窗口（`WM_NCCALCSIZE` 返回 0）在 Windows 11 上通过 `DwmSetWindowAttribute` 设置 `DWMWA_WINDOW_CORNER_PREFERENCE = DWMWCP_ROUND`，由 DWM 对四角进行抗锯齿圆角裁剪并保留窗口阴影；同时开启 `DWMWA_USE_IMMERSIVE_DARK_MODE` 并将 `DWMWA_BORDER_COLOR` 设为与 `pal::HeaderLine` 一致的深色，避免浅色描边。
- 旧系统不支持圆角属性时回退为按 DPI 计算的 `CreateRoundRectRgn` 窗口区域，并在 `WM_SIZE`（含最大化 / 还原 / 最小化）时同步更新或清除区域；DWM 可用时不创建区域。相关 API 通过 `dwmapi.dll` 动态解析，不增加链接依赖。
- 验证：`tools/capture.ps1 -Screen` 实际屏幕截图及左上角放大裁剪确认四角为平滑圆角过渡、无白边；最大化 / 还原 / 关闭仍正常；构建无警告，测试全部通过。

### 修复 UI 顶部白边（真正无边框客户区）
- 原因：窗口虽为 `WS_POPUP | WS_THICKFRAME`（无原生标题栏），但默认仍保留非客户区缩放边框，顶部几像素的浅色原生边框在深色界面上表现为明显白边。
- 修复：处理 `WM_NCCALCSIZE`（`wParam == TRUE` 时返回 0），使客户区覆盖整个窗口矩形，彻底去掉原生边框；`WM_NCHITTEST` 改为手动检测窗口四边与四角缩放区（按 DPI 与 `SM_CXSIZEFRAME / SM_CYSIZEFRAME + SM_CXPADDEDBORDER` 计算厚度）并返回 `HTLEFT / HTRIGHT / HTTOP / HTBOTTOM / HT*CORNER`，顶栏 `HTCAPTION` 与控件 `HTCLIENT` 逻辑保持不变；`WM_GETMINMAXINFO` 将最大化位置 / 尺寸对齐到显示器工作区（`rcWork - rcMonitor`），避免无边框窗口最大化时超出屏幕被裁切；最小窗口尺寸与初始窗口尺寸不再叠加边框（客户区即窗口矩形），移除 `AdjustWindowRectForDpi`。
- 验证：`tools/capture.ps1 -Screen` 实际屏幕截图确认顶部与四周白边消失、深色界面贴合窗口边缘；最大化填满工作区、还原、关闭均正常；构建无警告，测试全部通过。

### PowerShell 工具脚本迁移到 PowerShell 7
- `tools/capture.ps1` 与 `tools/ui_auto.ps1` 重构为 PowerShell 7（`pwsh`）脚本：添加 `#requires -Version 7.0`、`[CmdletBinding()]`、`Set-StrictMode -Version Latest` 与 `$ErrorActionPreference = 'Stop'`；改用 `Add-Type -AssemblyName System.Drawing.Common`、`::new()` 构造、三元表达式、`??`、`-split ':', 2`、`[IntPtr]::new(...)` / `[IntPtr]::Zero` 等现代写法；P/Invoke 声明统一格式并标注 `MarshalAs(UnmanagedType.Bool)`。
- 重构 `ui_auto.ps1` 内部辅助函数：坐标缩放、光标移动、`LParam` 组装、`WM_*` 发送与命名键表（`$script:SpecialKeys`）集中封装，保留原有全部动作（`click / dblclick / down / up / move / key / keyup / type / ctrl / paste / paste64 / cut / copy / selectall / fg / sleep / shot / wheel / reposition / dims`）与日志输出。
- 修复 `Update-ClientOrigin`：`ClientToScreen` 会以传入 `POINT` 作为输入坐标，原实现重复调用时把上次的屏幕坐标当客户坐标再次累加；现在每次查询前重置 `POINT` 为零。
- 清理未使用的 P/Invoke（如 `capture.ps1` 中未使用的 `GetClientRect` / `ShowWindow`）；路径创建与 PNG 保存改用 .NET API 并确保 `Graphics` / `Bitmap` 在 `finally` 中释放。
- 验证：使用 `pwsh` 7.7.1 运行 `tools/ui_auto.ps1`（点击标签页、`selectall` + `paste64`、双击、滚轮、截图、最大化 / 还原 / 关闭）与 `tools/capture.ps1` 均正常；项目构建与测试通过。

### 合并自定义标题栏与顶部栏（按参考样式）
- 参考样式要求窗口按钮位于顶部栏右上角、QuickJS 状态徽标与音效开关左移让位，因此移除独立的 34px 迷你标题栏条带与 `TitleBarPanel`，由 `HeaderPanel` 同时承担顶部栏与自定义标题栏渲染：左侧保留 Logo / VisualSort 标题，右侧依次为 QuickJS 状态徽标、音效开关、最小化 / 最大化（还原）/ 关闭按钮（`WindowButtonWidget` 仍为独立控件，`HeaderPanel` 持有并注册到命中测试）。
- 布局恢复单行顶栏：`AppLayout::Compute` 中 `top` 恢复为 `76`，标题栏窗口按钮放在顶栏右侧（`46×34` 逻辑像素、`y = 15`，关闭按钮贴右边缘），音效开关右缘贴齐 `btnWinMin.X - 10`、QuickJS 徽标紧随其左；统计、图表、侧栏等高度与原先一致，窗口最小客户区高度恢复为 `672`，初始高度恢复为 `clamp(workHeight - 16, 600, 900)`。`kTitleBarHeight` 改为 `64`（整个顶栏行作为拖动 / 双击最大化区域）。
- `WM_NCHITTEST` 对顶栏行内所有交互控件（`App::IsHeaderControl`，即 `HeaderPanel` 注册的音效开关与三个窗口按钮）返回 `HTCLIENT`，其余区域返回 `HTCAPTION`；`App::HitButton` / `CursorAt` 通过 `HeaderPanel` 命中按钮。`BindWidgetCallbacks()` 将窗口按钮绑定到最小化 / 最大化还原 / 关闭。
- 验证：项栏截图确认 QuickJS 徽标、音效开关左移并与右上角窗口按钮同一行对齐；自动化点击最大化（填满工作区、图标切换为还原）、还原、关闭均正常；构建无警告，测试全部通过。

### 自定义标题栏（不使用原生标题栏）
- 主窗口改为 `WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU` 样式并带 `WS_EX_APPWINDOW`：不再显示系统原生标题栏，同时保留原生缩放边框、Aero Snap、DWM 阴影、任务栏按钮与 Alt+Tab。`WM_NCHITTEST` 中，`ui::kTitleBarHeight`（34 逻辑像素）高度的标题栏条带除标题栏按钮外返回 `HTCAPTION`（由系统处理拖动、双击最大化 / 还原、右键系统菜单与贴靠），按钮区域返回 `HTCLIENT` 由 `App` 正常处理，其余区域沿用 `DefWindowProc` 的原生缩放命中结果。
- 新增 `ui/panels/title_bar_panel.*` 与 `ui/widgets/window_button.*`：`TitleBarPanel` 自绘标题栏底色、底部分割线、迷你应用图标与标题“VisualSort — 排序算法可视化”，并持有最小化 / 最大化（还原）/ 关闭三个 `WindowButtonWidget`（悬停浅色圆角高亮、关闭按钮悬停红色、矢量图标；窗口最大化时切换为还原图标）。按钮通过 `BindWidgetCallbacks()` 绑定 `ShowWindow(SW_MINIMIZE)`、最大化 / 还原切换与 `PostMessage(WM_CLOSE)`；`App::HitTitleBarControl` 暴露按钮命中供窗口过程区分 `HTCLIENT` / `HTCAPTION`。
- `UiLayout` 新增 `btnWinMin / btnWinMax / btnWinClose` 与 `kTitleBarHeight`；`AppLayout::Compute` 计算标题栏按钮矩形，并将顶栏 Logo / 标题 / QuickJS 徽标 / 音效开关及全部卡片内容下移标题栏高度；`HeaderModel::windowMaximized` 由 `IsZoomed(hwnd_)` 驱动还原图标。窗口最小客户区高度调整为 `672 + kTitleBarHeight`，初始窗口高度按标题栏高度补偿以保持内容区高度；`WM_GETMINMAXINFO`、初始尺寸计算与 `CreateWindowExW` 统一使用新窗口样式。
- 验证：UI 自动化点击最大化（窗口填满工作区、内容无裁切、最大化图标切换为还原）、还原、关闭（进程正常退出）均正常；标题栏排版与现有深色风格一致。

### 统一 JS 排序与 JS 生成器的图表操作条错误提示
- JS 排序脚本执行失败（`state_ == Error` 且 `algoMode_ == JavaScript`）时，排序动画上方操作条不再显示原始错误文本，而是与自定义数据生成器失败时保持同样方式：红色提示“自定义排序脚本执行失败 · 请查看右侧“JS 排序”面板并修复脚本”，引导用户到右侧面板查看错误框并修复脚本；完整错误信息仍显示在“JS 排序”面板错误框、编辑器出错行高亮及调试输出窗口中。
- 非脚本（内置算法）错误仍保留原有的原始错误文本提示。

### 脚本执行错误输出到调试窗口并红色高亮
- `App` 的调试输出缓冲由单一 `debugText_` 改为 `std::vector<ui::DebugLine>`（每行文本 + `error` 标志）；`DebugModel` 改为暴露 `lines`，`DebugPopup::Render` 直接按行渲染而不再每帧拆分字符串。错误行使用 `pal::Red` 文字并叠加浅红行底色（`Rgb(pal::Red, 28)`），普通输出保持原色。
- 新增 `App::AppendDebugText` / `AppendDebugError`：保持 `Debug.Print` 无换行拼接语义；错误输出强制另起一行并以普通空行结束，保证之后追加的普通输出不会被染红；仍按 200,000 字符裁剪并自动尾随滚动；连续相同的错误只记录一次（出现新的普通输出或不同错误后恢复显示）；清空按钮同时清除调试行与去重状态。
- 接入点：`App::PrepareSteps`（JS 排序脚本失败）与 `App::GenerateDataFromConfig`（JS 数据生成器失败，覆盖点击生成、编辑实时重新生成、数据分布 / 规模切换等路径）在追加 `result.debugOutput` 之后调用 `AppendDebugError(Utf8ToWide(result.error))`。
- 验证：UI 自动化截图确认排序脚本先 `Debug.Println("start")` 再 `throw new Error("boom")` 时，调试窗口显示白色 `start` 与红色错误及调用栈行；生成器抛出 `genfail` 时错误同样以红色高亮显示。

### 编辑器双击选词
- 主窗口过程新增 `WM_LBUTTONDBLCLK` 转发 `App::OnLButtonDoubleClick`：仅当双击位于当前 JS 标签页的编辑器矩形内时生效（调试弹窗 / 下拉弹层打开时忽略），进入编辑器焦点并调用 `CodeEditor::MouseDoubleClick`。
- `CodeEditor::MouseDoubleClick`：点击代码区时按实际字符宽度定位被点击字符，标识符 / 数字 / 非 ASCII 文本（如中文注释）按连续单词字符扩展到词边界后选中；标点等非单词字符只选中该字符；点击行尾之后仅移动光标；双击行号区选中整行。选区以单词起点为锚点并进入拖拽状态，按住继续移动可从单词起点扩展选择。
- 动画播放 / 校验期间双击同样走 `scriptRedrawPending_` 的脚本面板部分重绘路径，不触发整窗重绘。
- `tools/ui_auto.ps1` 新增 `dblclick` 动作；`ui.code_editor` 新增双击测试（单词 / 数字 / 标点 / 中文单词 / 行尾之外 / 行号区整行 / 双击后拖动扩展 / 越界忽略）。
- README 代码编辑器快捷键小节补充双击选词说明。

### 修复播放期间编辑器拖选导致动画卡顿
- 原因：`App::OnMouseMove` 在编辑器拖选分支中每次都置 `fullRedrawPending_ = true` 并 `Redraw()`；播放 / 校验动画运行期间每次鼠标移动都会触发一次整窗重绘（背景、顶栏、图表、侧栏全部重绘，约 14–20 ms），与动画帧竞争导致掉帧卡顿。
- 修复：动画运行期间（`smoothPlayback`）拖选只更新编辑器选区并置新增的 `scriptRedrawPending_` 标记，不再每次移动整窗重绘；`PumpAnimation` 按常规约 15 ms 帧节奏为该标记调度一次重绘，`App::Render` 的快速播放帧路径在保留后备缓冲上只额外重绘 `ScriptPanel`（并清除标记），其余静态区域保持上一帧像素。非动画状态仍走原有整窗重绘；整窗重绘、鼠标释放后的下一次全量帧会清除该标记。
- `tools/ui_auto.ps1` 新增 `down` / `up` 动作，便于自动化脚本模拟按住左键拖选。
- 验证：UI 自动化在播放中按住左键在编辑器内拖选，选区高亮实时显示、播放步数与统计继续推进，无卡顿；单元测试全部通过。

### 冗余代码清理与逻辑简化
- 布局共享：`AppLayout` 改为继承 `ui::UiLayout`，直接填充同一份几何快照；删除 `AppLayout` 重复声明的全部控件矩形字段、`UiLayout` 注释中过时的“App 负责命中测试 / Render 填充”描述，以及 `App::Render` 中每帧逐字段拷贝约 40 行布局快照的代码。音量浮层几何（`btnSound` / `volumePopup` / `volumeTrack`）改由 `Compute` 直接写入 `UiLayout`，`App::UpdateLayout` 同步到 `VolumeControl`，删除不再使用的 `VolumeControl::GetGeometry`。
- 图表几何共享：`ChartGeometry` 与 `ComputeChartGeometry` 移入 `ui/core/chart_metrics.h`，`App::GetChartGeom`（指针悬停 / 提示映射）与 `ChartPanel` 共用同一套绘图区公式；删除 `App::ChartGeom` 与 `ChartPanel` 内重复的 `ComputeGeometry`。
- DIB 缓存去重：新增 `CreatePremultipliedDib`（`ui/core/gdi_utils`），`Panel::EnsureCache` 与 `ChartPanel::EnsureSprite` 共用“PARGB 位图 → top-down DIB section”创建与像素拷贝逻辑，删除两处约 30 行重复代码。
- 脚本文件处理去重：`ReadTextFileUtf8` 统一移除 UTF-8 BOM，删除 `app_actions.cpp` 中三处重复的 BOM 判断（`readFile` 读取的外部数据文件同样受益）；新增 `App::LoadSortScript` / `App::LoadGeneratorScript` 与 `ReadTextFileIfChanged`，供导入脚本、导入文件自动重载、外部编辑临时文件同步三条路径复用。
- 播放逻辑简化：`PrepareSteps` 失败分支改用 `RewindPlayback(false)` 统一重置运行状态后再设置错误；`HandleStartPause` 合并重复的“步骤为空 / 已到末尾”立即完成分支；`PumpAnimation` 抽出 `frameDue` 判断替换四处重复的帧间隔检查；`DescribeStepText` 与 `TriggerStepAudio` 共用 `DataValueAt`。
- 输入与面板清理：`OnKillFocus` 复用 `StopBlinkTimer()`，编辑器点击路径去掉 `FocusEditor()` 之后重复的 `StartBlinkTimer()`，两个编辑器的失焦 / 拖拽清理改为统一循环；`ScriptPanel` 的 JS 排序与 JS 生成器标签页共用底部“错误框 / 文件错误 / API 卡片”绘制；`DebugPopup` 的行高、内容顶部、底部内边距与文本内缩提升为类常量，供 `App::DebugVisibleLineCount` 复用，避免两处常量漂移。
- 删除未引用代码：`gdi_utils` 的 `FormatInt` / `FillEllipse` / `DrawVerticalGradient`，`DrawIcon` 未使用的 `primary` 参数，`ButtonWidget::GetIcon / Enabled / Visible`，`CodeEditor::CharWidth / LineHeight / ErrorLine / LineCount` 与 `lineHeight_`、`Pos::operator!=`，`DropdownWidget::PopupContains`（`ItemAt` 改为未展开时返回 -1），`App::InRect`，`theme.h` 中 5 个未使用配色与 `tag` 字体，以及若干未使用 include。
- `CodeEditor::TokenColor` 改为私有静态成员函数并直接接收 `TokenKind` 枚举（`switch` 覆盖全部枚举值），移除原先 `int` 参数、`static_cast<int>` 转换与“与私有枚举对应”的硬编码注释。
- 验证：构建无警告，测试 2668 / 2668 全部通过；UI 自动化回归截图确认初始界面、下拉弹层、脚本错误状态（`PrepareSteps` 重置路径、底部错误卡片）、图表与卡片缓存渲染无视觉回退。

### 修复编辑器滚轮滚动被每帧 SetBounds 重置的问题
- 原因：`ScriptPanel::Update()` 每帧对两个 `CodeEditor` 调用 `SetBounds(layout.editor)`，而 `CodeEditor::SetBounds()` 无条件调用 `EnsureCaretVisible()`；光标位于第 0 行时，`EnsureCaretVisible()` 会把 `firstLine_` 拉回光标所在行，导致滚轮刚滚动就被下一帧重置为顶部（首次启动切换 JS 标签页后必现）。
- 修复：`CodeEditor::SetBounds()` 在矩形（X / Y / Width / Height）未变化时直接返回，仅在实际尺寸或位置变化时重新执行光标 / 滚动夹取；`ScriptPanel::Update()` 仍可每帧同步边界。
- `ui.code_editor` 新增滚轮回归测试：每帧重复 `SetBounds` 时保持滚动位置、滚轮上下滚动与顶部夹取、真实尺寸变化时重新夹取、内容全部可见时无法滚动。

### 下拉框与编辑器组件化（自持列表 / 逻辑与变更回调）
- `DropdownWidget` 自带完整下拉逻辑：内部持有 `items_`、`selectedIndex_`、`displayText_`（自定义 / 外部脚本时的显示覆盖）、`open_` 与 `hoveredItem_`，以及静态项表填充（`SetItems`）、选中同步（`SetSelectedIndex`）、视图高度（`SetViewHeight`）和 `OnSelect(int)` 回调；弹层几何（`PopupRect` 依据触发器矩形的下方 5px 放置、超出视图底部时自动上翻并夹取）、条目命中（`ItemAt`）、悬停高亮（`UpdatePopupHover` 返回是否变化）、键盘导航（Up / Down 循环、Enter / Space 提交、Esc 关闭，`HandleKeyDown`）、点击提交（`Pick` 关闭后设置选中并触发 `OnSelect`）以及弹层列表绘制（`RenderPopup`，原 `PopupMenu` 浮层绘制全部移入控件）均由控件自己完成。
- 删除 `PopupMenu` 浮层、`PopupModel` / `UiModel::popup`、`DropdownId` 枚举、`App::PopupRect / PopupItemAt / DropdownCount / DropdownSelected / DropdownItem / DropdownDisplayText / DropdownTriggerRect / ApplyDropdown`、`AppLayout::PopupRect / DropdownTrigger`、`ActionRegistry<DropdownId, int>` 与 `action_registry.h`。`App::openDropdown_` 改为 `ui::DropdownWidget*`：只负责“同时只有一个列表展开”的协调、把鼠标 / 键盘 / 滚轮事件转发给打开的下拉框、在 `App::Render` 末尾调用 `openDropdown_->RenderPopup(ctx)` 叠加绘制；`App::BindWidgetCallbacks()` 填充四个下拉框的静态项表并绑定 `OnSelect` 与触发按钮回调。
- 视图模型只携带数据：`DataModel::distributionIndex`、`ScriptModel::algorithmIndex / sortPresetIndex / sortPresetCustomText / genPresetIndex / genPresetCustomText`；移除 `ScriptModel` 中的编辑器指针、下拉文本与 `openDropdown`，取消 / 应用切换由下拉控件自己的选中状态驱动。
- `CodeEditor` 新增 `OnTextChanged` 回调：所有用户编辑入口（`InsertText` / 自动缩进 / `Backspace` / `DeleteForward` / `CutSelection` / `Undo` / `Redo` / 缩进与反缩进）在文本实际变化后触发回调；程序化 `SetText`（切换预设、导入、外部同步）保持静默。`App` 不再在按键 / 字符输入前后比较 `Text()`，由回调直接调用 `NotifySortScriptEdited` / `NotifyGeneratorScriptEdited`。
- 两个 `CodeEditor` 实例从 `App` 移入 `ScriptPanel`（`SortEditor()` / `GeneratorEditor()` 访问器），由面板在 `Update()` 中设置几何并根据 `Graphics` 首次测量等宽字符宽度；`App` 通过 `SortEditor()` / `GeneratorEditor()` / `ActiveEditor()` 访问，`ScriptModel` 不再暴露编辑器指针。
- 新增 `ui.dropdown_widget`（60 项）与 `ui.code_editor`（40 项）测试套件，覆盖下拉框项表 / 显示覆盖 / 弹层几何与上翻 / 条带命中 / 悬停变化 / 鼠标与键盘选择 / 关闭规则，以及编辑器文本变化回调、光标移动与无变化操作不触发、撤销重做与 Tab 缩进通知。

### 按钮组件回调化与移除 ButtonId 分派
- `ButtonWidget` 从“每帧临时创建、只负责绘制”的绘制助手改为长期存在的交互组件：内部持有事件回调 `OnClick` / `OnPress` / `OnRelease` / `OnHover`（`SetOnClick` / `SetOnPress` / `SetOnRelease` / `SetOnHover`），自行维护 `pressed_` / `hovered_` / `enabled_` / `visible_` / 标签 / 图标 / 主次样式状态，并由 `Press()` → `Release(inside)` → `Click()` 驱动激活：`Press()` 触发 `OnPress`（禁用或隐藏时拒绝按下），`Release(inside)` 触发 `OnRelease` 并在指针仍在按钮内时触发 `OnClick`，`Click()` 供键盘快捷键等程序化激活复用同一 `OnClick`；`OnHover` 在 `TrackHover(ctx)` / `SetHovered()` 检测到进入 / 离开变化时触发。
- 删除 `ButtonId` 枚举、`ActionRegistry<ButtonId>`、`App::ActivateButton` 与 `AppLayout::HitButton` 的 id 命中测试；`app_commands.cpp` 的 `BindWidgetCallbacks()` 在启动时直接为每个按钮绑定回调。`App::pressedButton_` 改为 `ui::ButtonWidget*`，鼠标按下记录被按下的组件指针，抬起时调用其 `Release(HitButton(x,y) == pressed)`；键盘空格 / S / F / R 直接调用对应按钮的 `Click()`，与鼠标点击走同一条回调路径（下拉选择最初仍由 `ActionRegistry<DropdownId, int>` 注册，随后改为 `DropdownWidget` 自持项表与 `OnSelect`，见上一节）。
- `UiComponent` 新增 `AddButton()` 注册交互子控件、`HitButton(x, y)` 按注册顺序（从前到后）返回命中的子按钮、`UpdateButtons(ctx)` 批量刷新子按钮的悬停状态；各面板在非 const 的 `Update(ctx)` 中同步子控件几何、选中 / 打开 / 可见状态与标签，再在 const 的 `Render()` / `RenderContent()` 中绘制自身。
- 新增 `ui/widgets/chip.h/.cpp` 承载自绘切换类控件：`ChipWidget`（`Style::Tab` 侧栏标签、`Style::Segment` 柱角切换）、`SwitchChipWidget`（`Debug.Pause` 开关）、`SoundToggleWidget`（顶栏音效开关）；`DropdownWidget` 改为继承 `ButtonWidget`，改为内部持有标签与打开状态。脚本面板、图表面板、顶栏、数据面板、播放面板与调试输出弹窗分别持有各自的常驻控件成员，按标签页显示 / 隐藏，点击直接触发控件自身回调。
- 对外观细节保持一致：标签、下拉触发框、柱角分段、开关、音效开关的配色 / 圆角 / 字体与原先的面板内联绘制一致；播放快速帧路径仍只刷新统计 / 图表 / 播放条，并同步更新其子控件的几何与选中状态。
- 新增 `ui.button_widget` 测试套件（`tests/ui/test_button_widget.cpp`），覆盖按下 / 释放 / 点击协议、禁用与隐藏拦截、悬停进入 / 离开与弹出层抑制、组件命中顺序与回退、`PlaybackPanel` 按钮回调及禁用状态联动。

### 移除 JS 数据生成器数据 Trace
- 已移除自定义 JS 生成器数据 Trace（`GeneratorTrace` 模块、界面“数据 Trace”开关及 `visualsort_generator_trace.csv` 输出），脚本调试统一使用 `Debug.Print(...)`。
- 可选帧耗时 Trace（`frame_trace` 与 `visualsort_trace.csv`）保持不变。

### 柱状图抗锯齿性能优化
- 细柱抗锯齿由每帧创建含上千矩形的 `GraphicsPath` + `FillPath`，改为“完整像素行 + 4 档量化透明度顶部像素行”并全部并入 `FillRectangles` 批量绘制，在保留平滑顶部边缘的同时消除高密度播放/校验时的显著性能回退。

### 高密度柱状图与柱体显示
- 恢复为恒定整数节距布局（`stepPx = barPx + gapPx`，整组居中），避免间隙宽窄交替产生不均匀条纹感；仅当整数节距退化到 1 设备像素时使用密集列回退。柱宽仍按 `barPx` 统一。
- 细柱场景（`barPx <= 2`，覆盖中高密度）非零柱体最小高度降为 1 设备像素，避免小数值被最小 3px 高度抬高形成底部平台；低密度（`barPx >= 3`）继续保留 3px 最小高度。
- 细柱使用低开销抗锯齿：按浮点高度拆分为完整像素行 + 顶部 1 像素部分覆盖行，部分覆盖行按 1/4 步进量化为 4 档透明度，与完整行一起按（颜色、透明度）批量调用 `FillRectangles()` 合成，避免每帧构建上千个 `GraphicsPath` 导致的性能退化；低密度圆角柱体继续使用缓存圆角贴图与 `FillRectangles` 批量填充。
- 索引刻度、悬停命中与排序范围背景跟随同一套布局；`barPx < 3` 时自然关闭圆角。

### 标签切换与播放连续性
- 在“内置算法 / JS 排序 / JS 生成器”之间切换、修改算法选择或排序脚本、导入/切换生成器脚本（当前数据分布不是自定义 JS 时）不再重播或重置当前数据与正在运行的动画。
- 当前动画继续按已准备的算法步骤和数据分布播放；新的算法/脚本选择在下一次重新开始或点击重置后生效。数据分布、生成器内容、规模、数值范围或排序范围变化仍会重新生成数据并回到初始状态。

### 外部编辑器编辑 JS 脚本
- 在“JS 排序”和“JS 生成器”标签页的标题行新增“外部编辑”按钮：如果当前标签页正在使用已导入的外部脚本文件（`importedScriptPath_` 非空），直接调用外部编辑器打开该源文件，不再创建临时副本；否则将当前编辑区内容以 UTF-8 写入 `%TEMP%\VisualSort\sort_<pid>.js` / `generator_<pid>.js` 后打开。
- 通过 `AssocQueryStringW` 检查 `.js` 的 `open` 关联：若用户已选择真实编辑器（如 VS Code / Notepad3 等非 `wscript.exe` / `cscript.exe`）则优先用 `open` 动词打开用户选择的编辑器；否则使用 `edit` 动词（系统记事本）并回退 `notepad.exe`，避免 `.js` 的脚本宿主关联直接执行脚本。
- 通过 400 ms 定时轮询与窗口重新获得焦点检查外部文件变化；导入的源文件直接复用自动重新加载监听，临时文件则使用独立的外部编辑会话监听；保存后自动读回编辑区（处理 UTF-8 BOM），排序脚本更新走 `MarkAlgorithmChanged` 不打断播放，生成器在自定义分布激活时自动重新生成数据。
- 手动编辑脚本、导入文件或切换预设时取消对应槽位的同步；程序退出时停止定时器并尝试清理临时文件（不会删除导入的源文件）。

### JS 脚本 Debug.Print / Debug.Println / Debug.Pause 与调试输出弹窗
- 在 QuickJS 的排序与数据生成器两个运行上下文中注册全局 `Debug` 对象及 `Debug.Print(...)`、`Debug.Println(...)`、`Debug.Pause()` 方法。
- 参数按字符串转换并用空格拼接；`Debug.Print` 不附加换行，`Debug.Println` 追加 `\n`。输出到 `OutputDebugStringW`（前缀 `[VisualSort JS] `），并以原始文本流记录在运行结果的 `debugOutput` 字符串中；不产生排序步骤、不影响统计计数。
- 排序脚本的 `Debug.Pause()` 通过 `Recorder::debugPause()` 在步骤序列中按调用顺序插入 `StepType::DebugPause` 标记（无统计计数、受最大步数上限约束）；数据生成器运行时的 `Debug.Pause()` 为空操作。
- JS 排序页“超时(ms)”输入框右侧新增 `Debug.Pause` 开关（`SwitchChipWidget`，默认关闭）。开启时 `RunJavaScriptSort(..., debugPauseEnabled=true)` 让 `Debug.Pause()` 记录暂停标记并在回放 / 单步时暂停；关闭（默认）时 `Debug.Pause()` 不记录标记，回放 / 单步遇到旧步骤中的暂停标记也会自动跳过继续执行。`RunJavaScriptSort` 的 `debugPauseEnabled` 参数默认值同样为 `false`。切换时设置 `algorithmChangePending_`，完成后的再次播放会按新开关重新录制步骤。
- 调整脚本限制行布局：缩小“最大步数”与“超时(ms)”标签和输入框宽度、把超时字段紧贴提示文字（间距由约 27px 缩至约 5px），并将侧栏最小宽度从 340 提升到 390 以保证开关不重叠。
- 播放回放遇到 `StepType::DebugPause` 时在 `App::PumpAnimation()` 中直接跳过该标记并立刻将状态设为 `Paused`、清空待播放音频、中断当前帧剩余步骤，不覆盖上一步的 `activeStep_` / `activeOpText_` / 高亮动画，保持与单步暂停相同的上一步操作展示；单步执行遇到暂停标记同样只跳过标记并保持暂停。点击继续 / 单步从后续步骤恢复；若暂停标记位于末尾，继续时会进入校验流程；“直接完成”跳过暂停标记直接完成。
- `App::HandleStep()` 单步应用完序列最后一个操作后不再调用 `FinishPlayback()`，而是保持 `Paused` 与最后一步高亮；再次点击继续或单步时才进入校验流程。
- 新增 GDI+ 自绘的“调试输出”浮层弹窗（`ui/overlays/debug_popup.*`）：不自动弹出，通过 JS 标签页标题行新增的“调试输出”按钮打开；弹窗显示已收集的输出并保留 `Print` 的无换行拼接语义，弹窗打开期间新输出实时刷新；支持清空、关闭与滚轮滚动，输出过长时最多保留最近 200,000 个字符；播放期间也会在快速帧路径中绘制浮层。

### 图表信息胶囊悬停稳定与自适应动画
- 为图表标题区的元信息胶囊增加粘性命中区域（同时覆盖原圆点区域、上一帧与当前帧展开矩形），并在面板尺寸变化时重置命中缓存；修复窄窗口下展开算法信息后因其它胶囊收缩导致布局重排、鼠标落在展开矩形之外从而反复折叠 / 展开的震荡问题。
- 信息胶囊宽度改为连续自适应：最小宽度为一个圆点胶囊（22px），任意中间宽度都按可用文本区域绘制部分文字并自动加省略号，文本区域不足省略号宽度时只保留圆点 / 空白胶囊，不再只能在完整文字与圆点之间跳变。
- 增加胶囊展开 / 收起宽度动画：按帧循环以指数缓动平滑过渡当前宽度到目标宽度，动画期间持续由主循环调度重绘帧，完成后自动停止；窗口尺寸变化时重置动画与命中缓存。

### 导入外部脚本自动重新加载
- 导入 JS 排序脚本或 JS 生成器脚本时记录源文件路径与最后读取的 UTF-8 内容（去除 BOM），复用外部编辑器的 400 ms 轮询定时器检测文件变化；检测到变化后自动更新对应编辑器（生成器在自定义分布启用时重新生成数据），并保留生成器的相对 `readFile` 基准目录。
- 手动编辑脚本、切换预设或重新导入另一个文件时清除对应监听；程序退出时停止计时器。排序脚本外部修改仍走 `MarkAlgorithmChanged`，不会打断当前正在播放的动画。

### 脚本最大步数与超时可配置
- 在 JS 排序 / JS 生成器标签页新增“最大步数”与“超时(ms)”数值输入框（纳入统一 FieldEditor 与数值裁剪规则）。
- 最大步数默认 1,200,000，范围 100–10,000,000；超时默认 3,000 ms，范围 100–600,000 ms。运行 JS 排序时把当前值传入 `RunJavaScriptSort(maxSteps, timeoutMs)`，运行自定义生成器时把当前超时传入 `RunJavaScriptGenerator(timeoutMs)`；修改后立即生效，下一次执行脚本使用新限制。

### 校验遍历期间禁用悬浮提示并复用快速帧
- 校验遍历期间禁用柱状图悬浮数值提示（与播放期间一致），并让鼠标移动不再触发额外整窗重绘，避免悬浮提示导致校验动画卡顿。
- 校验动画帧复用播放期间的保留后备缓冲快速路径，只重绘统计卡片、图表和播放条，进一步提升 `N = 1000` 等场景的校验遍历流畅度。

### 排序完成后的程序校验遍历
- 算法步骤播放完成后不再直接以脚本标记作为最终结果，而是由程序对**原始数据**的排序范围 `[L, R]` 生成排序目标副本，再与当前结果逐位置比较，得到独立的错误位置集合；除大小顺序外，还会检测脚本是否修改、覆盖或丢失数组成员。
- 彻底移除 `markSorted` / `MarkSorted`：删除 JS SortArray 的 `markSorted(i)`（并清理 JS 预设与示例调用）、`StepType::MarkSorted`、`Recorder::markSorted`、内置算法中的标记步骤，以及 `ApplyStep` 的 `sortedMarks` 参数；校验状态改用独立字段 `verifyMarks_`（`1 = 校验通过`，`2 = 位置或数值错误`）。
- 校验阶段从左到右（低下标到高下标）按连续进度依次将柱体点亮为原先“已就位”使用的青绿色（`Teal` / `BarTealTop` / `BarTealBottom`），操作条、状态徽标与图例同步使用青绿色；校验期间状态徽标显示“校验中”。
- 遍历结束后，位置与成员正确的元素保持青绿色，错误元素标红，状态徽标与操作条显示“校验失败”及错误元素数量；全部正确则显示“校验通过”。校验动画由帧循环驱动，`N = 1000` 时约 1.2 秒完成。
- 校验遍历进度推进时，按最新校验到的元素值映射音高播放提示音（沿用音效开关与音量设置；每帧仅保留最新音符，避免高速校验时堆积）。

### 紧凑步骤负载与最大规模 1000
- 最大数据规模从 200 扩展到 1000，数据规模输入框支持 4 位输入。
- `Step` 的下标 `i / j` 与数值 `value / value2` 改为 `uint16_t`（未使用下标用 `kNoStepIndex = 0xFFFF` 标记），结构体从 32 字节缩小到 24 字节；合法下标覆盖 0–999，记录数值限制在 0–65,535，并将默认步数上限提升到 1,200,000。
- 内置算法、分布生成器、JS 排序 / 生成器与界面数值规则均同步支持 `N = 1000`。

## 性能与稳定性优化

在 1440×900 逻辑像素 @150% DPI（客户区 2160×1350 物理像素）的测试环境上，优化前单帧约 **70 ms**，经过以下优化后降至约 **13–16 ms**（按当前标签页不同）：

- **背景缓存**：背景渐变与径向辉光只在尺寸 / DPI 变化时用 GDI+ 渲染到 32 位 DIB，每帧通过 `BitBlt` 复制；窗口实时拖动缩放期间先拉伸旧缓存，结束后再精确重建。
- **卡片背景缓存**：`Panel` 将圆角渐变 + 阴影一次性绘制到 PARGB 位图，每帧用 `AlphaBlend` 合成；实时缩放期间退化为快速的 GDI 矩形填充，松手后重建圆角缓存。
- **柱状图批处理与恒定节距**：柱体布局使用恒定整数节距 `stepPx = barPx + gapPx` 并在绘图区内整组居中，柱宽与间隙各自保持恒定，不产生宽窄交替的条纹感；整数节距退化为 1px 时使用密集列回退避免两侧空白过宽。中高密度细柱使用浮点高度与量化透明顶行批处理平滑顶部边缘，小值不再形成平台。方角风格下柱体与顶部高光条共用同一贴合矩形；低密度圆角风格下，柱体主体仍按颜色分组用 `Graphics::FillRectangles` 批量填充，顶部圆角 + 高光带则由按（柱宽、圆角半径、颜色）缓存的 PARGB 小贴图通过 `AlphaBlend` 合成，既保持圆角抗锯齿，也避免逐柱 GDI+ 路径绘制。网格线、基线、刻度线也改为设备像素上的填充矩形而非 GDI+ 画笔。
- **避免大面积 Alpha / 路径填充**：排序范围背景在非全范围时使用不透明纯色矩形；信息面板与 API 面板改用无抗锯齿的平铺矩形 + 边框。
- **编辑器与文本**：将相邻同色 token 合并为单次 `DrawString`；内置算法摘要的 `WrapText` 结果按算法 / 宽度 / 行数缓存。
- **播放期间保留后备缓冲**：排序播放时只重绘真正变化的统计卡片、图表和播放控制条，背景、顶栏与右侧静态面板直接复用后备缓冲中上一帧的完整像素；任何会改变静态外壳的操作（点击、键盘、窗口缩放、焦点变化、光标闪烁、弹出浮层）都会先触发一次全量重绘，保证界面始终正确。播放帧耗时从约 13–16 ms 降到约 **8–9 ms**（`N = 200` 实测约 8.5–9.2 ms），为 60 fps 留出充足余量。
- **音量浮层小区域合成（修复快速悬停卡顿）**：播放期间把音量浮层作为保留后备缓冲上的小型覆盖层，打开前先保存浮层覆盖区域的底层像素，更新/关闭时先恢复底层再按需重绘浮层；悬停进出、滚轮调节与拖动音量只重绘该小区域，不再触发整窗重绘。实测在 `N = 200` 播放中每 ~5 ms 音效按钮进出切换一次，平均帧间隔 **15.59 ms**、最大 **19.8 ms**、零帧超过 22 ms。
- **长时间播放稳定性（偶发卡顿修复）**：用帧级 Trace 定位到长时播放偶发卡顿的两类来源：一是播放过程中鼠标移动会无条件置位 `fullRedrawPending_`，触发 14–20 ms 的整窗重绘，超过 16.7 ms 帧预算，鼠标一动就会掉帧；二是外部 CPU 负载、后台程序抢占或 Windows 节能节流会让渲染线程偶发被拖慢。修复方式：播放中鼠标移动只更新悬停坐标与命中，不再强制整窗重绘（动态图表 / 播放控制条随动画帧刷新，静态侧栏的悬停高亮延后到下一次全量重绘；音量弹层、下拉菜单、拖拽等浮层变化仍立即全量重绘）；同时将进程提升为 `ABOVE_NORMAL_PRIORITY_CLASS`、UI 线程设为 `THREAD_PRIORITY_HIGHEST`，并通过 `SetProcessInformation(ProcessPowerThrottling)` 关闭执行速度节流。验证：`N = 200` 冒泡排序连续播放 40 秒（含“完成一次 → 修改算法 → 再次播放”）无超过 24 ms 的帧；播放中注入 490 次跨越图表与侧栏的鼠标移动，平均帧间隔 **15.66 ms**、最大 **21.5 ms**、零掉帧。
- **主循环驱动的帧调度（消除动画卡顿根因）**：动画不再依赖 `WM_TIMER`，而是由消息主循环调用 `App::PumpAnimation()` 按 15 ms 目标间隔推进并按需 `UpdateWindow()` 同步出帧。`SetTimer` 的短间隔会被系统向上取整到约 15.6 ms 的时钟节拍，偶尔错过一个节拍就会产生 31 ms 的掉帧；同时让 15 ms 帧间隔阈值与 15.6 ms 定时器节拍相撞，形成周期性跳帧，数据规模越大单帧越慢、越容易触发。改为帧驱动后，150% DPI 下 `N = 200` 播放 5 秒的实测结果为：圆角 / 方角平均帧间隔均约 **15.7 ms**，最大帧间隔约 **20.6 / 19.5 ms**，没有超过 24 ms 的掉帧；主循环在空闲时通过 `WaitMessage()` 阻塞，不额外占用 CPU。
- **播放专项优化**：圆角柱体的全部高亮 / 已排序颜色贴图在布局建立时一次性预生成，避免新颜色首次出现时的瞬时构建卡顿；动画补步上限从 150 ms 收紧到 50 ms，系统偶发调度延迟后不会一次性跳过大量步骤；播放期间隐藏随数值变化的悬停提示，既避免误导也保证快速路径始终可用。
- **统一精确排版**：`DrawTextInRect` 与 `DrawTextCentered` 使用 `GenericTypographic` 测量紧致文本盒后自行计算位置，修复了 GDI+ 内建对齐导致的“偏上 / 偏右”问题，并使按钮、标签、操作条文本真正居中。

## 可选帧耗时 Trace（开发）

构建时可开启帧耗时 Trace（默认 `OFF`，关闭时 Trace 宏全部为空操作）：

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DVISUALSORT_ENABLE_TRACE=ON
cmake --build build
```

开启后正常关闭窗口会在工作目录生成 `visualsort_trace.csv`，记录每帧的间隔、绘制 / 渲染 / BitBlt / 等待 / 动画推进耗时、线程周期数和 GDI 对象数。

## 编译期上限配置

顶层 CMake 提供 `VISUALSORT_MAX_ANIMATION_SPEED`（默认 `2000`，需 ≥ 2）与 `VISUALSORT_MAX_DATA_SIZE`（默认 `1000`，范围 8–65535）两个缓存选项。配置阶段通过 `configure_file` 将 `src/config.h.in` 渲染为构建目录 `generated/config.h`，`CompilerOptions.cmake` 为所有第一方 target 添加其包含目录；`numeric_ranges.h` 与 `sort_types.h` 分别从 `config.h` 读取 `VISUALSORT_CONFIG_MAX_ANIMATION_SPEED` 和 `VISUALSORT_CONFIG_MAX_DATA_SIZE` 初始化 `kMaxSpeed`、`kMaxSize`，界面滑块、输入框、数据生成与测试均使用同一上限。

## 工程结构

```
VisualSort/
├─ CMakeLists.txt                 顶层：include 两个 CMake 模块、生成 config.h、add_subdirectory(src / tests)
├─ cmake/
│  ├─ QuickJS.cmake               QuickJS 集成（独立 CMake 文件，仅配置 quickjs target）
│  ├─ Vulkan.cmake                可选 Vulkan 头文件探测与 VISUALSORT_HAS_VULKAN 开关
│  └─ CompilerOptions.cmake       通过 target_compile_features/definitions/options 配置第一方 target
├─ src/
│  ├─ CMakeLists.txt              VisualSort 可执行文件
│  ├─ config.h.in                 编译期上限配置模板（生成 config.h）
│  ├─ main.cpp                    Win32 入口、窗口过程、DPI、拖放、双缓冲
│  ├─ app/                        应用控制器（按职责拆分，均实现 App 的成员函数）
│  │  ├─ app.h                    控制器声明与状态
│  │  ├─ app.cpp                  构造 / 析构与核心访问
│  │  ├─ app_layout.h/.cpp        组合式布局控制器 AppLayout（继承 UiLayout）：填充全部控件几何快照与滑块命中几何
│  │  ├─ field_editor.h/.cpp      组合式数值输入控制器 FieldEditor：字段文本、编辑缓冲与输入解析
│  │  ├─ app_actions.cpp          数据生成、字段提交、脚本文件读写等动作实现
│  │  ├─ app_commands.cpp         控件回调绑定（BindWidgetCallbacks）、下拉项表填充与选择处理
│  │  ├─ volume_control.h/.cpp    组合式音量控制器：浮层开关 / 拖拽 / 滚轮 / 小区域覆盖层缓存
│  │  ├─ app_playback.cpp         步骤准备、动画推进与播放控制
│  │  ├─ app_input.cpp            鼠标 / 键盘 / 焦点 / 定时器输入处理
│  │  ├─ app_render.cpp           仅构建 UiModel / UiLayout 并调用 UI 组件树
│  │  ├─ app_helpers.h/.cpp       拆分文件共享的小工具与错误行解析
│  │  ├─ frame_trace.h/.cpp       可选帧耗时 Trace（宏封装，CMake 开关控制）
│  │  └─ CMakeLists.txt
│  ├─ common/                     文本编码转换与外部文件读写
│  ├─ sorting/                    纯 C++ 排序核心：类型、Recorder、内置算法、算法档案
│  ├─ data/                       内置数据分布生成器
│  ├─ javascript/                 QuickJS 集成层：JS 排序运行器、JS 生成器运行器、预设
│  ├─ audio/                      WinMM waveOut 音符合成器（支持音量）
│  └─ ui/                         自绘 UI 组件树
│     ├─ core/                    基础与继承根：UiComponent、Panel、UiRenderContext、UiLayout、UiModel、chart_metrics、chart_primitives、numeric_ranges、theme、gdi_utils
│     ├─ widgets/                 通用控件：ButtonWidget、ChipWidget / SwitchChipWidget / SoundToggleWidget、WindowButtonWidget、DropdownWidget、SliderWidget、NumFieldWidget、StatCardWidget、icons
│     ├─ panels/                  功能面板：Background / Header / Stats / Chart（chart_scene 场景构建）/ Playback / Data / Script
│     ├─ overlays/                浮层：DebugPopup、Tooltip、VolumePopup
│     ├─ editor/                  CodeEditor（继承 UiComponent）
│     ├─ vulkan/                  ChartPanel 的 Vulkan 离屏渲染后端（chart_renderer、GLSL / SPIR-V 着色器）
│     └─ CMakeLists.txt
├─ third_party/quickjs/           QuickJS-ng 0.10.1（MIT）
├─ examples/
│  ├─ generators/from-file.js     外部生成器示例（readFile 读取同目录 numbers.txt）
│  ├─ generators/numbers.txt      外部数据文件示例
│  └─ sorts/cocktail.js           外部排序脚本示例（含 CompareValue 调用）
├─ tests/
│  ├─ CMakeLists.txt              唯一的 visualsort_tests 可执行文件 + 唯一 add_test
│  ├─ support/                    test_harness.h（套件注册/断言）与 test_runner.cpp（唯一 main）
│  ├─ sorting/                    test_recorder.cpp、test_builtin_algorithms.cpp
│  ├─ data/                       test_distributions.cpp
│  ├─ scripting/                  test_js_sort.cpp、test_js_generator.cpp
│  ├─ ui/                         test_ui_numeric.cpp、test_button_widget.cpp、test_chart_scene.cpp
├─ resources/                     图标、DPI 清单、资源脚本
├─ tools/                         图标生成、shader 编译与 UI 自动化辅助脚本（Python / PowerShell 7 / pwsh，开发用）
└─ docs/                          README 截图
```

### UI 分层与继承关系

`App` 只负责状态、布局、输入与命中测试；绘制全部委托给 `src/ui` 下的组件。`App::Render` 每帧构建 `UiLayout`（逻辑坐标快照）与 `UiModel`（纯视图数据），通过 `UiRenderContext` 传给组件。

```
UiComponent（核心基类：bounds、SetBounds、Render(ctx)、AddButton / HitButton / UpdateButtons）
├─ Panel（圆角卡片背景缓存 + AlphaBlend；子类只实现 RenderContent）
│  ├─ ChartPanel             柱状图、图例、操作条、刻度（chart_scene 图元经 Vulkan 离屏渲染，失败回退 GDI+）
│  ├─ PlaybackPanel         播放按钮、步数、速度滑块/输入框、进度线
│  ├─ DataPanel             规模滑块/输入框、分布下拉、数值/范围字段
│  ├─ ScriptPanel           内置算法档案 / JS 排序 / JS 生成器三个标签页（持有两个 CodeEditor 与全部控件）
│  └─ StatCardWidget        单张统计卡片（由 StatsPanel 复用 4 次）
├─ BackgroundPanel          背景渐变与辉光（DIB 缓存 + BitBlt）
├─ HeaderPanel              标题、状态徽标、音效开关与自定义标题栏窗口按钮（最小化 / 最大化还原 / 关闭）
├─ StatsPanel               4 张统计卡片的组合
├─ CodeEditor               自绘代码编辑器（选区、撤销重做、语法着色、输入法字符、OnTextChanged 回调）
├─ Tooltip                 柱状图悬停提示浮层
├─ VolumePopup              悬停音效按钮时弹出的音量条浮层
└─ Widgets（可复用控件）
   ├─ ButtonWidget          交互按钮基类：OnClick / OnPress / OnRelease / OnHover 回调、按下 / 悬停 / 禁用 / 可见状态；主按钮 / 次按钮外观
   ├─ ChipWidget            可选芯片（Style::Tab 标签 / Style::Segment 分段切换）
   ├─ SwitchChipWidget      带开关轨道的切换胶囊（Debug.Pause 开关）
   ├─ SoundToggleWidget     顶栏音效开关胶囊
   ├─ WindowButtonWidget    自定义标题栏窗口按钮（最小化 / 最大化还原 / 关闭）
   ├─ DropdownWidget        下拉框（继承 ButtonWidget）：自持项表 / 选中项 / 弹层状态、命中、悬停、键盘导航与 OnSelect 回调
   ├─ SliderWidget          滑轨、渐变进度、滑块手柄
   ├─ NumFieldWidget        可编辑数字框
   └─ StatCardWidget（见上）
```

- `ui/core/` 只包含基础抽象与数据（`UiComponent`、`Panel`、`UiRenderContext`、`UiLayout`、`UiModel`、`ui_types`、`chart_primitives`、`theme`、`gdi_utils`），不依赖 App 或排序实现。
- 每个面板 / 浮层 / 控件在独立文件中实现，功能模块一目了然；`app/app_render.cpp` 仅剩视图模型组装与组件调用，`app.cpp` 原单体控制器已按布局 / 动作 / 播放 / 输入拆分为多个实现文件。
- 按钮与下拉类控件由组件自身持有回调、内容与交互状态：面板持有常驻控件成员并在 `Update(ctx)`（非 const，渲染前调用）中同步几何、可见性、选中 / 展开状态、标签与数值模型；鼠标命中由 `UiComponent::HitButton` 按注册顺序返回控件指针，`App` 只负责按下 / 释放 / 键盘转发与设置捕获，不再维护 `ButtonId` / `DropdownId` 或 id → 动作表。`DropdownWidget` 自持项表、弹层几何与列表绘制，`CodeEditor` 通过 `OnTextChanged` 自报文本修改。数值范围规则（数值上下限、L/R 范围、数据规模与速度、滑块映射）统一收敛在 `ui/core/numeric_ranges.h`。
- App 通过组合持有功能模块而非堆积状态：`VolumeControl` 封装音效浮层的全部状态（开关、拖拽、滚轮、几何、小区域 underlay 缓存与覆盖层绘制）；`AppLayout` 封装全部控件矩形与布局计算；`FieldEditor` 封装 8 个数值字段的显示文本、编辑缓冲与输入解析；`AudioEngine` 负责音频输出，`UiComponent` 树负责绘制、按钮 / 下拉交互与编辑器输入，`App` 只做协调与转发。

## CMake 组织

- `CMakeLists.txt` 只负责工程定义、include `cmake/QuickJS.cmake` / `cmake/CompilerOptions.cmake` / `cmake/Vulkan.cmake`、调用 `visualsort_add_quickjs()` 并 `add_subdirectory(src / tests)`。
- **QuickJS 集成全部位于 `cmake/QuickJS.cmake`**：源文件、include 路径、C11、宏与编译选项都通过 `target_include_directories / target_compile_features / target_compile_definitions / target_compile_options` 绑定到 `quickjs` target。
- 所有第一方 target 通过 `cmake/CompilerOptions.cmake` 中的 `visualsort_configure_target()` 使用 `target_compile_features`、`target_compile_definitions`、`target_compile_options`、`target_link_options` 配置，不使用全局 `add_definitions`、`add_compile_options` 或 `CMAKE_CXX_FLAGS` 直接 `set`。
- 每个模块目录自带 `CMakeLists.txt`：`common / sorting / data / javascript / ui / audio / app` 各自产生静态库，`VisualSort` 可执行文件位于构建根目录。
- MinGW 构建的 `VisualSort` 使用 `-static -static-libgcc -static-libstdc++` 静态链接 C / C++ 运行库与 `libwinpthread`，避免在其它电脑上因缺少 `libwinpthread-1.dll` 或系统存在旧版 `libwinpthread-1.dll`（缺少 `clock_gettime64` 导入点）而无法启动；产物为单文件可执行程序。
- **可选帧 Trace**：`src/app/frame_trace.h` 用宏封装 `Paint* / Frame* / Wait* / Idle / Flush` 钩子，默认全部展开为空操作，不污染业务逻辑也无运行时开销；`-DVISUALSORT_ENABLE_TRACE=ON` 时 CMake 才把 `frame_trace.cpp` 编入 `visualsort_app` 并定义 `VISUALSORT_ENABLE_TRACE=1`（同时传递给 `VisualSort` 主程序），正常关闭窗口后输出 `visualsort_trace.csv`。

## 自测

测试源码按模块放在不同目录，但**只有一个测试入口** `tests/support/test_runner.cpp` 和唯一的可执行文件 `build/tests/visualsort_tests.exe`：

- 套件通过 `VSTEST_SUITE("名称", 函数)` 自注册；运行器按名称排序执行并汇总每个套件与全局结果。
- 可直接运行全部套件，也可用命令行参数按套件名称子串过滤（例如 `visualsort_tests.exe scripting`）。
- 运行方式：

```powershell
.\build\tests\visualsort_tests.exe
ctest --test-dir build --output-on-failure
```

- 已验证环境：Windows 11，MSYS2 UCRT64 `g++ 16.2.0`、CMake 4.4.4、Ninja。CMake 同时包含 MSVC 编译选项，但未在本次环境中实际验证 MSVC 构建。

| 套件 | 目录 | 检查数 | 覆盖内容 |
| --- | --- | ---: | --- |
| `sorting.recorder` | `tests/sorting/test_recorder.cpp` | 75 | Recorder 操作、`CompareValue` 步骤负载、`Debug.Pause` 暂停标记、范围局部下标映射、计数口径、越界与步数上限、`uint16_t` 紧凑 Step 与 65535 数值边界、程序校验顺序与成员完整性检测 |
| `sorting.builtin_algorithms` | `tests/sorting/test_builtin_algorithms.cpp` | 1528 | 8 种内置算法 × 多规模 / 多分布 / 子范围 / 单元素范围；回放一致性；计数排序口径；`N = 1000` 最大规模；步数上限 |
| `data.distributions` | `tests/data/test_distributions.cpp` | 92 | 8 种内置分布（含 `N = 1000`）；确定性形状；单值域；规模裁剪；自定义分布守卫 |
| `scripting.js_sort` | `tests/scripting/test_js_sort.cpp` | 557 | 5 个 JS 排序预设（含 200 元素最坏递归深度）、`CompareValue` 返回值 / 别名 / 计数 / 越界 / NaN / Infinity、`get/set/swap`（含 65535 数值边界、已移除 `markSorted`）、`Debug.Print` / `Debug.Println` / `Debug.Pause`（默认关闭与显式开启）、语法 / 运行时 / 步数 / 超时 |
| `scripting.js_generator` | `tests/scripting/test_js_generator.cpp` | 162 | 5 个生成器预设（含 `N = 1000`）、取整与裁剪、返回类型 / 长度 / NaN 校验、`readFile` 外部文件（含子目录、缺失文件）、`Debug.Print` / `Debug.Println` / `Debug.Pause`、语法 / 运行时 / 超时错误 |
| `ui.numeric_ranges` | `tests/ui/test_ui_numeric.cpp` | 94 | 数值范围 min/max 夹取与交叉约束、排序范围 L/R 夹取与交叉约束、数据规模 8–1000 与范围自动调整、1000 柱密集回退与 200 柱恒定节距布局、脚本最大步数与超时范围裁剪、播放速度 2–2000 及滑块映射 |
| `ui.button_widget` | `tests/ui/test_button_widget.cpp` | 53 | `ButtonWidget` 按下 / 释放 / 点击回调协议、`Click()` 程序化激活、禁用与隐藏拦截、`OnHover` 进入 / 离开与弹出层抑制、`UiComponent::HitButton` 注册顺序与隐藏回退、`PlaybackPanel` 按钮回调与禁用联动 |
| `ui.dropdown_widget` | `tests/ui/test_dropdown_widget.cpp` | 60 | `DropdownWidget` 自带项表 / 选中项 / 显示覆盖、弹层几何与底部上翻、条目命中与边距、悬停高亮变化检测、鼠标点击与键盘 Up / Down / Enter / Space / Esc 选择、无效 / 关外操作与触发按钮回调 |
| `ui.code_editor` | `tests/ui/test_code_editor.cpp` | 58 | `CodeEditor::OnTextChanged`（输入、退格、删除、回车自动缩进、撤销 / 重做、Tab 缩进 / 反缩进），未聚焦输入、光标移动、无变化撤销、程序化 `SetText` 不触发回调；滚轮滚动在每帧 `SetBounds` 下保持位置、上下滚动与夹取、尺寸变化重新夹取；双击选词 / 标点 / 中文单词 / 行号整行 / 双击后拖动扩展 / 行尾与越界行为 |
| **合计** |  | **2679** | 9 个套件全部通过（`PASS VisualSort tests: 2679 / 2679 checks passed in 9 suites`） |
