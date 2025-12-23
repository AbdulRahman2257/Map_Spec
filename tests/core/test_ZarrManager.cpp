#include <QtTest/QtTest>
#include <QObject>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <blosc.h>
#include "Map_Spec/core/ZarrManager.h"

using namespace Map_Spec::core;

/**
 * @brief Test suite for ZarrManager
 *
 * Tests:
 * - Loading Zarr files
 * - Metadata parsing
 * - Data access (spectra, pixels)
 * - Chunk caching
 * - Worker creation
 * - Validation
 * - Error handling
 */
class TestZarrManager : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void init();
    void cleanup();

    // Load and close tests
    void test_construction();
    void test_load_validZarr();
    void test_load_nonExistentPath();
    void test_load_missingIntensities();
    void test_load_missingWavelength();
    void test_load_invalidMetadata();
    void test_close_afterLoad();
    void test_load_twice();

    // Metadata access tests
    void test_getWavelengths();
    void test_getShape();
    void test_getGridInfo();
    void test_getMetadata();
    void test_getSummary();

    // Data access tests
    void test_getSpectrum_validPixel();
    void test_getSpectrum_invalidPixel();
    void test_getSpectrum_outOfBounds();
    void test_getPixelSpectrum();
    void test_getVoltage();
    void test_getSpectrum_multiplePixels();

    // Chunk caching tests
    void test_chunkCache_basic();
    void test_chunkCache_eviction();
    void test_chunkCache_clear();

    // Worker creation tests
    void test_createHeatmapWorker();
    void test_createHeatmapWithBackgroundWorker();
    void test_createWorker_notLoaded();
    void test_createWorker_invalidBackground();

    // Validation tests
    void test_validateIndices();
    void test_validateWavelengthRange();

    // Error handling tests
    void test_errorMessages();
    void test_getSpectrum_notLoaded();

private:
    ZarrManager* manager_;
    QTemporaryDir* temp_dir_;
    QString test_zarr_path_;

    // Test data dimensions
    static constexpr int kTestRows = 10;
    static constexpr int kTestCols = 10;
    static constexpr int kTestWavelengths = 50;

    // Helper methods
    void CreateCompleteZarrFile();
    void CreateZarrStructure();
    void CreateMetadataFiles();
    void CreateWavelengthData();
    void CreateIntensityChunks();
    QByteArray CompressData(const QByteArray& data);
    QByteArray CreateFloatArray(const QVector<float>& values);
    QByteArray CreateDoubleArray(const QVector<double>& values);
};

// ==================== Test Case Setup ====================

void TestZarrManager::initTestCase() {
    qDebug() << "\n========================================";
    qDebug() << "Starting ZarrManager Test Suite";
    qDebug() << "========================================\n";
}

void TestZarrManager::cleanupTestCase() {
    qDebug() << "\n========================================";
    qDebug() << "Finished ZarrManager Test Suite";
    qDebug() << "========================================\n";
}

void TestZarrManager::init() {
    manager_ = new ZarrManager();

    temp_dir_ = new QTemporaryDir();
    QVERIFY(temp_dir_->isValid());

    test_zarr_path_ = temp_dir_->path() + "/test.zarr";
}

void TestZarrManager::cleanup() {
    if (manager_ && manager_->isLoaded()) {
        manager_->close();
    }
    delete manager_;
    manager_ = nullptr;

    delete temp_dir_;
    temp_dir_ = nullptr;
}

// ==================== Helper Methods ====================

void TestZarrManager::CreateCompleteZarrFile() {
    CreateZarrStructure();
    CreateMetadataFiles();
    CreateWavelengthData();
    CreateIntensityChunks();
}

void TestZarrManager::CreateZarrStructure() {
    QDir dir(temp_dir_->path());

    QVERIFY(dir.mkdir("test.zarr"));
    QVERIFY(dir.mkdir("test.zarr/intensities"));
    QVERIFY(dir.mkdir("test.zarr/wavelength"));
}

void TestZarrManager::CreateMetadataFiles() {
    // Create intensities/.zarray
    {
        QJsonObject zarray;
        zarray["shape"] = QJsonArray{kTestRows, kTestCols, kTestWavelengths};
        zarray["chunks"] = QJsonArray{1, 1, kTestWavelengths};
        zarray["dtype"] = "<f4";
        zarray["order"] = "C";
        zarray["fill_value"] = 0;

        QJsonObject compressor;
        compressor["id"] = "blosc";
        compressor["cname"] = "zstd";
        compressor["clevel"] = 5;
        compressor["shuffle"] = 1;
        zarray["compressor"] = compressor;

        QJsonDocument doc(zarray);
        QFile file(test_zarr_path_ + "/intensities/.zarray");
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(doc.toJson());
        file.close();
    }

    // Create wavelength/.zarray
    {
        QJsonObject zarray;
        zarray["shape"] = QJsonArray{kTestWavelengths};
        zarray["chunks"] = QJsonArray{kTestWavelengths};
        zarray["dtype"] = "<f8";
        zarray["order"] = "C";
        zarray["fill_value"] = 0;

        QJsonObject compressor;
        compressor["id"] = "blosc";
        compressor["cname"] = "zstd";
        compressor["clevel"] = 5;
        zarray["compressor"] = compressor;

        QJsonDocument doc(zarray);
        QFile file(test_zarr_path_ + "/wavelength/.zarray");
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(doc.toJson());
        file.close();
    }

    // Create .zattrs
    {
        QJsonObject zattrs;
        zattrs["start_voltage_x"] = -1.0;
        zattrs["end_voltage_x"] = 1.0;
        zattrs["start_voltage_y"] = -2.0;
        zattrs["end_voltage_y"] = 2.0;
        zattrs["step_x"] = 2.0 / kTestCols;
        zattrs["step_y"] = 4.0 / kTestRows;
        zattrs["measurement_name"] = "Test Measurement";

        QJsonDocument doc(zattrs);
        QFile file(test_zarr_path_ + "/.zattrs");
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(doc.toJson());
        file.close();
    }
}

void TestZarrManager::CreateWavelengthData() {
    QVector<double> wavelengths;
    for (int i = 0; i < kTestWavelengths; ++i) {
        wavelengths.append(400.0 + i * 4.0);
    }

    QByteArray data = CreateDoubleArray(wavelengths);
    QByteArray compressed = CompressData(data);

    QFile file(test_zarr_path_ + "/wavelength/0");
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(compressed);
    file.close();
}

void TestZarrManager::CreateIntensityChunks() {
    for (int row = 0; row < kTestRows; ++row) {
        for (int col = 0; col < kTestCols; ++col) {
            QVector<float> spectrum;
            for (int wl = 0; wl < kTestWavelengths; ++wl) {
                float value = static_cast<float>(row * 100 + col * 10 + wl);
                spectrum.append(value);
            }

            QByteArray data = CreateFloatArray(spectrum);
            QByteArray compressed = CompressData(data);

            QString chunk_path = QString("%1/intensities/%2.%3.0")
                                     .arg(test_zarr_path_)
                                     .arg(row)
                                     .arg(col);

            QFile file(chunk_path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(compressed);
            file.close();
        }
    }
}

QByteArray TestZarrManager::CompressData(const QByteArray& data) {
    size_t compressed_size = data.size() + BLOSC_MAX_OVERHEAD;
    QByteArray compressed;
    compressed.resize(compressed_size);

    int result = blosc_compress(
        5,
        BLOSC_SHUFFLE,
        sizeof(float),
        data.size(),
        data.data(),
        compressed.data(),
        compressed_size
        );

    if (result <= 0) {
        return QByteArray();
    }

    compressed.resize(result);
    return compressed;
}

QByteArray TestZarrManager::CreateFloatArray(const QVector<float>& values) {
    QByteArray data;
    data.resize(values.size() * sizeof(float));

    float* ptr = reinterpret_cast<float*>(data.data());
    for (int i = 0; i < values.size(); ++i) {
        ptr[i] = values[i];
    }

    return data;
}

QByteArray TestZarrManager::CreateDoubleArray(const QVector<double>& values) {
    QByteArray data;
    data.resize(values.size() * sizeof(double));

    double* ptr = reinterpret_cast<double*>(data.data());
    for (int i = 0; i < values.size(); ++i) {
        ptr[i] = values[i];
    }

    return data;
}

// ==================== Load and Close Tests ====================

void TestZarrManager::test_construction() {
    QVERIFY(manager_ != nullptr);
    QVERIFY(!manager_->isLoaded());
    QVERIFY(manager_->lastError().isEmpty());
}

void TestZarrManager::test_load_validZarr() {
    CreateCompleteZarrFile();

    bool result = manager_->load(test_zarr_path_);

    QVERIFY(result);
    QVERIFY(manager_->isLoaded());
    QVERIFY(manager_->lastError().isEmpty());
}

void TestZarrManager::test_load_nonExistentPath() {
    QString fake_path = temp_dir_->path() + "/nonexistent.zarr";

    bool result = manager_->load(fake_path);

    QVERIFY(!result);
    QVERIFY(!manager_->isLoaded());
    QVERIFY(!manager_->lastError().isEmpty());
}

void TestZarrManager::test_load_missingIntensities() {
    CreateZarrStructure();
    CreateMetadataFiles();
    CreateWavelengthData();

    QDir dir(test_zarr_path_ + "/intensities");
    dir.removeRecursively();

    bool result = manager_->load(test_zarr_path_);

    QVERIFY(!result);
    QVERIFY(!manager_->isLoaded());
}

void TestZarrManager::test_load_missingWavelength() {
    CreateZarrStructure();
    CreateMetadataFiles();
    CreateIntensityChunks();

    QDir dir(test_zarr_path_ + "/wavelength");
    dir.removeRecursively();

    bool result = manager_->load(test_zarr_path_);

    QVERIFY(!result);
    QVERIFY(!manager_->isLoaded());
}

void TestZarrManager::test_load_invalidMetadata() {
    CreateZarrStructure();

    QFile file(test_zarr_path_ + "/intensities/.zarray");
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("invalid json");
    file.close();

    bool result = manager_->load(test_zarr_path_);

    QVERIFY(!result);
    QVERIFY(!manager_->isLoaded());
}

void TestZarrManager::test_close_afterLoad() {
    CreateCompleteZarrFile();

    QVERIFY(manager_->load(test_zarr_path_));
    QVERIFY(manager_->isLoaded());

    manager_->close();

    QVERIFY(!manager_->isLoaded());
}

void TestZarrManager::test_load_twice() {
    CreateCompleteZarrFile();

    // First load
    QVERIFY(manager_->load(test_zarr_path_));
    QVERIFY(manager_->isLoaded());

    // Get shape from first load
    QVector<qint64> shape1 = manager_->getShape();
    QCOMPARE(shape1.size(), 3);

    // Second load should work and reset state properly
    QVERIFY(manager_->load(test_zarr_path_));
    QVERIFY(manager_->isLoaded());

    // Shape should still be 3D, not corrupted
    QVector<qint64> shape2 = manager_->getShape();
    QCOMPARE(shape2.size(), 3);
    QCOMPARE(shape2, shape1);
}

// ==================== Metadata Access Tests ====================

void TestZarrManager::test_getWavelengths() {
    CreateCompleteZarrFile();
    QVERIFY(manager_->load(test_zarr_path_));

    QVector<double> wavelengths = manager_->getWavelengths();

    QCOMPARE(wavelengths.size(), kTestWavelengths);
    QCOMPARE(wavelengths.first(), 400.0);
    QCOMPARE(wavelengths.last(), 400.0 + (kTestWavelengths - 1) * 4.0);
}

void TestZarrManager::test_getShape() {
    CreateCompleteZarrFile();
    QVERIFY(manager_->load(test_zarr_path_));

    QVector<qint64> shape = manager_->getShape();

    QCOMPARE(shape.size(), 3);
    QCOMPARE(shape[0], qint64(kTestRows));
    QCOMPARE(shape[1], qint64(kTestCols));
    QCOMPARE(shape[2], qint64(kTestWavelengths));
}

void TestZarrManager::test_getGridInfo() {
    CreateCompleteZarrFile();
    QVERIFY(manager_->load(test_zarr_path_));

    GridInfo grid = manager_->getGridInfo();

    QCOMPARE(grid.rows, kTestRows);
    QCOMPARE(grid.cols, kTestCols);
    QCOMPARE(grid.nWavelengths, kTestWavelengths);
    QCOMPARE(grid.startVoltageX, -1.0);
    QCOMPARE(grid.endVoltageX, 1.0);
    QCOMPARE(grid.startVoltageY, -2.0);
    QCOMPARE(grid.endVoltageY, 2.0);
}

void TestZarrManager::test_getMetadata() {
    CreateCompleteZarrFile();
    QVERIFY(manager_->load(test_zarr_path_));

    QMap<QString, QVariant> meta = manager_->getMetadata();

    QVERIFY(meta.contains("rows"));
    QVERIFY(meta.contains("cols"));
    QVERIFY(meta.contains("n_wavelengths"));
    QCOMPARE(meta["rows"].toInt(), kTestRows);
    QCOMPARE(meta["cols"].toInt(), kTestCols);
}

void TestZarrManager::test_getSummary() {
    CreateCompleteZarrFile();
    QVERIFY(manager_->load(test_zarr_path_));

    QString summary = manager_->getSummary();

    QVERIFY(!summary.isEmpty());
    QVERIFY(summary.contains("Zarr Metadata Summary"));
    QVERIFY(summary.contains(QString::number(kTestRows)));
    QVERIFY(summary.contains(QString::number(kTestCols)));
}

// ==================== Data Access Tests ====================

void TestZarrManager::test_getSpectrum_validPixel() {
    CreateCompleteZarrFile();
    QVERIFY(manager_->load(test_zarr_path_));

    auto result = manager_->getSpectrum(5, 5);

    QVERIFY(!result.first.isEmpty());
    QVERIFY(!result.second.isEmpty());
    QCOMPARE(result.first.size(), kTestWavelengths);
    QCOMPARE(result.second.size(), kTestWavelengths);
}

void TestZarrManager::test_getSpectrum_invalidPixel() {
    CreateCompleteZarrFile();
    QVERIFY(manager_->load(test_zarr_path_));

    auto result = manager_->getSpectrum(-1, 5);

    QVERIFY(result.first.isEmpty());
    QVERIFY(result.second.isEmpty());
    QVERIFY(!manager_->lastError().isEmpty());
}

void TestZarrManager::test_getSpectrum_outOfBounds() {
    CreateCompleteZarrFile();
    QVERIFY(manager_->load(test_zarr_path_));

    auto result = manager_->getSpectrum(100, 100);

    QVERIFY(result.first.isEmpty());
    QVERIFY(result.second.isEmpty());
}

void TestZarrManager::test_getPixelSpectrum() {
    CreateCompleteZarrFile();
    QVERIFY(manager_->load(test_zarr_path_));

    QVector<float> spectrum = manager_->getPixelSpectrum(3, 4);

    QCOMPARE(spectrum.size(), kTestWavelengths);

    float expected_first = 3.0f * 100 + 4.0f * 10 + 0.0f;
    QCOMPARE(spectrum[0], expected_first);
}

void TestZarrManager::test_getVoltage() {
    CreateCompleteZarrFile();
    QVERIFY(manager_->load(test_zarr_path_));

    auto voltage = manager_->getVoltage(0, 0);

    QCOMPARE(voltage.first, -1.0);
    QCOMPARE(voltage.second, -2.0);
}

void TestZarrManager::test_getSpectrum_multiplePixels() {
    CreateCompleteZarrFile();
    QVERIFY(manager_->load(test_zarr_path_));

    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) {
            auto result = manager_->getSpectrum(col, row);

            QVERIFY(!result.first.isEmpty());
            QVERIFY(!result.second.isEmpty());
            QCOMPARE(result.second.size(), kTestWavelengths);
        }
    }
}

// ==================== Chunk Caching Tests ====================

void TestZarrManager::test_chunkCache_basic() {
    CreateCompleteZarrFile();
    QVERIFY(manager_->load(test_zarr_path_));

    QVector<float> spectrum1 = manager_->getPixelSpectrum(0, 0);
    QVERIFY(!spectrum1.isEmpty());

    QVector<float> spectrum2 = manager_->getPixelSpectrum(0, 0);
    QVERIFY(!spectrum2.isEmpty());

    QCOMPARE(spectrum1, spectrum2);
}

void TestZarrManager::test_chunkCache_eviction() {
    CreateCompleteZarrFile();
    QVERIFY(manager_->load(test_zarr_path_));

    for (int i = 0; i < kTestRows * kTestCols; ++i) {
        int row = i / kTestCols;
        int col = i % kTestCols;

        QVector<float> spectrum = manager_->getPixelSpectrum(row, col);
        QVERIFY(!spectrum.isEmpty());
    }

    QVector<float> spectrum = manager_->getPixelSpectrum(0, 0);
    QVERIFY(!spectrum.isEmpty());
}

void TestZarrManager::test_chunkCache_clear() {
    CreateCompleteZarrFile();
    QVERIFY(manager_->load(test_zarr_path_));

    QVector<float> spectrum1 = manager_->getPixelSpectrum(5, 5);
    QVERIFY(!spectrum1.isEmpty());

    manager_->close();

    QVERIFY(!manager_->isLoaded());
}

// ==================== Worker Creation Tests ====================

void TestZarrManager::test_createHeatmapWorker() {
    CreateCompleteZarrFile();
    QVERIFY(manager_->load(test_zarr_path_));

    HeatmapLoadWorker* worker = manager_->createHeatmapWorker(400.0, 500.0, 5);

    QVERIFY(worker != nullptr);
    delete worker;
}

void TestZarrManager::test_createHeatmapWithBackgroundWorker() {
    CreateCompleteZarrFile();
    QVERIFY(manager_->load(test_zarr_path_));

    HeatmapWithBackgroundLoadWorker* worker =
        manager_->createHeatmapWithBackgroundWorker(400.0, 500.0, 5, 5, 2);

    QVERIFY(worker != nullptr);
    delete worker;
}

void TestZarrManager::test_createWorker_notLoaded() {
    HeatmapLoadWorker* worker = manager_->createHeatmapWorker(400.0, 500.0);

    QVERIFY(worker == nullptr);
}

void TestZarrManager::test_createWorker_invalidBackground() {
    CreateCompleteZarrFile();
    QVERIFY(manager_->load(test_zarr_path_));

    HeatmapWithBackgroundLoadWorker* worker =
        manager_->createHeatmapWithBackgroundWorker(400.0, 500.0, 100, 100);

    QVERIFY(worker == nullptr);
}

// ==================== Validation Tests ====================

void TestZarrManager::test_validateIndices() {
    CreateCompleteZarrFile();
    QVERIFY(manager_->load(test_zarr_path_));

    QVERIFY(manager_->validateIndices(0, 0));
    QVERIFY(manager_->validateIndices(kTestCols - 1, kTestRows - 1));
    QVERIFY(manager_->validateIndices(5, 5));

    QVERIFY(!manager_->validateIndices(-1, 0));
    QVERIFY(!manager_->validateIndices(0, -1));
    QVERIFY(!manager_->validateIndices(kTestCols, 0));
    QVERIFY(!manager_->validateIndices(0, kTestRows));
}

void TestZarrManager::test_validateWavelengthRange() {
    CreateCompleteZarrFile();
    QVERIFY(manager_->load(test_zarr_path_));

    QVERIFY(manager_->validateWavelengthRange(400.0, 500.0));
    QVERIFY(manager_->validateWavelengthRange(420.0, 480.0));

    QVERIFY(!manager_->validateWavelengthRange(500.0, 400.0));
    QVERIFY(!manager_->validateWavelengthRange(600.0, 700.0));
}

// ==================== Error Handling Tests ====================

void TestZarrManager::test_errorMessages() {
    QString fake_path = temp_dir_->path() + "/fake.zarr";

    manager_->load(fake_path);

    QVERIFY(!manager_->lastError().isEmpty());
}

void TestZarrManager::test_getSpectrum_notLoaded() {
    auto result = manager_->getSpectrum(0, 0);

    QVERIFY(result.first.isEmpty());
    QVERIFY(result.second.isEmpty());
    QVERIFY(!manager_->lastError().isEmpty());
}

// ==================== Main ====================

QTEST_MAIN(TestZarrManager)
#include "test_ZarrManager.moc"
