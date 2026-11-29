#include "capture/stitch.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <vector>

namespace {

using stitch::Profile;
using stitch::RowFeature;

constexpr int kDescriptorWidth = 96;        // 描述子宽度，控制成本
constexpr int kColumnCount = stitch::kColumnCount; // 横向分栏数
constexpr int kMinOverlapRows = 16;         // 最少重叠行数
constexpr int kSameRowDifference = 4;       // 单行视为一致的误差上限
constexpr int kSameRowPercent = 75;         // 一致行占比达到该值视为没滚动
constexpr int kContrastThreshold = 20;      // 区分平坦行
constexpr int kCoarseSamples = 32;          // 粗筛每栏采样行数
constexpr int kFineSamples = 128;           // 精验每栏采样行数
constexpr int kPixelTolerance = 6;          // 单像素容差，抗锯齿
constexpr double kColumnValidError = 6.0;   // 有效列的最大误差
constexpr double kColumnAgreementMargin = 0.5; // 各栏结论一致的误差容差
constexpr double kTieMargin = 1e-3;         // 判定为并列的误差差
constexpr int kTexturePercent = 25;         // 有效纹理行占比门槛
constexpr int kTopCandidatesPerColumn = 5;  // 每栏保留的粗筛候选数
constexpr int kCandidateExpand = 2;         // 候选向两侧扩展的行数
constexpr double kContentRowDifference = 4.0; // 与首行差异超过该值视为有内容

// 悬停浮层：小面积、局部、框外区域保持对齐
constexpr int kOverlayPixelDifference = 12;  // 单像素灰阶差，超过噪声容差
constexpr int kOverlayRowPercent = 20;       // 变化行数占比上限
constexpr int kOverlayColumnPercent = 50;    // 变化列数占比上限
constexpr int kOverlayAreaPercent = 8;       // 变化像素占比上限
constexpr int kOverlayMaxRows = 64;          // 允许多个小区域，行跨度设绝对上限
constexpr int kOverlayMaxPixels = 1200;      // 小片段里也允许一定面积的浮层
constexpr int kUnchangedRowPercent = 90;     // 变化行之外必须保持一致的行比例
constexpr int kMinimumOverlayPixels = 4;     // 至少几个像素才算浮层
constexpr int kStaticPixelDifference = 4;    // 同坐标近似不变，认为是静止浮层
constexpr int kChangedRowMinPercent = 50;    // 浮层框外至少一半行发生变化才认为在滚动
constexpr int kRowChangedPixelPercent = 60;  // 一行超过 60% 像素变化才算滚动行
constexpr int kMinimumStaticRows = 4;        // 静止区域至少几行
constexpr int kOverlayTileSize = 8;          // 用小块密度定位浮层，避开散落噪声
constexpr int kOverlayTileDensityPercent = 50;
constexpr int kMinimumDenseTiles = 2;

// 把画面缩成窄条，每行每栏提取三个特征
Profile buildProfile(const QImage& source)
{
    Profile profile;
    profile.height = source.height();

    const QImage gray = source.convertToFormat(QImage::Format_Grayscale8);
    profile.image = gray.scaled(kDescriptorWidth, profile.height, Qt::IgnoreAspectRatio,
                                Qt::FastTransformation);
    profile.width = profile.image.width();
    profile.margin = std::min(3, profile.width / 12);
    profile.columnWidth = std::max(1, (profile.width - 2 * profile.margin) / kColumnCount);
    profile.rows.assign(std::size_t(profile.height) * kColumnCount, RowFeature{});

    for (int y = 0; y < profile.height; ++y) {
        const uchar* line = profile.image.constScanLine(y);
        for (int c = 0; c < kColumnCount; ++c) {
            int x0 = profile.margin + c * profile.columnWidth;
            int x1 = std::min(profile.width, x0 + profile.columnWidth);
            if (x1 <= x0) {
                x0 = 0;
                x1 = profile.width;
            }

            double sum = 0.0;
            int low = 255;
            int high = 0;
            for (int x = x0; x < x1; ++x) {
                const int v = line[x];
                sum += v;
                low = std::min(low, v);
                high = std::max(high, v);
            }

            const double count = x1 - x0;
            const double mean = sum / count;
            double weightedSum = 0.0;
            double weightSum = 0.0;
            for (int x = x0; x < x1; ++x) {
                const double weight = std::fabs(line[x] - mean) + 1.0;
                weightedSum += line[x] * weight;
                weightSum += weight;
            }

            RowFeature& feature = profile.rows[std::size_t(y) * kColumnCount + c];
            feature.mean = float(mean);
            feature.weighted = float(weightedSum / weightSum);
            feature.contrast = float(high - low);
        }
    }

    // 平坦行用上下邻近行的纵向跨度补强对比度
    for (int c = 0; c < kColumnCount; ++c) {
        for (int y = 0; y < profile.height; ++y) {
            RowFeature& feature = profile.rows[std::size_t(y) * kColumnCount + c];
            if (feature.contrast >= kContrastThreshold)
                continue;

            double span = 0.0;
            if (y > 0)
                span = std::max(span, std::fabs(double(feature.mean)
                                                 - double(profile.feature(y - 1, c).mean)));
            if (y + 1 < profile.height)
                span = std::max(span, std::fabs(double(feature.mean)
                                                 - double(profile.feature(y + 1, c).mean)));
            feature.contrast = std::max(feature.contrast, float(span));
        }
    }

    return profile;
}

// 有纹理行的纵向跨度，作为该栏的权重
int textureWeight(const Profile& profile, int column)
{
    int first = -1;
    int last = -1;
    for (int y = 0; y < profile.height; ++y) {
        if (profile.feature(y, column).contrast >= kContrastThreshold) {
            if (first < 0)
                first = y;
            last = y;
        }
    }
    return first < 0 ? 0 : last - first + 1;
}

// 纹理证据是否足够。门槛放宽到 25%，让窄栏或偏侧的内容也能参与匹配。
bool hasTexture(const Profile& profile)
{
    int total = 0;
    for (int c = 0; c < kColumnCount; ++c)
        total += textureWeight(profile, c);
    return total * 100 > profile.height * kColumnCount * kTexturePercent;
}

// 复用评分阶段的临时缓冲，避免每个偏移/候选反复分配
struct ScoreBuffers {
    std::vector<float> tailMean;
    std::vector<float> tailWeighted;
    std::vector<float> frameMean;
    std::vector<float> frameWeighted;
    std::vector<float> medianScratch;
    std::vector<double> errors;
    std::vector<double> strictErrors;

    ScoreBuffers()
    {
        tailMean.reserve(kCoarseSamples + 2);
        tailWeighted.reserve(kCoarseSamples + 2);
        frameMean.reserve(kCoarseSamples + 2);
        frameWeighted.reserve(kCoarseSamples + 2);
        medianScratch.reserve(kCoarseSamples + 2);
        errors.reserve(kFineSamples + 2);
        strictErrors.reserve(kFineSamples + 2);
    }
};

// 在 scratch 中拷贝后取中位数，保持传入样本顺序不变
double medianOf(const std::vector<float>& values, std::vector<float>& scratch)
{
    if (values.empty())
        return 0.0;

    scratch.assign(values.begin(), values.end());
    const std::size_t middle = scratch.size() / 2;
    std::nth_element(scratch.begin(), scratch.begin() + middle, scratch.end());
    const double upper = scratch[middle];
    if (scratch.size() % 2 == 1)
        return upper;

    std::nth_element(scratch.begin(), scratch.begin() + middle - 1,
                     scratch.begin() + middle);
    return 0.5 * (scratch[middle - 1] + upper);
}

// 排序后丢掉最差 1/3，再取平均；会重排传入的错误值
double trimmedMean(std::vector<double>& errors)
{
    if (errors.empty())
        return 1e9;

    std::sort(errors.begin(), errors.end());
    const std::size_t keep = std::max<std::size_t>(1, errors.size() * 2 / 3);
    double total = 0.0;
    for (std::size_t i = 0; i < keep; ++i)
        total += errors[i];
    return total / keep;
}

struct ColumnScore {
    double error = 1e9;       // 容差后的误差，用于判定列是否有效
    double strictError = 1e9; // 不容差的误差，用于区分相邻偏移
    int weight = 0;
};

// 粗筛：比较行特征，跳过两帧都平坦的行
ColumnScore scoreCoarse(const Profile& tail, const Profile& frame, int overlap, int column,
                        ScoreBuffers& buffers)
{
    ColumnScore score;
    const int height = tail.height;
    const int step = std::max(1, overlap / kCoarseSamples);

    std::vector<float>& tailMean = buffers.tailMean;
    std::vector<float>& tailWeighted = buffers.tailWeighted;
    std::vector<float>& frameMean = buffers.frameMean;
    std::vector<float>& frameWeighted = buffers.frameWeighted;
    tailMean.clear();
    tailWeighted.clear();
    frameMean.clear();
    frameWeighted.clear();
    int firstRow = -1;
    int lastRow = -1;

    for (int y = 0; y < overlap; y += step) {
        const int tailRow = height - overlap + y;
        const RowFeature& a = tail.feature(tailRow, column);
        const RowFeature& b = frame.feature(y, column);
        if (a.contrast < kContrastThreshold && b.contrast < kContrastThreshold)
            continue;

        tailMean.push_back(a.mean);
        tailWeighted.push_back(a.weighted);
        frameMean.push_back(b.mean);
        frameWeighted.push_back(b.weighted);
        if (firstRow < 0)
            firstRow = tailRow;
        lastRow = tailRow;
    }

    if (firstRow < 0)
        return score;

    const double tailMeanBase = medianOf(tailMean, buffers.medianScratch);
    const double tailWeightedBase = medianOf(tailWeighted, buffers.medianScratch);
    const double frameMeanBase = medianOf(frameMean, buffers.medianScratch);
    const double frameWeightedBase = medianOf(frameWeighted, buffers.medianScratch);

    std::vector<double>& errors = buffers.errors;
    errors.clear();
    for (std::size_t i = 0; i < tailMean.size(); ++i) {
        const double meanDifference =
            std::fabs((tailMean[i] - tailMeanBase) - (frameMean[i] - frameMeanBase));
        const double weightedDifference =
            std::fabs((tailWeighted[i] - tailWeightedBase)
                      - (frameWeighted[i] - frameWeightedBase));
        errors.push_back(0.5 * (meanDifference + weightedDifference));
    }

    score.error = trimmedMean(errors);
    score.weight = lastRow - firstRow + 1;
    return score;
}

// 精验：逐像素比较，行内先去掉均值，再用容差削弱噪声
ColumnScore scoreFine(const Profile& tail, const Profile& frame, int overlap, int column,
                      ScoreBuffers& buffers)
{
    ColumnScore score;
    const int height = tail.height;
    const int step = std::max(1, overlap / kFineSamples);

    int x0 = tail.margin + column * tail.columnWidth;
    int x1 = std::min(tail.width, x0 + tail.columnWidth);
    if (x1 <= x0) {
        x0 = 0;
        x1 = tail.width;
    }
    const double count = x1 - x0;

    std::vector<double>& errors = buffers.errors;
    std::vector<double>& strictErrors = buffers.strictErrors;
    errors.clear();
    strictErrors.clear();
    int firstRow = -1;
    int lastRow = -1;

    for (int y = 0; y < overlap; y += step) {
        const int tailRow = height - overlap + y;
        const RowFeature& a = tail.feature(tailRow, column);
        const RowFeature& b = frame.feature(y, column);
        if (a.contrast < kContrastThreshold && b.contrast < kContrastThreshold)
            continue;

        double tailSum = 0.0;
        double frameSum = 0.0;
        for (int x = x0; x < x1; ++x) {
            tailSum += tail.pixel(tailRow, x);
            frameSum += frame.pixel(y, x);
        }
        const double tailBase = tailSum / count;
        const double frameBase = frameSum / count;

        double error = 0.0;
        double strictError = 0.0;
        for (int x = x0; x < x1; ++x) {
            const double difference =
                std::fabs((tail.pixel(tailRow, x) - tailBase)
                          - (frame.pixel(y, x) - frameBase));
            error += std::max(0.0, difference - kPixelTolerance);
            strictError += difference;
        }

        errors.push_back(error / count);
        strictErrors.push_back(strictError / count);
        if (firstRow < 0)
            firstRow = tailRow;
        lastRow = tailRow;
    }

    if (firstRow < 0)
        return score;

    score.error = trimmedMean(errors);
    score.strictError = trimmedMean(strictErrors);
    score.weight = lastRow - firstRow + 1;
    return score;
}

// 判定两帧是否基本一致：逐行比较，允许小面积动画
bool mostlySame(const Profile& a, const Profile& b)
{
    if (a.height != b.height || a.height == 0)
        return false;

    double meanBase[kColumnCount] = {};
    double weightedBase[kColumnCount] = {};
    for (int c = 0; c < kColumnCount; ++c) {
        for (int y = 0; y < a.height; ++y) {
            meanBase[c] += a.feature(y, c).mean - b.feature(y, c).mean;
            weightedBase[c] += a.feature(y, c).weighted - b.feature(y, c).weighted;
        }
        meanBase[c] /= a.height;
        weightedBase[c] /= a.height;
    }

    int sameRows = 0;
    for (int y = 0; y < a.height; ++y) {
        double rowError = 0.0;
        for (int c = 0; c < kColumnCount; ++c) {
            const RowFeature& fa = a.feature(y, c);
            const RowFeature& fb = b.feature(y, c);
            rowError += std::fabs((fa.mean - fb.mean) - meanBase[c]);
            rowError += std::fabs((fa.weighted - fb.weighted) - weightedBase[c]);
        }
        rowError /= kColumnCount * 2;
        if (rowError < kSameRowDifference)
            ++sameRows;
    }

    return sameRows * 100 >= a.height * kSameRowPercent;
}

// 指定行区间内是否只是少量局部浮层变化：先按栏抵消整体亮度变化，
// 再要求变化行/列/像素足够少，且未变化行绝大多数与另一帧 1:1 对齐。
bool hasLocalChange(const Profile& a, const Profile& b, int aStart, int bStart, int rows)
{
    if (rows <= 0 || a.width != b.width || a.width < 3 || a.height == 0
        || aStart < 0 || bStart < 0 || aStart + rows > a.height || bStart + rows > b.height) {
        return false;
    }

    double meanBase[kColumnCount] = {};
    double weightedBase[kColumnCount] = {};
    for (int c = 0; c < kColumnCount; ++c) {
        for (int y = 0; y < rows; ++y) {
            const RowFeature& fa = a.feature(aStart + y, c);
            const RowFeature& fb = b.feature(bStart + y, c);
            meanBase[c] += fa.mean - fb.mean;
            weightedBase[c] += fa.weighted - fb.weighted;
        }
        meanBase[c] /= rows;
        weightedBase[c] /= rows;
    }

    std::vector<char> rowChanged(std::size_t(rows), 0);
    std::vector<char> columnChanged(std::size_t(a.width), 0);
    int changedRows = 0;
    int changedColumns = 0;
    int changedPixels = 0;

    for (int y = 0; y < rows; ++y) {
        const uchar* lineA = a.image.constScanLine(aStart + y);
        const uchar* lineB = b.image.constScanLine(bStart + y);
        for (int c = 0; c < kColumnCount; ++c) {
            int x0 = a.margin + c * a.columnWidth;
            int x1 = std::min(a.width, x0 + a.columnWidth);
            if (x1 <= x0) {
                x0 = 0;
                x1 = a.width;
            }
            for (int x = x0; x < x1; ++x) {
                const double diff =
                    std::fabs((double(lineA[x]) - double(lineB[x])) - meanBase[c]);
                if (diff < kOverlayPixelDifference)
                    continue;
                ++changedPixels;
                if (!rowChanged[std::size_t(y)]) {
                    rowChanged[std::size_t(y)] = 1;
                    ++changedRows;
                }
                if (!columnChanged[std::size_t(x)]) {
                    columnChanged[std::size_t(x)] = 1;
                    ++changedColumns;
                }
            }
        }
    }

    if (changedPixels < kMinimumOverlayPixels || changedRows == 0)
        return false;

    const int maxRows = qMax(rows * kOverlayRowPercent / 100, kOverlayMaxRows);
    const int maxColumns = a.width * kOverlayColumnPercent / 100;
    const int maxPixels = qMax(rows * a.width * kOverlayAreaPercent / 100,
                               kOverlayMaxPixels);
    if (changedRows > maxRows || changedColumns > maxColumns || changedPixels > maxPixels)
        return false;

    int outside = 0;
    int aligned = 0;
    for (int y = 0; y < rows; ++y) {
        if (rowChanged[std::size_t(y)])
            continue;
        ++outside;
        double rowError = 0.0;
        for (int c = 0; c < kColumnCount; ++c) {
            const RowFeature& fa = a.feature(aStart + y, c);
            const RowFeature& fb = b.feature(bStart + y, c);
            rowError += std::fabs((fa.mean - fb.mean) - meanBase[c]);
            rowError += std::fabs((fa.weighted - fb.weighted) - weightedBase[c]);
        }
        rowError /= kColumnCount * 2;
        if (rowError < kSameRowDifference)
            ++aligned;
    }

    return outside > 0 && aligned * 100 >= outside * kUnchangedRowPercent;
}

// 页面整体在滚动，但某块小区域在同坐标保持不变，通常是持续显示的提示窗/悬停浮层。
bool detectStaticOverlay(const Profile& previous, const Profile& current)
{
    if (previous.height != current.height || previous.width != current.width
        || previous.height == 0) {
        return false;
    }

    const int height = previous.height;
    const int width = previous.width;
    std::vector<char> same(std::size_t(height) * std::size_t(width), 0);
    const int tilesX = (width + kOverlayTileSize - 1) / kOverlayTileSize;
    const int tilesY = (height + kOverlayTileSize - 1) / kOverlayTileSize;
    std::vector<int> tileSame(std::size_t(tilesX) * std::size_t(tilesY), 0);
    int samePixels = 0;

    for (int y = 0; y < height; ++y) {
        const uchar* lineA = previous.image.constScanLine(y);
        const uchar* lineB = current.image.constScanLine(y);
        for (int x = 0; x < width; ++x) {
            if (std::fabs(int(lineA[x]) - int(lineB[x])) > kStaticPixelDifference)
                continue;
            same[std::size_t(y) * std::size_t(width) + std::size_t(x)] = 1;
            ++samePixels;
            ++tileSame[std::size_t(y / kOverlayTileSize) * std::size_t(tilesX)
                       + std::size_t(x / kOverlayTileSize)];
        }
    }

    if (samePixels < kMinimumOverlayPixels)
        return false;

    int minTileX = tilesX;
    int maxTileX = -1;
    int minTileY = tilesY;
    int maxTileY = -1;
    int denseTiles = 0;
    for (int ty = 0; ty < tilesY; ++ty) {
        for (int tx = 0; tx < tilesX; ++tx) {
            const int tileHeight = std::min(kOverlayTileSize, height - ty * kOverlayTileSize);
            const int tileWidth = std::min(kOverlayTileSize, width - tx * kOverlayTileSize);
            const int tilePixels = tileHeight * tileWidth;
            const int count = tileSame[std::size_t(ty) * std::size_t(tilesX)
                                       + std::size_t(tx)];
            if (count * 100 < tilePixels * kOverlayTileDensityPercent)
                continue;
            ++denseTiles;
            minTileX = std::min(minTileX, tx);
            maxTileX = std::max(maxTileX, tx);
            minTileY = std::min(minTileY, ty);
            maxTileY = std::max(maxTileY, ty);
        }
    }
    if (denseTiles < kMinimumDenseTiles || maxTileX < 0 || maxTileY < 0)
        return false;

    const int minX = minTileX * kOverlayTileSize;
    const int maxX = std::min(width - 1, maxTileX * kOverlayTileSize + kOverlayTileSize - 1);
    const int minY = minTileY * kOverlayTileSize;
    const int maxY = std::min(height - 1, maxTileY * kOverlayTileSize + kOverlayTileSize - 1);

    const int rowSpan = maxY - minY + 1;
    const int columnSpan = maxX - minX + 1;
    int sameInside = 0;
    for (int y = minY; y <= maxY; ++y) {
        for (int x = minX; x <= maxX; ++x) {
            if (same[std::size_t(y) * std::size_t(width) + std::size_t(x)])
                ++sameInside;
        }
    }
    const int maxRows = qMax(height * kOverlayRowPercent / 100, kOverlayMaxRows);
    const int maxPixels = qMax(height * width * kOverlayAreaPercent / 100,
                               kOverlayMaxPixels);
    if (rowSpan < kMinimumStaticRows || rowSpan > maxRows
        || columnSpan * 100 > width * kOverlayColumnPercent
        || sameInside > maxPixels) {
        return false;
    }
    if (minY < kMinOverlapRows || maxY >= height - kMinOverlapRows)
        return false;

    // 框内应是同一块浮层：大部分像素同坐标不变
    if (sameInside * 100 < rowSpan * columnSpan * 50)
        return false;

    // 框外应是真实滚动：多数行只有少量像素保持不变
    int changedRows = 0;
    int outsideRows = 0;
    for (int y = 0; y < height; ++y) {
        if (y >= minY && y <= maxY)
            continue;
        ++outsideRows;
        int changed = 0;
        for (int x = 0; x < width; ++x) {
            if (!same[std::size_t(y) * std::size_t(width) + std::size_t(x)])
                ++changed;
        }
        if (changed * 100 > width * kRowChangedPixelPercent)
            ++changedRows;
    }
    return outsideRows > 0 && changedRows * 100 >= outsideRows * kChangedRowMinPercent;
}

struct CoarseResult {
    int overlap = 0;
    ColumnScore columns[kColumnCount];
};

struct CandidateScore {
    int overlap = 0;
    double strictError = 1e9; // 不容差误差，用于区分相邻偏移
};

} // namespace

namespace stitch {

// 基于已生成的描述子求重叠，避免同一帧重复灰度化和缩放
OverlapResult evaluateOverlap(const Profile& tail, const Profile& frame)
{
    const Profile& tailProfile = tail;
    const Profile& frameProfile = frame;
    const int height = frame.height;
    if (tail.height != frame.height || height < kMinOverlapRows + 1)
        return {};

    // 低纹理画面没有足够证据，直接丢弃
    if (!hasTexture(tailProfile))
        return {};

    if (mostlySame(tailProfile, frameProfile))
        return {-1, 1.0};

    const int minOverlap = std::max(kMinOverlapRows, height / 20);
    const int maxOverlap = height - 1;
    if (minOverlap > maxOverlap)
        return {};

    ScoreBuffers buffers;

    // 粗筛：逐偏移打分，每栏保留最好的几个候选
    std::vector<CoarseResult> coarse;
    coarse.reserve(std::size_t(maxOverlap - minOverlap + 1));
    for (int overlap = maxOverlap; overlap >= minOverlap; --overlap) {
        CoarseResult result;
        result.overlap = overlap;
        for (int c = 0; c < kColumnCount; ++c)
            result.columns[c] = scoreCoarse(tailProfile, frameProfile, overlap, c, buffers);
        coarse.push_back(result);
    }

    std::vector<int> candidates;
    candidates.reserve(kColumnCount * kTopCandidatesPerColumn
                       * (2 * kCandidateExpand + 1));
    std::vector<std::size_t> order;
    order.reserve(coarse.size());
    for (int c = 0; c < kColumnCount; ++c) {
        order.resize(coarse.size());
        std::iota(order.begin(), order.end(), std::size_t(0));

        std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
            const ColumnScore& left = coarse[a].columns[c];
            const ColumnScore& right = coarse[b].columns[c];
            if (left.error != right.error)
                return left.error < right.error;
            // 误差相同时偏好重叠更大的偏移
            return coarse[a].overlap > coarse[b].overlap;
        });

        const int keep = std::min<int>(kTopCandidatesPerColumn, int(order.size()));
        for (int i = 0; i < keep; ++i) {
            const CoarseResult& result = coarse[order[i]];
            if (result.columns[c].weight == 0)
                continue;
            for (int delta = -kCandidateExpand; delta <= kCandidateExpand; ++delta) {
                const int overlap =
                    std::clamp(result.overlap + delta, minOverlap, maxOverlap);
                candidates.push_back(overlap);
            }
        }
    }

    if (candidates.empty())
        return {};

    std::sort(candidates.begin(), candidates.end());
    candidates.erase(std::unique(candidates.begin(), candidates.end()), candidates.end());

    // 精验所有候选
    struct FineCandidate {
        int overlap = 0;
        ColumnScore columns[kColumnCount];
    };
    std::vector<FineCandidate> fine;
    fine.reserve(candidates.size());

    double minima[kColumnCount];
    std::fill_n(minima, kColumnCount, 1e9);

    for (int overlap : candidates) {
        FineCandidate candidate;
        candidate.overlap = overlap;
        for (int c = 0; c < kColumnCount; ++c) {
            candidate.columns[c] = scoreFine(tailProfile, frameProfile, overlap, c, buffers);
            if (candidate.columns[c].weight > 0)
                minima[c] = std::min(minima[c], candidate.columns[c].error);
        }
        fine.push_back(candidate);
    }

    // 有效列：该栏有纹理，且最好误差足够小
    bool columnValid[kColumnCount];
    for (int c = 0; c < kColumnCount; ++c)
        columnValid[c] = minima[c] <= kColumnValidError;

    // 候选仲裁：列间一致才通过，再用不容差误差区分相邻偏移
    double bestScore = 1e9;
    int bestOverlap = 0;
    std::vector<CandidateScore> consistent;
    consistent.reserve(fine.size());

    for (const FineCandidate& candidate : fine) {
        const int totalWeight = candidate.overlap * kColumnCount;
        double agreeingWeight = 0.0;
        double weightedStrict = 0.0;

        for (int c = 0; c < kColumnCount; ++c) {
            const ColumnScore& column = candidate.columns[c];
            if (!columnValid[c] || column.weight == 0)
                continue;
            if (column.error > minima[c] + kColumnAgreementMargin)
                continue;
            agreeingWeight += column.weight;
            weightedStrict += column.weight * column.strictError;
        }

        if (agreeingWeight * 100 <= totalWeight * kTexturePercent)
            continue;

        const double strictScore = weightedStrict / agreeingWeight;
        consistent.push_back({candidate.overlap, strictScore});
        if (strictScore < bestScore) {
            bestScore = strictScore;
            bestOverlap = candidate.overlap;
        }
    }

    if (bestOverlap == 0)
        return {};

    // 严格误差真正并列时才取重叠最大的候选，避免在真实页面上误选更大的重叠
    int chosen = bestOverlap;
    for (const CandidateScore& score : consistent) {
        if (score.strictError <= bestScore + kTieMargin && score.overlap > chosen)
            chosen = score.overlap;
    }

    const double confidence = std::clamp(1.0 - bestScore / kColumnValidError, 0.0, 1.0);
    return {chosen, confidence};
}

int detectOverlap(const Profile& tail, const Profile& frame)
{
    return evaluateOverlap(tail, frame).overlap;
}

bool hasReliableTexture(const Profile& profile)
{
    return hasTexture(profile);
}

bool framesMostlySame(const Profile& previous, const Profile& current)
{
    return mostlySame(previous, current);
}

Profile makeProfile(const QImage& source)
{
    return buildProfile(source);
}

int detectOverlap(const QImage& tail, const QImage& frame)
{
    if (tail.isNull() || frame.isNull() || tail.size() != frame.size())
        return 0;
    if (frame.width() < 3 || frame.height() < kMinOverlapRows + 1)
        return 0;

    return detectOverlap(buildProfile(tail), buildProfile(frame));
}

bool hasReliableTexture(const QImage& frame)
{
    if (frame.isNull() || frame.width() < 3 || frame.height() < kMinOverlapRows + 1)
        return false;

    return hasReliableTexture(buildProfile(frame));
}

bool framesMostlySame(const QImage& previous, const QImage& current)
{
    if (previous.isNull() || current.isNull() || previous.size() != current.size())
        return false;

    return framesMostlySame(buildProfile(previous), buildProfile(current));
}

bool isTransientOverlay(const Profile& previous, const Profile& current)
{
    if (previous.height != current.height || previous.width != current.width
        || previous.height == 0) {
        return false;
    }
    return hasLocalChange(previous, current, 0, 0, previous.height);
}

bool isTransientOverlay(const QImage& previous, const QImage& current)
{
    if (previous.isNull() || current.isNull() || previous.size() != current.size())
        return false;

    return isTransientOverlay(buildProfile(previous), buildProfile(current));
}

bool hasStaticOverlay(const Profile& previous, const Profile& current)
{
    return detectStaticOverlay(previous, current);
}

bool hasOverlayArtifact(const Profile& tail, const Profile& frame, int overlap)
{
    if (overlap <= 0 || tail.height != frame.height || overlap > tail.height)
        return false;

    return hasLocalChange(tail, frame, tail.height - overlap, 0, overlap);
}

bool hasVisibleContent(const QImage& strip)
{
    if (strip.isNull() || strip.height() == 0)
        return false;

    const QImage gray = strip.convertToFormat(QImage::Format_Grayscale8)
                            .scaled(64, strip.height(), Qt::IgnoreAspectRatio,
                                    Qt::FastTransformation);
    const int width = gray.width();
    if (width == 0)
        return false;

    // 以首行为基准逐行比较：文字、图片等内容行的灰度分布必然不同，
    // 而回弹露出的背景、纯色条每行几乎一致。
    const uchar* first = gray.constScanLine(0);
    for (int y = 1; y < gray.height(); ++y) {
        const uchar* line = gray.constScanLine(y);
        double difference = 0.0;
        for (int x = 0; x < width; ++x)
            difference += std::fabs(double(line[x]) - double(first[x]));
        if (difference / width >= kContentRowDifference)
            return true;
    }
    return false;
}

} // namespace stitch
