#include <QtTest/QtTest>
#include <QObject>
#include "Map_Spec/core/ZarrMetadata.h"

using namespace Map_Spec::core;

/**
 * @brief Test suite for ZarrMetadata structures
 *
 * Tests the data structures and helper methods in ZarrMetadata.h
 */
class TestZarrMetadata : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    // ZarrArrayInfo tests
    void test_ZarrArrayInfo_construction();
    void test_ZarrArrayInfo_isValid();
    void test_ZarrArrayInfo_totalElements();
    void test_ZarrArrayInfo_numChunks();
    void test_ZarrArrayInfo_bytesPerElement();
    void test_ZarrArrayInfo_endianness();
    void test_ZarrArrayInfo_isFloat();

    // ZarrAttributes tests
    void test_ZarrAttributes_construction();
    void test_ZarrAttributes_hasVoltageInfo();
    void test_ZarrAttributes_voltageRange();

    // ZarrMetadata tests
    void test_ZarrMetadata_construction();
    void test_ZarrMetadata_dimensions();
    void test_ZarrMetadata_isValid();
    void test_ZarrMetadata_wavelengthRange();

    // GridInfo tests
    void test_GridInfo_construction();
    void test_GridInfo_pixelToVoltage();
    void test_GridInfo_voltageToPixel();
    void test_GridInfo_isValidPixel();
    void test_GridInfo_isValidVoltage();
    void test_GridInfo_roundTripConversion();
};

// ==================== Test Case Setup ====================

void TestZarrMetadata::initTestCase()
{
    qDebug() << "\n========================================";
    qDebug() << "Starting ZarrMetadata Test Suite";
    qDebug() << "========================================\n";
}

void TestZarrMetadata::cleanupTestCase()
{
    qDebug() << "\n========================================";
    qDebug() << "Finished ZarrMetadata Test Suite";
    qDebug() << "========================================\n";
}

// ==================== ZarrArrayInfo Tests ====================

void TestZarrMetadata::test_ZarrArrayInfo_construction()
{
    ZarrArrayInfo info;

    QVERIFY(info.shape.isEmpty());
    QVERIFY(info.chunks.isEmpty());
    QVERIFY(info.dtype.isEmpty());
    QCOMPARE(info.compressorLevel, 5);
    QCOMPARE(info.fillValue, 0);
    QCOMPARE(info.order, QString("C"));
}

void TestZarrMetadata::test_ZarrArrayInfo_isValid()
{
    ZarrArrayInfo info;

    // Empty info is invalid
    QVERIFY(!info.isValid());

    // Add shape only - still invalid
    info.shape = {100, 100, 500};
    QVERIFY(!info.isValid());

    // Add chunks - still invalid (no dtype)
    info.chunks = {1, 1, 500};
    QVERIFY(!info.isValid());

    // Add dtype - now valid
    info.dtype = "<f4";
    QVERIFY(info.isValid());
}

void TestZarrMetadata::test_ZarrArrayInfo_totalElements()
{
    ZarrArrayInfo info;
    info.shape = {10, 20, 30};

    qint64 total = info.totalElements();

    QCOMPARE(total, qint64(10 * 20 * 30));
    QCOMPARE(total, qint64(6000));
}

void TestZarrMetadata::test_ZarrArrayInfo_numChunks()
{
    ZarrArrayInfo info;
    info.shape = {100, 100, 500};
    info.chunks = {1, 1, 500};

    QVector<qint64> numChunks = info.numChunks();

    QCOMPARE(numChunks.size(), 3);
    QCOMPARE(numChunks[0], qint64(100));  // 100/1 = 100 chunks in dim 0
    QCOMPARE(numChunks[1], qint64(100));  // 100/1 = 100 chunks in dim 1
    QCOMPARE(numChunks[2], qint64(1));    // 500/500 = 1 chunk in dim 2
}

void TestZarrMetadata::test_ZarrArrayInfo_bytesPerElement()
{
    ZarrArrayInfo info;

    // Test float32
    info.dtype = "<f4";
    QCOMPARE(info.bytesPerElement(), 4);

    // Test float64
    info.dtype = "<f8";
    QCOMPARE(info.bytesPerElement(), 8);

    // Test int32
    info.dtype = "<i4";
    QCOMPARE(info.bytesPerElement(), 4);

    // Test int16
    info.dtype = "<i2";
    QCOMPARE(info.bytesPerElement(), 2);

    // Test int8
    info.dtype = "<i1";
    QCOMPARE(info.bytesPerElement(), 1);
}

void TestZarrMetadata::test_ZarrArrayInfo_endianness()
{
    ZarrArrayInfo info;

    // Little-endian
    info.dtype = "<f4";
    QVERIFY(info.isLittleEndian());
    QVERIFY(!info.isBigEndian());

    // Big-endian
    info.dtype = ">f4";
    QVERIFY(!info.isLittleEndian());
    QVERIFY(info.isBigEndian());
}

void TestZarrMetadata::test_ZarrArrayInfo_isFloat()
{
    ZarrArrayInfo info;

    // Float types
    info.dtype = "<f4";
    QVERIFY(info.isFloat());

    info.dtype = "<f8";
    QVERIFY(info.isFloat());

    // Integer types
    info.dtype = "<i4";
    QVERIFY(!info.isFloat());

    info.dtype = "<u2";
    QVERIFY(!info.isFloat());
}

// ==================== ZarrAttributes Tests ====================

void TestZarrMetadata::test_ZarrAttributes_construction()
{
    ZarrAttributes attrs;

    QCOMPARE(attrs.startVoltageX, 0.0);
    QCOMPARE(attrs.startVoltageY, 0.0);
    QCOMPARE(attrs.endVoltageX, 0.0);
    QCOMPARE(attrs.endVoltageY, 0.0);
    QCOMPARE(attrs.stepX, 0.0);
    QCOMPARE(attrs.stepY, 0.0);
}

void TestZarrMetadata::test_ZarrAttributes_hasVoltageInfo()
{
    ZarrAttributes attrs;

    // Default - no voltage info
    QVERIFY(!attrs.hasVoltageInfo());

    // Set stepX only
    attrs.stepX = 0.1;
    QVERIFY(!attrs.hasVoltageInfo());

    // Set both steps
    attrs.stepY = 0.1;
    QVERIFY(attrs.hasVoltageInfo());
}

void TestZarrMetadata::test_ZarrAttributes_voltageRange()
{
    ZarrAttributes attrs;
    attrs.startVoltageX = -1.0;
    attrs.endVoltageX = 1.0;
    attrs.startVoltageY = -2.0;
    attrs.endVoltageY = 2.0;

    QCOMPARE(attrs.voltageRangeX(), 2.0);
    QCOMPARE(attrs.voltageRangeY(), 4.0);
}

// ==================== ZarrMetadata Tests ====================

void TestZarrMetadata::test_ZarrMetadata_construction()
{
    ZarrMetadata meta;

    QVERIFY(meta.zarrRootPath.isEmpty());
    QVERIFY(meta.wavelengths.isEmpty());
    QVERIFY(!meta.isValid());
}

void TestZarrMetadata::test_ZarrMetadata_dimensions()
{
    ZarrMetadata meta;
    meta.intensitiesInfo.shape = {100, 200, 500};

    QCOMPARE(meta.rows(), 100);
    QCOMPARE(meta.cols(), 200);
    QCOMPARE(meta.nWavelengths(), 500);
}

void TestZarrMetadata::test_ZarrMetadata_isValid()
{
    ZarrMetadata meta;

    // Empty metadata is invalid
    QVERIFY(!meta.isValid());

    // Set intensities info
    meta.intensitiesInfo.shape = {10, 10, 100};
    meta.intensitiesInfo.chunks = {1, 1, 100};
    meta.intensitiesInfo.dtype = "<f4";
    QVERIFY(!meta.isValid());  // Still need wavelength info

    // Set wavelength info
    meta.wavelengthInfo.shape = {100};
    meta.wavelengthInfo.chunks = {100};
    meta.wavelengthInfo.dtype = "<f8";
    QVERIFY(!meta.isValid());  // Still need actual wavelength data

    // Add wavelength data
    for (int i = 0; i < 100; ++i) {
        meta.wavelengths.append(400.0 + i * 2.0);  // 400-598 nm
    }

    // Now should be valid
    QVERIFY(meta.isValid());
}

void TestZarrMetadata::test_ZarrMetadata_wavelengthRange()
{
    ZarrMetadata meta;

    // Empty wavelengths
    auto range1 = meta.wavelengthRange();
    QCOMPARE(range1.first, 0.0);
    QCOMPARE(range1.second, 0.0);

    // Add wavelengths
    meta.wavelengths = {400.0, 450.0, 500.0, 550.0, 600.0};

    auto range2 = meta.wavelengthRange();
    QCOMPARE(range2.first, 400.0);
    QCOMPARE(range2.second, 600.0);

    // Non-sorted wavelengths
    meta.wavelengths = {500.0, 400.0, 600.0, 450.0};
    auto range3 = meta.wavelengthRange();
    QCOMPARE(range3.first, 400.0);
    QCOMPARE(range3.second, 600.0);
}

// ==================== GridInfo Tests ====================

void TestZarrMetadata::test_GridInfo_construction()
{
    GridInfo grid;

    QCOMPARE(grid.rows, 0);
    QCOMPARE(grid.cols, 0);
    QCOMPARE(grid.nWavelengths, 0);
    QCOMPARE(grid.stepX, 0.0);
    QCOMPARE(grid.stepY, 0.0);
}

void TestZarrMetadata::test_GridInfo_pixelToVoltage()
{
    GridInfo grid;
    grid.startVoltageX = -1.0;
    grid.startVoltageY = -2.0;
    grid.stepX = 0.1;
    grid.stepY = 0.2;

    // Test origin
    auto v1 = grid.pixelToVoltage(0, 0);
    QCOMPARE(v1.first, -1.0);
    QCOMPARE(v1.second, -2.0);

    // Test some pixel
    auto v2 = grid.pixelToVoltage(10, 5);
    QCOMPARE(v2.first, -1.0 + 10 * 0.1);  // 0.0
    QCOMPARE(v2.second, -2.0 + 5 * 0.2);   // -1.0
}

void TestZarrMetadata::test_GridInfo_voltageToPixel()
{
    GridInfo grid;
    grid.startVoltageX = -1.0;
    grid.startVoltageY = -2.0;
    grid.stepX = 0.1;
    grid.stepY = 0.2;

    // Test origin voltage
    auto p1 = grid.voltageToPixel(-1.0, -2.0);
    QCOMPARE(p1.first, 0);
    QCOMPARE(p1.second, 0);

    // Test some voltage
    auto p2 = grid.voltageToPixel(0.0, -1.0);
    QCOMPARE(p2.first, 10);  // (0.0 - (-1.0)) / 0.1 = 10
    QCOMPARE(p2.second, 5);  // (-1.0 - (-2.0)) / 0.2 = 5
}

void TestZarrMetadata::test_GridInfo_isValidPixel()
{
    GridInfo grid;
    grid.rows = 100;
    grid.cols = 200;

    // Valid pixels
    QVERIFY(grid.isValidPixel(0, 0));
    QVERIFY(grid.isValidPixel(199, 99));
    QVERIFY(grid.isValidPixel(100, 50));

    // Invalid pixels
    QVERIFY(!grid.isValidPixel(-1, 0));
    QVERIFY(!grid.isValidPixel(0, -1));
    QVERIFY(!grid.isValidPixel(200, 0));   // >= cols
    QVERIFY(!grid.isValidPixel(0, 100));   // >= rows
    QVERIFY(!grid.isValidPixel(300, 200));
}

void TestZarrMetadata::test_GridInfo_isValidVoltage()
{
    GridInfo grid;
    grid.startVoltageX = -1.0;
    grid.endVoltageX = 1.0;
    grid.startVoltageY = -2.0;
    grid.endVoltageY = 2.0;

    // Valid voltages
    QVERIFY(grid.isValidVoltage(0.0, 0.0));
    QVERIFY(grid.isValidVoltage(-1.0, -2.0));
    QVERIFY(grid.isValidVoltage(1.0, 2.0));
    QVERIFY(grid.isValidVoltage(0.5, -1.0));

    // Invalid voltages
    QVERIFY(!grid.isValidVoltage(-2.0, 0.0));   // X too low
    QVERIFY(!grid.isValidVoltage(2.0, 0.0));    // X too high
    QVERIFY(!grid.isValidVoltage(0.0, -3.0));   // Y too low
    QVERIFY(!grid.isValidVoltage(0.0, 3.0));    // Y too high
}

void TestZarrMetadata::test_GridInfo_roundTripConversion()
{
    GridInfo grid;
    grid.rows = 100;
    grid.cols = 200;
    grid.startVoltageX = -1.0;
    grid.endVoltageX = 1.0;
    grid.startVoltageY = -2.0;
    grid.endVoltageY = 2.0;
    grid.stepX = (1.0 - (-1.0)) / 200;   // 0.01
    grid.stepY = (2.0 - (-2.0)) / 100;   // 0.04

    // Test round-trip: pixel -> voltage -> pixel
    int testX = 50;
    int testY = 25;

    auto voltage = grid.pixelToVoltage(testX, testY);
    auto pixel = grid.voltageToPixel(voltage.first, voltage.second);

    QCOMPARE(pixel.first, testX);
    QCOMPARE(pixel.second, testY);
}

// ==================== Main ====================

QTEST_MAIN(TestZarrMetadata)
#include "test_ZarrMetadata.moc"
