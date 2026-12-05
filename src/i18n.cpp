#include "i18n.h"
#include <QDir>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QMutex>

namespace Hon {
namespace {
const QString fallbackLanguage = QStringLiteral("ja");

struct Catalog {
    QHash<QString, QString> text;
    QHash<QString, QStringList> lists;
};

struct State {
    QMutex mutex;
    bool loaded = false;
    QString language;
    Catalog active, fallback;
};

State &state() { static State s; return s; }

void flatten(const QJsonObject &object, const QString &prefix, Catalog *out) {
    for (auto it = object.begin(); it != object.end(); ++it) {
        const auto key = prefix.isEmpty() ? it.key() : prefix + '.' + it.key();
        if (it->isObject()) flatten(it->toObject(), key, out);
        else if (it->isArray()) {
            QStringList values;
            for (const auto &value : it->toArray()) values.append(value.toString());
            out->lists.insert(key, values);
        } else if (it->isString()) out->text.insert(key, it->toString());
    }
}

// A file in HON_I18N_PATH replaces the embedded one, so text can be edited
// and checked without rebuilding.
QString catalogPath(const QString &name) {
    const auto external = qEnvironmentVariable("HON_I18N_PATH");
    if (!external.isEmpty()) {
        const auto path = QDir(external).filePath(name + ".json");
        if (QFile::exists(path)) return path;
    }
    return QStringLiteral(":/i18n/%1.json").arg(name);
}

Catalog readCatalog(const QString &name) {
    Catalog catalog;
    QFile file(catalogPath(name));
    if (!file.open(QIODevice::ReadOnly)) return catalog;
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError) {
        qWarning("hon: %s: %s", qPrintable(file.fileName()), qPrintable(error.errorString()));
        return catalog;
    }
    flatten(document.object().value("strings").toObject(), {}, &catalog);
    return catalog;
}

QString pickLanguage(const QString &requested) {
    const auto available = languages();
    for (auto name : {requested, qEnvironmentVariable("HON_LANG"), QLocale::system().name()}) {
        name = name.section('_', 0, 0).section('-', 0, 0).toLower();
        if (!name.isEmpty() && available.contains(name)) return name;
    }
    return fallbackLanguage;
}

void load(State &s, const QString &requested) {
    s.language = pickLanguage(requested);
    s.fallback = readCatalog(fallbackLanguage);
    s.active = s.language == fallbackLanguage ? s.fallback : readCatalog(s.language);
    s.loaded = true;
}
}

QStringList languages() {
    QStringList names;
    QStringList directories{QStringLiteral(":/i18n")};
    const auto external = qEnvironmentVariable("HON_I18N_PATH");
    if (!external.isEmpty()) directories.append(external);
    for (const auto &directory : directories)
        for (const auto &file : QDir(directory).entryList({"*.json"}, QDir::Files, QDir::Name)) {
            const auto name = file.chopped(5);
            if (!names.contains(name)) names.append(name);
        }
    return names;
}

void setLanguage(const QString &name) {
    auto &s = state();
    QMutexLocker lock(&s.mutex);
    load(s, name);
}

void reloadMessages() {
    auto &s = state();
    QMutexLocker lock(&s.mutex);
    load(s, s.language);
}

QString language() {
    auto &s = state();
    QMutexLocker lock(&s.mutex);
    if (!s.loaded) load(s, {});
    return s.language;
}

QString msg(const QString &key) {
    auto &s = state();
    QMutexLocker lock(&s.mutex);
    if (!s.loaded) load(s, {});
    auto it = s.active.text.constFind(key);
    if (it != s.active.text.constEnd()) return *it;
    it = s.fallback.text.constFind(key);
    if (it != s.fallback.text.constEnd()) return *it;
    qWarning("hon: missing text \"%s\"", qPrintable(key));
    return key;
}

QString msg(const char *key) { return msg(QString::fromLatin1(key)); }

QStringList msgList(const QString &key) {
    auto &s = state();
    QMutexLocker lock(&s.mutex);
    if (!s.loaded) load(s, {});
    auto it = s.active.lists.constFind(key);
    if (it != s.active.lists.constEnd()) return *it;
    it = s.fallback.lists.constFind(key);
    if (it != s.fallback.lists.constEnd()) return *it;
    qWarning("hon: missing text list \"%s\"", qPrintable(key));
    return {};
}

QStringList missingMessages(const QString &name) {
    const auto reference = readCatalog(fallbackLanguage), other = readCatalog(name);
    QStringList missing;
    for (auto it = reference.text.begin(); it != reference.text.end(); ++it)
        if (!other.text.contains(it.key())) missing.append(it.key());
    for (auto it = reference.lists.begin(); it != reference.lists.end(); ++it)
        if (!other.lists.contains(it.key()) || other.lists[it.key()].size() != it->size()) missing.append(it.key());
    missing.sort();
    return missing;
}
}

QString I18n::t(const QString &key, const QVariant &a, const QVariant &b, const QVariant &c,
                const QVariant &d, const QVariant &e) const {
    auto text = Hon::msg(key);
    // Replace every marker in one pass, so an argument containing "%2" stays as typed.
    QStringList values;
    for (const auto *value : {&a, &b, &c, &d, &e})
        if (value->isValid()) values.append(value->toString());
    switch (values.size()) {
    case 0: return text;
    case 1: return text.arg(values[0]);
    case 2: return text.arg(values[0], values[1]);
    case 3: return text.arg(values[0], values[1], values[2]);
    case 4: return text.arg(values[0], values[1], values[2], values[3]);
    default: return text.arg(values[0], values[1], values[2], values[3], values[4]);
    }
}
