#include "capture/overlapdetector.h"

MatchResult HeuristicDetector::detect(const stitch::Profile& tail, const stitch::Profile& frame)
{
    const stitch::OverlapResult result = stitch::evaluateOverlap(tail, frame);
    MatchResult match;
    match.overlap = result.overlap;
    match.confidence = result.confidence;
    if (result.overlap < 0)
        match.reason = MatchReason::NoScroll;
    else if (result.overlap > 0)
        match.reason = MatchReason::Overlap;
    return match;
}

bool HeuristicDetector::framesMostlySame(const stitch::Profile& previous,
                                         const stitch::Profile& current)
{
    return stitch::framesMostlySame(previous, current);
}

bool HeuristicDetector::isTransientOverlay(const stitch::Profile& previous,
                                           const stitch::Profile& current)
{
    return stitch::isTransientOverlay(previous, current);
}

bool HeuristicDetector::hasOverlayArtifact(const stitch::Profile& tail,
                                           const stitch::Profile& frame, int overlap)
{
    return stitch::hasOverlayArtifact(tail, frame, overlap);
}

bool HeuristicDetector::hasStaticOverlay(const stitch::Profile& previous,
                                         const stitch::Profile& current)
{
    return stitch::hasStaticOverlay(previous, current);
}

bool HeuristicDetector::hasReliableTexture(const stitch::Profile& frame)
{
    return stitch::hasReliableTexture(frame);
}
