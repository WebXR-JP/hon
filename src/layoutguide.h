#pragma once

#include <QJsonArray>
#include <QVariantMap>

namespace LayoutGuide {

// Compute a drag preview in millimetres. Missing guideX/guideY means that
// axis did not snap to a guide. The caller supplies the current scope's frames.
QVariantMap position(const QJsonArray &frames, int index, double x, double y,
                     double toleranceX, double toleranceY, bool grid);

}
