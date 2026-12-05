#include "pageitem.h"
#include "editorassets.h"
#include <QJsonArray>
#include <QtMath>
void PageItem::setEditor(Editor *editor) {
    if(m_editor) disconnect(m_editor,nullptr,this,nullptr);
    m_editor=editor;
    if(editor) connect(editor,&Editor::viewChanged,this,[this]{update();});
    emit editorChanged(); update();
}
void PageItem::geometryChange(const QRectF &now,const QRectF &before) {
    QQuickPaintedItem::geometryChange(now,before);
    // Qt adds devicePixelRatio itself. Supersample logical pixels once, cap memory at high zoom.
    const double factor=std::min(2.0,2400.0/std::max(1.0,now.height()));
    setTextureSize(QSize(qCeil(now.width()*factor),qCeil(now.height()*factor)));
}
void PageItem::paint(QPainter *p) {
    if(!m_editor) return;
    auto doc=m_editor->document();
    const int page=m_pageIndex<0?m_editor->page():m_pageIndex;
    if(page==m_editor->page() && m_editor->scope()!="page") doc["masterStartPage"]=1;
    if(page==m_editor->page() && !m_preview.isEmpty()) {
        auto pages=doc["pages"].toArray(); auto page=pages[m_editor->page()].toObject();
        auto frames=m_editor->scope()=="page"?page["frames"].toArray():doc[m_editor->scope()].toArray();
        const int index=m_preview.value("index",-1).toInt();
        if(index>=0 && index<frames.size()) {
            auto f=frames[index].toObject();
            for(const auto &key:{"x","y","width","height"}) if(m_preview.contains(key)) f[key]=m_preview[key].toDouble();
            frames[index]=f;
            if(m_editor->scope()=="page") { page["frames"]=frames; pages[m_editor->page()]=page; doc["pages"]=pages; }
            else doc[m_editor->scope()]=frames;
        }
    }
    p->scale(width()/(210*Hon::mm),height()/(297*Hon::mm));
    Hon::paintPage(p,doc,page,m_editor->root());
}
QImage BookImageProvider::requestImage(const QString &id,QSize *size,const QSize &requestedSize) {
    const auto path=id.section('?',0,0).split('/');
    const bool illustration=path.value(0)=="illustration";
    const bool asset=path.value(0)=="asset",block=path.value(0)=="block";
    auto blockFrames=block?Hon::makeBlock(path.value(1)):QJsonArray{};
    QSize natural=(illustration||asset)?QSize(240,240):QSize(210,297);
    if(block) {
        double w=5,h=5;
        for(auto v:blockFrames) { const auto f=v.toObject(); w=std::max(w,f["x"].toDouble()+f["width"].toDouble()); h=std::max(h,f["y"].toDouble()+f["height"].toDouble()); }
        natural=QSize(qCeil(w),qCeil(h));
    }
    const QSize requested=requestedSize.isValid()?requestedSize:QSize(240,340);
    QSize output=natural.scaled(requested.boundedTo(QSize(1200,1700)),Qt::KeepAspectRatio);
    const QString key=id+QString("/%1x%2").arg(output.width()).arg(output.height());
    if(auto cached=m_cache.object(key)) { if(size) *size=cached->size(); return *cached; }
    if(block) {
        QJsonArray gallery; QString error;
        if(!EditorAssets::installBlockImages(&blockFrames,m_templateAssets.path(),&gallery,&error))
            qWarning("Cannot load block preview images: %s",qPrintable(error));
    }
    QImage image(output,QImage::Format_ARGB32_Premultiplied); image.fill(illustration?Qt::transparent:Qt::white);
    QPainter painter(&image); painter.setRenderHint(QPainter::Antialiasing);
    if(asset) Hon::paintVectorAsset(&painter,QRectF(QPointF(0,0),output),path.value(1),QColor("#2457bf"));
    else if(block) {
        QJsonObject doc{{"pages",QJsonArray{QJsonObject{{"frames",blockFrames}}}}};
        painter.scale(output.width()/(natural.width()*Hon::mm),output.height()/(natural.height()*Hon::mm));
        Hon::paintPage(&painter,doc,0,m_templateAssets.path());
    }
    else if(illustration) Hon::paintIllustration(&painter,QRectF(QPointF(0,0),output),path.value(1),QColor("#8b78bd"));
    else {
        const bool preview=path.value(0)=="template";
        auto doc=preview?Hon::makeTemplate(path.value(1)):m_editor->document();
        QString error;
        if(preview) Hon::installTemplateAssets(&doc,m_templateAssets.path(),&error);
        const int page=preview?0:path.value(1).toInt();
        painter.scale(output.width()/(210*Hon::mm),output.height()/(297*Hon::mm));
        Hon::paintPage(&painter,doc,page,preview?m_templateAssets.path():m_editor->root());
    }
    painter.end(); if(size) *size=output;
    m_cache.insert(key,new QImage(image),int(image.sizeInBytes()/1024)+1);
    return image;
}
