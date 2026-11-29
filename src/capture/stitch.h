// 模块 capture：长截图拼接的核心判定——比较上一帧底部与当前帧顶部的重叠行数。
#pragma once

#include <QImage>

#include <cstddef>
#include <vector>

namespace stitch {

inline constexpr int kColumnCount = 3; // 横向分栏数

struct RowFeature {
    float mean = 0.0f;     // 行内均值
    float weighted = 0.0f; // 行内加权均值，弱化纯色像素
    float contrast = 0.0f; // 有效对比度，含纵向跨度
};

// 一帧画面的窄条灰度描述子。同一帧只生成一次，供多个判定函数复用。
struct Profile {
    int width = 0;
    int height = 0;
    int margin = 0;
    int columnWidth = 0;
    QImage image; // 宽度缩到 96 的灰度图
    std::vector<RowFeature> rows;

    const RowFeature& feature(int row, int column) const
    {
        return rows[std::size_t(row) * kColumnCount + column];
    }

    int pixel(int row, int x) const { return image.constScanLine(row)[x]; }
};

Profile makeProfile(const QImage& source);

// 带置信度的重叠判定结果，供策略层按置信度决定后续动作
struct OverlapResult {
    int overlap = 0;       // -1 无滚动；0 不可靠；>0 重叠行数
    double confidence = 0.0; // 0~1，越大越可信
};

OverlapResult evaluateOverlap(const Profile& tail, const Profile& frame);

// 返回当前帧相对已有内容的重叠行数：
//   -1 画面没有滚动；
//    0 没有可靠匹配，应丢弃该帧；
//   >0 当前帧顶部与上一帧底部重合的行数。
//
// 判定会横向分栏比对，并抵消整体亮度变化，容忍编码噪声、固定页头、
// 小面积动画和滚动条。低纹理画面、横向抖动和反向滚动都会返回 0。
// 嵌在长图中无法与旧内容重叠的大段空白同样返回 0，这部分内容会被压缩，
// 属于当前版本的已知限制。
int detectOverlap(const QImage& tail, const QImage& frame);
int detectOverlap(const Profile& tail, const Profile& frame);

// 画面是否有足够纹理作为拼接锚点。低纹理画面不应触发重新锚点。
bool hasReliableTexture(const QImage& frame);
bool hasReliableTexture(const Profile& profile);

// 两帧是否基本一致（容忍小面积动画）。用于判断用户是否真的在滚动。
bool framesMostlySame(const QImage& previous, const QImage& current);
bool framesMostlySame(const Profile& previous, const Profile& current);

// 两帧是否只是局部浮层变化（鼠标悬停提示、气泡等），其余区域保持 1:1 对齐。
bool isTransientOverlay(const QImage& previous, const QImage& current);
bool isTransientOverlay(const Profile& previous, const Profile& current);

// 已知重叠行数时，重叠区是否只是多了局部浮层。
bool hasOverlayArtifact(const Profile& tail, const Profile& frame, int overlap);

// 两帧同坐标比较：页面在滚动，但某块小区域保持不变，通常是持续显示的浮层。
bool hasStaticOverlay(const Profile& previous, const Profile& current);

// 一段画面是否含有实际内容。整条纵向几乎不变（纯背景或纯色条）时返回 false，
// 用于识别页面到底后回弹露出的背景，避免反复追加空白条。
bool hasVisibleContent(const QImage& strip);

} // namespace stitch
