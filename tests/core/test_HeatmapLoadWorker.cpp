// tests/core/test_HeatmapLoadWorker.cpp
#include <QtTest/QtTest>
#include <QObject>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QSignalSpy>
#include <blosc.h>
#include "Map_Spec/core/HeatmapLoadWorker.h"
#include "Map_Spec/core/ZarrManager.h"

using namespace Map_Spec::core;

/**
 * @brief Test suite for HeatmapLoadWorker
 *
 * Tests:
 * - Basic worker functionality
 * - Progressive loading
 * - Signal emission
 * - Cancellation
 * - Background correction
 * - Error handling
 */
class TestHeatmapLoadWorker : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void init();
    void cleanup();

    // Basic HeatmapLoadWorker tests
    void test_construction();
    void test_run_complete();
    void test_signals_chunkReady();
    void test_signals_progress();
    void test_signals_finished();
    void test_cancellation();
    void test_wavelengthRange();
    void test_chunkSize();
    void test_invalidZarrManager();

    // HeatmapWithBackgroundLoadWorker tests
    void test_backgroundWorker_construction();
    void test_backgroundWorker_run_complete();
    void test_backgroundWorker_contrastCalculation();
    void test_backgroundWorker_signals();
    void test_backgroundWorker_cancellation();
    void test_backgroundWorker_invalidBackground();

    // Integration tests
    void test_multipleWorkers_sequential();
    void test_workerDeletion_duringRun();

private:
    ZarrManager* manager_;
    QTemporaryDir* temp_dir_;
    QString test_zarr_path_;

    static constexpr int kTestRows = 20;
    static constexpr int kTestCols = 20;
    static constexpr int kTestWavelengths = 100;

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

void TestHeatmapLoadWorker::initTestCase() {
    qDebug() << "\n========================================";
    qDebug() << "Starting HeatmapLoadWorker Test Suite";
    qDebug() << "========================================\n";
}

void TestHeatmapLoadWorker::cleanupTestCase() {
    qDebug() << "\n========================================";
    qDebug() << "Finished HeatmapLoadWorker Test Suite";
    qDebug() << "========================================\n";
}

void TestHeatmapLoadWorker::init() {
    manager_ = new ZarrManager();

    temp_dir_ = new QTemporaryDir();
    QVERIFY(temp_dir_->isValid());

    test_zarr_path_ = temp_dir_->path() + "/test.zarr";
    CreateCompleteZarrFile();

    QVERIFY(manager_->load(test_zarr_path_));
}

void TestHeatmapLoadWorker::cleanup() {
    if (manager_ && manager_->isLoaded()) {
        manager_->close();
    }
    delete manager_;
    manager_ = nullptr;

    delete temp_dir_;
    temp_dir_ = nullptr;
}

// ==================== Helper Methods ====================

void TestHeatmapLoadWorker::CreateCompleteZarrFile() {
    CreateZarrStructure();
    CreateMetadataFiles();
    CreateWavelengthData();
    CreateIntensityChunks();
}

void TestHeatmapLoadWorker::CreateZarrStructure() {
    QDir dir(temp_dir_->path());
    QVERIFY(dir.mkdir("test.zarr"));
    QVERIFY(dir.mkdir("test.zarr/intensities"));
    QVERIFY(dir.mkdir("test.zarr/wavelength"));
}

void TestHeatmapLoadWorker::CreateMetadataFiles() {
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

void TestHeatmapLoadWorker::CreateWavelengthData() {
    QVector<double> wavelengths;
    for (int i = 0; i < kTestWavelengths; ++i) {
        wavelengths.append(400.0 + i * 2.0);
    }

    QByteArray data = CreateDoubleArray(wavelengths);
    QByteArray compressed = CompressData(data);

    QFile file(test_zarr_path_ + "/wavelength/0");
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(compressed);
    file.close();
}

void TestHeatmapLoadWorker::CreateIntensityChunks() {
    for (int row = 0; row < kTestRows; ++row) {
        for (int col = 0; col < kTestCols; ++col) {
            QVector<float> spectrum;
            for (int wl = 0; wl < kTestWavelengths; ++wl) {
                double wavelength = 400.0 + wl * 2.0;
                float intensity = 1000.0f + row * 10.0f + col * 1.0f +
                                  (wavelength - 400.0f) * 0.1f;
                spectrum.append(intensity);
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

QByteArray TestHeatmapLoadWorker::CompressData(const QByteArray& data) {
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

QByteArray TestHeatmapLoadWorker::CreateFloatArray(const QVector<float>& values) {
    QByteArray data;
    data.resize(values.size() * sizeof(float));

    float* ptr = reinterpret_cast<float*>(data.data());
    for (int i = 0; i < values.size(); ++i) {
        ptr[i] = values[i];
    }

    return data;
}

QByteArray TestHeatmapLoadWorker::CreateDoubleArray(const QVector<double>& values) {
    QByteArray data;
    data.resize(values.size() * sizeof(double));

    double* ptr = reinterpret_cast<double*>(data.data());
    for (int i = 0; i < values.size(); ++i) {
        ptr[i] = values[i];
    }

    return data;
}

// ==================== Basic HeatmapLoadWorker Tests ====================

void TestHeatmapLoadWorker::test_construction() {
    HeatmapLoadWorker worker(manager_, 400.0, 500.0, 5);

    QVERIFY(!worker.isCancelled());
    QVERIFY(!worker.isRunning());
}

void TestHeatmapLoadWorker::test_run_complete() {
    HeatmapLoadWorker* worker = new HeatmapLoadWorker(manager_, 400.0, 500.0, 5);

    QSignalSpy spy_finished(worker, &HeatmapLoadWorker::finished);

    worker->start();
    QVERIFY(worker->wait(5000));

    QCOMPARE(spy_finished.count(), 1);

    QVector<float> heatmap = spy_finished.at(0).at(0).value<QVector<float>>();
    QCOMPARE(heatmap.size(), kTestRows * kTestCols);

    delete worker;
}

void TestHeatmapLoadWorker::test_signals_chunkReady() {
    HeatmapLoadWorker* worker = new HeatmapLoadWorker(manager_, 400.0, 500.0, 5);

    QSignalSpy spy_chunk(worker, &HeatmapLoadWorker::chunkReady);

    worker->start();
    QVERIFY(worker->wait(5000));

    QVERIFY(spy_chunk.count() > 0);

    int total_chunks = (kTestRows + 5 - 1) / 5;
    QCOMPARE(spy_chunk.count(), total_chunks);

    delete worker;
}

void TestHeatmapLoadWorker::test_signals_progress() {
    HeatmapLoadWorker* worker = new HeatmapLoadWorker(manager_, 400.0, 500.0, 5);

    QSignalSpy spy_progress(worker, &HeatmapLoadWorker::progress);

    worker->start();
    QVERIFY(worker->wait(5000));

    QVERIFY(spy_progress.count() > 0);

    int last_progress = spy_progress.last().at(0).toInt();
    QCOMPARE(last_progress, 100);

    delete worker;
}

void TestHeatmapLoadWorker::test_signals_finished() {
    HeatmapLoadWorker* worker = new HeatmapLoadWorker(manager_, 400.0, 500.0, 10);

    QSignalSpy spy_finished(worker, &HeatmapLoadWorker::finished);
    QSignalSpy spy_error(worker, &HeatmapLoadWorker::error);

    worker->start();
    QVERIFY(worker->wait(5000));

    QCOMPARE(spy_finished.count(), 1);
    QCOMPARE(spy_error.count(), 0);

    delete worker;
}

void TestHeatmapLoadWorker::test_cancellation() {
    HeatmapLoadWorker* worker = new HeatmapLoadWorker(manager_, 400.0, 500.0, 1);

    QSignalSpy spy_finished(worker, &HeatmapLoadWorker::finished);
    QSignalSpy spy_chunk(worker, &HeatmapLoadWorker::chunkReady);

    int chunkCount = 0;
    connect(worker, &HeatmapLoadWorker::chunkReady, worker, [worker, &chunkCount]() {
        chunkCount++;
        if (chunkCount == 2) {
            worker->cancel();
        }
    }, Qt::DirectConnection);

    worker->start();

    QVERIFY(worker->wait(2000));

    QVERIFY(worker->isCancelled());
    QVERIFY(spy_chunk.count() >= 2); 
    QVERIFY(spy_chunk.count() < kTestRows);  
    QCOMPARE(spy_finished.count(), 0);

    delete worker;
}

void TestHeatmapLoadWorker::test_wavelengthRange() {
    HeatmapLoadWorker* worker1 = new HeatmapLoadWorker(manager_, 400.0, 450.0, 10);
    HeatmapLoadWorker* worker2 = new HeatmapLoadWorker(manager_, 450.0, 500.0, 10);

    QSignalSpy spy1(worker1, &HeatmapLoadWorker::finished);
    QSignalSpy spy2(worker2, &HeatmapLoadWorker::finished);

    worker1->start();
    QVERIFY(worker1->wait(5000));

    worker2->start();
    QVERIFY(worker2->wait(5000));

    QCOMPARE(spy1.count(), 1);
    QCOMPARE(spy2.count(), 1);

    QVector<float> heatmap1 = spy1.at(0).at(0).value<QVector<float>>();
    QVector<float> heatmap2 = spy2.at(0).at(0).value<QVector<float>>();

    QVERIFY(heatmap1 != heatmap2);

    delete worker1;
    delete worker2;
}

void TestHeatmapLoadWorker::test_chunkSize() {
    HeatmapLoadWorker* worker1 = new HeatmapLoadWorker(manager_, 400.0, 500.0, 5);
    HeatmapLoadWorker* worker2 = new HeatmapLoadWorker(manager_, 400.0, 500.0, 10);

    QSignalSpy spy1(worker1, &HeatmapLoadWorker::chunkReady);
    QSignalSpy spy2(worker2, &HeatmapLoadWorker::chunkReady);

    worker1->start();
    QVERIFY(worker1->wait(5000));

    worker2->start();
    QVERIFY(worker2->wait(5000));

    QVERIFY(spy1.count() > spy2.count());

    delete worker1;
    delete worker2;
}

void TestHeatmapLoadWorker::test_invalidZarrManager() {
    HeatmapLoadWorker* worker = new HeatmapLoadWorker(nullptr, 400.0, 500.0, 5);

    QSignalSpy spy_error(worker, &HeatmapLoadWorker::error);
    QSignalSpy spy_finished(worker, &HeatmapLoadWorker::finished);

    worker->start();
    QVERIFY(worker->wait(2000));

    QCOMPARE(spy_error.count(), 1);
    QCOMPARE(spy_finished.count(), 0);

    delete worker;
}

// ==================== HeatmapWithBackgroundLoadWorker Tests ====================

void TestHeatmapLoadWorker::test_backgroundWorker_construction() {
    HeatmapWithBackgroundLoadWorker worker(manager_, 400.0, 500.0, 5, 5, 2);

    QVERIFY(!worker.isCancelled());
    QVERIFY(!worker.isRunning());
}

void TestHeatmapLoadWorker::test_backgroundWorker_run_complete() {
    HeatmapWithBackgroundLoadWorker* worker =
        new HeatmapWithBackgroundLoadWorker(manager_, 400.0, 500.0, 5, 5, 2);

    QSignalSpy spy_finished(worker, &HeatmapWithBackgroundLoadWorker::finished);

    worker->start();
    QVERIFY(worker->wait(10000));

    QCOMPARE(spy_finished.count(), 1);

    QVector<float> heatmap = spy_finished.at(0).at(0).value<QVector<float>>();
    QCOMPARE(heatmap.size(), kTestRows * kTestCols);

    delete worker;
}

void TestHeatmapLoadWorker::test_backgroundWorker_contrastCalculation() {
    HeatmapWithBackgroundLoadWorker* worker =
        new HeatmapWithBackgroundLoadWorker(manager_, 400.0, 500.0, 10, 10, 5);

    QSignalSpy spy_finished(worker, &HeatmapWithBackgroundLoadWorker::finished);

    worker->start();
    QVERIFY(worker->wait(10000));

    QCOMPARE(spy_finished.count(), 1);

    QVector<float> heatmap = spy_finished.at(0).at(0).value<QVector<float>>();

    int bg_index = 10 * kTestCols + 10;
    float bg_value = heatmap[bg_index];

    QVERIFY(qAbs(bg_value) < 1e-3);

    delete worker;
}

void TestHeatmapLoadWorker::test_backgroundWorker_signals() {
    HeatmapWithBackgroundLoadWorker* worker =
        new HeatmapWithBackgroundLoadWorker(manager_, 400.0, 500.0, 5, 5, 5);

    QSignalSpy spy_chunk(worker, &HeatmapWithBackgroundLoadWorker::chunkReady);
    QSignalSpy spy_progress(worker, &HeatmapWithBackgroundLoadWorker::progress);
    QSignalSpy spy_finished(worker, &HeatmapWithBackgroundLoadWorker::finished);

    worker->start();
    QVERIFY(worker->wait(10000));

    QVERIFY(spy_chunk.count() > 0);
    QVERIFY(spy_progress.count() > 0);
    QCOMPARE(spy_finished.count(), 1);

    delete worker;
}

void TestHeatmapLoadWorker::test_backgroundWorker_cancellation() {


    HeatmapWithBackgroundLoadWorker* worker =
        new HeatmapWithBackgroundLoadWorker(manager_, 400.0, 500.0, 5, 5, 1);

    QSignalSpy spy_finished(worker, &HeatmapWithBackgroundLoadWorker::finished);

    worker->cancel();
    QVERIFY(worker->isCancelled());

    delete worker;
    worker = new HeatmapWithBackgroundLoadWorker(manager_, 400.0, 500.0, 5, 5, 1);

    worker->start();
    worker->cancel(); 
    QVERIFY(worker->wait(2000));


    delete worker;
}

void TestHeatmapLoadWorker::test_backgroundWorker_invalidBackground() {
    HeatmapWithBackgroundLoadWorker* worker =
        new HeatmapWithBackgroundLoadWorker(manager_, 400.0, 500.0, 100, 100, 2);

    QSignalSpy spy_error(worker, &HeatmapWithBackgroundLoadWorker::error);

    worker->start();
    QVERIFY(worker->wait(2000));

    QCOMPARE(spy_error.count(), 1);

    delete worker;
}

// ==================== Integration Tests ====================

void TestHeatmapLoadWorker::test_multipleWorkers_sequential() {
    HeatmapLoadWorker* worker1 = new HeatmapLoadWorker(manager_, 400.0, 450.0, 5);
    HeatmapLoadWorker* worker2 = new HeatmapLoadWorker(manager_, 450.0, 500.0, 5);

    QSignalSpy spy1(worker1, &HeatmapLoadWorker::finished);
    QSignalSpy spy2(worker2, &HeatmapLoadWorker::finished);

    worker1->start();
    QVERIFY(worker1->wait(5000));
    QCOMPARE(spy1.count(), 1);

    worker2->start();
    QVERIFY(worker2->wait(5000));
    QCOMPARE(spy2.count(), 1);

    delete worker1;
    delete worker2;
}

void TestHeatmapLoadWorker::test_workerDeletion_duringRun() {
    HeatmapLoadWorker* worker = new HeatmapLoadWorker(manager_, 400.0, 500.0, 1);

    worker->start();

    QThread::msleep(50);

    delete worker;
}

// ==================== Main ====================

QTEST_MAIN(TestHeatmapLoadWorker)
#include "test_HeatmapLoadWorker.moc"
