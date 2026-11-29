# 长截图体验重构规划

> 创建日期：2026-11-29

## 1. 背景

当前长截图链路已经完成一轮 P0 性能优化和一轮体验修复：

- 抓帧改为只抓选区。
- 每帧只生成一次描述子。
- 粗筛/精验阶段复用临时缓冲。
- 缩略图改为增量追加。
- 帧处理和最终合成移到后台线程。
- 双屏下结果预览/钉图的位置问题已修复。
- 悬停浮层帧会被识别和跳过。

但用户反馈长截图体验仍与 Windows 平台 QQ 自带截图存在明显差距：

- QQ 是“滚一下拼接一下”，跟随感强。
- QQ 在长图变长时自动压缩，缩放流畅。
- LumeShot 的预览仍有跳变感，抓帧时机和呈现方式不够自然。

## 2. 实测结论

在真实双屏 X11 环境下开启 `LUMESHOT_SCROLL_TIMING=1`，日志显示：

| 阶段 | 实测 |
| --- | ---: |
| GUI 抓屏 `grabRegion()` | 1–3 ms |
| `result-copy` | 0.03–0.13 ms |
| 缩略图追加 | 0.05–0.45 ms |
| GUI 回调总计 | 0.05–0.74 ms |
| 后台 `addFrame()` 静止帧 | 1–4 ms |
| 后台 `addFrame()` 滚动帧 | 12–22 ms |
| 抓帧间隔 | 稳定约 200 ms |

结论：

- GUI 线程每帧阻塞只有 2–4 ms，CPU 阶段不是当前主要瓶颈。
- 12–22 ms 的匹配计算已在后台线程，不直接阻塞鼠标。
- 体验差距更多来自**抓帧时机、X11 抓屏行为、预览呈现策略、算法工程积累**，而不是缺少 OpenCV 或单点性能不足。

## 3. 与 QQ 的主要差异

### 3.1 平台能力

Windows QQ 可以使用 DWM / BitBlt / Desktop Duplication 等系统接口，拿到的合成帧更确定。

LumeShot 当前使用 Qt6 + X11：

- `QScreen::grabWindow(0, ...)` 底层是同步 XGetImage。
- 结果受合成器、直接扫描输出、透明置顶窗口影响。
- 项目里已有注释说明：覆盖整屏可能让合成器进入直接扫描输出，抓屏拿到旧画面。

这部分差距属于平台能力差异，不是简单换库能解决。

### 3.2 触发方式

当前实现是固定 200ms 轮询：

```text
定时 → 抓屏 → 判定 → 再定时
```

QQ 的“滚一下拼接一下”更像事件驱动：

```text
滚动事件 → 抓一帧 → 判定 → 回到事件循环
```

轮询会导致：

- 滚得慢时抓到多帧重复内容，依赖去重丢弃。
- 滚得快时中间内容可能漏掉。
- 不滚动时仍然持续抓屏判断。

事件驱动是下一步最值得做的改造。

### 3.3 匹配算法

当前 `stitch` 使用纯 Qt/C++ 启发式算法：

- 96 宽灰度描述子。
- 横向分 3 栏。
- 行均值、加权均值、对比度特征。
- 粗筛 + 精验 + 列间仲裁。
- 单独处理静止帧、浮层、空白条、低纹理、重锚。

这套算法能覆盖常见页面，但本质是规则驱动。重复纹理、固定页头、浮层、横向抖动、快速滚动都会增加误判概率。

QQ 这类成熟产品大概率有更完整的特征匹配和长期真实页面数据调参。引入 OpenCV 只能提供算子，不能直接提供“哪些像素该信”的业务策略。

### 3.4 预览呈现

QQ 的长图压缩通常是固定尺寸缓存 + 分档缩放或 mipmap，配合 GPU 合成。

LumeShot 当前是 CPU 侧 `QPainter`，已实现“整图适配 + 按档压缩 + 固定尺寸缓存”，方向接近，但仍可继续细化压缩档位和缓存结构。

## 4. 重构方向

按“触发 → 采集 → 判定 → 预览 → 输出”五段拆分。

---

## 阶段 0：基线固定

状态：部分完成。

目标：让后续重构可对比、可回归。

内容：

- 保留 `LUMESHOT_SCROLL_TIMING` 阶段计时日志。
- 使用 `tools/scrollreplay.cpp` 作为拼接结果回归工具。
- 建立性能预算：
  - GUI 单帧阻塞 < 5ms。
  - 预览绘制 < 1ms。
  - 匹配 p95 < 30ms；当前合成 1200×800 纹理页约 45ms，先接受。
- 录制一组固定双屏滚动样本，作为验收基准。
- 真机验收必须先向上滚动一段距离，再启动长截图并向下滚动截图。当前实现只处理向下滚动，向上滚动不会回退已截内容，不能作为有效拼接测试。

---

## 阶段 1：事件驱动抓帧

状态：已完成。

优先级：最高。

这是最接近 QQ “滚一下拼接一下”的核心改造。

### 现状

`ScrollCapture` 使用 200ms `QTimer` 轮询抓帧。

### 目标

改为：

```text
滚动事件 → 抓一帧 → 判定 → 回到事件循环
定时 watchdog → 长时间无事件时低频巡检
```

### 改动

- 新增 `src/platform/scrolleventmonitor.h/.cpp`。
  - 基于项目已有的 XInput2 能力监听 root window 的滚轮事件。
  - 识别 button4 / button5、触摸板滚动等。
  - 过滤来自侧栏、边框窗口的事件。
  - 高频事件合并，例如 30–50ms 内只触发一次抓帧。
- `ScrollCapture` 增加 `requestCapture()` 槽。
- `QTimer` 从主触发器改为 watchdog / fallback：
  - 有滚动事件时重置 watchdog。
  - 长时间无事件时低频巡检。
  - 拖动滚动条、惯性滚动、键盘 PageDown 等场景靠兜底覆盖。
- 继续保留 `m_busy` 背压，避免事件爆 burst 堆积任务。

### 风险

- XInput2 滚动事件坐标需要处理虚拟桌面负坐标和多屏。
- 不能删除兜底轮询，否则非滚轮滚动会停止拼接。
- 需要避免应用自身窗口产生的事件误触发。

---

## 阶段 2：常驻 Worker 流水线

状态：已完成。

优先级：高。

### 现状

每帧通过 `QtConcurrent::run`：

```text
GUI 抓屏 → copy ScrollSession 到后台 → 结果 copy 回 GUI
```

可用，但状态来回复制，取消/结束逻辑复杂。

### 目标

改为常驻 worker：

```text
GUI: 抓屏 → QImage 交给 worker
Worker: 持有 ScrollSession、缩略图构建、调试导出、compose
GUI: 只接收预览和最终结果
```

### 改动

- 新增 `src/capture/scrollprocessor.h/.cpp`。
  - `QObject`，`moveToThread(QThread)`。
  - 持有 `ScrollSession m_session`。
  - 持有缩略图构建状态。
  - 持有调试导出状态。
  - 槽：`processFrame(QImage)`、`compose()`、`reset()`、`cancel()`。
  - 信号：`frameProcessed(...)`、`previewChanged(...)`、`compositionDone(...)`。
- `ScrollCapture` 瘦身为控制器：
  - 生命周期管理。
  - 事件/定时触发。
  - GUI 信号转发。
- 调试 PNG 保存与 `flush()` 移到 worker，避免 debug 模式卡顿。

### 收益

- 消除每帧 `ScrollSession` 拷贝。
- 顺序天然确定。
- `cancel()` / `finish()` 状态机更简单。
- 为替换抓屏实现、匹配算法实现留出边界。

---

## 阶段 3：抓屏源抽象化

状态：抽象与 QtFrameSource 已完成；X11ShmFrameSource 按规划后置。

优先级：中。

### 现状

`ScreenCapture::grabRegion()` 直接依赖 `QScreen::grabWindow`。

### 目标

定义接口并允许替换实现：

```text
FrameSource
 ├─ QtFrameSource       当前实现，QScreen::grabWindow
 └─ X11ShmFrameSource   可选，XShmGetImage，在 worker 线程抓
```

### 改动

- 新增 `src/capture/framesource.h`。
- 新增 `src/capture/qtframesource.cpp`。
- 新增 `src/capture/x11shmframesource.cpp`，可后置。
- `ScrollCapture` / `ScrollProcessor` 依赖 `FrameSource` 接口，而不是直接依赖 `ScreenCapture`。

### 注意

- `QPixmap` 不跨线程；只传 `QImage`。
- 如果实现 `X11ShmFrameSource`，需要在程序启动时调用 `XInitThreads()`。
- 当前抓屏实测只有 1–3ms，因此本阶段的价值主要是减少 X11 合成器不确定性，而不是 CPU 性能。

---

## 阶段 4：预览模型与视图分离

状态：已完成。

优先级：中高。

### 现状

`SidebarThumbnailLabel` 同时持有：

- 源缩略图缓冲。
- 缩放比例。
- 缓存图。
- 绘制逻辑。

逻辑和绘制混在一起，不利于测试和继续调优。

### 目标

拆分：

- `src/ui/longcapture/thumbnailmodel.h/.cpp`
  - 累计缩略图。
  - 缩放档位。
  - 缓存更新。
  - 可单元测试。
- `src/ui/longcapture/thumbnailview.h/.cpp`
  - 只负责 `paintEvent()`，1:1 绘制缓存。

### 细化项

- 当前压缩档位是 ×0.5，跨度偏大。
- 改为可配置档位，例如 ×0.8，或者多级缓存。
- 压缩时使用高质量重采样。
- 可选：压缩前后短暂交叉淡入，减轻跳变感。

---

## 阶段 5：匹配算法策略化

状态：已完成（HeuristicDetector + 置信度透出）。

补充：针对鼠标悬停浮层，增加了同坐标静态小块检测、多区域变化统计，并将连续跳过上限提高到 8 帧。

优先级：中。

### 现状

`ScrollSession` 直接调用：

- `stitch::detectOverlap()`
- `stitch::framesMostlySame()`
- 浮层检测函数

状态机和算法细节耦合。

### 目标

抽出 `OverlapDetector` 接口：

```text
OverlapDetector
 ├─ HeuristicDetector    当前纯 Qt 实现
 └─ FeatureDetector      可选，未来可接 OpenCV/其他特征算法
```

匹配结果从单个 `int` 扩展为：

```text
MatchResult {
    overlap,
    confidence,
    reason
}
```

### 收益

- `ScrollSession` 只做状态机。
- 可根据 confidence 决定“追加 / 丢弃 / 等下一帧 / 重锚”。
- 将来引入 OpenCV 只是新增一个 detector 实现，不污染主流程。
- 用 replay 工具做 A/B 对比。

---

## 阶段 6：输出与内存

优先级：低。

长图很大时再处理。

内容：

- 新增 `src/output/longimagebuilder.h/.cpp`。
  - 分块构建最终长图，降低峰值内存。
  - PNG 保存到 worker，不阻塞 GUI。
- 达到高度上限时给出明确提示，而不是静默停止。

---

## 5. 推荐执行顺序

1. 阶段 1：事件驱动抓帧。
2. 阶段 2：常驻 Worker 流水线。
3. 阶段 4：预览模型/视图分离。
4. 阶段 5：匹配算法策略化。
5. 阶段 3：X11 Shm 抓屏源。
6. 阶段 6：输出与内存。

## 6. 技术原则

- 不为了“看起来高级”引入 OpenCV。
- 语法库不能替代业务策略；真正难的是浮层、重复纹理、固定页头、回弹、横向抖动等真实页面判断。
- 所有重构都先用 replay 和 timing 日志建立基线。
- GUI 线程只做轻量工作：事件处理、QImage 转发、最终信号回传。
- 平台相关逻辑隔离到独立实现，避免污染 `capture` 和 `ui`。
- 每个阶段都要能独立回滚。

## 7. 验收标准

| 项目 | 标准 |
| --- | --- |
| GUI 单帧阻塞 | < 5ms |
| 预览绘制 | < 1ms |
| 正常滚动拼接 | 不漏行、不重复有内容行 |
| 悬停浮层 | 不进入结果图，不触发重锚 |
| 多屏 | 结果预览/钉图出现在操作屏或用户拖到的屏 |
| replay 回归 | 既有场景全部通过 |
| 事件驱动 | 滚轮事件能触发抓帧，兜底轮询仍覆盖非滚轮滚动 |
| 内存 | 20000px 高度上限内不异常增长 |

## 8. 当前状态

已完成：

- P0 性能优化。
- 后台线程化。
- 双屏结果位置修复。
- 悬停浮层过滤。
- 阶段计时日志。
- 整图适配 + 按档压缩预览缓存。
- 事件驱动抓帧（XInput2 全局滚轮事件 + watchdog 兜底）。
- 常驻 Worker 流水线（ScrollProcessor 持有会话、缩略图与调试导出）。
- FrameSource 抽象（默认 QtFrameSource）。
- 预览模型/视图分离（ThumbnailModel + ThumbnailView，压缩档位 ×0.8）。
- 匹配算法策略化（OverlapDetector + HeuristicDetector + 置信度）。
- 悬停浮层增强检测（多区域变化统计 + 同坐标静态小块 + 跳过上限 8）。

未完成：

- FeatureDetector（可选，未来接 OpenCV/其他特征算法）。
- X11ShmFrameSource（可选，按规划后置）。
- 分块输出。

---

## 9. 实施总结

### 9.1 最终架构

```text
XInput2 滚轮事件 / watchdog
        ↓
ScrollCapture（GUI）
  - 只抓选区
  - 只做事件分发和生命周期
        ↓ QImage
ScrollProcessor（常驻 worker 线程）
  - ScrollSession 状态机
  - OverlapDetector 匹配策略
  - 缩略图缓存构建
  - 调试导出 / 最终合成
        ↓ 信号
LongCaptureSidebar（ThumbnailModel + ThumbnailView）
  - 模型负责整图适配、按档压缩
  - 视图只做 1:1 绘制
```

关键解耦：

- 抓屏源：`FrameSource` 接口，当前默认 `QtFrameSource`。
- 匹配算法：`OverlapDetector` 接口，当前默认 `HeuristicDetector`。
- 预览：`ThumbnailModel` 与 `ThumbnailView` 分离。
- 线程：GUI 只负责抓屏与事件，耗时逻辑都在 worker。

### 9.2 实际效果

真实双屏 X11 环境、当前 CodeBuddy 对话区域测试：

- 先向上滚动预留内容，再启动长截图向下滚动。
- 抓屏耗时 median 约 6ms，最大约 10ms。
- 后台匹配耗时 median 约 23ms，最高约 40ms，均在 worker。
- GUI 回调基本为 0ms。
- 一次穿插鼠标悬停动作的测试：16 帧中 9 次有效追加，最终长图 1380px，没有 `no-match`。

体验变化：

- 从固定 200ms 轮询变成“滚一下抓一下”，watchdog 只做兜底。
- 鼠标移动不再被拼接计算阻塞。
- 侧栏预览不再每次整体缩放，而是按 ×0.8 档位压缩并缓存。
- 双屏下结果预览与钉图会留在操作屏或用户拖到的屏。
- 悬停提示窗、按钮高亮等局部浮层更难进入最终结果。

### 9.3 仍然存在的限制

- 当前匹配仍是启发式规则，重复纹理、固定页头、极端快速滚动仍可能误判。
- 向上滚动不会回退已截内容，这是既有产品决策。
- `X11ShmFrameSource` 和 `FeatureDetector` 尚未实现，保留为可选后续工作。
- 最终长图仍是一次性合成，极大高度下可继续做分块输出优化。

### 9.4 回归验证方式

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

调试与复现：

```bash
LUMESHOT_SCROLL_TIMING=1 ./build/lumeshot
LUMESHOT_SCROLL_DEBUG=$PWD/build/scroll-debug ./build/lumeshot
./build/lumeshot-replay <导出的帧目录>
```

真机验收时务必先向上滚动一段距离，再启动长截图向下滚动；当前实现不支持向上回退。
