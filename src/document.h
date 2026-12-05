#pragma once
#include <QJsonObject>
#include <QPainter>
#include <QTextDocument>
#include <memory>

namespace Hon {
constexpr double mm = 72.0 / 25.4;
QStringList templateNames();
QString defaultFont(bool serif = false);
QStringList bundledFonts();
QString codeFont();
QVariantList templateCatalog();
QVariantList libraryTemplateCatalog();
QVariantList blockCatalog();
QVariantList assetCatalog();
QJsonObject makeLibraryTemplate(const QString &name);
bool hasLibraryTemplate(const QString &name);
QJsonArray makeBlock(const QString &name);
QString libraryAssetSource(const QString &relative);
bool hasVectorAsset(const QString &name);
void paintVectorAsset(QPainter *p, const QRectF &rect, const QString &name, const QColor &color);
void paintCode(QPainter *p, const QRectF &rect, const QJsonObject &frame, const QString &root);
bool codeOverflows(const QJsonObject &frame, const QString &root);
QJsonObject makeTemplate(const QString &name);
QJsonObject makeTechnicalTemplate(const QString &name);
bool installTemplateAssets(QJsonObject *doc, const QString &root, QString *error);
bool validate(const QJsonObject &doc, QString *error);
QString revision(const QByteArray &bytes);
bool read(const QString &path, QJsonObject *doc, QString *rev, QString *error);
bool save(const QString &path, const QJsonObject &doc, const QString &expectedRevision, QString *newRevision, QString *error);
QString assetPath(const QString &root, const QString &relative);
QString importImage(const QString &source, const QString &root, QString *error);
std::unique_ptr<QTextDocument> textDocument(const QJsonObject &frame, const QString &root);
bool textOverflows(const QJsonObject &frame, const QString &root);
QJsonObject textMetrics(const QJsonObject &frame, const QString &root);
QJsonObject layoutReport(const QJsonObject &doc, const QString &root);
QJsonObject resolvedFrame(QJsonObject frame, const QJsonObject &doc, int page);
void paintIllustration(QPainter *p, const QRectF &rect, const QString &name, const QColor &accent);
QStringList warnings(const QJsonObject &doc, const QString &root);
void paintPage(QPainter *p, const QJsonObject &doc, int page, const QString &root);
bool exportPdf(const QString &path, const QJsonObject &doc, const QString &root, QString *error);
bool exportPng(const QString &path, const QJsonObject &doc, int page, const QString &root, int dpi, QString *error);
}
