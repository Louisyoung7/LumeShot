#include <QtTest>

#include <QImage>

#include "ui/editor/cropgeometry.h"

namespace {
const QSize kImageSize(100, 80);

// 通过实际的边缩放得到内部矩形，顺带固定 (10, 5, 80, 60) 的基线。
CropRect innerCrop(const QRect& target = QRect(10, 5, 80, 60))
{
    CropRect crop(kImageSize);
    crop.resize(CropRect::Handle::Left, QPoint(target.left(), 0));
    crop.resize(CropRect::Handle::Top, QPoint(0, target.top()));
    crop.resize(CropRect::Handle::Right,
                QPoint(target.right() - (kImageSize.width() - 1), 0));
    crop.resize(CropRect::Handle::Bottom,
                QPoint(0, target.bottom() - (kImageSize.height() - 1)));
    return crop;
}
} // namespace

class TestCrop : public QObject {
    Q_OBJECT

private slots:
    void initialRectCoversImage();
    void movesWithinBounds();
    void resizesHandles_data();
    void resizesHandles();
    void clampsResizeToImageBounds();
    void neverFlipsOrBreaksMinimumSize();
    void resizeFromSavedRectDoesNotDrift();
    void cropImageExtractsPixels_data();
    void cropImageExtractsPixels();
    void cropImageClampsAndRejectsInvalidRects();
};

void TestCrop::initialRectCoversImage()
{
    CropRect crop(kImageSize);
    QCOMPARE(crop.imageSize(), kImageSize);
    QCOMPARE(crop.imageRect(), QRect(0, 0, 100, 80));
    QCOMPARE(crop.rect(), QRect(0, 0, 100, 80));
    QVERIFY(crop.isFullImage());

    CropRect empty{QSize()};
    QVERIFY(empty.rect().isEmpty());
    QVERIFY(empty.imageRect().isEmpty());
    QVERIFY(!empty.isFullImage());
    QVERIFY(!empty.moveBy(QPoint(1, 1)));
    QVERIFY(!empty.resize(CropRect::Handle::Right, QPoint(-1, 0)));
}

void TestCrop::movesWithinBounds()
{
    CropRect crop = innerCrop();

    QVERIFY(crop.moveBy(QPoint(4, 6)));
    QCOMPARE(crop.rect(), QRect(14, 11, 80, 60));
    QVERIFY(!crop.moveBy(QPoint(0, 0)));

    QVERIFY(crop.moveBy(QPoint(-100, -100)));
    QCOMPARE(crop.rect(), QRect(0, 0, 80, 60));

    QVERIFY(crop.moveBy(QPoint(100, 100)));
    QCOMPARE(crop.rect(), QRect(20, 20, 80, 60));

    CropRect full(kImageSize);
    QVERIFY(!full.moveBy(QPoint(10, 10)));
    QVERIFY(full.isFullImage());

    CropRect resized = innerCrop();
    QVERIFY(resized.resize(CropRect::Handle::Move, QPoint(-3, 2)));
    QCOMPARE(resized.rect(), QRect(7, 7, 80, 60));
    QVERIFY(!resized.resize(CropRect::Handle::None, QPoint(3, 2)));
    QCOMPARE(resized.rect(), QRect(7, 7, 80, 60));
}

void TestCrop::resizesHandles_data()
{
    QTest::addColumn<int>("handle");
    QTest::addColumn<QPoint>("delta");
    QTest::addColumn<QRect>("expected");

    using Handle = CropRect::Handle;
    QTest::newRow("top-left") << int(Handle::TopLeft) << QPoint(-5, -3)
                              << QRect(5, 2, 85, 63);
    QTest::newRow("top") << int(Handle::Top) << QPoint(0, -3)
                         << QRect(10, 2, 80, 63);
    QTest::newRow("top-right") << int(Handle::TopRight) << QPoint(5, -2)
                               << QRect(10, 3, 85, 62);
    QTest::newRow("right") << int(Handle::Right) << QPoint(7, 0)
                           << QRect(10, 5, 87, 60);
    QTest::newRow("bottom-right") << int(Handle::BottomRight) << QPoint(5, 4)
                                  << QRect(10, 5, 85, 64);
    QTest::newRow("bottom") << int(Handle::Bottom) << QPoint(0, -5)
                            << QRect(10, 5, 80, 55);
    QTest::newRow("bottom-left") << int(Handle::BottomLeft) << QPoint(-5, 4)
                                 << QRect(5, 5, 85, 64);
    QTest::newRow("left") << int(Handle::Left) << QPoint(-3, 0)
                          << QRect(7, 5, 83, 60);
    QTest::newRow("move") << int(Handle::Move) << QPoint(4, 6)
                          << QRect(14, 11, 80, 60);
}

void TestCrop::resizesHandles()
{
    QFETCH(int, handle);
    QFETCH(QPoint, delta);
    QFETCH(QRect, expected);

    CropRect crop = innerCrop();
    QVERIFY(crop.resize(static_cast<CropRect::Handle>(handle), delta));
    QCOMPARE(crop.rect(), expected);
    QVERIFY(!crop.isFullImage());
}

void TestCrop::clampsResizeToImageBounds()
{
    {
        CropRect crop = innerCrop();
        QVERIFY(crop.resize(CropRect::Handle::TopLeft, QPoint(-100, -100)));
        QCOMPARE(crop.rect(), QRect(0, 0, 90, 65));
    }
    {
        CropRect crop = innerCrop();
        QVERIFY(crop.resize(CropRect::Handle::BottomRight, QPoint(100, 100)));
        QCOMPARE(crop.rect(), QRect(10, 5, 90, 75));
    }
    {
        CropRect crop = innerCrop();
        QVERIFY(crop.resize(CropRect::Handle::Right, QPoint(100, 0)));
        QCOMPARE(crop.rect(), QRect(10, 5, 90, 60));
    }
    {
        CropRect crop = innerCrop();
        QVERIFY(crop.resize(CropRect::Handle::Bottom, QPoint(0, 100)));
        QCOMPARE(crop.rect(), QRect(10, 5, 80, 75));
    }
    {
        CropRect crop = innerCrop();
        QVERIFY(crop.resize(CropRect::Handle::Top, QPoint(0, -100)));
        QCOMPARE(crop.rect(), QRect(10, 0, 80, 65));
    }
    {
        CropRect crop = innerCrop();
        QVERIFY(crop.resize(CropRect::Handle::Left, QPoint(-100, 0)));
        QCOMPARE(crop.rect(), QRect(0, 5, 90, 60));
    }

    // 已经贴住原图边界时继续向外拖不应产生变化。
    CropRect full(kImageSize);
    QVERIFY(!full.resize(CropRect::Handle::TopLeft, QPoint(-5, -5)));
    QVERIFY(!full.resize(CropRect::Handle::BottomRight, QPoint(5, 5)));
    QVERIFY(full.isFullImage());
}

void TestCrop::neverFlipsOrBreaksMinimumSize()
{
    {
        CropRect crop = innerCrop();
        QVERIFY(crop.resize(CropRect::Handle::TopLeft, QPoint(100, 100)));
        QCOMPARE(crop.rect(), QRect(89, 64, 1, 1));
    }
    {
        CropRect crop = innerCrop();
        QVERIFY(crop.resize(CropRect::Handle::BottomRight, QPoint(-100, -100)));
        QCOMPARE(crop.rect(), QRect(10, 5, 1, 1));
    }
    {
        CropRect crop = innerCrop();
        QVERIFY(crop.resize(CropRect::Handle::Top, QPoint(50, 100)));
        QCOMPARE(crop.rect(), QRect(10, 64, 80, 1));
    }
    {
        CropRect crop = innerCrop();
        QVERIFY(crop.resize(CropRect::Handle::Bottom, QPoint(0, -100)));
        QCOMPARE(crop.rect(), QRect(10, 5, 80, 1));
    }
    {
        CropRect crop = innerCrop();
        QVERIFY(crop.resize(CropRect::Handle::Left, QPoint(100, 0)));
        QCOMPARE(crop.rect(), QRect(89, 5, 1, 60));
    }
    {
        CropRect crop = innerCrop();
        QVERIFY(crop.resize(CropRect::Handle::Right, QPoint(-100, 0)));
        QCOMPARE(crop.rect(), QRect(10, 5, 1, 60));
    }
    {
        CropRect crop = innerCrop();
        QVERIFY(crop.resize(CropRect::Handle::TopRight, QPoint(-100, 100)));
        QCOMPARE(crop.rect(), QRect(10, 64, 1, 1));
    }
    {
        CropRect crop = innerCrop();
        QVERIFY(crop.resize(CropRect::Handle::BottomLeft, QPoint(100, -100)));
        QCOMPARE(crop.rect(), QRect(89, 5, 1, 1));
    }
}

void TestCrop::resizeFromSavedRectDoesNotDrift()
{
    // 模拟拖动：每次从按下时的基准矩形加总位移，边界钳制不会累积偏移。
    const CropRect base = innerCrop();

    CropRect clamped = base;
    QVERIFY(clamped.resize(CropRect::Handle::Bottom, QPoint(0, 100)));
    QCOMPARE(clamped.rect(), QRect(10, 5, 80, 75));

    CropRect returned = base;
    QVERIFY(returned.resize(CropRect::Handle::Bottom, QPoint(0, 10)));
    QCOMPARE(returned.rect(), QRect(10, 5, 80, 70));

    CropRect expanded = base;
    QVERIFY(expanded.resize(CropRect::Handle::TopLeft, QPoint(-10, -5)));
    QVERIFY(expanded.resize(CropRect::Handle::BottomRight, QPoint(100, 100)));
    QVERIFY(expanded.isFullImage());
}

void TestCrop::cropImageExtractsPixels_data()
{
    QTest::addColumn<qreal>("dpr");

    QTest::newRow("dpr-1.0") << qreal(1.0);
    QTest::newRow("dpr-1.5") << qreal(1.5);
    QTest::newRow("dpr-2.0") << qreal(2.0);
}

void TestCrop::cropImageExtractsPixels()
{
    QFETCH(qreal, dpr);

    QImage source(40, 30, QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < source.height(); ++y) {
        for (int x = 0; x < source.width(); ++x) {
            source.setPixel(x, y, qRgb((x * 5 + y) % 256, (y * 7 + x) % 256,
                                       (x * 3 + y * 11) % 256));
        }
    }
    source.setDevicePixelRatio(dpr);

    const QRect target(7, 5, 10, 8);
    const QImage cropped = cropImage(source, target);
    QCOMPARE(cropped.size(), target.size());
    QCOMPARE(cropped.width(), 10);
    QCOMPARE(cropped.height(), 8);
    QCOMPARE(cropped.format(), source.format());
    QVERIFY(qFuzzyCompare(cropped.devicePixelRatio(), dpr));
    for (int y = 0; y < cropped.height(); ++y) {
        for (int x = 0; x < cropped.width(); ++x)
            QCOMPARE(cropped.pixel(x, y), source.pixel(target.x() + x, target.y() + y));
    }
}

void TestCrop::cropImageClampsAndRejectsInvalidRects()
{
    QImage source(20, 10, QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < source.height(); ++y) {
        for (int x = 0; x < source.width(); ++x)
            source.setPixel(x, y, qRgb(x * 10, y * 20, x + y));
    }

    const QImage partial = cropImage(source, QRect(-5, -3, 20, 10));
    QCOMPARE(partial.size(), QSize(15, 7));
    QCOMPARE(partial.pixel(0, 0), source.pixel(0, 0));
    QCOMPARE(partial.pixel(14, 6), source.pixel(14, 6));

    const QImage normalized = cropImage(source, QRect(5, 5, -4, -3));
    QCOMPARE(normalized.size(), QSize(4, 3));
    QCOMPARE(normalized.pixel(0, 0), source.pixel(1, 2));

    QVERIFY(cropImage(source, QRect(30, 20, 5, 5)).isNull());
    QVERIFY(cropImage(source, QRect()).isNull());
    QVERIFY(cropImage(QImage(), QRect(0, 0, 5, 5)).isNull());
}

QTEST_GUILESS_MAIN(TestCrop)

#include "tst_crop.moc"
