#pragma once
#include <QQuickPaintedItem>
#include <QQuickImageProvider>
#include <QCache>
#include <QTemporaryDir>
#include "editor.h"
class PageItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(Editor* editor READ editor WRITE setEditor NOTIFY editorChanged)
    Q_PROPERTY(QVariantMap previewFrame READ previewFrame WRITE setPreviewFrame NOTIFY previewFrameChanged)
    Q_PROPERTY(int pageIndex READ pageIndex WRITE setPageIndex NOTIFY pageIndexChanged)
public:
    explicit PageItem(QQuickItem *parent=nullptr):QQuickPaintedItem(parent) { setAntialiasing(true); setMipmap(true); setOpaquePainting(true); }
    Editor *editor() const { return m_editor; }
    void setEditor(Editor *editor);
    void paint(QPainter *p) override;
    int pageIndex() const { return m_pageIndex; }
    void setPageIndex(int index) { if(m_pageIndex==index) return; m_pageIndex=index; emit pageIndexChanged(); update(); }
    QVariantMap previewFrame() const { return m_preview; }
    void setPreviewFrame(const QVariantMap &frame) { m_preview=frame; emit previewFrameChanged(); update(); }
signals:
    void editorChanged();
    void previewFrameChanged();
    void pageIndexChanged();
protected:
    void geometryChange(const QRectF &now,const QRectF &before) override;
private:
    Editor *m_editor=nullptr;
    QVariantMap m_preview;
    int m_pageIndex=-1;
};

class BookImageProvider : public QQuickImageProvider {
public:
    explicit BookImageProvider(Editor *editor):QQuickImageProvider(Image),m_editor(editor),m_cache(12000) {}
    QImage requestImage(const QString &id,QSize *size,const QSize &requestedSize) override;
private:
    Editor *m_editor;
    QCache<QString,QImage> m_cache;
    QTemporaryDir m_templateAssets;
};
