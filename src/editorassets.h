#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>

namespace EditorAssets {
// Rebase every image reference when a document is saved in a new directory.
// The document is only replaced after all of its references were imported.
bool copyForSaveAs(QJsonObject *document, const QString &sourceRoot,
                   const QString &destinationRoot, QString *error);

// Install a block's image references into the project and append them to its
// gallery. Both arrays remain unchanged if any reference cannot be installed.
bool installBlockImages(QJsonArray *frames, const QString &root,
                        QJsonArray *gallery, QString *error);
}
