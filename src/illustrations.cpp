#include "document.h"
#include <QPainterPath>
namespace Hon {
void paintIllustration(QPainter *p,const QRectF &rect,const QString &name,const QColor &accent) {
    p->save();
    const double scale=std::min(rect.width(),rect.height())/100;
    p->translate(rect.center()); p->scale(scale,scale); p->translate(-50,-50);
    p->setRenderHint(QPainter::Antialiasing);
    const QColor ink("#494054"),paper("#fff9ee"),pink("#efb8b7");
    p->setPen(QPen(ink,2.2,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    if(name=="plant") {
        p->setPen(QPen(QColor("#78957b"),2.8,Qt::SolidLine,Qt::RoundCap));
        p->drawLine(QPointF(50,69),QPointF(50,22));
        p->setBrush(QColor("#bfd5b7"));
        p->drawEllipse(QRectF(25,22,25,14)); p->drawEllipse(QRectF(50,36,25,14)); p->drawEllipse(QRectF(29,48,21,13));
        p->setPen(QPen(ink,2)); p->setBrush(accent.lighter(145));
        QPainterPath pot; pot.moveTo(29,68); pot.lineTo(71,68); pot.lineTo(65,91); pot.lineTo(35,91); pot.closeSubpath(); p->drawPath(pot);
        p->drawLine(QPointF(29,72),QPointF(71,72));
    } else {
        p->setBrush(paper); p->drawEllipse(QRectF(22,46,56,43));
        if(name=="rabbit") {
            p->drawRoundedRect(QRectF(28,7,16,38),8,8); p->drawRoundedRect(QRectF(55,5,16,40),8,8);
            p->setPen(Qt::NoPen); p->setBrush(pink); p->drawRoundedRect(QRectF(33,14,6,22),3,3); p->drawRoundedRect(QRectF(60,12,6,24),3,3);
        } else {
            QPainterPath ears; ears.moveTo(24,41); ears.lineTo(25,15); ears.lineTo(42,29); ears.lineTo(60,29); ears.lineTo(76,15); ears.lineTo(77,43); ears.closeSubpath(); p->drawPath(ears);
        }
        p->setPen(QPen(ink,2.2)); p->setBrush(paper); p->drawEllipse(QRectF(20,25,60,48));
        p->setPen(Qt::NoPen); p->setBrush(pink); p->drawEllipse(QRectF(26,49,12,6)); p->drawEllipse(QRectF(62,49,12,6));
        p->setBrush(ink); p->drawEllipse(QRectF(36,42,3,5)); p->drawEllipse(QRectF(61,42,3,5));
        p->setPen(QPen(ink,1.8,Qt::SolidLine,Qt::RoundCap));
        p->drawLine(QPointF(48,50),QPointF(50,52)); p->drawLine(QPointF(50,52),QPointF(52,50));
        p->drawArc(QRectF(43,49,7,9),185*16,150*16); p->drawArc(QRectF(50,49,7,9),185*16,150*16);
        p->setBrush(accent.lighter(140));
        QPainterPath book; book.moveTo(20,66); book.lineTo(49,70); book.lineTo(80,66); book.lineTo(78,89); book.lineTo(50,94); book.lineTo(22,89); book.closeSubpath(); p->drawPath(book);
        p->drawLine(QPointF(50,70),QPointF(50,94));
        p->setBrush(paper); p->drawEllipse(QRectF(15,71,13,9)); p->drawEllipse(QRectF(72,71,13,9));
    }
    p->restore();
}
}
