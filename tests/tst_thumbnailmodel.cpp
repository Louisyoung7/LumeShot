#include <QtTest>

#include "ui/longcapture/thumbnailmodel.h"

namespace {
QImage sourceWithRows(int rows)
{
    QImage image(140, rows, QImage::Format_RGB32);
    for (int y = 0; y < rows; ++y) {
        QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x)
            line[x] = qRgb((y * 7 + x) % 256, (y * 3 + x) % 256, (y + x * 5) % 256);
    }
    return image;
}
} // namespace

class TestThumbnailModel : public QObject {
    Q_OBJECT

private slots:
    void appendsWithoutRescalingWithinView();
    void compressesWhenExceedingView();
    void resetsOnNewSession();
};

void TestThumbnailModel::appendsWithoutRescalingWithinView()
{
    ThumbnailModel model(QSize(140, 260));

    model.setThumbnail(sourceWithRows(100), 100);
    QCOMPARE(model.scale(), 1.0);
    QCOMPARE(model.cachedRows(), 100);
    QCOMPARE(model.displayHeight(), 100);

    model.setThumbnail(sourceWithRows(200), 200);
    QCOMPARE(model.scale(), 1.0);
    QCOMPARE(model.cachedRows(), 200);
    QCOMPARE(model.displayHeight(), 200);
}

void TestThumbnailModel::compressesWhenExceedingView()
{
    ThumbnailModel model(QSize(140, 260));
    model.setThumbnail(sourceWithRows(300), 300);

    QVERIFY(model.scale() < 1.0);
    QCOMPARE(model.cachedRows(), 300);
    QCOMPARE(model.displayHeight(), qRound(300 * model.scale()));
    QVERIFY(model.displayHeight() <= 260);
}

void TestThumbnailModel::resetsOnNewSession()
{
    ThumbnailModel model(QSize(140, 260));
    model.setThumbnail(sourceWithRows(300), 300);
    QVERIFY(model.scale() < 1.0);

    model.setThumbnail(sourceWithRows(50), 50);
    QCOMPARE(model.scale(), 1.0);
    QCOMPARE(model.cachedRows(), 50);
    QCOMPARE(model.displayHeight(), 50);
}

QTEST_GUILESS_MAIN(TestThumbnailModel)

#include "tst_thumbnailmodel.moc"
