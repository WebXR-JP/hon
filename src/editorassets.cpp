#include "i18n.h"
#include "editorassets.h"
#include "document.h"

#include <QJsonArray>
#include <QSet>

namespace {
bool copyReference(QJsonObject *object, const char *key, const QString &sourceRoot,
                   const QString &destinationRoot, QString *error) {
    const auto relative = Hon::importImage(Hon::assetPath(sourceRoot, (*object)[key].toString()),
                                           destinationRoot, error);
    if (relative.isEmpty()) return false;
    (*object)[key] = relative;
    return true;
}

bool copyFrames(QJsonArray *frames, const QString &sourceRoot,
                const QString &destinationRoot, QString *error) {
    for (int i = 0; i < frames->size(); ++i) {
        auto frame = (*frames)[i].toObject();
        for (const auto key : {"source", "floatImage"}) {
            if (frame.contains(key) && !copyReference(&frame, key, sourceRoot, destinationRoot, error))
                return false;
        }
        (*frames)[i] = frame;
    }
    return true;
}
}

bool EditorAssets::copyForSaveAs(QJsonObject *document, const QString &sourceRoot,
                                 const QString &destinationRoot, QString *error) {
    auto copy = *document;
    auto pages = copy["pages"].toArray();
    for (int i = 0; i < pages.size(); ++i) {
        auto page = pages[i].toObject();
        auto frames = page["frames"].toArray();
        if (!copyFrames(&frames, sourceRoot, destinationRoot, error)) return false;
        page["frames"] = frames;
        pages[i] = page;
    }
    copy["pages"] = pages;
    for (const auto region : {"header", "footer"}) {
        if (!copy.contains(region)) continue;
        auto frames = copy[region].toArray();
        if (!copyFrames(&frames, sourceRoot, destinationRoot, error)) return false;
        copy[region] = frames;
    }
    if (copy.contains("assets")) {
        auto gallery = copy["assets"].toArray();
        for (int i = 0; i < gallery.size(); ++i) {
            auto asset = gallery[i].toObject();
            if (!copyReference(&asset, "source", sourceRoot, destinationRoot, error)) return false;
            gallery[i] = asset;
        }
        copy["assets"] = gallery;
    }
    *document = copy;
    return true;
}

bool EditorAssets::installBlockImages(QJsonArray *frames, const QString &root,
                                      QJsonArray *gallery, QString *error) {
    // The template installer resolves both bundled and external library assets,
    // validates their contents, copies them into assets/, and rewrites the refs.
    QJsonObject doc{{"pages", QJsonArray{QJsonObject{{"frames", *frames}}}}};
    if (!Hon::installTemplateAssets(&doc, root, error)) return false;
    auto installed = doc.value("pages").toArray().first().toObject().value("frames").toArray();
    for (const auto &value : installed) {
        const auto frame = value.toObject();
        for (const auto key : {"source", "floatImage"}) {
            if (!frame.contains(key)) continue;
            if (Hon::assetPath(root, frame.value(key).toString()).isEmpty()) {
                if (error) *error = Hon::msg("assets.blockImageUnreadable").arg(frame.value(key).toString());
                return false;
            }
        }
    }
    auto updated = *gallery;
    QSet<QString> known;
    for (const auto &value : updated) known.insert(value.toObject().value("source").toString());
    for (const auto &value : doc.value("assets").toArray()) {
        const auto source = value.toObject().value("source").toString();
        if (!known.contains(source)) {
            if (updated.size() >= 2000) {
                if (error) *error = Hon::msg("assets.limit");
                return false;
            }
            updated.append(value);
            known.insert(source);
        }
    }
    *frames = installed;
    *gallery = updated;
    return true;
}
