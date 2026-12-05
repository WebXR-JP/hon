#include "i18n.h"
#include "document.h"
#include <QFontDatabase>
#include <QJsonArray>
#include <QUuid>

namespace Hon {
QString defaultFont(bool serif) {
    bundledFonts();
    const auto families = QFontDatabase::families();
    const QStringList preferred = serif
        ? QStringList{"Noto Serif JP", "Noto Serif CJK JP", "Yu Mincho", "Hiragino Mincho ProN", "MS Mincho"}
        : QStringList{"Noto Sans JP", "Noto Sans CJK JP", "Yu Gothic", "Hiragino Sans", "Meiryo"};
    for (const auto &family : preferred) if (families.contains(family)) return family;
    return QFontDatabase::systemFont(QFontDatabase::GeneralFont).family();
}
QVariantList templateCatalog() {
    // Legacy factories remain available for compatibility, but only installed
    // JSON definitions belong in the editor and MCP template choices.
    return libraryTemplateCatalog();
}
static QString id() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }
static QJsonObject block(double x,double y,double w,double h,const QString &text,double size=11,const QString &color="#302d3b") {
    return {{"id",id()},{"type","text"},{"x",x},{"y",y},{"width",w},{"height",h},{"text",text},{"fontSize",size},
            {"fontFamily",defaultFont()},{"lineHeight",1.8},{"color",color}};
}
static QJsonObject art(double x,double y,double w,double h,const QString &name) {
    return {{"id",id()},{"type","illustration"},{"x",x},{"y",y},{"width",w},{"height",h},{"illustration",name},{"color","#8b78bd"}};
}
static QJsonObject page(const QJsonArray &frames) { return {{"id",id()},{"frames",frames}}; }
QJsonObject designedTemplate(const QString &name) {
    QJsonObject doc{{"version",3},{"title",Hon::msg("content.newBookTitle")},{"pageSize","A4"}};
    if(name=="book-guide" || name=="book-literary") {
        const QStringList sequence=name=="book-guide"
            ? QStringList{"cover-pastel","toc-editorial","chapter-soft","illustrated-guide","colophon"}
            : QStringList{"cover-literary","toc-editorial","body-vertical","colophon"};
        QJsonArray pages;
        for(const auto &item:sequence) pages.append(designedTemplate(item)["pages"].toArray()[0]);
        // Starter books have a real contents page, with page numbers matching the set.
        auto contents=pages[1].toObject(); auto rows=contents["frames"].toArray();
        QJsonArray toc{rows[0],rows[1]};
        for(int i=2;i<pages.size();++i) {
            const auto frames=pages[i].toObject()["frames"].toArray(); QString heading;
            for(auto value:frames) { auto f=value.toObject(); if(f["fontSize"].toDouble()>=18 && !f["text"].toString().isEmpty() && !f["text"].toString().at(0).isDigit()) { heading=f["text"].toString().section('\n',0,0); break; } }
            toc.append(block(22,76+(i-2)*32,140,14,heading,13));
            auto number=block(172,76+(i-2)*32,16,12,QString::number(i+1),11); number["align"]="right"; toc.append(number);
        }
        contents["frames"]=toc; pages[1]=contents;
        doc["pages"]=pages;
        auto header=block(22,10,166,8,"{title}",8,"#45536b"); header["lineHeight"]=1.4;
        auto footer=block(22,279,166,8,"{page}",9,"#45536b"); footer["align"]="center"; footer["lineHeight"]=1.4;
        doc["header"]=QJsonArray{header}; doc["footer"]=QJsonArray{footer};
        doc["masterStartPage"]=2;
        return doc;
    }
    QJsonArray fs;
    if(name=="cover-pastel") {
        auto panel=block(16,18,178,258,"",11); panel["background"]="#f3effb"; fs.append(panel);
        fs.append(block(30,38,150,12,QStringLiteral("わたしの制作ノート"),11,"#65519c"));
        auto title=block(30,65,150,65,QStringLiteral("つくる時間を、\n一冊に。"),32); title["bold"]=true; title["lineHeight"]=1.4; fs.append(title);
        fs.append(block(30,138,140,28,QStringLiteral("試したこと、見つけたこと。\nあなたの言葉で残していこう。"),12));
        fs.append(art(115,188,62,62,"cat"));
        fs.append(block(30,246,78,12,QStringLiteral("著者名"),10));
    } else if(name=="cover-literary") {
        auto title=block(115,42,48,170,QStringLiteral("日々のかけら"),28); title["fontFamily"]=defaultFont(true); title["writingMode"]="vertical-rl"; fs.append(title);
        auto subtitle=block(78,63,20,145,QStringLiteral("小さな発見を、ことばにする。"),12); subtitle["writingMode"]="vertical-rl"; subtitle["fontFamily"]=defaultFont(true); fs.append(subtitle);
        fs.append(art(30,208,42,45,"plant"));
        fs.append(block(125,253,55,12,QStringLiteral("著者名"),11));
    } else if(name=="chapter-soft") {
        auto no=block(22,37,166,42,"01",64,"#9b86c5"); no["lineHeight"]=1; fs.append(no);
        fs.append(block(22,97,166,10,QStringLiteral("第1章"),11,"#65519c"));
        auto title=block(22,120,142,55,QStringLiteral("はじめの一歩"),28); title["bold"]=true; title["lineHeight"]=1.4; fs.append(title);
        fs.append(block(22,190,120,43,QStringLiteral("この章で伝えたいことを書きます。\n読者に向けた短い導入文を添えましょう。"),12));
        fs.append(art(153,226,35,40,"plant"));
    } else if(name=="toc-editorial") {
        auto title=block(22,27,166,18,QStringLiteral("目次"),24); title["lineHeight"]=1.3; fs.append(title);
        fs.append(block(22,47,166,10,QStringLiteral("この本で出会うこと"),10,"#45536b"));
        const QStringList titles{QStringLiteral("はじめに"),QStringLiteral("はじめの一歩"),QStringLiteral("やってみよう"),QStringLiteral("工夫を重ねる"),QStringLiteral("あとがき")};
        for(int i=0;i<titles.size();++i) {
            fs.append(block(22,76+i*32,16,12,QString("%1").arg(i+1,2,10,QChar('0')),11,"#8b78bd"));
            fs.append(block(46,76+i*32,116,14,titles[i],13));
            auto number=block(172,76+i*32,16,12,QString::number(i*4+3),11); number["align"]="right"; fs.append(number);
        }
    } else if(name=="body" || name=="body-vertical") {
        const bool vertical=name=="body-vertical";
        auto heading=block(22,25,166,16,QStringLiteral("日々の小さな発見"),18); heading["lineHeight"]=1.4; fs.append(heading);
        auto body=block(22,54,166,209,QStringLiteral("ここから本文を書き始めます。\n\n朝の光が、机の上に落ちていた。いつもと同じ景色なのに、今日は少し違って見える。\n\n気づいたことを一つずつ、ことばにしていく。余白もまた、この本の一部です。"),11);
        body["fontFamily"]=defaultFont(true); body["lineHeight"]=1.8;
        if(vertical) body["writingMode"]="vertical-rl";
        else body["align"]="justify";
        fs.append(body);
    } else if(name=="illustrated-guide") {
        auto title=block(22,25,166,22,QStringLiteral("まずは、やってみよう"),22); title["bold"]=true; fs.append(title);
        fs.append(block(22,63,166,66,QStringLiteral("ここには手順や説明を書きます。\n\n一つのページで伝えることを絞ると、読みやすくなります。写真やイラストも必要な場所に添えましょう。"),11));
        fs.append(block(22,141,166,44,QStringLiteral("① 準備する\n② 小さく試す\n③ できたものを残す"),12));
        auto note=block(74,215,114,44,QStringLiteral("ねこのひとこと\n\nうまくいったところから、少しずつ。"),10); note["background"]="#f3effb"; note["padding"]=4; fs.append(note);
        fs.append(art(22,215,44,44,"cat"));
    } else if(name=="photo-essay") {
        auto picture=block(22,27,166,130,QStringLiteral("写真をここに配置\n画像ギャラリーからドラッグできます"),12,"#45536b"); picture["background"]="#f2eee9"; picture["padding"]=8; fs.append(picture);
        fs.append(block(22,170,166,20,QStringLiteral("ある日の風景"),20));
        fs.append(block(22,204,166,52,QStringLiteral("写真に添える文章を書きます。\n\n場所や時間、撮ったときに感じたこと。短い言葉で残しておきましょう。"),11));
    } else if(name=="worksheet") {
        fs.append(block(22,26,166,20,QStringLiteral("アイデアを書き留める"),21));
        fs.append(art(22,61,34,38,"rabbit"));
        auto hint=block(66,63,122,35,QStringLiteral("うさぎのヒント\n思いついたことを、自由に書いてみよう。"),10); hint["background"]="#fff2e6"; hint["padding"]=3; fs.append(hint);
        auto note=block(22,118,166,138,QStringLiteral("メモ\n\n"),11); note["background"]="#faf7f2"; note["padding"]=6; fs.append(note);
    } else if(name=="colophon") {
        fs.append(block(22,160,166,18,QStringLiteral("この本のタイトル"),18));
        fs.append(block(22,194,166,58,QStringLiteral("著者　著者名\n発行　20XX年X月X日\n連絡先　example.com\n\n© 著者名"),10));
    }
    doc["pages"]=QJsonArray{page(fs)};
    return doc;
}
}
