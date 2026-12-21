cmake_minimum_required(VERSION 3.16)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# 版本号唯一来源：改这里即可，打包脚本和 CI 都读这个值
project(LumeShot VERSION 0.10.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

# 仅对项目自身代码开启警告，third_party 的 fcitx5 插件不在此列
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set(LUMESHOT_WARNINGS -Wall -Wextra)
else()
    set(LUMESHOT_WARNINGS)
endif()

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# 本地安装的 Qt6（~/Qt/<version>/gcc_64）不在系统搜索路径里，这里补一个提示
find_package(Qt6 6.5 QUIET COMPONENTS Widgets)
if(NOT Qt6_FOUND AND EXISTS "$ENV{HOME}/Qt")
    file(GLOB _qt6_roots LIST_DIRECTORIES true "$ENV{HOME}/Qt/*/gcc_64")
    if(_qt6_roots)
        list(SORT _qt6_roots)
        list(REVERSE _qt6_roots)
        list(GET _qt6_roots 0 _qt6_root)
        list(PREPEND CMAKE_PREFIX_PATH "${_qt6_root}")
    endif()
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Gui Network Concurrent DBus)
find_package(Qt6Gui 6.5 REQUIRED Private)
find_package(X11 REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(XKBCOMMON REQUIRED IMPORTED_TARGET xkbcommon)

# 源文件按模块分组，目录即模块边界：
#   app      应用编排：主控制器、长截图会话
#   capture  抓屏与长截图拼接
#   config   配置读写
#   log      运行日志：捕获 Qt 消息并写入用户数据目录
#   output   截图输出：剪贴板与 PNG 保存
#   platform 平台适配：X11 全局热键、XDG 开机自启
#   update   检查更新、下载与安装
#   ui       界面层：托盘、框选、标注、长截图、钉图、设置
set(LUMESHOT_APP_SOURCES
    src/app/appcontroller.cpp
    src/app/longcapturesession.cpp
)

set(LUMESHOT_CAPTURE_SOURCES
    src/capture/screencapture.cpp
    src/capture/qtframesource.cpp
    src/capture/scrollcapture.cpp
    src/capture/scrollprocessor.cpp
    src/capture/scrollsession.cpp
    src/capture/overlapdetector.cpp
    src/capture/stitch.cpp
)

set(LUMESHOT_CONFIG_SOURCES
    src/config/appsettings.cpp
)

set(LUMESHOT_LOG_SOURCES
    src/log/filelogger.cpp
)

set(LUMESHOT_OUTPUT_SOURCES
    src/output/screenshotoutput.cpp
)

set(LUMESHOT_PLATFORM_SOURCES
    src/platform/autostart.cpp
    src/platform/globalhotkey.cpp
    src/platform/scrolleventmonitor.cpp
)

set(LUMESHOT_UPDATE_SOURCES
    src/update/releasemetadata.cpp
    src/update/updatechecker.cpp
    src/update/updateinstaller.cpp
    src/update/version.cpp
)

set(LUMESHOT_UI_SOURCES
    src/ui/common/theme.cpp
    src/ui/tray/traycontroller.cpp
    src/ui/editor/cropgeometry.cpp
    src/ui/editor/annotationeditor.cpp
    src/ui/selection/selectionoverlay.cpp
    src/ui/pin/pinwindow.cpp
    src/ui/longcapture/longcaptureframe.cpp
    src/ui/longcapture/longcapturepreview.cpp
    src/ui/longcapture/longcapturesidebar.cpp
    src/ui/longcapture/thumbnailmodel.cpp
    src/ui/longcapture/thumbnailview.cpp
    src/ui/settings/hotkeyedit.cpp
    src/ui/settings/settingsdialog.cpp
)

qt_add_executable(lumeshot
    src/main.cpp
    ${LUMESHOT_APP_SOURCES}
    ${LUMESHOT_CAPTURE_SOURCES}
    ${LUMESHOT_CONFIG_SOURCES}
    ${LUMESHOT_LOG_SOURCES}
    ${LUMESHOT_OUTPUT_SOURCES}
    ${LUMESHOT_PLATFORM_SOURCES}
    ${LUMESHOT_UPDATE_SOURCES}
    ${LUMESHOT_UI_SOURCES}
)

# 界面主题资源：复选框对勾
qt_add_resources(lumeshot "theme_resources"
    PREFIX "/theme"
    BASE "resources"
    FILES resources/check.png resources/check@2x.png
)

# src 作为头文件根，源文件里用 "app/xxx.h"、"ui/tray/xxx.h" 标明所属模块
target_include_directories(lumeshot PRIVATE src)

target_compile_definitions(lumeshot PRIVATE APP_VERSION="${PROJECT_VERSION}")
target_compile_options(lumeshot PRIVATE ${LUMESHOT_WARNINGS})

target_link_libraries(lumeshot PRIVATE
    Qt6::Widgets
    Qt6::Gui
    Qt6::Network
    Qt6::Concurrent
    X11::X11
    ${X11_Xi_LIB}
)

# 输入法插件不在 Qt 默认部署集合里，需显式包含；桌面端用不到 eglfs 与 networkinformation 插件
qt_import_plugins(lumeshot
    INCLUDE Qt6::QIbusPlatformInputContextPlugin Qt6::QComposePlatformInputContextPlugin
    EXCLUDE_BY_TYPE egldeviceintegrations
    EXCLUDE_BY_TYPE networkinformation
)

# ---------- fcitx5 输入法平台插件 ----------
# 本地 Qt 6.8.3 自带插件目录没有 fcitx 平台输入上下文，系统自带的 fcitx5 插件又基于
# 更旧的 Qt 版本无法加载。这里用项目使用的 Qt 编译随包的 fcitx5-qt Qt6 插件，
# 安装到 Qt 插件目录，保证输入框能切换中文输入法。
set(LUMESHOT_FCITX5_QT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/fcitx5-qt")
set(LUMESHOT_FCITX5_PLUGIN_DIR "${CMAKE_CURRENT_BINARY_DIR}/fcitx5-plugin")
file(MAKE_DIRECTORY "${LUMESHOT_FCITX5_PLUGIN_DIR}/generated")

set(FCITX5_QT_EXTRA_PLUGIN_NAME "\"fcitx\",")
configure_file(
    "${LUMESHOT_FCITX5_QT_DIR}/qt6/platforminputcontext/fcitx5.json.in"
    "${LUMESHOT_FCITX5_PLUGIN_DIR}/fcitx5.json"
    @ONLY
)

set(LUMESHOT_FCITX5_PLUGIN_SOURCES
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/platforminputcontext/fcitx4inputcontextproxy.cpp
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/platforminputcontext/fcitx4inputcontextproxyimpl.cpp
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/platforminputcontext/fcitx4inputmethodproxy.cpp
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/platforminputcontext/fcitx4watcher.cpp
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/platforminputcontext/fcitxcandidatewindow.cpp
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/platforminputcontext/fcitxtheme.cpp
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/platforminputcontext/font.cpp
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/platforminputcontext/hybridinputcontext.cpp
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/platforminputcontext/main.cpp
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/platforminputcontext/qfcitxplatforminputcontext.cpp
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/platforminputcontext/qtkey.cpp
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/dbusaddons/fcitxqtcontrollerproxy.cpp
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/dbusaddons/fcitxqtdbustypes.cpp
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/dbusaddons/fcitxqtinputcontextproxy.cpp
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/dbusaddons/fcitxqtinputcontextproxyimpl.cpp
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/dbusaddons/fcitxqtinputmethodproxy.cpp
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/dbusaddons/fcitxqtwatcher.cpp
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/platforminputcontext/main.h
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/platforminputcontext/qfcitxplatforminputcontext.h
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/platforminputcontext/hybridinputcontext.h
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/platforminputcontext/fcitxcandidatewindow.h
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/platforminputcontext/fcitxtheme.h
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/platforminputcontext/font.h
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/dbusaddons/fcitxqtdbustypes.h
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/dbusaddons/fcitxqtinputcontextproxy.h
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/dbusaddons/fcitxqtcontrollerproxy.h
    ${LUMESHOT_FCITX5_QT_DIR}/qt6/dbusaddons/fcitxqtwatcher.h
)

add_library(lumeshot_fcitx5_platforminputcontext MODULE
    ${LUMESHOT_FCITX5_PLUGIN_SOURCES}
)
set_target_properties(lumeshot_fcitx5_platforminputcontext PROPERTIES
    OUTPUT_NAME fcitx5platforminputcontextplugin
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/platforminputcontexts"
    INSTALL_RPATH "$ORIGIN/../../lib"
)

include(GenerateExportHeader)
generate_export_header(lumeshot_fcitx5_platforminputcontext
    BASE_NAME Fcitx5Qt6DBusAddons
    EXPORT_FILE_NAME "${LUMESHOT_FCITX5_PLUGIN_DIR}/generated/fcitx5qt6dbusaddons_export.h"
)

target_include_directories(lumeshot_fcitx5_platforminputcontext PRIVATE
    "${LUMESHOT_FCITX5_QT_DIR}/common"
    "${LUMESHOT_FCITX5_QT_DIR}/qt6/platforminputcontext"
    "${LUMESHOT_FCITX5_QT_DIR}/qt6/dbusaddons"
    "${LUMESHOT_FCITX5_PLUGIN_DIR}/generated"
)

target_compile_definitions(lumeshot_fcitx5_platforminputcontext PRIVATE
    "FCITX5_QT_VERSION=\"5.1.4\""
    "FCITX5_QT_WITH_FCITX_NAME"
    "FCITX_PLUGIN_DATA_FILE_PATH=\"${LUMESHOT_FCITX5_PLUGIN_DIR}/fcitx5.json\""
    "FCITX5QT6DBUSADDONS_STATIC_DEFINE"
)

target_link_libraries(lumeshot_fcitx5_platforminputcontext PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::GuiPrivate
    Qt6::DBus
    Qt6::Widgets
    PkgConfig::XKBCOMMON
)

install(TARGETS lumeshot_fcitx5_platforminputcontext
    LIBRARY DESTINATION plugins/platforminputcontexts)

# ---------- 安装 ----------
include(GNUInstallDirs)

# 安装后的程序从 ../lib 找内置 Qt 库；Qt 官方插件自带 $ORIGIN/../../lib
set_target_properties(lumeshot PROPERTIES INSTALL_RPATH "$ORIGIN/../lib")

install(TARGETS lumeshot RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES packaging/lumeshot.desktop DESTINATION /usr/share/applications)
install(FILES packaging/lumeshot.svg DESTINATION /usr/share/icons/hicolor/scalable/apps)

# /usr/bin 下放软链接，实际程序在 /opt/lumeshot
install(CODE [[
    file(MAKE_DIRECTORY "$ENV{DESTDIR}/usr/bin")
    file(CREATE_LINK "${CMAKE_INSTALL_PREFIX}/bin/lumeshot"
         "$ENV{DESTDIR}/usr/bin/lumeshot" SYMBOLIC)
]])

# 安装时由 Qt 官方部署脚本收集运行库与插件，不再手写 DT_NEEDED 遍历
qt_generate_deploy_app_script(
    TARGET lumeshot
    OUTPUT_SCRIPT deploy_script
    NO_TRANSLATIONS
)
install(SCRIPT ${deploy_script})

# 离线复现工具：重放 LUMESHOT_SCROLL_DEBUG 导出的帧序列，用于定位拼接问题
add_executable(lumeshot-replay
    tools/scrollreplay.cpp
    src/capture/scrollsession.cpp
    src/capture/overlapdetector.cpp
    src/capture/stitch.cpp
)
target_include_directories(lumeshot-replay PRIVATE src)
target_compile_options(lumeshot-replay PRIVATE ${LUMESHOT_WARNINGS})
target_link_libraries(lumeshot-replay PRIVATE Qt6::Gui)

# 单元测试：ctest --preset release
include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
    add_subdirectory(tests)
endif()

# ---------- CPack：deb 安装包 ----------
set(CPACK_GENERATOR "DEB")
set(CPACK_PACKAGE_NAME "lumeshot")
set(CPACK_PACKAGE_VENDOR "lumeshot")
set(CPACK_PACKAGE_CONTACT "Louis <louis@localhost>")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "X11 screenshot tool with scroll capture and pinning")
set(CPACK_PACKAGE_DESCRIPTION
    "LumeShot captures screen regions, the full desktop and active windows, stitches scrolling pages into one long image, and pins screenshots on top of the desktop. It stays in the system tray and is triggered by a configurable global hotkey.")
set(CPACK_PACKAGING_INSTALL_PREFIX "/opt/lumeshot")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SECTION "graphics")
set(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")
set(CPACK_DEBIAN_COMPRESSION_TYPE "xz")
# Qt 与 ICU 已随包内置，Qt 库的系统依赖由下面手工声明
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS OFF)
set(CPACK_DEBIAN_PACKAGE_DEPENDS
    "libc6 (>= 2.34), libstdc++6, libgcc-s1, \
libegl1, libgl1, libglx0, libopengl0, \
libx11-6, libx11-xcb1, libxext6, libxi6, \
libxcb1, libxcb-cursor0, libxcb-glx0, libxcb-icccm4, libxcb-image0, \
libxcb-keysyms1, libxcb-randr0, libxcb-render0, libxcb-render-util0, \
libxcb-shape0, libxcb-shm0, libxcb-sync1, libxcb-xfixes0, libxcb-xkb1, \
libxkbcommon0, libxkbcommon-x11-0")

execute_process(COMMAND dpkg --print-architecture
                OUTPUT_VARIABLE LUMESHOT_DEB_ARCH
                OUTPUT_STRIP_TRAILING_WHITESPACE)
if(LUMESHOT_DEB_ARCH)
    set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "${LUMESHOT_DEB_ARCH}")
endif()

include(CPack)

