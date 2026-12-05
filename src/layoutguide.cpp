#include "layoutguide.h"

#include <QJsonObject>
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace {
struct AxisResult {
    double position;
    double guide;
    bool snapped;
};

bool geometry(const QJsonObject &frame, double *x, double *y, double *width, double *height) {
    for (const auto key : {"x", "y", "width", "height"})
        if (!frame.value(key).isDouble() || !std::isfinite(frame.value(key).toDouble())) return false;
    *x = frame.value("x").toDouble();
    *y = frame.value("y").toDouble();
    *width = frame.value("width").toDouble();
    *height = frame.value("height").toDouble();
    // Match the document validator's tolerance for existing saved geometry.
    return *width >= 5 && *height >= 5 && *x >= 0 && *y >= 0
        && *x + *width <= 210.001 && *y + *height <= 297.001;
}

AxisResult snapAxis(double value, double size, double pageSize, double tolerance,
                    bool grid, const std::vector<double> &targets) {
    const double limit = std::max(0.0, pageSize - size);
    const double requested = std::clamp(value, 0.0, limit);
    double bestDistance = std::numeric_limits<double>::infinity();
    AxisResult best{0, 0, false};
    for (const double target : targets) {
        for (const double offset : {0.0, size / 2, size}) {
            const double candidate = target - offset;
            if (candidate < 0 || candidate > limit) continue;
            const double distance = std::abs(candidate - requested);
            if (distance <= tolerance && distance < bestDistance) {
                bestDistance = distance;
                best = {candidate, target, true};
            }
        }
    }
    if (best.snapped) return best;
    // Match the ordinary drag path: round first, then clamp to the page edge.
    const double rounded = grid ? std::round(value / 5) * 5 : std::round(value * 10) / 10;
    return {std::clamp(rounded, 0.0, limit), 0, false};
}
}

QVariantMap LayoutGuide::position(const QJsonArray &frames, int index, double x, double y,
                                  double toleranceX, double toleranceY, bool grid) {
    if (index < 0 || index >= frames.size() || !std::isfinite(x) || !std::isfinite(y)
            || !std::isfinite(toleranceX) || !std::isfinite(toleranceY)
            || toleranceX < 0 || toleranceY < 0) return {};
    double oldX, oldY, width, height;
    if (!geometry(frames[index].toObject(), &oldX, &oldY, &width, &height)) return {};

    std::vector<double> xTargets{22, 105, 188}, yTargets{26, 148.5, 271};
    for (int i = 0; i < frames.size(); ++i) {
        if (i == index) continue;
        double otherX, otherY, otherWidth, otherHeight;
        if (!geometry(frames[i].toObject(), &otherX, &otherY, &otherWidth, &otherHeight)) continue;
        xTargets.insert(xTargets.end(), {otherX, otherX + otherWidth / 2, otherX + otherWidth});
        yTargets.insert(yTargets.end(), {otherY, otherY + otherHeight / 2, otherY + otherHeight});
    }
    const auto horizontal = snapAxis(x, width, 210, toleranceX, grid, xTargets);
    const auto vertical = snapAxis(y, height, 297, toleranceY, grid, yTargets);
    QVariantMap result{{"x", horizontal.position}, {"y", vertical.position}};
    if (horizontal.snapped) result.insert("guideX", horizontal.guide);
    if (vertical.snapped) result.insert("guideY", vertical.guide);
    return result;
}
