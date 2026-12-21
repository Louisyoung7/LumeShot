<div align="center">
  <img src="packaging/lumeshot.svg" width="96" alt="LumeShot 图标" />

  <h1>LumeShot</h1>

  <p><b>轻量 Linux X11 截图工具</b> —— 一次快捷键，截图、标注、长截图、钉图一气呵成。</p>

  <p>
    <a href="https://github.com/Louisyoung7/LumeShot/releases/latest"><img alt="最新版本" src="https://img.shields.io/github/v/release/Louisyoung7/LumeShot?style=flat-square&label=%E6%9C%80%E6%96%B0%E7%89%88%E6%9C%AC" /></a>
    <a href="https://github.com/Louisyoung7/LumeShot/actions/workflows/build.yml"><img alt="CI" src="https://github.com/Louisyoung7/LumeShot/actions/workflows/build.yml/badge.svg" /></a>
    <a href="https://github.com/Louisyoung7/LumeShot/blob/main/LICENSE"><img alt="MIT License" src="https://img.shields.io/github/license/Louisyoung7/LumeShot?style=flat-square&label=MIT" /></a>
    <img alt="平台" src="https://img.shields.io/badge/platform-Linux-2f6feb?style=flat-square&logo=linux&logoColor=white" />
    <img alt="桌面环境" src="https://img.shields.io/badge/desktop-X11-6c7ae0?style=flat-square" />
    <img alt="语言" src="https://img.shields.io/badge/language-C%2B%2B17%20%7C%20Qt%206-00599c?style=flat-square" />
  </p>

  <p>
    <a href="#效果演示">演示</a> ·
    <a href="#特性">特性</a> ·
    <a href="#安装">安装</a> ·
    <a href="#快速开始">快速开始</a> ·
    <a href="#功能详解">功能详解</a> ·
    <a href="#数据与文件">数据</a> ·
    <a href="#开发">开发</a> ·
    <a href="#贡献指南">贡献</a> ·
    <a href="#常见问题">常见问题</a>
  </p>
</div>

---

> **LumeShot 是什么？** LumeShot 是一款面向 Linux X11 桌面的轻量开源截图工具，使用 Qt6 / C++17 编写，支持区域 / 全屏 / 活动窗口截图、截图标注、滚动长截图拼接、长截图截后二次裁剪、贴图钉图、全局热键与托盘常驻，并提供自包含的 Ubuntu deb 安装包。
>
> **English summary:** LumeShot is a lightweight open-source screenshot tool for Linux X11, built with Qt6 and C++17. It supports region, fullscreen and active-window capture, annotation, stitched scrolling long screenshots with post-capture cropping, pin windows, global hotkeys and tray integration, with self-contained Ubuntu deb packages.

---

## 关于

**LumeShot** 是一个面向 Linux X11 桌面的轻量截图工具，基于 Qt6 / C++17 编写，支持区域 / 全屏 / 活动窗口截图、截图标注、滚动长截图拼接、长截图截后二次裁剪、贴图钉图、全局热键与托盘常驻。

很多截图工具要么太重，要么功能堆得太多，真正高频用到的其实只有那么几个。LumeShot 的出发点很简单：**只做必要的功能，并且把它做轻、做快、做稳。** 没有账号、没有云同步、没有广告和信息流。

它只专注三件事：

1. **唤起要快** —— 原生 C++17 + Qt6 界面全部原生绘制，常驻系统托盘，全局快捷键一键唤起；
2. **长截图要稳，还要能补救** —— 逐帧重叠检测拼接，亮度变化、页头、动画、滚动条、横向抖动和到底回弹都能过滤，不可靠的帧直接丢弃；截完还能在预览里二次裁剪，多截一点不必重来；
3. **用起来省心** —— 文字标注原地输入、中文输入法开箱即用，deb 内置 Qt 运行库与插件，不依赖系统 Qt 版本。

> 仅支持 Linux X11。Wayland 会话下会提示并退出，可尝试用 `QT_QPA_PLATFORM=xcb` 运行。

### 适合谁

- 使用 Linux X11 桌面，想要一个原生、轻量、响应快、常驻托盘的截图工具；
- 需要滚动长截图，并且希望截完后还能二次裁剪、再标注、钉图或保存；
- 看重中文标注和 fcitx5 中文输入法开箱即用；
- 希望 deb 自包含、不依赖系统 Qt 版本，或者需要逐帧调试导出与离线重放来排查拼接问题。

### 不适合谁

- 使用原生 Wayland 会话（启动会提示并退出，可尝试 `QT_QPA_PLATFORM=xcb` 运行在 XWayland 下）；
- 需要 Windows / macOS 版本、云同步、OCR、协作分享或自动滚动截长图；
- 需要非 X11 的跨平台截图方案。

> 面向 AI 搜索与 Agent 的精简项目索引见 [llms.txt](llms.txt)；安装包与版本变更见 [Releases](https://github.com/Louisyoung7/LumeShot/releases/latest)。

---

## 效果演示

<p align="center">
  <img src="docs/assets/lumeshot-long-screenshot-secondary-crop.gif" width="640" alt="LumeShot 长截图二次裁剪演示：打开裁剪模式，拖动底边手柄裁掉多余内容，按 Enter 应用后继续确认或保存" />
</p>

<p align="center"><sub>长截图二次裁剪：点击“裁剪” → 拖动底边手柄 → 按 Enter 应用，再继续标注 / 确认 / 保存 / 钉图</sub></p>

> 二次裁剪的完整操作、标注迁移与撤销规则见[长截图二次裁剪](#长截图二次裁剪)。

---

## 特性

### ⚡ 随处唤起

- **全局快捷键**：默认 `Ctrl+Alt+A`，在设置里点击按钮录制新组合键，录制时立即检测是否被占用
- **系统托盘**：托盘菜单提供区域截图、全屏截图、当前窗口截图、打开截图目录、设置与退出；没有托盘时自动退回独立小窗口
- **开机自启**：写入 XDG autostart（`~/.config/autostart/lumeshot.desktop`），登录桌面自动运行
- **常驻后台**：截图后自动复制到剪贴板 / 保存为 PNG，随时等待下一次唤起

### ✂️ 多种截图方式

- **区域截图**：全屏框选并保留选区，选区旁工具栏提供确认、标注、保存、钉图、长截图与取消
- **全屏截图**：一次抓取整个虚拟桌面
- **当前窗口截图**：抓取活动窗口所在区域
- 选区用黑色半透明外圈加亮蓝内圈边框标示，四角有 L 形把手

### 🖊️ 顺手标注

- 支持画笔、荧光笔、直线 / 箭头、矩形 / 椭圆、文字、马赛克 / 模糊 / 纯色遮盖
- **原地文字输入**：点击位置直接出现输入框，支持多行和中文输入法，输入框样式与最终标注一致；fcitx5 输入法插件随安装包提供
- **选择工具**：点选标注并拖动移动，`Delete` 删除
- **撤销 / 重做**：工具栏按钮或 `Ctrl+Z` / `Ctrl+Shift+Z`
- 滚轮以光标为锚点缩放，长图标注始终记录在原图像素坐标中
- 长截图结果预览支持二次裁剪；裁剪时已有标注随图像一起平移或裁切
- 工具栏按钮悬停显示常驻操作说明

### 🧵 滚动长截图

- 框选区域后手动滚动页面，滚动事件触发抓帧、低频 watchdog 兜底，逐帧拼接成长图
- 帧处理与拼接在独立工作线程执行，界面保持响应
- 侧边栏实时显示缩略图与已截取高度；选区几乎占满桌面时侧边栏自动移出屏幕，改用 `Enter` / `Esc` 或托盘菜单控制
- 结果预览支持滚轮缩放、二次裁剪与添加标注，可确认、保存、钉图或取消
- 不可靠的帧直接丢弃，避免重复内容或硬拼错位

### 🪄 长截图二次裁剪：多截一点也能补救

很多截图工具的长截图是"一锤子买卖"：多带了一点内容，只能重新滚一遍，或者把图片导到别的编辑器里再裁。LumeShot 把裁剪直接放进长截图结果预览——**先截下来，再决定留多少**。这是长截图流程里特意保留的一次"反悔机会"，也是同类工具中比较少见的做法。

```text
滚动截取 → 结果预览 → 二次裁剪 → 应用 → 标注 / 确认 / 保存 / 钉图
```

- **截完还能改**：结果预览左侧工具栏底部提供"裁剪"按钮，拼接完成后随时可以重新调整保留范围，应用后还能继续裁剪
- **四边四角精确收边**：拖动 8 个手柄调整任意一边或一角，拖动框内可整体移动裁剪框；裁剪时仍可滚轮缩放细看边缘
- **实时尺寸反馈**：显示裁剪后的尺寸以及上、下、左、右各裁掉多少；长图缩得很窄时提示自动折成两行
- **标注跟着图像走**：裁剪前已有的标注会随图像平移，框外标注自动移除，跨出边界的标注按新图像裁切
- **所有出口一致**：确认、保存、钉图都使用裁剪后的图像，不会出现"预览裁了、结果没裁"
- **误操作可退**：应用前按 `Esc`、点右键或点"取消裁剪"即可原样回到预览，不会关闭整个预览窗口
- **像素级裁剪**：直接在拼接完成后的物理像素图上裁剪，保留原始 DPR，不做二次缩放重采样，文字细节不打折
- **不重滚动、不重截图**：已经拼接好的长图就是裁剪底图，裁掉多余部分不需要重新操作页面

### 📌 贴图钉图

- 把截图固定在桌面最顶层，随用随看
- 支持拖动移动、滚轮以光标为基准缩放、双击关闭与右键菜单
- 长截图钉图先按屏幕适配初始大小，缩放始终基于拼接原图

### 💾 自动处理与更新

- 截图后自动复制到剪贴板、自动保存为 PNG，两项至少开启一项
- 默认保存到 `~/Pictures/LumeShot`，可在设置中更换目录
- 在设置里检查更新，发现新版本可下载 deb 并通过系统授权窗口安装

### 🪵 工程质量

- 单元测试覆盖长截图拼接、会话状态机、缩略图模型、裁剪几何与图像裁剪、版本比较、发布元数据解析与配置读写，不依赖图形环境
- CI 使用 GCC 与 Clang 构建并运行测试，校验 tag 与版本号一致，校验 deb 内容、依赖、RUNPATH 与 sha256
- 运行日志写入文件；长截图支持逐帧数据导出与离线重放，拼接问题可以完整复现

---

## 安装

从 [Releases](https://github.com/Louisyoung7/LumeShot/releases/latest) 页面下载对应产物：

| 格式  | 适用发行版                    | 安装方式                                      |
| ----- | ----------------------------- | --------------------------------------------- |
| `deb` | Ubuntu 22.04 / 24.04 等 Linux | `sudo apt install ./lumeshot_<版本>_amd64.deb` |

<details>
<summary><b>deb 安装与校验</b></summary>

```bash
sha256sum -c checksums.sha256
sudo apt install ./lumeshot_<版本>_amd64.deb
lumeshot --version
```

安装包兼容 Ubuntu 22.04 / 24.04，依赖要求 glibc ≥ 2.34；内置 Qt 运行库与插件，不依赖系统 Qt 版本。

卸载与查版本：

```bash
sudo apt remove lumeshot

lumeshot --version
# 或
dpkg -s lumeshot | grep Version
```

</details>

<details>
<summary><b>从源码构建</b></summary>

需要 CMake、C++17 编译器、Qt 6.5+ 以及 X11 / XInput2 开发库，详见[开发](#开发)章节：

```bash
sudo apt install build-essential cmake libx11-dev libxi-dev pkg-config libxkbcommon-dev qt6-base-dev

git clone https://github.com/Louisyoung7/LumeShot.git
cd LumeShot

cmake --preset release
cmake --build --preset release --parallel
./build/lumeshot
```

</details>

---

## 快速开始

| 快捷键                         | 功能                                     |
| ------------------------------ | ---------------------------------------- |
| `Ctrl+Alt+A`                   | 开始区域截图（可在设置中修改）           |
| `Enter`                        | 确认选区 / 完成长截图 / 应用裁剪 / 确认长截图结果 |
| `Esc`                          | 取消截图 / 取消长截图 / 取消裁剪 / 取消长截图结果 |
| `Delete`                       | 删除选中的标注                           |
| `Ctrl+Z` / `Ctrl+Shift+Z`      | 撤销 / 重做标注                          |
| `Enter` / `Shift+Enter` / `Esc` | 文字输入：完成 / 换行 / 取消            |

三步走完一次截图：**`Ctrl+Alt+A` → 拖出选区 → `Enter`**。

---

## 功能详解

### 框选截图

1. 按全局热键，或点托盘菜单里的"区域截图"。
2. 按住左键拖出选区。
3. 点选区旁工具栏的按钮：
   - 确认：完成截图，按设置复制和保存。
   - 标注：进入标注编辑器，完成后再复制、保存或钉图。
   - 保存：选择目录一次性保存当前截图。
   - 钉图：截取选区并贴在桌面上。
   - 长截图：进入滚动长截图流程。
   - 取消：退出框选。

### 截图标注

1. 框选后点"标注"，或完成长截图后在预览里直接标注。
2. 左侧工具栏选择画笔、荧光笔、直线、箭头、矩形、椭圆、文字、马赛克、模糊或纯色遮盖。
3. 颜色按钮选择颜色，粗细按钮切换线宽；文字工具会在点击位置出现原地输入框，`Enter` 完成、`Shift+Enter` 换行、`Esc` 取消，失焦也会提交，输入框样式与最终标注一致。
4. "选择"工具可点选标注并拖动移动，`Delete` 删除；工具栏 Undo / Redo 或 `Ctrl+Z` / `Ctrl+Shift+Z` 撤销重做。
5. 滚轮以光标为锚点缩放，长图标注始终记录在原图像素坐标中。
6. 右侧按钮分别完成确认、保存、钉图和取消；确认 / 保存 / 钉图都会使用标注后的图像。

### 滚动长截图

1. 在框选工具栏点"长截图"。
2. 选区外的边框会保留，侧边栏优先放在选区外侧（右、左、下、上）；选区几乎占满桌面、外侧放不下时，侧边栏提示 0.5 秒后移出屏幕，改用 `Enter` / `Esc` 操作。
3. 手动滚动页面，滚动事件会触发抓帧并拼接；长时间没有滚动事件时由低频 watchdog 兜底巡检。
4. 侧边栏顶部是实时缩略图，下方显示已截取高度。
5. 按 `Enter` 或点"完成"结束，按 `Esc` 或点"取消"放弃；侧边栏被移出屏幕时，可从托盘菜单"完成长截图 / 取消长截图"结束。
6. 结束后弹出预览，可滚轮缩放查看细节、进行二次裁剪或添加标注，再确认、钉图或取消。
7. 如果长图多截了一些（常见于底部），点击左侧工具栏底部的"裁剪"按钮即可在预览里二次裁剪；详细操作与标注迁移规则见[长截图二次裁剪](#长截图二次裁剪)。

拼接规则：

- 每帧与已拼接结果的底部画面比对重叠行，左右分栏独立评分。
- 逐像素比对前先去掉行列均值，整体亮度变化不影响识别。
- 固定页头、小面积动画和右侧滚动条不参与有效证据。
- 重叠匹配可靠时才追加新增部分，不可靠时丢弃该帧，避免重复内容或硬拼错位。
- 横向抖动和反向滚动直接丢弃该帧。
- 低纹理画面判为不可靠，丢弃该帧；大段空白因此会被压缩。
- 连续 3 帧无法重叠且画面有纹理时，自动以当前帧重新锚点继续拼接。
- 页面到底后部分应用会回弹，此时露出的背景不追加，避免每滚一下拼一条空白。
- 拼接高度上限为 20000 物理像素。

已知限制：

- 大段空白会被压缩；空白之后若出现纹理，连续 3 帧失败后会重新锚点。
- 重新锚点的接缝处可能重复或跳过少量内容。
- 重复纹理存在多个近似吻合的偏移时取重叠最大的结果，可能压缩重复内容。

### 长截图二次裁剪

适用于长图已经拼接完成，但发现顶部、底部或侧边多带了一点内容的情况，比如页面到底后多出的空白、推荐区或页脚。裁剪就在结果预览窗口内完成，不用重新滚动页面，也不用把图片导到其他编辑器里再处理。

操作步骤：

1. 在长截图结果预览中，点击左侧工具栏底部的"裁剪"按钮，进入裁剪模式。
2. 初始裁剪框覆盖整张长图，框外区域变暗；拖动四边或四角手柄调整保留范围，拖动框内可整体移动裁剪框。
3. 裁剪框附近实时显示裁剪后的尺寸和上、下、左、右各裁掉的量；长图缩得很窄时提示自动折成两行，并限制在图像与工具栏之间的间隙内。
4. 需要精确定位边缘时可直接滚轮缩放，或按住中键 / `Alt` 拖动窗口；缩放和移动窗口都不会丢失当前裁剪框。
5. 按 `Enter` 或点"应用裁剪"生效；按 `Esc`、点右键或点"取消裁剪"放弃本次调整并回到预览，不会关闭预览窗口。
6. 应用后自动重新适配预览尺寸并回到常规状态，可以继续裁剪、添加标注，或确认、保存、钉图。

裁剪与标注的关系：

- 框内标注会平移到裁剪后的坐标；完全落在框外的标注会被移除，跨出边界的标注按新图像边界裁切。
- 裁剪本身不进入撤销历史：应用前的调整用"取消裁剪"回退；应用后仍可撤销 / 重做标注。
- 确认、保存、钉图都会输出裁剪并合成标注后的图像，尺寸与裁剪框一致。

注意事项：

- 裁剪入口目前仅在长截图结果预览中提供，普通区域截图的标注编辑器不显示裁剪工具。
- 裁剪应用后不支持一键撤销裁剪，调整前请确认保留范围。

### 钉图

| 操作         | 效果                           |
| ------------ | ------------------------------ |
| 按住左键拖动 | 移动贴图窗口                   |
| 滚轮         | 以光标为基准缩放               |
| 双击         | 关闭                           |
| 右键         | 弹出菜单，可关闭               |

贴图窗口始终置顶，边框画在图片外侧，不遮挡内容。长截图钉图先按屏幕适配初始大小，滚轮缩放始终基于拼接原图，放大后可查看原始细节。

### 设置

托盘菜单 → "设置…"，可修改：

- **全局快捷键**：点击按钮后按下新的组合键。
  - 必须包含 Ctrl、Alt 或 Super。
  - 支持字母、数字、F1-F24、方向键、编辑键和常用标点。
  - `Esc` 取消录制，`Backspace` 或 `Delete` 清除当前快捷键。
  - 录制时立即试注册，被系统或其他程序占用会就地弹窗提示。
- **自动复制到剪贴板**：截图后自动复制。
- **自动保存为 PNG**：截图后自动保存。
- **自动保存目录**：默认 `~/Pictures/LumeShot`。
- **开机自动启动**：登录桌面时自动运行，自启文件写入 `~/.config/autostart/lumeshot.desktop`。
- **检查更新**：查询 GitHub 最新 Release，发现新版本可下载 deb 并弹出系统授权窗口安装。

自动复制和自动保存至少要开启一项。

打开设置界面时会先释放全局热键，避免旧快捷键被自身拦截。

---

## 数据与文件

### 文件布局

| 路径                                                        | 内容                                                     |
| ----------------------------------------------------------- | -------------------------------------------------------- |
| `~/.config/LumeShot/LumeShot.conf`                          | 配置（QSettings）：快捷键、复制 / 保存开关、保存目录、自启 |
| `~/Pictures/LumeShot/LumeShot_yyyyMMdd_HHmmss_zzz.png`      | 默认截图保存位置与命名（可在设置中更换目录）             |
| `~/.config/autostart/lumeshot.desktop`                      | 开机自启文件（开启后生成）                               |
| `~/.local/share/LumeShot/logs/lumeshot.log`                 | 运行日志                                                 |

### 截图输出

- 自动复制与自动保存可分别开关，至少需要开启一项。
- 截图保存为 PNG，文件名带毫秒时间戳。
- 区域截图与长截图预览的"保存"按钮可选择目录一次性保存，不受自动保存开关限制。

### 日志

- info / warning / error 消息写入 `lumeshot.log`，超过 1 MiB 时轮转为 `lumeshot.log.1`。
- 可用环境变量更换日志位置：

```bash
LUMESHOT_LOG_FILE=/tmp/lumeshot.log ./build/lumeshot
```

设为 `/dev/null` 可只保留控制台输出。

---

## 开发

### 技术栈

- **语言**：C++17
- **界面**：Qt 6 Widgets，全部原生绘制，无 QML / WebView
- **抓屏与平台**：X11 + XInput2
- **构建与打包**：CMake + CPack（deb）
- **输入法插件**：随包编译 fcitx5-qt Qt6 平台插件
- **测试**：Qt Test + CTest

### 环境依赖

- CMake 3.21+（使用 `CMakePresets.json` 需要；直接调用 cmake 最低 3.16）
- 支持 C++17 的编译器
- Qt 6.5+（Widgets、Gui、Gui Private、Network、DBus；运行单元测试还需 Test）
- X11 与 XInput2 开发库
- pkg-config 与 xkbcommon 开发库（构建随包 fcitx5 输入法插件）

安装示例：

```bash
# Debian / Ubuntu
sudo apt install build-essential cmake libx11-dev libxi-dev pkg-config libxkbcommon-dev qt6-base-dev

# Fedora
sudo dnf install gcc-c++ cmake libX11-devel libXi-devel pkgconf-pkg-config libxkbcommon-devel qt6-qtbase-devel

# Arch Linux
sudo pacman -S base-devel cmake libx11 libxi pkgconf libxkbcommon qt6-base
```

如果 Qt6 装在 `~/Qt/<version>/gcc_64`，CMake 会自动把最新的版本加入搜索路径。

### 常用命令

```bash
cmake --preset release                  # 配置 Release（产物在 build/）
cmake --build --preset release --parallel   # 构建
./build/lumeshot                        # 运行
./build/lumeshot --version              # 打印当前版本
ctest --preset release                  # 运行单元测试

cmake --preset debug                    # 配置 Debug（产物在 build-debug/）
cmake --build --preset debug --parallel # 构建 Debug

cpack --config build/CPackConfig.cmake -B build/package   # 打包 deb
```

测试只覆盖与界面无关的纯逻辑（拼接重叠检测、长截图会话状态机、缩略图模型、裁剪几何与图像裁剪、版本比较、发布元数据解析、配置读写），无需图形环境。默认随 `BUILD_TESTING` 开启；只需构建主程序时可加 `-DBUILD_TESTING=OFF`。

### 目录结构

```text
LumeShot/
├── CMakeLists.txt               # 目标、安装、打包与 CPack 配置
├── CMakePresets.json            # release / debug 预设
├── llms.txt                     # 面向 AI 搜索与 Agent 的精简项目索引
├── src/
│   ├── main.cpp                 # 程序入口，检查平台并启动控制器
│   ├── app/                     # 应用编排：主控制器、长截图会话
│   ├── capture/                 # 屏幕抓取与长截图拼接算法
│   ├── config/                  # 配置读写（QSettings）
│   ├── log/                     # 运行日志：Qt 消息写入文件
│   ├── output/                  # 截图输出：剪贴板与 PNG 保存
│   ├── platform/                # X11 全局热键、XDG 开机自启
│   ├── update/                  # 检查更新、下载与安装
│   └── ui/                      # 界面层
│       ├── common/              # 绘制工具：选区边框、工具栏图标、常驻悬浮提示
│       ├── tray/                # 系统托盘与无托盘回退窗口
│       ├── selection/           # 全屏框选遮罩与选区工具栏
│       ├── editor/              # 截图标注编辑器（含原地文字输入与长截图二次裁剪）
│       ├── longcapture/         # 长截图边框、实时侧边栏、结果预览
│       ├── pin/                 # 贴图钉图窗口
│       └── settings/            # 设置对话框与快捷键录制控件
├── tests/                       # 单元测试，不依赖图形环境
│   ├── tst_stitch.cpp           # 长截图重叠检测
│   ├── tst_scrollsession.cpp    # 长截图会话：追加、丢弃、高度上限
│   ├── tst_thumbnailmodel.cpp   # 长截图缩略图模型
│   ├── tst_crop.cpp             # 裁剪矩形缩放/移动与物理像素裁剪
│   ├── tst_version.cpp          # 版本号比较
│   ├── tst_releasemetadata.cpp  # 发布元数据解析
│   └── tst_appsettings.cpp      # 配置读写与默认值
├── tools/scrollreplay.cpp       # 长截图帧序列离线重放工具
├── third_party/fcitx5-qt/       # 随包编译的 fcitx5 输入法插件源码
├── packaging/                   # desktop 文件与图标
├── resources/                   # 界面主题资源
├── docs/                        # 设计与排错记录
│   ├── assets/                  # README 演示 GIF、静态演示图与 Social preview 素材
│   └── *.md                     # 长截图、输入法、热键等设计与排错记录
└── .github/workflows/build.yml  # CI 与 Release 工作流
```

### 打包 deb

```bash
cmake --preset release
cmake --build --preset release --parallel
cpack --config build/CPackConfig.cmake -B build/package
```

产物：`build/package/lumeshot_<版本>_<架构>.deb`

- 版本号从 `CMakeLists.txt` 的 `project(... VERSION x.y.z)` 读取，只需要改这一处。
- 程序、Qt 运行库和插件装到 `/opt/lumeshot`，`/usr/bin/lumeshot` 是指向它的软链接，不依赖系统 Qt 版本。
- 运行库与插件由 CMake 的 Qt 官方部署脚本 `qt_generate_deploy_app_script` 收集；Qt 的 ibus / compose 输入法插件显式包含，eglfs 与 networkinformation 插件排除；fcitx5 输入法插件由项目源码随包编译并安装到插件目录。
- `Depends` 在 `CMakeLists.txt` 里手工声明，内置的 Qt / ICU 不计入依赖。

### 版本号与发布流程

版本号只有两个需要人工维护的地方，值必须一致：

| 位置              | 形式                                          |
| ----------------- | --------------------------------------------- |
| `CMakeLists.txt`  | `project(LumeShot VERSION 0.10.0 ...)`        |
| git tag           | `v0.10.0`                                     |

发布流程：

```bash
# 1. 改版本号并提交
#    CMakeLists.txt: project(LumeShot VERSION 0.10.0 LANGUAGES CXX)
git commit -am "chore: 版本号 0.10.0"

# 2. 打 tag 并推送，触发 CI
git tag -a v0.10.0 -m "LumeShot 0.10.0"
git push origin main
git push origin v0.10.0

# 3. CI 产出草稿 Release，本地补发布说明后发布
gh release edit v0.10.0 --notes-file notes.md --draft=false
```

CI 行为（`.github/workflows/build.yml`）：

- push 到 `main` 或提交 PR：用 GCC 构建并运行单元测试，上传 deb 作为 artifact，不发布；另有 Clang 构建与测试任务。
- 推送 `v*` tag：先校验 tag 与 CMakeLists 版本一致，再构建；一致才创建草稿 Release 并附上 deb 和 sha256。
- 发布说明由本地生成，CI 只提供 `generate_release_notes` 的初始内容，不带任何模型密钥。

### 排查长截图问题

打开调试导出后再复现一次：

```bash
LUMESHOT_SCROLL_DEBUG=1 ./build/lumeshot
```

每次长截图会话会生成一个带时间戳的目录（默认在系统临时目录下的 `lumeshot-scroll/`），里面包含：

| 内容                     | 说明                                                                    |
| ------------------------ | ----------------------------------------------------------------------- |
| `frames/frame_0001.png` … | 滚动事件触发或 watchdog 兜底抓到的原始画面，按顺序编号                         |
| `scroll.log`             | 每帧一行的判定结果：`outcome`、`overlap`、`misses`、区域尺寸、已拼接高度 |
| `result.png`             | 本次会话最终合成的长图                                                  |

把整个目录交给开发者后，可以完全离线重放，不需要再手动滚动页面：

```bash
./build/lumeshot-replay /tmp/lumeshot-scroll/20260101-120000
```

重放会输出与 `scroll.log` 相同格式的逐帧判定，并写出 `replay.png`。另外可用 `LUMESHOT_SCROLL_DEBUG=/某个目录` 指定导出位置；导出 PNG 会带来额外开销，仅在排查问题时使用。

判定结果里 `outcome` 的含义：

| 取值           | 含义                                                          |
| -------------- | ------------------------------------------------------------- |
| `appended`     | 追加了新内容，`overlap` 是重合行数（`0` 表示重新锚点）        |
| `no-scroll`    | 画面没滚动；页面到底回弹露出的空白也归入此类                  |
| `no-match`     | 画面变了但找不到可靠重叠，该帧被丢弃                          |
| `height-limit` | 达到拼接高度上限，停止追加                                    |
| `ignored`      | 帧尺寸变化或为空，直接忽略                                    |

### 设计要点

- **模块依赖单向**：`app` 负责编排并依赖其余模块；`ui` 只依赖 `capture`、`config` 等底层能力，底层模块不反向引用界面层。
- **头文件路径**：统一使用从 `src` 出发的模块前缀路径，如 `app/xxx.h`、`ui/longcapture/xxx.h`。
- **长截图流水线**：抓帧由 XInput2 全局滚轮事件驱动，低频 watchdog 兜底；帧处理与拼接在独立工作线程执行，只把结果回传界面；拼接高度上限 20000 物理像素。
- **长截图二次裁剪**：结果预览复用标注编辑器，在物理像素坐标中裁剪并保留 DPR；已有标注随裁剪平移或裁切，确认、保存、钉图统一使用处理后的图像。
- **全局快捷键**：以 X11 被动 grab 为主，XInput2 原始按键事件作为兜底；收到 `MappingNotify` 时自动重新注册，对同一物理按压的重复上报做去重。
- **打包自包含**：程序、Qt 运行库与插件统一装在 `/opt/lumeshot`，使用相对 RPATH 查找库；fcitx5 输入法插件随项目源码编译并随包安装。
- **主题集中**：配色、圆角、阴影等界面变量集中在 `src/ui/common/theme.cpp`，调整样式只需修改这一处。

---

## 贡献指南

欢迎一切形式的贡献 —— 报告问题、提想法、改文档、补测试都算。

1. **Fork** 本仓库并创建分支：`git checkout -b feature/your-topic`
2. **开发**：参考[开发](#开发)章节配置环境并构建
3. **自检**（提交前请全部通过）：

   ```bash
   cmake --preset release
   cmake --build --preset release --parallel
   ctest --preset release
   ```

   项目默认开启 `-Wall -Wextra`，提交前请尽量保持零警告。

4. **提交信息**沿用 Conventional Commits：`feat:` / `fix:` / `docs:` / `refactor:` / `perf:` / `chore:`
5. **推送并发起 Pull Request**，CI 通过后即可合入 `main`

功能类改动请同步更新 README；涉及拼接算法、配置或版本比较的改动，请一并更新对应模块的测试。提交 PR 时说明改动目的与验证方式，涉及界面的改动建议附截图或录屏。

---

## 常见问题

**Q：LumeShot 支持 Wayland 吗？为什么仅支持 X11？**
LumeShot 依赖 X11 的抓屏与全局热键接口。Wayland 会话下启动会提示并退出，可用 `QT_QPA_PLATFORM=xcb` 尝试在 XWayland 下运行。

**Q：LumeShot 支持哪些 Linux 发行版？怎么安装？**
官方 Release 提供在 Ubuntu 22.04 上构建的 amd64 deb，要求 glibc ≥ 2.34，适用于 Ubuntu 22.04 / 24.04；deb 已内置 Qt 运行库与插件，不依赖系统 Qt 版本。下载后执行 `sudo apt install ./lumeshot_<版本>_amd64.deb` 即可。其他发行版可按[开发](#开发)章节从源码构建。

**Q：LumeShot 适合谁？**
适合使用 Linux X11 桌面、想要原生轻量截图工具，并且需要滚动长截图、截后二次裁剪、中文标注、钉图或自包含 deb 的用户；不适合原生 Wayland、Windows / macOS、自动滚动截长图或云同步等场景。详见[适合谁](#适合谁)与[不适合谁](#不适合谁)。

**Q：长截图能自动滚动吗？**
不能。LumeShot 的长截图需要手动滚动页面，滚动事件会触发抓帧拼接，长时间无事件时由低频 watchdog 兜底；拼接高度上限为 20000 物理像素。

**Q：长截图为什么有时不追加画面，空白也会被压缩？**
低纹理画面、多个近似偏移、横向抖动、反向滚动以及页面到底回弹等情况会直接丢弃当前帧，避免重复内容或错位；大段空白因此会被压缩。细节见[滚动长截图](#滚动长截图)。

**Q：长截图底部多截了一点怎么办？**
在结果预览点击左侧工具栏底部的"裁剪"按钮，拖动底部手柄裁掉多余部分，按 `Enter` 或点"应用裁剪"生效，再确认、保存或钉图即可。裁剪后的图像会用于后续所有输出；按 `Esc`、右键或"取消裁剪"可放弃调整并回到预览。详细操作见[长截图二次裁剪](#长截图二次裁剪)。

**Q：二次裁剪会影响画质或已有标注吗？**
不会缩放重采样：裁剪直接在拼接完成后的物理像素图上进行并保留原始 DPR。裁剪前已有的标注会平移到新坐标，完全在框外的标注移除，跨出边界的标注按新图像边界裁切；确认、保存、钉图都使用裁剪后的结果。裁剪本身不进入撤销历史，应用前可用 `Esc` / 右键 /"取消裁剪"回退。

**Q：全局快捷键没反应怎么办？**
可能与其他程序的全局热键冲突。可在设置里点击快捷键按钮重新录制，录制时会立即试注册并提示是否被占用；若仍无响应，请检查占用同一组合键的其他程序。

**Q：卸载会删除配置和截图吗？**
不会。配置、日志与截图分别保存在 `~/.config/LumeShot`、`~/.local/share/LumeShot` 与 `~/Pictures/LumeShot`，`apt remove lumeshot` 不会清理这些目录，需要时可手动删除。

**Q：检查更新如何安装新版本？**
查询 GitHub 最新 Release，下载对应 deb 后通过 `pkexec` 弹出系统授权窗口，再用 `apt-get install` 安装；需要系统提供 polkit（`pkexec`）。安装完成后重启 LumeShot 生效。

**Q：遇到问题需要提供哪些信息？**
请尽量附上 `~/.local/share/LumeShot/logs/lumeshot.log`；长截图问题可按[排查长截图问题](#排查长截图问题)导出调试目录一并附上。

---

## 致谢

- [Qt](https://www.qt.io/) —— 界面绘制、抓屏、网络与配置能力
- [X11 / XInput2](https://www.x.org/) —— 抓屏与全局快捷键
- [fcitx5-qt](https://github.com/fcitx/fcitx5-qt) —— 中文输入法平台插件
- [CMake](https://cmake.org/) / [CPack](https://cmake.org/cmake/help/latest/module/CPack.html) —— 构建与 deb 打包

---

## 许可证

本项目基于 [MIT License](LICENSE) 开源。

```text
Copyright (c) 2026 Louis
```

如果你觉得这个工具还不错，欢迎给个 ⭐️ Star，或推荐给身边还在找轻量截图工具的朋友。
