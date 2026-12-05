#include "i18n.h"
#include "document.h"
#include <QTextBlock>
#include <QTextLayout>
#include <QAbstractTextDocumentLayout>
#include <QJsonArray>
#include <QPdfWriter>
#include <QPainterPath>
#include <QSaveFile>
#include <QTextBlockFormat>
#include <QTextCursor>
#include <QTextImageFormat>
#include <QGlyphRun>
#include <cmath>

namespace Hon {
QJsonObject designedTemplate(const QString &name);
void paintVerticalText(QPainter *p,const QJsonObject &frame);
static bool fail(QString *error, const QString &message) { if (error) *error = message; return false; }
static QJsonObject text(const QString &id, double x, double y, double w, double h, const QString &s, double size = 11) {
    return {{"id",id},{"type","text"},{"x",x},{"y",y},{"width",w},{"height",h},{"text",s},
            {"fontFamily",defaultFont()},{"fontSize",size},{"lineHeight",1.65},{"color","#263138"}};
}
QJsonObject makeTemplate(const QString &name) {
    if(hasLibraryTemplate(name)) return makeLibraryTemplate(name);
    if (QStringList{"book-tech","cover-tech","toc-tech","chapter-tech","body-tech"}.contains(name)) return makeTechnicalTemplate(name);
    if (!QStringList{"cover","cover-center","guide","blank","chapter","toc","closing"}.contains(name)) return designedTemplate(name);
    QJsonArray frames;
    if (name == "cover") {
        auto title = text("title",22,65,166,66,QStringLiteral("はじめての\nXRift Studio"),32);
        title["bold"] = true;
        frames.append(text("label",22,30,166,12,QStringLiteral("ワールド制作ノート"),12));
        frames.append(title);
        frames.append(text("subtitle",22,148,166,40,QStringLiteral("自分の世界を作って、みんなで共有しよう。"),15));
        frames.append(text("author",22,250,166,14,QStringLiteral("著者名"),11));
    } else if (name == "cover-center") {
        auto title = text("title",22,70,166,80,QStringLiteral("はじめての\nXRift Studio"),36);
        title["bold"] = true; title["align"] = "center";
        auto label = text("label",22,48,166,12,QStringLiteral("ワールド制作ノート"),12);
        label["align"] = "center";
        auto subtitle = text("subtitle",22,160,166,40,QStringLiteral("自分の世界を作って、みんなで共有しよう。"),15);
        subtitle["align"] = "center";
        auto author = text("author",22,250,166,14,QStringLiteral("著者名"),11);
        author["align"] = "center";
        frames.append(label); frames.append(title); frames.append(subtitle); frames.append(author);
    } else if (name == "guide") {
        auto title = text("title",20,20,170,24,QStringLiteral("01　最初のワールドを作る"),22);
        title["bold"] = true;
        frames.append(title);
        frames.append(text("body",20,55,103,200,QStringLiteral("ここから本文を書き始めます。\n\n画面の右側で文章を編集し、紙面の枠をドラッグして位置を調整できます。文字の大きさや行間も変更できます。\n\n画像を選び、「回り込み画像」にすると、この文章の中で画像の横に文字が流れます。")));
        auto note = text("note",135,55,55,110,QStringLiteral("制作メモ\n\nスクリーンショットや補足を置ける余白です。"),10);
        note["color"] = "#627468";
        frames.append(note);
    } else if (name == "chapter") {
        auto no = text("chap-no",22,40,166,12,QStringLiteral("第1章"),12);
        no["color"] = "#627468";
        frames.append(no);
        auto title = text("chap-title",22,58,166,64,QStringLiteral("章のタイトル\n二行まで入ります"),30);
        title["bold"] = true; title["lineHeight"] = 1.4;
        frames.append(title);
        frames.append(text("chap-lead",22,130,166,44,QStringLiteral("この章の読みどころを二三行で書きます。何ができるようになるのか、最初に伝えます。"),12));
        auto points = text("chap-points",22,182,166,60,QStringLiteral("この章で扱うこと\n・はじめの一歩\n・つまずきやすい点\n・仕上げの確認"),11);
        points["background"] = "#eef3f6";
        frames.append(points);
    } else if (name == "toc") {
        auto title = text("toc-title",20,20,170,14,QStringLiteral("目次"),20);
        title["bold"] = true;
        frames.append(title);
        const QStringList rows{QStringLiteral("01　はじめに"),QStringLiteral("02　準備する"),QStringLiteral("03　作ってみる"),QStringLiteral("04　仕上げと共有"),QStringLiteral("05　困ったときは"),QStringLiteral("あとがき")};
        for(int i=0;i<rows.size();++i)
            frames.append(text(QString("toc-%1").arg(i+1),20,44+i*22,170,14,rows[i],11));
    } else if (name == "closing") {
        auto title = text("end-title",20,20,170,14,QStringLiteral("おわりに"),20);
        title["bold"] = true;
        frames.append(title);
        frames.append(text("end-body",20,42,170,150,QStringLiteral("本を読み終えた人への言葉を書きます。\n\n次の一歩や、問い合わせ先を添えると親切です。"),11));
        auto sign = text("end-sign",20,200,170,30,QStringLiteral("著者名\n20XX年X月X日"),11);
        sign["align"] = "right";
        frames.append(sign);
    }
    return {{"version",2},{"title",Hon::msg("content.newBookTitle")},{"pageSize","A4"},
            {"pages",QJsonArray{QJsonObject{{"id","page-1"},{"frames",frames}}}}};
}
QStringList templateNames() {
    QStringList names;
    for (const auto &entry : templateCatalog()) names.append(entry.toMap()["id"].toString());
    return names;
}
class LocalTextDocument : public QTextDocument {
public:
    QString root;
    explicit LocalTextDocument(QString dir): root(std::move(dir)) {}
protected:
    QVariant loadResource(int type,const QUrl &url) override {
        if(type!=QTextDocument::ImageResource || !url.scheme().isEmpty()) return {};
        QString path=assetPath(root,url.toString()); return path.isEmpty()?QVariant{}:QVariant(QImage(path));
    }
};
std::unique_ptr<QTextDocument> textDocument(const QJsonObject &f,const QString &root) {
    auto d=std::make_unique<LocalTextDocument>(root);
    d->setDocumentMargin(0);
    // Design metrics and a 72 dpi layout device keep physical layout independent of screen DPI.
    QFont font(f["fontFamily"].toString(defaultFont()));
    font.setPixelSize(qRound(f["fontSize"].toDouble(11)*4));
    // Layout uses four units per PDF point, retaining quarter-point font sizes.
    font.setBold(f["bold"].toBool()); font.setItalic(f["italic"].toBool());
    font.setHintingPreference(QFont::PreferNoHinting);
    font.setStyleStrategy(QFont::PreferAntialias);
    d->setDefaultFont(font);
    QTextOption opt; opt.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere); opt.setUseDesignMetrics(true); d->setDefaultTextOption(opt);
    d->setTextWidth((f["width"].toDouble()-2*f["padding"].toDouble())*mm*4);
    QTextCursor c(d.get()); QTextBlockFormat bf;
    // Express leading in em, rather than multiplying the font's often oversized CJK metric box.
    bf.setLineHeight(f["fontSize"].toDouble(11)*4*f["lineHeight"].toDouble(1.65),QTextBlockFormat::FixedHeight);
    auto align=f["align"].toString();
    bf.setAlignment(align=="center"?Qt::AlignHCenter:align=="right"?Qt::AlignRight:align=="justify"?Qt::AlignJustify:Qt::AlignLeft);
    c.setBlockFormat(bf);
    QTextCharFormat cf; cf.setForeground(QColor(f["color"].toString("#263138")));
    cf.setFontUnderline(f["underline"].toBool()); cf.setFontStrikeOut(f["strikeOut"].toBool());
    if(f.contains("highlight")) cf.setBackground(QColor(f["highlight"].toString()));
    c.setCharFormat(cf);
    if(f.contains("floatImage")) {
        QImage image(assetPath(root,f["floatImage"].toString()));
        if(!image.isNull()) {
            QTextImageFormat im; im.setName(f["floatImage"].toString());
            double width=f["floatWidth"].toDouble(30)*mm*4;
            im.setWidth(width); im.setHeight(width*image.height()/image.width());
            c.insertImage(im,f["floatSide"].toString()=="left"?QTextFrameFormat::FloatLeft:QTextFrameFormat::FloatRight);
        }
    }
    const int textStart=c.position();
    c.insertText(f["text"].toString());
    for(auto sv:f["spans"].toArray()) {
        auto span=sv.toObject(); QTextCursor range(d.get());
        range.setPosition(textStart+span["start"].toInt());
        range.setPosition(textStart+span["start"].toInt()+span["length"].toInt(),QTextCursor::KeepAnchor);
        QTextCharFormat style;
        if(span.contains("bold")) style.setFontWeight(span["bold"].toBool()?QFont::Bold:QFont::Normal);
        if(span.contains("italic")) style.setFontItalic(span["italic"].toBool());
        if(span.contains("underline")) style.setFontUnderline(span["underline"].toBool());
        if(span.contains("strikeOut")) style.setFontStrikeOut(span["strikeOut"].toBool());
        if(span.contains("color")) style.setForeground(QColor(span["color"].toString()));
        if(span.contains("highlight")) style.setBackground(QColor(span["highlight"].toString()));
        range.mergeCharFormat(style);
    }
    // Retain shaped glyphs for the same bounds check used by preview and export.
    for(auto block=d->begin();block.isValid();block=block.next()) block.layout()->setCacheEnabled(true);
    d->documentLayout()->documentSize();
    // Font side bearings can put visible ink left of the paragraph's origin.
    // Reserve the measured overhang (including styled/fallback glyphs), so
    // display faces and FreeType's A/Y remain inside the same strict clip.
    QList<QPair<int,qreal>> insets;
    for(auto block=d->begin();block.isValid();block=block.next()) {
        qreal left=0;
        const auto offset=d->documentLayout()->blockBoundingRect(block).topLeft();
        for(const auto &run:block.layout()->glyphRuns(0,block.length()-1,QTextLayout::RetrieveGlyphIndexes | QTextLayout::RetrieveGlyphPositions)) {
            const auto glyphs=run.glyphIndexes(); const auto positions=run.positions();
            for(int i=0;i<glyphs.size();++i) {
                auto bounds=run.rawFont().boundingRect(glyphs[i]);
                if(bounds.isEmpty()) bounds=run.rawFont().pathForGlyph(glyphs[i]).boundingRect();
                if(!bounds.isEmpty()) left=std::min(left,bounds.left()+offset.x()+positions[i].x());
            }
        }
        if(left<0) insets.append({block.position(),std::ceil(-left)});
    }
    for(const auto &inset:insets) {
        QTextCursor cursor(d.get()); cursor.setPosition(inset.first);
        auto format=cursor.blockFormat(); format.setLeftMargin(format.leftMargin()+inset.second);
        cursor.setBlockFormat(format);
    }
    if(!insets.isEmpty()) d->documentLayout()->documentSize();
    return d;
}
QStringList warnings(const QJsonObject &doc,const QString &root) {
    QStringList result;
    int page=0;
    for(auto pv:doc["pages"].toArray()) {
        ++page;
        auto frames=pv.toObject()["frames"].toArray();
        if(page>=doc["masterStartPage"].toInt(1)) for(auto region:{"header","footer"}) for(auto f:doc[region].toArray()) frames.append(f);
        for(auto fv:frames) {
            auto f=fv.toObject(); QString label=f["type"]=="text"?f["text"].toString().section('\n',0,0).left(18):Hon::msg("common.image");
            if(label.isEmpty()) label=Hon::msg("common.text");
            QString prefix=Hon::msg("warnings.prefix").arg(page).arg(label);
            if(f["type"]=="text") {
                const auto metrics=textMetrics(resolvedFrame(f,doc,page-1),root);
                if(metrics.contains("glyphsAvailable") && !metrics["glyphsAvailable"].toBool()) result.append(prefix+Hon::msg("warnings.noOutline"));
                else if(metrics["overflow"].toBool()) result.append(prefix+Hon::msg("warnings.textOverflow"));
            }
            if(f["type"]=="code" && codeOverflows(f,root)) result.append(prefix+Hon::msg("warnings.codeOverflow"));
            for(auto key:{"source","floatImage"}) if(f.contains(key) && QImage(assetPath(root,f[key].toString())).isNull()) result.append(prefix+Hon::msg("warnings.imageUnreadable"));
        }
    }
    return result;
}
void paintPage(QPainter *p,const QJsonObject &doc,int page,const QString &root) {
    p->fillRect(QRectF(0,0,210*mm,297*mm),Qt::white);
    auto pages=doc["pages"].toArray(); if(page<0 || page>=pages.size()) return;
    p->setRenderHint(QPainter::Antialiasing); p->setRenderHint(QPainter::TextAntialiasing); p->setRenderHint(QPainter::SmoothPixmapTransform);
    QJsonArray frames;
    if(page+1>=doc["masterStartPage"].toInt(1)) for(auto region:{"header","footer"}) for(auto f:doc[region].toArray()) frames.append(f);
    for(auto f:pages[page].toObject()["frames"].toArray()) frames.append(f);
    for(auto fv:frames) {
        auto f=resolvedFrame(fv.toObject(),doc,page); QRectF rect(f["x"].toDouble()*mm,f["y"].toDouble()*mm,f["width"].toDouble()*mm,f["height"].toDouble()*mm);
        const double radius=std::min(f["borderRadius"].toDouble()*mm,std::min(rect.width(),rect.height())/2);
        p->save(); p->setClipRect(rect); p->translate(rect.topLeft());
        if(radius>0) {
            QPainterPath shape; shape.addRoundedRect(QRectF(QPointF(0,0),rect.size()),radius,radius);
            p->setClipPath(shape,Qt::IntersectClip);
        }
        if(f.contains("background")) p->fillRect(QRectF(QPointF(0,0),rect.size()),QColor(f["background"].toString()));
        if(f["type"]=="text") {
            const double padding=f["padding"].toDouble()*mm;
            p->translate(padding,padding); p->scale(0.25,0.25);
            if(f["writingMode"]=="vertical-rl") paintVerticalText(p,f);
            else { auto d=textDocument(f,root); d->drawContents(p,QRectF(0,0,(rect.width()-2*padding)*4,(rect.height()-2*padding)*4)); }
        } else if(f["type"]=="code") {
            paintCode(p,QRectF(QPointF(0,0),rect.size()),f,root);
        } else if(f["type"]=="vector") {
            paintVectorAsset(p,QRectF(QPointF(0,0),rect.size()),f["asset"].toString(),QColor(f["color"].toString("#2457e6")));
        } else if(f["type"]=="illustration") {
            paintIllustration(p,QRectF(QPointF(0,0),rect.size()),f["illustration"].toString(),QColor(f["color"].toString("#8b78bd")));
        } else {
            QImage im(assetPath(root,f["source"].toString()));
            if(!im.isNull()) {
                QSizeF size=im.size();
                if(f["fit"].toString("contain")=="cover") size.scale(rect.size(),Qt::KeepAspectRatioByExpanding);
                else size.scale(rect.size(),Qt::KeepAspectRatio);
                p->drawImage(QRectF(QPointF((rect.width()-size.width())/2,(rect.height()-size.height())/2),size),im);
            }
        }
        p->restore();
        const double border=f["borderWidth"].toDouble()*mm;
        if (border>0) {
            p->save(); p->setPen(QPen(QColor(f["borderColor"].toString("#142239")),border)); p->setBrush(Qt::NoBrush);
            const auto outline=rect.adjusted(border/2,border/2,-border/2,-border/2);
            if(radius>0) p->drawRoundedRect(outline,std::max(0.0,radius-border/2),std::max(0.0,radius-border/2));
            else p->drawRect(outline);
            p->restore();
        }
    }
}
bool exportPdf(const QString &path,const QJsonObject &doc,const QString &root,QString *error) {
    if(!validate(doc,error)) return false;
    auto issues=warnings(doc,root); if(!issues.isEmpty()) return fail(error,issues.join('\n'));
    QSaveFile out(path); if(!out.open(QIODevice::WriteOnly)) return fail(error,out.errorString());
    {
        QPdfWriter pdf(&out); pdf.setResolution(72); pdf.setPageSize(QPageSize(QPageSize::A4)); pdf.setPageMargins(QMarginsF(0,0,0,0)); pdf.setTitle(doc["title"].toString()); pdf.setCreator("hon");
        QPainter p; if(!p.begin(&pdf)) return fail(error,"Could not begin PDF rendering");
        for(int i=0;i<doc["pages"].toArray().size();++i) {
            if(i && !pdf.newPage()) return fail(error,"Could not add PDF page");
            paintPage(&p,doc,i,root);
        }
        if(!p.end()) return fail(error,"Could not finish PDF rendering");
    }
    if(!out.commit()) return fail(error,out.errorString()); return true;
}
bool exportPng(const QString &path,const QJsonObject &doc,int page,const QString &root,int dpi,QString *error) {
    if(!validate(doc,error)) return false;
    if(page<0 || page>=doc["pages"].toArray().size() || dpi<72 || dpi>600) return fail(error,"Invalid page or DPI (72–600)");
    auto issues=warnings(doc,root); if(!issues.isEmpty()) return fail(error,issues.join('\n'));
    QImage image(qRound(210/25.4*dpi),qRound(297/25.4*dpi),QImage::Format_RGB32);
    if(image.isNull()) return fail(error,"Cannot allocate image");
    image.setDotsPerMeterX(qRound(dpi/0.0254)); image.setDotsPerMeterY(qRound(dpi/0.0254));
    QPainter p(&image); p.scale(dpi/72.0,dpi/72.0); paintPage(&p,doc,page,root); p.end();
    QSaveFile out(path); if(!out.open(QIODevice::WriteOnly) || !image.save(&out,"PNG") || !out.commit()) return fail(error,"Cannot save PNG"); return true;
}
}
