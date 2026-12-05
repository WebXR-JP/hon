#include "document.h"
#include <QFontDatabase>
#include <QRegularExpression>
#include <QTextBlock>
#include <QAbstractTextDocumentLayout>
#include <QTextCursor>

namespace Hon {
QString codeFont() {
    const auto families=QFontDatabase::families();
    for(const auto &name:QStringList{"JetBrains Mono","Cascadia Code","Consolas","Noto Sans Mono CJK JP","DejaVu Sans Mono","Menlo"})
        if(families.contains(name)) return name;
    return QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
}
namespace {
constexpr double filenameHeight=9;
constexpr double gutterWidth=10;
QJsonObject contentFrame(QJsonObject f) {
    const double padding=f["padding"].toDouble(4);
    f["width"]=f["width"].toDouble()-2*padding-(f["lineNumbers"].toBool(true)?gutterWidth:0);
    f["height"]=f["height"].toDouble()-2*padding-(!f["filename"].toString().isEmpty()?filenameHeight:0);
    f["padding"]=0;
    auto family=f.value("fontFamily").toString();
    if(family.isEmpty() || family=="@mono" || !QFontDatabase::families().contains(family)) family=codeFont();
    f["fontFamily"]=family;
    f["writingMode"]="horizontal-tb"; f["align"]="left";
    f.remove("floatImage"); return f;
}
void highlight(QTextDocument *d,const QString &language,const QColor &base) {
    if(language=="plain") return;
    const bool dark=base.lightnessF()>.6;
    const QString keyword=dark?"#a9c1ff":"#2457bf", string=dark?"#c8e89c":"#397145", number=dark?"#ffd095":"#985321", comment=dark?"#a7b4ca":"#65758b";
    const QString text=d->toPlainText();
    auto mark=[&](const QString &pattern,const QString &color) {
        QRegularExpression expression(pattern);
        auto matches=expression.globalMatch(text);
        while(matches.hasNext()) { const auto match=matches.next(); QTextCursor cursor(d);
            cursor.setPosition(match.capturedStart()); cursor.setPosition(match.capturedEnd(),QTextCursor::KeepAnchor);
            QTextCharFormat style; style.setForeground(QColor(color)); cursor.mergeCharFormat(style);
        }
    };
    if(language=="diff") {
        mark("(?m)^\\+[^\\n]*",dark?"#bce5a5":"#28753f"); mark("(?m)^-[^\\n]*",dark?"#ffb7b7":"#a9383d");
        mark("(?m)^@@[^\\n]*",keyword); return;
    }
    if(language=="shell") { mark("(?m)^(?:\\$|>) [^\\n]*",keyword); mark("(?m)^#[^\\n]*",comment); return; }
    mark("\\b(?:const|let|var|function|return|if|else|for|while|class|new|import|export|from|async|await|true|false|null|None|True|False|def|with|try|except|fn|pub|use|struct|impl|match|int|double|void|auto|bool|namespace|include)\\b",keyword);
    mark("\\b[0-9]+(?:\\.[0-9]+)?\\b",number);
    mark("\"(?:\\\\.|[^\"\\\\])*\"|'(?:\\\\.|[^'\\\\])*'|`(?:\\\\.|[^`\\\\])*`",string);
    if(language=="python") mark("(?m)#[^\\n]*",comment);
    else { mark("(?m)//[^\\n]*",comment); mark("/\\*[\\s\\S]*?\\*/",comment); }
}
std::unique_ptr<QTextDocument> codeDocument(const QJsonObject &frame,const QString &root) {
    auto doc=textDocument(contentFrame(frame),root);
    auto option=doc->defaultTextOption();
    option.setWrapMode(frame["wrap"].toBool(true)?QTextOption::WrapAnywhere:QTextOption::NoWrap);
    option.setTabStopDistance(frame["fontSize"].toDouble(9.5)*4*2.4);
    doc->setDefaultTextOption(option);
    highlight(doc.get(),frame["language"].toString("plain"),QColor(frame["color"].toString("#142239")));
    doc->documentLayout()->documentSize(); return doc;
}
}
bool codeOverflows(const QJsonObject &frame,const QString &root) {
    const auto f=contentFrame(frame); auto d=codeDocument(frame,root);
    return f["width"].toDouble()<=0 || f["height"].toDouble()<=0 ||
        d->size().height()>f["height"].toDouble()*mm*4+.5 ||
        (!frame["wrap"].toBool(true) && d->idealWidth()>f["width"].toDouble()*mm*4+.5);
}
void paintCode(QPainter *p,const QRectF &rect,const QJsonObject &frame,const QString &root) {
    auto d=codeDocument(frame,root); const double padding=frame["padding"].toDouble(4)*mm;
    const bool numbers=frame["lineNumbers"].toBool(true); const auto filename=frame["filename"].toString();
    p->save(); p->translate(rect.topLeft()+QPointF(padding,padding));
    if(!filename.isEmpty()) {
        QFont font(defaultFont()); font.setPointSizeF(8); p->setFont(font);
        p->setPen(QColor(frame["color"].toString("#142239")));
        p->drawText(QRectF(0,0,rect.width()-2*padding,filenameHeight*mm),Qt::AlignLeft|Qt::AlignTop,filename);
        p->translate(0,filenameHeight*mm);
    }
    if(numbers) p->translate(gutterWidth*mm,0);
    p->scale(.25,.25);
    if(numbers) {
        QFont font(codeFont()); font.setPixelSize(qRound(frame["fontSize"].toDouble(9.5)*4)); p->setFont(font);
        p->setPen(QColor(frame["color"].toString("#142239")).lightnessF()>.6?QColor("#a7b4ca"):QColor("#65758b"));
        int n=1; for(auto block=d->begin();block.isValid();block=block.next(),++n) {
            const auto r=d->documentLayout()->blockBoundingRect(block);
            p->drawText(QRectF(-gutterWidth*mm*4,r.top(),gutterWidth*mm*4-10,r.height()),Qt::AlignRight|Qt::AlignTop,QString::number(n));
        }
    }
    d->drawContents(p,QRectF(0,0,contentFrame(frame)["width"].toDouble()*mm*4,contentFrame(frame)["height"].toDouble()*mm*4));
    p->restore();
}
}
