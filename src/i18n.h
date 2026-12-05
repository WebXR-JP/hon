#pragma once
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>

// UI text lives in resources/i18n/<language>.json, never in C++ or QML.
// Keys are dotted paths into the "strings" object, e.g. "editor.saved".
namespace Hon {
// Text for the active language. Falls back to Japanese, then to the key.
QString msg(const char *key);
QString msg(const QString &key);
QStringList msgList(const QString &key);
QString language();
QStringList languages();
// An empty name selects HON_LANG, then the system language, then Japanese.
void setLanguage(const QString &name = {});
// Reads the files again. Used by QML hot reload and by --i18n <directory>.
void reloadMessages();
// Keys that the fallback language defines and `name` does not.
QStringList missingMessages(const QString &name);
}

// QML: i18n.t("main.pageCount", book.page + 1, book.pageCount)
class I18n : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString language READ language CONSTANT)
public:
    using QObject::QObject;
    QString language() const { return Hon::language(); }
    Q_INVOKABLE QString t(const QString &key, const QVariant &a = {}, const QVariant &b = {},
                          const QVariant &c = {}, const QVariant &d = {}, const QVariant &e = {}) const;
    Q_INVOKABLE QStringList list(const QString &key) const { return Hon::msgList(key); }
};
