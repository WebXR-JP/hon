#include "layoutguide.h"
#include <QJsonObject>
#include <QtTest>
#include <cmath>

static QJsonObject frame(double x, double y, double w, double h) {
    return {{"x",x},{"y",y},{"width",w},{"height",h}};
}

class LayoutGuideTest : public QObject {
    Q_OBJECT
private slots:
    void alignsEdgesAndCenters() {
        // Other frame left/top and center; the moving frame has odd widths so
        // an exact center alignment can require more than one decimal place.
        QJsonArray frames{frame(10,10,15.1,20), frame(53.2,91,40,30)};
        auto edges=LayoutGuide::position(frames,0,53.6,90.6,1,1,false);
        QCOMPARE(edges.value("x").toDouble(),53.2);
        QCOMPARE(edges.value("y").toDouble(),91.0);
        QCOMPARE(edges.value("guideX").toDouble(),53.2);
        QCOMPARE(edges.value("guideY").toDouble(),91.0);
        auto centers=LayoutGuide::position(frames,0,65.8,95.8,0.5,0.5,false);
        QVERIFY(std::abs(centers.value("x").toDouble()-65.65)<1e-9);
        QCOMPARE(centers.value("y").toDouble(),96.0);
        QCOMPARE(centers.value("guideX").toDouble(),73.2);
        QCOMPARE(centers.value("guideY").toDouble(),106.0);
    }
    void prefersGuidesToGridAndIgnoresDistantTargets() {
        QJsonArray frames{frame(10,10,20,20), frame(53,87,40,40)};
        auto guided=LayoutGuide::position(frames,0,52.6,71.9,1,0.5,true);
        QCOMPARE(guided.value("x").toDouble(),53.0);
        QCOMPARE(guided.value("guideX").toDouble(),53.0);
        QCOMPARE(guided.value("y").toDouble(),70.0);
        QVERIFY(!guided.contains("guideY"));
        auto plain=LayoutGuide::position(frames,0,60.26,75.24,0.1,0.1,false);
        QCOMPARE(plain.value("x").toDouble(),60.3);
        QCOMPARE(plain.value("y").toDouble(),75.2);
        QVERIFY(!plain.contains("guideX")); QVERIFY(!plain.contains("guideY"));
    }
    void excludesSelfInvalidFramesAndOutOfPageGuides() {
        QJsonArray frames{frame(10,10,30,20), frame(-1,30,10,10)};
        auto excluded=LayoutGuide::position(frames,0,10.0,41.0,0.1,0.1,false);
        QVERIFY(!excluded.contains("guideX")); QVERIFY(!excluded.contains("guideY"));
        auto boundary=LayoutGuide::position(frames,0,-5,300,1,1,false);
        QCOMPARE(boundary.value("x").toDouble(),0.0);
        QCOMPARE(boundary.value("y").toDouble(),277.0);
        QVERIFY(!boundary.contains("guideX")); QVERIFY(!boundary.contains("guideY"));
        QVERIFY(LayoutGuide::position(frames,4,1,1,1,1,false).isEmpty());
        QVERIFY(LayoutGuide::position(frames,0,qQNaN(),1,1,1,false).isEmpty());
    }
    void usesClosestCandidateAndMargins() {
        QJsonArray frames{frame(10,10,20,20), frame(55,90,40,30), frame(56,110,30,30)};
        auto nearest=LayoutGuide::position(frames,0,55.8,50,1,0.1,false);
        QCOMPARE(nearest.value("x").toDouble(),56.0);
        QCOMPARE(nearest.value("guideX").toDouble(),56.0);
        auto margins=LayoutGuide::position(frames,0,21.8,25.8,0.5,0.5,false);
        QCOMPARE(margins.value("x").toDouble(),22.0);
        QCOMPARE(margins.value("y").toDouble(),26.0);
        QCOMPARE(margins.value("guideX").toDouble(),22.0);
        QCOMPARE(margins.value("guideY").toDouble(),26.0);
    }
    void acceptsValidatorToleranceAndClampsGridAtPageEdge() {
        // Existing files can extend by up to 0.001mm beyond A4.
        QJsonArray nearEdge{frame(190,277,20.0005,20.0005)};
        auto position=LayoutGuide::position(nearEdge,0,180,270,0.1,0.1,false);
        QVERIFY(!position.isEmpty());
        QCOMPARE(position.value("x").toDouble(),180.0);
        QCOMPARE(position.value("y").toDouble(),270.0);

        QJsonArray fullPage{frame(0,0,210.0005,297.0005)};
        auto full=LayoutGuide::position(fullPage,0,1,1,0.1,0.1,true);
        QVERIFY(!full.isEmpty());
        QCOMPARE(full.value("x").toDouble(),0.0);
        QCOMPARE(full.value("y").toDouble(),0.0);

        QJsonArray ordinary{frame(10,10,43,20)};
        auto edge=LayoutGuide::position(ordinary,0,169.9,50,0.1,0.1,true);
        QCOMPARE(edge.value("x").toDouble(),167.0);
        QVERIFY(!edge.contains("guideX"));
    }
};
QTEST_APPLESS_MAIN(LayoutGuideTest)
#include "layoutguide_test.moc"
