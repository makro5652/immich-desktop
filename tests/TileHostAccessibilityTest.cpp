#include "ui/TileHostAccessibility.h"

#include <QAccessible>
#include <QElapsedTimer>
#include <QWidget>
#include <QtTest>

using namespace Aurora;

class TileHostAccessibilityTest final : public QObject {
    Q_OBJECT

private slots:
    void hitTestFindsTileQuickly()
    {
        installTileHostAccessibility();
        QWidget host;
        markAsTileHost(&host);
        constexpr int columns = 100;
        constexpr int rows = 100; // 10k tiles: the stock hit test takes seconds here.
        host.resize(columns * 10, rows * 10);
        QWidget *target = nullptr;
        for (int row = 0; row < rows; ++row) {
            for (int column = 0; column < columns; ++column) {
                auto *tile = new QWidget(&host);
                tile->setGeometry(column * 10, row * 10, 10, 10);
                new QWidget(tile); // nested child must resolve to the tile itself
                if (row == 73 && column == 42)
                    target = tile;
            }
        }
        host.show();

        QAccessibleInterface *hostInterface = QAccessible::queryAccessibleInterface(&host);
        QVERIFY(hostInterface);
        const QPoint global = host.mapToGlobal(QPoint(42 * 10 + 5, 73 * 10 + 5));

        QElapsedTimer timer;
        timer.start();
        for (int i = 0; i < 100; ++i) {
            QAccessibleInterface *hit = hostInterface->childAt(global.x(), global.y());
            QVERIFY(hit);
            QCOMPARE(hit->object(), target);
        }
        QVERIFY2(timer.elapsed() < 1000, "accessible hit test is too slow");

        const QPoint outside = host.mapToGlobal(QPoint(-50, -50));
        QVERIFY(!hostInterface->childAt(outside.x(), outside.y()));
    }

    void listsOnlyTilesOnScreen()
    {
        installTileHostAccessibility();
        QWidget viewport; // stands in for a scroll area viewport
        viewport.resize(100, 100);
        auto *host = new QWidget(&viewport);
        markAsTileHost(host);
        host->setGeometry(0, 0, 100, 10000);
        for (int row = 0; row < 1000; ++row)
            (new QWidget(host))->setGeometry(0, row * 10, 100, 10);
        viewport.show();

        QAccessibleInterface *hostInterface = QAccessible::queryAccessibleInterface(host);
        QVERIFY(hostInterface);
        QCOMPARE(hostInterface->childCount(), 10);
        QAccessibleInterface *first = hostInterface->child(0);
        QVERIFY(first);
        QCOMPARE(first->object(), host->children().first());
        QCOMPARE(hostInterface->indexOfChild(first), 0);
        QVERIFY(!hostInterface->child(10));
    }
};

QTEST_MAIN(TileHostAccessibilityTest)
#include "TileHostAccessibilityTest.moc"
