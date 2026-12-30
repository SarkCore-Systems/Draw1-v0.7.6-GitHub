#include "core/SelectionModel.h"

#include <QtTest>

using namespace draw1;

class SelectionTest final : public QObject
{
    Q_OBJECT
private slots:
    void rectangleClipsToCanvasAndIncludesEdge()
    {
        SelectionModel selection(QSize(10, 10));
        selection.beginRect(QPoint(-3, 2));
        selection.updateRect(QPoint(3, 5));
        const SelectionResult result = selection.finish();
        QVERIFY(result.accepted);
        QVERIFY(selection.contains(QPoint(0, 2)));
        QVERIFY(selection.contains(QPoint(3, 5)));
        QVERIFY(!selection.contains(QPoint(4, 5)));
        QVERIFY(!selection.contains(QPoint(0, 1)));
    }

    void lassoUsesEvenOddFill()
    {
        SelectionModel selection(QSize(12, 12));
        selection.beginLasso(QPoint(1, 1));
        selection.appendLasso(QPoint(10, 10));
        selection.appendLasso(QPoint(1, 10));
        selection.appendLasso(QPoint(10, 1));
        QVERIFY(selection.finish().accepted);
        QVERIFY(selection.contains(QPoint(5, 2)));
        QVERIFY(!selection.contains(QPoint(2, 5)));
    }

    void invertClearAndDeselectHaveDistinctMeaning()
    {
        SelectionModel selection(QSize(4, 4));
        QVERIFY(selection.selectAll().accepted);
        QVERIFY(selection.contains(QPoint(3, 3)));
        QVERIFY(selection.invert().accepted);
        QVERIFY(!selection.contains(QPoint(3, 3)));
        QVERIFY(selection.clear().accepted);
        QVERIFY(!selection.contains(QPoint(0, 0)));
        QVERIFY(selection.deselect().accepted);
        QVERIFY(selection.contains(QPoint(0, 0)));
    }

    void cancelLeavesPreviousSelectionUnchanged()
    {
        SelectionModel selection(QSize(6, 6));
        QVERIFY(selection.selectAll().accepted);
        selection.beginRect(QPoint(2, 2));
        selection.updateRect(QPoint(3, 3));
        selection.cancel();
        QVERIFY(selection.contains(QPoint(5, 5)));
        QCOMPARE(selection.maskSnapshot().size(), QSize(6, 6));
    }
};

QTEST_GUILESS_MAIN(SelectionTest)
#include "tst_selection.moc"
