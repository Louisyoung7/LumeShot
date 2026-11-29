// 模块 capture：重叠判定策略接口——将状态机与具体匹配算法解耦。
#pragma once

#include "capture/stitch.h"

enum class MatchReason {
    NoScroll, // 画面基本没动
    NoMatch,  // 没有可靠重叠
    Overlap,  // 找到可信重叠
};

struct MatchResult {
    int overlap = 0;             // -1 无滚动；0 不可靠；>0 重叠行数
    double confidence = 0.0;     // 0~1
    MatchReason reason = MatchReason::NoMatch;
};

class OverlapDetector {
public:
    virtual ~OverlapDetector() = default;

    virtual MatchResult detect(const stitch::Profile& tail, const stitch::Profile& frame) = 0;
    virtual bool framesMostlySame(const stitch::Profile& previous,
                                  const stitch::Profile& current) = 0;
    virtual bool isTransientOverlay(const stitch::Profile& previous,
                                    const stitch::Profile& current) = 0;
    virtual bool hasOverlayArtifact(const stitch::Profile& tail, const stitch::Profile& frame,
                                    int overlap) = 0;
    virtual bool hasStaticOverlay(const stitch::Profile& previous,
                                  const stitch::Profile& current) = 0;
    virtual bool hasReliableTexture(const stitch::Profile& frame) = 0;
};

// 当前纯 Qt/C++ 启发式实现；未来特征匹配实现可作为另一个 detector 注入。
class HeuristicDetector final : public OverlapDetector {
public:
    MatchResult detect(const stitch::Profile& tail, const stitch::Profile& frame) override;
    bool framesMostlySame(const stitch::Profile& previous,
                          const stitch::Profile& current) override;
    bool isTransientOverlay(const stitch::Profile& previous,
                            const stitch::Profile& current) override;
    bool hasOverlayArtifact(const stitch::Profile& tail, const stitch::Profile& frame,
                            int overlap) override;
    bool hasStaticOverlay(const stitch::Profile& previous,
                          const stitch::Profile& current) override;
    bool hasReliableTexture(const stitch::Profile& frame) override;
};
