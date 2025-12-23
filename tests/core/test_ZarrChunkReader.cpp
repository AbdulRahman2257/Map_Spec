#include <QtTest/QtTest>
#include <QObject>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <QSysInfo>
#include <blosc.h>
#include "Map_Spec/core/ZarrChunkReader.h"

using namespace Map_Spec::core;

/**
 * @brief Test suite for ZarrChunkReader
 *
 * Tests:
 * - Chunk file path building
 * - Reading uncompressed chunks
 * - Reading compressed chunks (Blosc)
 * - Blosc detection and decompression
 * - Binary to float/double conversion
 * - Endianness handling
 * - Error handling
 */
class TestZarrChunkReader : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void init();
    void cleanup();

    // Basic functionality tests
    void test_construction();
    void test_isBloscCompressed_validBlosc();
    void test_isBloscCompressed_notCompressed();
    void test_isBloscCompressed_emptyData();
    void test_isBloscCompressed_tooSmall();

    // Binary conversion tests - little endian
    void test_binaryToFloats_littleEndian_f4();
    void test_binaryToFloats_littleEndian_multipleValues();
    void test_binaryToDoubles_littleEndian_f8();
    void test_binaryToDoubles_littleEndian_f4_to_double();

    // Binary conversion tests - big endian
    void test_binaryToFloats_bigEndian_f4();
    void test_binaryToDoubles_bigEndian_f8();

    // Binary conversion tests - edge cases
    void test_binaryToFloats_emptyData();
    void test_binaryToFloats_invalidDtype();
    void test_binaryToFloats_insufficientData();

    // File reading tests
    void test_readChunkFile_success();
    void test_readChunkFile_nonExistent();
    void test_readChunkFile_emptyFile();
    void test_readChunkFile_multipleCoordinates();
    void test_readChunkFile_singleCoordinate();

    // Blosc decompression tests
    void test_decompressBlosc_validData();
    void test_decompressBlosc_uncompressedData();
    void test_decompressBlosc_emptyData();
    void test_decompressBlosc_invalidHeader();
    void test_decompressBlosc_corruptedData();

    // Integration tests
    void test_readAndDecompress_workflow();
    void test_readDecompressConvert_fullWorkflow();
    void test_multipleChunks_workflow();

private:
    ZarrChunkReader* reader_;
    QTemporaryDir* temp_dir_;
    QString test_zarr_path_;

    // Helper methods
    void CreateTestZarrStructure();
    void CreateTestChunkFile(const QString& dataset_name,
                             const QVector<int>& coords,
                             const QByteArray& data);
    QByteArray CreateTestFloatData(const QVector<float>& values,
                                   bool little_endian = true);
    QByteArray CreateTestDoubleData(const QVector<double>& values,
                                    bool little_endian = true);
    QByteArray CompressWithBlosc(const QByteArray& data);
    void ByteSwap(void* data, size_t element_size, size_t count);
};

// ==================== Test Case Setup ====================

void TestZarrChunkReader::initTestCase() {
    qDebug() << "\n========================================";
    qDebug() << "Starting ZarrChunkReader Test Suite";
    qDebug() << "========================================\n";
}

void TestZarrChunkReader::cleanupTestCase() {
    qDebug() << "\n========================================";
    qDebug() << "Finished ZarrChunkReader Test Suite";
    qDebug() << "========================================\n";
}

void TestZarrChunkReader::init() {
    reader_ = new ZarrChunkReader();

    temp_dir_ = new QTemporaryDir();
    QVERIFY(temp_dir_->isValid());

    test_zarr_path_ = temp_dir_->path() + "/test.zarr";
    CreateTestZarrStructure();
}

void TestZarrChunkReader::cleanup() {
    delete reader_;
    reader_ = nullptr;

    delete temp_dir_;
    temp_dir_ = nullptr;
}

// ==================== Helper Methods ====================

void TestZarrChunkReader::CreateTestZarrStructure() {
    QDir dir(temp_dir_->path());

    QVERIFY(dir.mkdir("test.zarr"));
    QVERIFY(dir.mkdir("test.zarr/intensities"));
    QVERIFY(dir.mkdir("test.zarr/wavelength"));
}

void TestZarrChunkReader::CreateTestChunkFile(
    const QString& dataset_name,
    const QVector<int>& coords,
    const QByteArray& data) {
    QString chunk_name;
    for (int i = 0; i < coords.size(); ++i) {
        if (i > 0) chunk_name += ".";
        chunk_name += QString::number(coords[i]);
    }

    QString chunk_path = test_zarr_path_ + "/" + dataset_name + "/" + chunk_name;

    QFile file(chunk_path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(data), static_cast<qint64>(data.size()));
    file.close();
}

QByteArray TestZarrChunkReader::CreateTestFloatData(
    const QVector<float>& values,
    bool little_endian) {
    QByteArray data;
    data.resize(values.size() * sizeof(float));

    float* ptr = reinterpret_cast<float*>(data.data());
    for (int i = 0; i < values.size(); ++i) {
        ptr[i] = values[i];
    }

    bool system_is_little_endian = (QSysInfo::ByteOrder == QSysInfo::LittleEndian);
    if (system_is_little_endian != little_endian) {
        ByteSwap(ptr, sizeof(float), values.size());
    }

    return data;
}

QByteArray TestZarrChunkReader::CreateTestDoubleData(
    const QVector<double>& values,
    bool little_endian) {
    QByteArray data;
    data.resize(values.size() * sizeof(double));

    double* ptr = reinterpret_cast<double*>(data.data());
    for (int i = 0; i < values.size(); ++i) {
        ptr[i] = values[i];
    }

    bool system_is_little_endian = (QSysInfo::ByteOrder == QSysInfo::LittleEndian);
    if (system_is_little_endian != little_endian) {
        ByteSwap(ptr, sizeof(double), values.size());
    }

    return data;
}

QByteArray TestZarrChunkReader::CompressWithBlosc(const QByteArray& data) {
    if (data.isEmpty()) {
        return QByteArray();
    }

    size_t compressed_size = data.size() + BLOSC_MAX_OVERHEAD;
    QByteArray compressed;
    compressed.resize(compressed_size);

    int result = blosc_compress(
        5,                          // compression level
        BLOSC_SHUFFLE,              // shuffle
        sizeof(float),              // type size
        data.size(),                // input size
        data.data(),                // input data
        compressed.data(),          // output buffer
        compressed_size             // output size
        );

    if (result <= 0) {
        qWarning() << "Blosc compression failed";
        return QByteArray();
    }

    compressed.resize(result);
    return compressed;
}

void TestZarrChunkReader::ByteSwap(void* data, size_t element_size, size_t count) {
    char* bytes = static_cast<char*>(data);

    for (size_t i = 0; i < count; ++i) {
        char* element = bytes + (i * element_size);

        for (size_t j = 0; j < element_size / 2; ++j) {
            std::swap(element[j], element[element_size - 1 - j]);
        }
    }
}

// ==================== Basic Functionality Tests ====================

void TestZarrChunkReader::test_construction() {
    QVERIFY(reader_ != nullptr);
    QVERIFY(reader_->lastError().isEmpty());
}

void TestZarrChunkReader::test_isBloscCompressed_validBlosc() {
    QVector<float> test_data = {1.0f, 2.0f, 3.0f};
    QByteArray binary = CreateTestFloatData(test_data);
    QByteArray compressed = CompressWithBlosc(binary);

    QVERIFY(!compressed.isEmpty());
    QVERIFY(reader_->isBloscCompressed(compressed));
}

void TestZarrChunkReader::test_isBloscCompressed_notCompressed() {
    QByteArray normal_data("This is not Blosc compressed data");
    QVERIFY(!reader_->isBloscCompressed(normal_data));
}

void TestZarrChunkReader::test_isBloscCompressed_emptyData() {
    QByteArray empty_data;
    QVERIFY(!reader_->isBloscCompressed(empty_data));
}

void TestZarrChunkReader::test_isBloscCompressed_tooSmall() {
    QByteArray small_data;
    small_data.resize(3);
    small_data[0] = 0x02;
    small_data[1] = 0x01;
    small_data[2] = 0x00;

    QVERIFY(!reader_->isBloscCompressed(small_data));
}

// ==================== Binary Conversion Tests - Little Endian ====================

void TestZarrChunkReader::test_binaryToFloats_littleEndian_f4() {
    QVector<float> test_values = {1.0f, 2.5f, 3.14f, -1.5f, 0.0f};
    QByteArray binary = CreateTestFloatData(test_values, true);

    QVector<float> result = reader_->binaryToFloats(binary, "<f4");

    QCOMPARE(result.size(), test_values.size());
    for (int i = 0; i < test_values.size(); ++i) {
        QCOMPARE(result[i], test_values[i]);
    }

    QVERIFY(reader_->lastError().isEmpty());
}

void TestZarrChunkReader::test_binaryToFloats_littleEndian_multipleValues() {
    QVector<float> test_values;
    for (int i = 0; i < 100; ++i) {
        test_values.append(static_cast<float>(i) * 0.1f);
    }

    QByteArray binary = CreateTestFloatData(test_values, true);
    QVector<float> result = reader_->binaryToFloats(binary, "<f4");

    QCOMPARE(result.size(), test_values.size());
    for (int i = 0; i < test_values.size(); ++i) {
        QCOMPARE(result[i], test_values[i]);
    }
}

void TestZarrChunkReader::test_binaryToDoubles_littleEndian_f8() {
    QVector<double> test_values = {1.0, 2.5, 3.14159, -1.5, 0.0};
    QByteArray binary = CreateTestDoubleData(test_values, true);

    QVector<double> result = reader_->binaryToDoubles(binary, "<f8");

    QCOMPARE(result.size(), test_values.size());
    for (int i = 0; i < test_values.size(); ++i) {
        QCOMPARE(result[i], test_values[i]);
    }
}

void TestZarrChunkReader::test_binaryToDoubles_littleEndian_f4_to_double() {
    QVector<float> test_values = {1.0f, 2.5f, 3.14f};
    QByteArray binary = CreateTestFloatData(test_values, true);

    QVector<double> result = reader_->binaryToDoubles(binary, "<f4");

    QCOMPARE(result.size(), test_values.size());
    for (int i = 0; i < test_values.size(); ++i) {
        QCOMPARE(result[i], static_cast<double>(test_values[i]));
    }
}

// ==================== Binary Conversion Tests - Big Endian ====================

void TestZarrChunkReader::test_binaryToFloats_bigEndian_f4() {
    QVector<float> test_values = {1.0f, 2.5f, 3.14f, -1.5f};
    QByteArray binary = CreateTestFloatData(test_values, false);

    QVector<float> result = reader_->binaryToFloats(binary, ">f4");

    QCOMPARE(result.size(), test_values.size());
    for (int i = 0; i < test_values.size(); ++i) {
        QCOMPARE(result[i], test_values[i]);
    }
}

void TestZarrChunkReader::test_binaryToDoubles_bigEndian_f8() {
    QVector<double> test_values = {1.0, 2.5, 3.14159};
    QByteArray binary = CreateTestDoubleData(test_values, false);

    QVector<double> result = reader_->binaryToDoubles(binary, ">f8");

    QCOMPARE(result.size(), test_values.size());
    for (int i = 0; i < test_values.size(); ++i) {
        QCOMPARE(result[i], test_values[i]);
    }
}

// ==================== Binary Conversion Tests - Edge Cases ====================

void TestZarrChunkReader::test_binaryToFloats_emptyData() {
    QByteArray empty_data;
    QVector<float> result = reader_->binaryToFloats(empty_data, "<f4");

    QVERIFY(result.isEmpty());
    QVERIFY(!reader_->lastError().isEmpty());
    QVERIFY(reader_->lastError().contains("Empty binary data"));
}

void TestZarrChunkReader::test_binaryToFloats_invalidDtype() {
    QVector<float> test_values = {1.0f, 2.0f};
    QByteArray binary = CreateTestFloatData(test_values);

    reader_->clearError();
    QVector<float> result = reader_->binaryToFloats(binary, "invalid_dtype");

    QVERIFY(result.isEmpty());
    QVERIFY(!reader_->lastError().isEmpty());
}

void TestZarrChunkReader::test_binaryToFloats_insufficientData() {
    QByteArray insufficient_data;
    insufficient_data.resize(3);

    QVector<float> result = reader_->binaryToFloats(insufficient_data, "<f4");

    QCOMPARE(result.size(), 0);
}

// ==================== File Reading Tests ====================

void TestZarrChunkReader::test_readChunkFile_success() {
    QVector<float> test_data = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f};
    QByteArray binary = CreateTestFloatData(test_data);

    CreateTestChunkFile("intensities", {0, 0, 0}, binary);

    QByteArray result = reader_->readChunkFile(
        test_zarr_path_,
        "intensities",
        {0, 0, 0}
        );

    QVERIFY(!result.isEmpty());
    QCOMPARE(result.size(), binary.size());
    QCOMPARE(result, binary);
    QVERIFY(reader_->lastError().isEmpty());
}

void TestZarrChunkReader::test_readChunkFile_nonExistent() {
    QByteArray result = reader_->readChunkFile(
        test_zarr_path_,
        "intensities",
        {99, 99, 99}
        );

    QVERIFY(result.isEmpty());
    QVERIFY(!reader_->lastError().isEmpty());
    QVERIFY(reader_->lastError().contains("Failed to open"));
}

void TestZarrChunkReader::test_readChunkFile_emptyFile() {
    CreateTestChunkFile("intensities", {1, 1, 0}, QByteArray());

    QByteArray result = reader_->readChunkFile(
        test_zarr_path_,
        "intensities",
        {1, 1, 0}
        );

    QVERIFY(result.isEmpty());
    QVERIFY(!reader_->lastError().isEmpty());
}

void TestZarrChunkReader::test_readChunkFile_multipleCoordinates() {
    QVector<float> test_data = {10.0f, 20.0f, 30.0f};
    QByteArray binary = CreateTestFloatData(test_data);

    CreateTestChunkFile("intensities", {2, 3, 1}, binary);

    QByteArray result = reader_->readChunkFile(
        test_zarr_path_,
        "intensities",
        {2, 3, 1}
        );

    QVERIFY(!result.isEmpty());
    QCOMPARE(result, binary);
}

void TestZarrChunkReader::test_readChunkFile_singleCoordinate() {
    QVector<double> test_data = {400.0, 450.0, 500.0};
    QByteArray binary = CreateTestDoubleData(test_data);

    CreateTestChunkFile("wavelength", {0}, binary);

    QByteArray result = reader_->readChunkFile(
        test_zarr_path_,
        "wavelength",
        {0}
        );

    QVERIFY(!result.isEmpty());
    QCOMPARE(result, binary);
}

// ==================== Blosc Decompression Tests ====================

void TestZarrChunkReader::test_decompressBlosc_validData() {
    QVector<float> test_data = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f};
    QByteArray original = CreateTestFloatData(test_data);
    QByteArray compressed = CompressWithBlosc(original);

    QVERIFY(!compressed.isEmpty());
    QVERIFY(compressed.size() < original.size() || compressed.size() <= original.size() + BLOSC_MAX_OVERHEAD);

    QByteArray decompressed = reader_->decompressBlosc(compressed);

    QVERIFY(!decompressed.isEmpty());
    QCOMPARE(decompressed.size(), original.size());
    QCOMPARE(decompressed, original);
    QVERIFY(reader_->lastError().isEmpty());
}

void TestZarrChunkReader::test_decompressBlosc_uncompressedData() {
    QByteArray uncompressed_data("Not compressed data");
    QByteArray result = reader_->decompressBlosc(uncompressed_data);

    QCOMPARE(result, uncompressed_data);
}

void TestZarrChunkReader::test_decompressBlosc_emptyData() {
    QByteArray empty_data;
    QByteArray result = reader_->decompressBlosc(empty_data);

    QVERIFY(result.isEmpty());
    QVERIFY(!reader_->lastError().isEmpty());
}

void TestZarrChunkReader::test_decompressBlosc_invalidHeader() {
    QByteArray invalid_data;
    invalid_data.resize(16);
    invalid_data[0] = 0x02;
    invalid_data[1] = 0x01;

    for (int i = 2; i < 16; ++i) {
        invalid_data[i] = 0x00;
    }

    QByteArray result = reader_->decompressBlosc(invalid_data);

    QVERIFY(result.isEmpty());
    QVERIFY(!reader_->lastError().isEmpty());
}

void TestZarrChunkReader::test_decompressBlosc_corruptedData() {
    QVector<float> test_data = {1.0f, 2.0f, 3.0f};
    QByteArray original = CreateTestFloatData(test_data);
    QByteArray compressed = CompressWithBlosc(original);

    // Corrupt the header instead of data to ensure failure
    if (compressed.size() > 4) {
        // Corrupt the version byte to make header invalid
        compressed[2] = 0xFF;
        compressed[3] = 0xFF;
    }

    QByteArray result = reader_->decompressBlosc(compressed);

    // Either decompression fails (empty result) or produces incorrect data
    bool is_error = result.isEmpty() || !reader_->lastError().isEmpty() || result != original;
    QVERIFY(is_error);
}

// ==================== Integration Tests ====================

void TestZarrChunkReader::test_readAndDecompress_workflow() {
    QVector<float> test_values = {10.0f, 20.0f, 30.0f, 40.0f, 50.0f};
    QByteArray original = CreateTestFloatData(test_values);
    QByteArray compressed = CompressWithBlosc(original);

    CreateTestChunkFile("intensities", {0, 0, 0}, compressed);

    QByteArray chunk_data = reader_->readChunkFile(
        test_zarr_path_,
        "intensities",
        {0, 0, 0}
        );
    QVERIFY(!chunk_data.isEmpty());

    QByteArray decompressed = reader_->decompressBlosc(chunk_data);
    QVERIFY(!decompressed.isEmpty());

    QCOMPARE(decompressed, original);
}

void TestZarrChunkReader::test_readDecompressConvert_fullWorkflow() {
    QVector<float> test_values = {1.5f, 2.5f, 3.5f, 4.5f};
    QByteArray original = CreateTestFloatData(test_values);
    QByteArray compressed = CompressWithBlosc(original);

    CreateTestChunkFile("intensities", {5, 5, 0}, compressed);

    QByteArray chunk_data = reader_->readChunkFile(
        test_zarr_path_,
        "intensities",
        {5, 5, 0}
        );
    QVERIFY(!chunk_data.isEmpty());

    QByteArray decompressed = reader_->decompressBlosc(chunk_data);
    QVERIFY(!decompressed.isEmpty());

    QVector<float> result = reader_->binaryToFloats(decompressed, "<f4");

    QCOMPARE(result.size(), test_values.size());
    for (int i = 0; i < test_values.size(); ++i) {
        QCOMPARE(result[i], test_values[i]);
    }
}

void TestZarrChunkReader::test_multipleChunks_workflow() {
    QVector<float> chunk1_data = {1.0f, 2.0f, 3.0f};
    QVector<float> chunk2_data = {4.0f, 5.0f, 6.0f};
    QVector<float> chunk3_data = {7.0f, 8.0f, 9.0f};

    CreateTestChunkFile("intensities", {0, 0, 0}, CreateTestFloatData(chunk1_data));
    CreateTestChunkFile("intensities", {0, 1, 0}, CreateTestFloatData(chunk2_data));
    CreateTestChunkFile("intensities", {1, 0, 0}, CreateTestFloatData(chunk3_data));

    QByteArray data1 = reader_->readChunkFile(test_zarr_path_, "intensities", {0, 0, 0});
    QVector<float> result1 = reader_->binaryToFloats(data1, "<f4");
    QCOMPARE(result1, chunk1_data);

    QByteArray data2 = reader_->readChunkFile(test_zarr_path_, "intensities", {0, 1, 0});
    QVector<float> result2 = reader_->binaryToFloats(data2, "<f4");
    QCOMPARE(result2, chunk2_data);

    QByteArray data3 = reader_->readChunkFile(test_zarr_path_, "intensities", {1, 0, 0});
    QVector<float> result3 = reader_->binaryToFloats(data3, "<f4");
    QCOMPARE(result3, chunk3_data);
}

// ==================== Main ====================

QTEST_MAIN(TestZarrChunkReader)
#include "test_ZarrChunkReader.moc"
