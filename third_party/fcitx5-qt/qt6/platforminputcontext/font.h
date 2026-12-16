// 最小字体描述解析：供 fcitx5 候选窗口主题使用，替代上游依赖 GPL 的 font.cpp。
#pragma once

#include <QFont>
#include <QString>

namespace fcitx {

QFont parseFont(const QString &str);

} // namespace fcitx
