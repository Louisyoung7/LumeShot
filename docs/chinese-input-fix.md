# 文字标注输入框无法切换中文输入法：排查与修复记录

> 创建日期：2026-12-16

## 1. 问题现象

环境：

- Ubuntu X11 会话
- 系统输入法 fcitx5，环境变量 `QT_IM_MODULE=fcitx`、`XMODIFIERS=@im=fcitx`
- LumeShot 使用本地 Qt 6.8.3（`~/Qt/6.8.3/gcc_64`）构建
- 文字标注的原地输入框使用 Qt 自带的输入法框架

异常特征：

- 文字标注输入框里只能输入英文和数字。
- 切换到中文输入法后按键没有产生预编辑文本，也没有中文候选词上屏。
- 系统里单独用 GTK 程序或系统 Qt 程序输入中文正常。

## 2. 排查过程与根因

确认基础环境正常：

- fcitx5 进程正在运行，`fcitx5-remote` 能与之通信。
- `QT_IM_MODULE=fcitx`、`XMODIFIERS=@im=fcitx` 均已设置。
- 问题不是用户没有启动输入法或环境变量缺失。

检查 Qt 平台输入上下文插件：

- LumeShot 使用的本地 Qt 6.8.3 插件目录 `~/Qt/6.8.3/gcc_64/plugins/platforminputcontexts` 下只有：
  - `libibusplatforminputcontextplugin.so`
  - `libcomposeplatforminputcontextplugin.so`
- 没有 fcitx / fcitx5 对应的平台输入上下文插件。
- 系统 `/usr/lib/x86_64-linux-gnu/qt6/plugins/platforminputcontexts/libfcitx5platforminputcontextplugin.so` 存在，但它基于系统 Qt 6.4.2 构建。
- 用 `QT_DEBUG_PLUGINS=1` 验证时，Qt 因插件版本不匹配忽略了该插件（Qt 插件版本 `394240` vs `395264`）。

排除过的方向：

- 不是 `QT_IM_MODULE` 或 `XMODIFIERS` 未设置。
- 不是 fcitx5 未启动。
- 不是单纯缺 `QT_PLUGIN_PATH`：即使把系统 Qt 6.4.2 的插件路径加进来，也会因 ABI / 版本不匹配被 Qt 拒绝加载。
- 系统 Qt 的 `qt_import_plugins` 只显式部署 `QIbusPlatformInputContextPlugin` 和 `QComposePlatformInputContextPlugin`，没有 fcitx 插件；因此内置 Qt 的打包方式也不会自带 fcitx 输入法支持。

根因结论：

- LumeShot 内嵌的 Qt 6.8.3 没有可用的 fcitx5 平台输入上下文插件。
- 系统自带的 fcitx5 Qt 插件不能用，必须在同一套 Qt 6.8.3 下重新编译插件。

## 3. 修复方案

把 fcitx5-qt 5.1.4 的 Qt6 平台输入上下文插件裁剪后纳入项目，跟随项目使用同一套 Qt 构建和打包。

### 3.1 源码接入

- 将所需源码放入 `third_party/fcitx5-qt/`：
  - `common/fcitxflags.h`
  - `qt6/platforminputcontext/`：Qt 平台输入上下文插件主体、fcitx4 兼容代理、候选窗口与主题。
  - `qt6/dbusaddons/`：与 fcitx5 通信的 DBus 监听、代理和数据类型。
  - `LICENSES/BSD-3-Clause.txt`
- 仅保留插件实际需要的文件，不引入 quickphrase 编辑器、配置工具等无关组件。
- 上游 `font.cpp` / `font.h` 为 GPL 许可，项目中改为独立实现的最小字体描述解析，避免把 GPL 代码混入仓库；插件其余源码保持 BSD-3-Clause 许可。

### 3.2 构建配置

`CMakeLists.txt` 中新增：

- 依赖：
  - Qt6 `DBus` 组件
  - Qt6 `GuiPrivate`
  - `pkg-config` 查找 `xkbcommon`
- 目标 `lumeshot_fcitx5_platforminputcontext`：
  - 输出 `libfcitx5platforminputcontextplugin.so`
  - 编译定义：
    - `FCITX5_QT_VERSION="5.1.4"`
    - `FCITX5_QT_WITH_FCITX_NAME`
    - `FCITX_PLUGIN_DATA_FILE_PATH` 指向生成的 `fcitx5.json`
    - `FCITX5QT6DBUSADDONS_STATIC_DEFINE`
  - 插件元数据同时声明 `fcitx` 和 `fcitx5` 两个 key，兼容 `QT_IM_MODULE=fcitx` 与 `QT_IM_MODULE=fcitx5`。
  - 设置 `INSTALL_RPATH "$ORIGIN/../../lib"`，让安装后的插件从 `/opt/lumeshot/lib` 加载随包 Qt 库。
- 构建目录输出：
  - `LIBRARY_OUTPUT_DIRECTORY` 设为 `${CMAKE_BINARY_DIR}/platforminputcontexts`。
  - Qt 会搜索程序所在目录下的 `platforminputcontexts` 子目录，因此直接运行 `./build/lumeshot` 也能加载该插件，无需手动设置 `QT_PLUGIN_PATH`。
- 安装规则：
  - 安装到 `plugins/platforminputcontexts`，打包 deb 后路径为 `/opt/lumeshot/plugins/platforminputcontexts/libfcitx5platforminputcontextplugin.so`。
  - 程序 `qt.conf` 的 Prefix 指向 `/opt/lumeshot`，启动后会自动搜索这个插件目录。

CI 依赖同步在 `.github/workflows/build.yml` 中增加 `pkg-config libxkbcommon-dev`。

## 4. 验证结果

1. 编译与单测：
   - `cmake --build build -j"$(nproc)"` 通过。
   - `ctest` 6 项测试全部通过。
2. 插件加载：
   - 设置 `QT_DEBUG_PLUGINS=1` 后可以看到 Qt 从构建目录或安装目录搜索并加载 `libfcitx5platforminputcontextplugin.so`，元数据包含 `fcitx`、`fcitx5`。
   - `./build/lumeshot` 不设置 `QT_PLUGIN_PATH` 也可加载。
3. 中文输入端到端测试：
   - 使用 `dbus-run-session` + `xvfb-run` 启动隔离的 fcitx5 拼音会话。
   - 使用 Qt 6.8.3 编译最小 `QLineEdit` 测试程序，设置 `QT_IM_MODULE=fcitx`，通过安装目录的插件路径运行。
   - 用 `xdotool` 输入 `nihao` 再按空格，输入框成功得到中文 `你好`。
4. 打包检查：
   - `cpack` 生成的 deb 中包含 `opt/lumeshot/plugins/platforminputcontexts/libfcitx5platforminputcontextplugin.so`。
   - 安装后的插件通过 `$ORIGIN/../../lib` 正确解析到随包 Qt6 库。

## 5. 注意事项

- 该插件必须和 LumeShot 使用同一套 Qt 版本构建；升级 Qt 后重新编译即可，不能直接复制系统插件。
- 当前仅在 X11 环境下验证；LumeShot 本身也只支持 X11。
- 如果用户环境使用其他输入法框架（如 ibus），仍走 Qt 自带的 ibus 平台输入上下文插件。
- deb 运行依赖中已包含 `libxkbcommon0`，插件额外依赖的 `libQt6DBus` 已随包部署在 `/opt/lumeshot/lib`。
