# LumeShot

[![Build](https://github.com/Louisyoung7/LumeShot/actions/workflows/build.yml/badge.svg)](https://github.com/Louisyoung7/LumeShot/actions/workflows/build.yml)
[![Release](https://img.shields.io/github/v/release/Louisyoung7/LumeShot)](https://github.com/Louisyoung7/LumeShot/releases/latest)
[![Platform](https://img.shields.io/badge/platform-Linux%20X11-lightgrey)](#已知限制)
[![Qt](https://img.shields.io/badge/Qt-6.5%2B-41cd52)](https://www.qt.io/)
[![C++](https://img.shields.io/badge/C%2B%2B-17-00599c)](https://isocpp.org/)
[![License](https://img.shields.io/github/license/Louisyoung7/LumeShot)](LICENSE)

Linux X11 下的轻量截图工具，基于 Qt6 / C++17 编写。支持区域截图、全屏截图、窗口截图、截图标注、滚动长截图和贴图钉图，常驻系统托盘，全局快捷键一键唤起。

## 为什么是 LumeShot

很多截图工具要么太重，要么功能堆得太多，真正高频用的其实只有那么几个。LumeShot 的出发点很简单：**只做必要的功能，并且把它做轻、做快、做稳。**

- **轻量**：原生 C++17 + Qt6 实现，程序体积小、启动快、常驻托盘占用低，不依赖 Electron 或浏览器内核。
- **克制**：只保留高频刚需——区域 / 全屏 / 窗口截图、标注、滚动长截图、钉图、全局热键、开机自启。没有账号、没有云同步、没有广告和信息流。
- **够快**：界面全部原生绘制；长截图的帧处理与拼接放在独立工作线程，200ms 抓一帧也不卡住界面，性能和响应没有明显负担。
- **长截图不将就**：很多滚动长截图工具拼出来会重复、错位或夹杂空白。LumeShot 用重叠检测逐帧拼接，亮度变化、页头、动画、滚动条、横向抖动和到底回弹都能过滤，不可靠的帧直接丢弃而不是硬拼。
- **中文输入开箱即用**：文字标注在点击位置原地输入，支持多行和中文输入法，输入框样式与最终标注一致；fcitx5 输入法插件随安装包提供。
- **安装省心**：deb 包内置 Qt 运行库和插件，不依赖系统 Qt 版本，Ubuntu 22.04 / 24.04 装完即用；支持在设置里检查更新并下载安装。
- **好排查**：运行日志写入文件；长截图支持导出逐帧数据并离线重放，拼接问题可以完整复现。

## 功能特性

- **区域截图**：全屏框选，保留选区，侧边工具栏提供确认、标注、保存、钉图、长截图、取消。
- **截图标注**：支持画笔、荧光笔、直线/箭头、矩形/椭圆、文字、马赛克/模糊/纯色遮盖，以及撤销重做。文字标注在点击位置原地输入，支持多行与中文输入法（随包提供 fcitx5 Qt 插件）。
- **按钮提示**：框选工具栏与标注工具栏按钮悬停会显示常驻操作说明。
- **全屏截图**：一次抓取整个虚拟桌面。
- **当前窗口截图**：抓取活动窗口所在区域。
- **滚动长截图**：框选区域后手动滚动页面，逐帧拼接成长图。
- **贴图钉图**：把截图固定在桌面最顶层，随用随看。
- **全局热键**：默认 `Ctrl+Alt+A`，在设置里点击按钮录制，录制时立即检测是否被占用。
- **开机自启**：可写入 XDG autostart，登录桌面时自动运行。
- **系统托盘**：托盘菜单提供全部入口；没有托盘时自动退回独立小窗口。
- **自动处理**：截图后自动复制到剪贴板、自动保存为 PNG。
- **检查更新**：在设置里检查新版本，可直接下载 deb 并通过系统授权窗口安装。
- **配置持久化**：通过 QSettings 保存，重启后保留。

## 安装

### 下载 deb 包

从 [GitHub Releases](https://github.com/Louisyoung7/LumeShot/releases/latest) 下载对应版本的 deb 和校验文件，然后安装：

```bash
sha256sum -c checksums.sha256
sudo apt install ./lumeshot_<版本>_amd64.deb
lumeshot --version
```

卸载：

```bash
sudo apt remove lumeshot
```

查版本：

```bash
lumeshot --version
# 或
dpkg -s lumeshot | grep Version
```

安装包兼容 Ubuntu 22.04 / 24.04，依赖要求 glibc ≥ 2.34。

### 从源码构建

见下方[开发](#开发)章节，构建完成后运行：

```bash
./build/lumeshot
```

## 使用说明

### 框选截图

1. 按全局热键，或点托盘菜单里的“区域截图”。
2. 按住左键拖出选区。
3. 点选区旁工具栏的按钮：
   - 确认：完成截图，按设置复制和保存。
   - 标注：进入标注编辑器，完成后再复制、保存或钉图。
   - 钉图：截取选区并贴在桌面上。
   - 长截图：进入滚动长截图流程。
   - 取消：退出框选。

框选界面用黑色半透明外圈加亮蓝内圈的边框，四角有 L 形把手。

### 截图标注

1. 框选后点“标注”，或完成长截图后在预览里直接标注。
2. 左侧工具栏选择画笔、荧光笔、直线、箭头、矩形、椭圆、文字、马赛克、模糊或纯色遮盖。
3. 颜色按钮选择颜色，粗细按钮切换线宽；文字工具会在点击位置出现原地输入框，`Enter` 完成、`Shift+Enter` 换行、`Esc` 取消，失焦也会提交，输入框样式与最终标注一致。
4. “选择”工具可点选标注并拖动移动，Delete 删除；Undo/Redo 或 `Ctrl+Z` / `Ctrl+Shift+Z` 撤销重做。
5. 滚轮以光标为锚点缩放，长图标注始终记录在原图像素坐标中。
6. 右侧按钮分别完成确认、保存、钉图和取消；确认/保存/钉图都会使用标注后的图像。

### 滚动长截图

1. 在框选工具栏点“长截图”。
2. 选区外的边框会保留，侧边栏优先放在选区外侧（右、左、下、上）；
   选区几乎占满桌面、外侧放不下时，侧边栏提示 0.5 秒后移出屏幕，改用 `Enter` / `Esc` 操作。
3. 手动滚动页面，工具每 200ms 抓一帧。
4. 侧边栏顶部是实时缩略图，下方显示已截取高度。
5. 按 `Enter` 或点“完成”结束，按 `Esc` 或点“取消”放弃；
   侧边栏被移出屏幕时，可从托盘菜单“完成长截图 / 取消长截图”结束。
6. 结束后弹出预览，可滚轮缩放查看细节并添加标注，再确认、钉图或取消。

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

### 钉图

| 操作 | 效果 |
| --- | --- |
| 按住左键拖动 | 移动贴图窗口 |
| 滚轮 | 以光标为基准缩放 |
| 双击 | 关闭 |
| 右键 | 弹出菜单，可关闭 |

贴图窗口始终置顶，边框画在图片外侧，不遮挡内容。长截图钉图先按屏幕适配初始大小，滚轮缩放始终基于拼接原图，放大后可查看原始细节。

### 设置

托盘菜单 → “设置…”，可修改：

- 全局快捷键：点击按钮后按下新的组合键。
  - 必须包含 Ctrl、Alt 或 Super。
  - 支持字母、数字、F1-F24、方向键、编辑键和常用标点。
  - `Esc` 取消录制，`Backspace` 或 `Delete` 清除当前快捷键。
  - 录制时立即试注册，被系统或其他程序占用会就地弹窗提示。
- 截图后自动复制到剪贴板。
- 截图后自动保存为 PNG。
- 自动保存目录：默认 `~/Pictures/LumeShot`。
- 开机自动启动：登录桌面时自动运行，自启文件写入 `~/.config/autostart/lumeshot.desktop`。
- 检查更新：查询 GitHub 最新 Release，发现新版本可下载 deb 并弹出系统授权窗口安装。

自动复制和自动保存至少要开启一项。

打开设置界面时会先释放全局热键，避免旧快捷键被自身拦截。

### 键盘快捷键

| 场景 | 按键 | 作用 |
| --- | --- | --- |
| 全局 | `Ctrl+Alt+A` | 开始区域截图（可修改） |
| 框选 | `Enter` | 确认选区 |
| 框选 | `Esc` | 取消截图 |
| 长截图侧边栏 | `Enter` | 完成拼接 |
| 长截图侧边栏 | `Esc` | 取消拼接 |
| 长截图预览 | `Enter` | 确认结果 |
| 长截图预览 | `Esc` | 取消结果 |

## 配置与日志

- 配置（QSettings）：`~/.config/LumeShot/LumeShot.conf`
- 运行日志：`~/.local/share/LumeShot/logs/lumeshot.log`，info / warning / error 消息会写入这里；超过 1 MiB 时轮转为 `lumeshot.log.1`。可用环境变量换位置：

```bash
LUMESHOT_LOG_FILE=/tmp/lumeshot.log ./build/lumeshot
```

设为 `/dev/null` 可只保留控制台输出。

## 开发

### 环境依赖

- CMake 3.16+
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

### 构建与运行

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/lumeshot
./build/lumeshot --version    # 打印当前版本
```

### 单元测试

测试只覆盖与界面无关的纯逻辑（拼接重叠检测、长截图会话状态机、版本比较、配置读写），无需图形环境：

```bash
ctest --test-dir build --output-on-failure
```

默认随 `BUILD_TESTING` 开启；只需构建主程序时可加 `-DBUILD_TESTING=OFF`。

### 排查长截图问题

打开调试导出后再复现一次：

```bash
LUMESHOT_SCROLL_DEBUG=1 ./build/lumeshot
```

每次长截图会话会生成一个带时间戳的目录（默认在系统临时目录下的 `lumeshot-scroll/`），里面包含：

| 内容 | 说明 |
| --- | --- |
| `frames/frame_0001.png` … | 每 200ms 抓到的原始画面，按顺序编号 |
| `scroll.log` | 每帧一行的判定结果：`outcome`、`overlap`、`misses`、区域尺寸、已拼接高度 |
| `result.png` | 本次会话最终合成的长图 |

把整个目录交给开发者后，可以完全离线重放，不需要再手动滚动页面：

```bash
./build/lumeshot-replay /tmp/lumeshot-scroll/20260101-120000
```

重放会输出与 `scroll.log` 相同格式的逐帧判定，并写出 `replay.png`。
另外可用 `LUMESHOT_SCROLL_DEBUG=/某个目录` 指定导出位置；导出 PNG 会带来额外开销，仅在排查问题时使用。

判定结果里 `outcome` 的含义：

| 取值 | 含义 |
| --- | --- |
| `appended` | 追加了新内容，`overlap` 是重合行数（`0` 表示重新锚点） |
| `no-scroll` | 画面没滚动；页面到底回弹露出的空白也归入此类 |
| `no-match` | 画面变了但找不到可靠重叠，该帧被丢弃 |
| `height-limit` | 达到拼接高度上限，停止追加 |
| `ignored` | 帧尺寸变化或为空，直接忽略 |

### 项目结构

```text
src/
├── main.cpp                    程序入口，检查平台并启动控制器
├── app/                        应用编排：主控制器、长截图会话
├── capture/                    屏幕抓取与长截图拼接算法
├── config/                     配置读写（QSettings）
├── log/                        运行日志：Qt 消息写入文件
├── output/                     截图输出：剪贴板与 PNG 保存
├── platform/                   X11 全局热键、XDG 开机自启
├── update/                     检查更新、下载与安装
└── ui/                         界面层，按功能拆分
    ├── common/                 绘制工具：选区边框、工具栏图标、常驻悬浮提示
    ├── tray/                   系统托盘与无托盘回退窗口
    ├── selection/              全屏框选遮罩与选区工具栏
    ├── editor/                 截图标注编辑器（含原地文字输入）
    ├── longcapture/            长截图边框、实时侧边栏、结果预览
    ├── pin/                    贴图钉图窗口
    └── settings/               设置对话框与快捷键录制控件

tests/                          单元测试，不依赖图形环境
├── tst_stitch.cpp              长截图重叠检测
├── tst_scrollsession.cpp       长截图会话：追加、丢弃、高度上限
├── tst_version.cpp             版本号比较
└── tst_appsettings.cpp         配置读写与默认值
```

模块依赖单向：`app` 负责编排并依赖其余模块；`ui` 只依赖 `capture`、`config` 等底层能力，底层模块不反向引用界面层。

头文件统一使用从 `src` 出发的模块前缀路径，如 `app/xxx.h`、`ui/longcapture/xxx.h`。

### 打包 deb

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel "$(nproc)"
cpack --config build/CPackConfig.cmake -B build/package
```

产物：`build/package/lumeshot_<版本>_<架构>.deb`

- 版本号从 `CMakeLists.txt` 的 `project(... VERSION x.y.z)` 读取，只需要改这一处。
- 程序、Qt 运行库和插件装到 `/opt/lumeshot`，`/usr/bin/lumeshot` 是指向它的软链接，不依赖系统 Qt 版本。
- 运行库与插件由 CMake 的 Qt 官方部署脚本 `qt_generate_deploy_app_script` 收集；Qt 的 ibus/compose 输入法插件显式包含，eglfs 与 networkinformation 插件排除；fcitx5 输入法插件由项目源码随包编译并安装到插件目录。
- `Depends` 在 `CMakeLists.txt` 里手工声明，内置的 Qt / ICU 不计入依赖。

### 版本号与发布流程

版本号只有两个需要人工维护的地方，值必须一致：

| 位置 | 形式 |
| --- | --- |
| `CMakeLists.txt` | `project(LumeShot VERSION 0.9.0 ...)` |
| git tag | `v0.9.0` |

发布流程：

```bash
# 1. 改版本号并提交
#    CMakeLists.txt: project(LumeShot VERSION 0.9.0 LANGUAGES CXX)
git commit -am "chore: 版本号 0.9.0"

# 2. 打 tag 并推送，触发 CI
git tag v0.9.0
git push origin main
git push origin v0.9.0

# 3. CI 产出草稿 Release，本地补发布说明后发布
gh release edit v0.9.0 --notes-file notes.md --draft=false
```

CI 行为（`.github/workflows/build.yml`）：

- push 到 `main` 或提交 PR：构建并上传 deb 作为 artifact，不发布。
- 推送 `v*` tag：先校验 tag 与 CMakeLists 版本一致，再构建；一致才创建草稿 Release 并附上 deb 和 sha256。
- 发布说明由本地生成，CI 只提供 `generate_release_notes` 的初始内容，不带任何模型密钥。

## 已知限制

- 仅支持 X11。Wayland 会话下会提示并退出，可用 `QT_QPA_PLATFORM=xcb` 尝试运行。
- 长截图需要手动滚动页面，不做自动滚动。
- 长截图依赖画面重叠匹配，纯色或大面积重复内容可能降低识别准确度。

## 参与贡献

欢迎提交 Issue 和 Pull Request：

1. Fork 本仓库并从 `main` 创建分支。
2. 修改后在本地跑通构建与测试：`cmake --build build -j && ctest --test-dir build --output-on-failure`。
3. 提交 PR 时说明改动目的与验证方式；涉及界面的改动建议附截图或录屏。

遇到问题时，请尽量附上 `~/.local/share/LumeShot/logs/lumeshot.log`，长截图问题可附上调试导出目录。

## 许可证

本项目采用 [MIT License](LICENSE)。
