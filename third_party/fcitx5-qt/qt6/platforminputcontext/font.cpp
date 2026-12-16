// 最小字体描述解析：支持 “Family [Bold] [Italic] Size” 形式，未知样式词作为字体名的一部分。
#include "font.h"

#include <QStringList>

namespace fcitx {

QFont parseFont(const QString &str)
{
    QStringList tokens = str.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    int pointSize = 9;
    if (!tokens.isEmpty()) {
        bool ok = false;
        const int size = tokens.last().toInt(&ok);
        if (ok && size > 0) {
            pointSize = size;
            tokens.removeLast();
        }
    }

    bool bold = false;
    bool italic = false;
    while (!tokens.isEmpty()) {
        const QString style = tokens.last().toLower();
        if (style == QLatin1String("bold") || style == QLatin1String("black")
            || style == QLatin1String("heavy")) {
            bold = true;
            tokens.removeLast();
        } else if (style == QLatin1String("italic") || style == QLatin1String("oblique")) {
            italic = true;
            tokens.removeLast();
        } else {
            break;
        }
    }

    QFont font(tokens.join(QLatin1Char(' ')));
    font.setPointSize(pointSize);
    font.setBold(bold);
    font.setItalic(italic);
    return font;
}

} // namespace fcitx
