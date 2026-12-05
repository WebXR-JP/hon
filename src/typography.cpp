#include "document.h"
#include <QFontMetricsF>
#include <QJsonArray>
#include <QTextBoundaryFinder>
#include <QTextLayout>
#include <QTextBlock>
#include <QAbstractTextDocumentLayout>
#include <QGlyphRun>
#include <QPainterPath>
#include <algorithm>

namespace Hon {
struct VerticalCell {
    QString text;
    int start=0;
    qreal advance=0;
    bool rotated=false;
    bool compact=false;
    QPointF position;
};
struct VerticalLayout { QList<VerticalCell> cells; bool overflow=false; };
static QFont frameFont(const QJsonObject &f) {
    QFont font(f["fontFamily"].toString(defaultFont()));
    font.setPixelSize(qRound(f["fontSize"].toDouble(11)*4));
    font.setBold(f["bold"].toBool()); font.setItalic(f["italic"].toBool());
    font.setHintingPreference(QFont::PreferNoHinting); font.setStyleStrategy(QFont::PreferAntialias);
    return font;
}
static bool latin(QChar c) { return c.unicode()>=0x21 && c.unicode()<=0x7e && c!=QChar('(') && c!=QChar(')'); }
static bool digits(const QString &s) { for(const auto &c:s) if(c<'0' || c>'9') return false; return !s.isEmpty(); }
static bool forbiddenStart(const QString &s) { return !s.isEmpty() && QStringLiteral("、。，．！？：；)]）］｝〉》」』】〕ぁぃぅぇぉっゃゅょゎァィゥェォッャュョヮー").contains(s[0]); }
static bool forbiddenEnd(const QString &s) { return !s.isEmpty() && QStringLiteral("([（［｛〈《「『【〔").contains(s[0]); }
static VerticalLayout verticalLayout(const QJsonObject &f) {
    const auto text=f["text"].toString();
    const qreal em=frameFont(f).pixelSize(), gap=em*f["lineHeight"].toDouble(1.65);
    const qreal width=(f["width"].toDouble()-2*f["padding"].toDouble())*mm*4;
    const qreal height=(f["height"].toDouble()-2*f["padding"].toDouble())*mm*4;
    QFontMetricsF metrics(frameFont(f));
    QList<VerticalCell> tokens;
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme,text);
    int pos=0;
    while(pos<text.size()) {
        finder.setPosition(pos); int end=finder.toNextBoundary(); if(end<0) end=text.size();
        QString glyph=text.mid(pos,end-pos);
        if(glyph=="\r\n" || glyph=="\r") glyph="\n";
        bool rotate=false, compact=false;
        if(latin(text[pos])) {
            int runEnd=pos;
            while(runEnd<text.size() && latin(text[runEnd])) ++runEnd;
            const auto run=text.mid(pos,runEnd-pos);
            compact=digits(run) && run.size()<=2;
            if(compact) end=runEnd;
            else {
                end=pos+1;
                while(end<runEnd && metrics.horizontalAdvance(text.mid(pos,end-pos+1))<=height) ++end;
                rotate=true;
            }
            glyph=text.mid(pos,end-pos);
        } else if(QStringLiteral("ー―—–…‥〜～（）()［］[]｛｝〈〉《》「」『』【】").contains(glyph)) rotate=true;
        const qreal advance=rotate?std::max(em,metrics.horizontalAdvance(glyph)):em;
        tokens.append({glyph,pos,advance,rotate,compact,{}}); pos=end;
    }
    VerticalLayout result; int column=0; qreal y=0;
    for(int i=0;i<tokens.size();++i) {
        auto cell=tokens[i];
        if(cell.text=="\n") { ++column; y=0; continue; }
        const bool needsFollower=forbiddenEnd(cell.text) || (i+1<tokens.size() && forbiddenStart(tokens[i+1].text));
        const qreal nextAdvance=needsFollower && i+1<tokens.size()?tokens[i+1].advance:0;
        if(y>0 && y+cell.advance+nextAdvance>height+0.01) { ++column; y=0; }
        cell.position=QPointF(width-em-column*gap,y);
        if(cell.position.x()<-0.01 || y+cell.advance>height+0.01) result.overflow=true;
        result.cells.append(cell); y+=cell.advance;
    }
    // Alignment is along each vertical line, never a rotation of the whole page.
    if(f["align"]=="center" || f["align"]=="right") {
        int begin=0;
        while(begin<result.cells.size()) {
            int end=begin+1; const auto x=result.cells[begin].position.x();
            while(end<result.cells.size() && result.cells[end].position.x()==x) ++end;
            const auto last=result.cells[end-1]; const qreal extent=last.position.y()+last.advance;
            const qreal offset=std::max(0.0,height-extent)*(f["align"]=="center"?0.5:1.0);
            for(int j=begin;j<end;++j) result.cells[j].position.ry()+=offset;
            begin=end;
        }
    }
    return result;
}
QJsonObject textMetrics(const QJsonObject &f,const QString &root) {
    const double scale=mm*4;
    const double width=(f["width"].toDouble()-2*f["padding"].toDouble())*scale;
    const double height=(f["height"].toDouble()-2*f["padding"].toDouble())*scale;
    if(f["writingMode"]=="vertical-rl") return {{"overflow",verticalLayout(f).overflow},{"writingMode","vertical-rl"}};
    auto document=textDocument(f,root);
    QRectF ink;
    int lines=0, glyphCount=0;
    for(auto block=document->begin();block.isValid();block=block.next()) {
        auto layout=block.layout(); if(!layout) continue;
        lines+=layout->lineCount();
        const auto offset=document->documentLayout()->blockBoundingRect(block).topLeft();
        for(const auto &run:layout->glyphRuns(0,block.length()-1,QTextLayout::RetrieveGlyphIndexes | QTextLayout::RetrieveGlyphPositions)) {
            const auto glyphs=run.glyphIndexes(); const auto positions=run.positions();
            glyphCount+=glyphs.size();
            for(int i=0;i<glyphs.size();++i) {
                auto bounds=run.rawFont().boundingRect(glyphs[i]);
                if(bounds.isEmpty()) bounds=run.rawFont().pathForGlyph(glyphs[i]).boundingRect();
                if(!bounds.isEmpty()) ink=ink.united(bounds.translated(offset+positions[i]));
            }
        }
    }
    const double requiredHeight=std::max(document->size().height(),ink.bottom());
    const bool glyphsAvailable=f["text"].toString().trimmed().isEmpty() || glyphCount>0;
    const bool overflow=!glyphsAvailable || requiredHeight>height+0.5 || ink.right()>width+0.5 || ink.left()<-0.5 || ink.top()<-0.5;
    return {{"overflow",overflow},{"availableWidthMm",width/scale},{"availableHeightMm",height/scale},
            {"requiredHeightMm",requiredHeight/scale},{"inkLeftMm",ink.left()/scale},{"inkTopMm",ink.top()/scale},
            {"inkRightMm",ink.right()/scale},{"inkBottomMm",ink.bottom()/scale},{"lines",lines},
            {"glyphs",glyphCount},{"glyphsAvailable",glyphsAvailable}};
}
bool textOverflows(const QJsonObject &f,const QString &root) {
    return textMetrics(f,root)["overflow"].toBool();
}
QJsonObject layoutReport(const QJsonObject &doc,const QString &root) {
    QJsonArray measurements;
    const auto pages=doc["pages"].toArray();
    for(int page=0;page<pages.size();++page) {
        auto scan=[&](const QJsonArray &frames,const QString &scope) {
            for(int index=0;index<frames.size();++index) {
                const auto frame=resolvedFrame(frames[index].toObject(),doc,page);
                if(frame["type"]!="text" && frame["type"]!="code") continue;
                auto item=frame["type"]=="text"?textMetrics(frame,root):QJsonObject{{"overflow",codeOverflows(frame,root)}};
                item["page"]=page; item["scope"]=scope; item["frame"]=index; item["id"]=frame["id"];
                item["text"]=frame["text"].toString().left(80); item["fontSizePt"]=frame["fontSize"].toDouble(11);
                measurements.append(item);
            }
        };
        scan(pages[page].toObject()["frames"].toArray(),"page");
        if(page+1>=doc["masterStartPage"].toInt(1)) for(auto scope:{"header","footer"}) scan(doc[scope].toArray(),scope);
    }
    const auto issues=warnings(doc,root);
    return {{"valid",issues.isEmpty()},{"warnings",QJsonArray::fromStringList(issues)},{"frames",measurements}};
}
QJsonObject resolvedFrame(QJsonObject frame,const QJsonObject &doc,int page) {
    if(frame["type"]=="code") return frame;
    auto content=frame["text"].toString();
    if(!content.contains("{page}") && !content.contains("{pages}") && !content.contains("{title}")) return frame;
    content.replace("{page}",QString::number(page+1));
    content.replace("{pages}",QString::number(doc["pages"].toArray().size()));
    content.replace("{title}",doc["title"].toString());
    frame["text"]=content;
    // Template variables change UTF-16 offsets; frame-wide formatting remains applicable.
    frame.remove("spans");
    return frame;
}
void paintVerticalText(QPainter *p,const QJsonObject &f) {
    const QFont font=frameFont(f); const qreal em=font.pixelSize();
    const auto layout=verticalLayout(f);
    for(const auto &cell:layout.cells) {
        if(cell.position.x()<0) continue;
        QTextLayout text(cell.text,font);
        QTextCharFormat base;
        base.setForeground(QColor(f["color"].toString("#302d3b")));
        base.setFontUnderline(f["underline"].toBool()); base.setFontStrikeOut(f["strikeOut"].toBool());
        if(f.contains("highlight")) base.setBackground(QColor(f["highlight"].toString()));
        QList<QTextLayout::FormatRange> formats{{0,int(cell.text.size()),base}};
        for(auto value:f["spans"].toArray()) {
            auto s=value.toObject();
            const int start=std::max(cell.start,s["start"].toInt());
            const int end=std::min(cell.start+int(cell.text.size()),s["start"].toInt()+s["length"].toInt());
            if(end<=start) continue;
            auto style=base;
            if(s.contains("bold")) style.setFontWeight(s["bold"].toBool()?QFont::Bold:QFont::Normal);
            if(s.contains("italic")) style.setFontItalic(s["italic"].toBool());
            if(s.contains("underline")) style.setFontUnderline(s["underline"].toBool());
            if(s.contains("strikeOut")) style.setFontStrikeOut(s["strikeOut"].toBool());
            if(s.contains("color")) style.setForeground(QColor(s["color"].toString()));
            if(s.contains("highlight")) style.setBackground(QColor(s["highlight"].toString()));
            formats.append({start-cell.start,end-start,style});
        }
        text.setFormats(formats); text.beginLayout(); auto line=text.createLine(); line.setLineWidth(100000); text.endLayout();
        p->save(); p->translate(cell.position);
        if(cell.rotated) {
            p->translate(em,0); p->rotate(90);
            text.draw(p,QPointF((cell.advance-line.naturalTextWidth())/2,(em-line.height())/2));
        } else {
            const qreal factor=cell.compact?std::min(1.0,em/line.naturalTextWidth()):1.0;
            p->scale(factor,1);
            const bool punctuation=cell.text==QStringLiteral("、") || cell.text==QStringLiteral("。");
            text.draw(p,QPointF((em/factor-line.naturalTextWidth())/2+(punctuation?em*0.35:0),(em-line.height())/2-(punctuation?em*0.3:0)));
        }
        p->restore();
    }
}
}
