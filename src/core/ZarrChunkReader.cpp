#include "Map_Spec/core/ZarrChunkReader.h"
#include <blosc.h>
#include <QFile>
#include <QDir>
#include <QDebug>
#include <QSysInfo>
#include <QThread>
#include <cstring>

namespace Map_Spec {
namespace core {

ZarrChunkReader::ZarrChunkReader(QObject* parent)
    : QObject(parent)
{
    blosc_init();

    int numThreads = QThread::idealThreadCount();
    if (numThreads < 1) numThreads = 4;
    blosc_set_nthreads(numThreads);
}

ZarrChunkReader::~ZarrChunkReader()
{
    blosc_destroy();
}

QByteArray ZarrChunkReader::readChunkFile(
    const QString& zarrPath,
    const QString& datasetName,
    const QVector<int>& chunkCoords)
{
    m_lastError.clear();

    // Build chunk file path
    QString chunkPath = buildChunkPath(zarrPath, datasetName, chunkCoords);

    // Open file
    QFile file(chunkPath);

    if (!file.open(QIODevice::ReadOnly)) {
        m_lastError = QString("Failed to open chunk file: %1").arg(chunkPath);
        qWarning() << "ERROR:" << m_lastError;
        return QByteArray();
    }

    // Get file size and pre-allocate buffer
    qint64 fileSize = file.size();
    if (fileSize == 0) {
        m_lastError = QString("Chunk file is empty: %1").arg(chunkPath);
        file.close();
        return QByteArray();
    }

    // Read all bytes at once
    QByteArray data;
    data.resize(fileSize);
    qint64 bytesRead = file.read(data.data(), fileSize);
    file.close();

    if (bytesRead != fileSize) {
        m_lastError = QString("Incomplete read: got %1 bytes, expected %2")
            .arg(bytesRead).arg(fileSize);
        qWarning() << m_lastError;
        return QByteArray();
    }

    return data;
}


bool ZarrChunkReader::isBloscCompressed(const QByteArray& data) const
{
    if (data.size() < 4) {
        return false;
    }

    return (static_cast<unsigned char>(data[0]) == 0x02) &&
           (static_cast<unsigned char>(data[1]) == 0x01);
}

QByteArray ZarrChunkReader::decompressBlosc(const QByteArray& compressed)
{
    m_lastError.clear();

    if (compressed.isEmpty()) {
        m_lastError = "Empty input data for decompression";
        return QByteArray();
    }

    // Check if actually Blosc-compressed
    if (!isBloscCompressed(compressed)) {
        return compressed;
    }

    size_t nbytes, cbytes, blocksize;
    blosc_cbuffer_sizes(compressed.data(), &nbytes, &cbytes, &blocksize);

    if (nbytes == 0) {
        m_lastError = "Invalid Blosc header: decompressed size is 0";
        qWarning() << m_lastError;
        return QByteArray();
    }

    QByteArray decompressed;
    decompressed.resize(nbytes);

    int dsize = blosc_decompress(
        compressed.data(),
        decompressed.data(),
        nbytes
    );

    if (dsize < 0) {
        m_lastError = QString("Blosc decompression failed with error code: %1").arg(dsize);
        qWarning() << m_lastError;
        return QByteArray();
    }

    if ((size_t)dsize != nbytes) {
        m_lastError = QString("Decompressed size mismatch: expected %1, got %2")
            .arg(nbytes).arg(dsize);
        qWarning() << m_lastError;
        return QByteArray();
    }

    return decompressed;
}

QVector<float> ZarrChunkReader::binaryToFloats(
    const QByteArray& binary,
    const QString& dtype)
{
    m_lastError.clear();

    if (binary.isEmpty()) {
        m_lastError = "Empty binary data";
        return QVector<float>();
    }

    int bytesPerElem = bytesPerElement(dtype);
    if (bytesPerElem == 0) {
        m_lastError = QString("Unknown dtype: %1").arg(dtype);
        qWarning() << m_lastError;
        return QVector<float>();
    }

    int numElements = binary.size() / bytesPerElem;

    QVector<float> result;
    result.resize(numElements);

    // Check if in need of byte swapping
    bool needSwap = false;
    bool systemIsLittleEndian = (QSysInfo::ByteOrder == QSysInfo::LittleEndian);
    bool dataIsLittleEndian = isLittleEndian(dtype);

    if (systemIsLittleEndian != dataIsLittleEndian) {
        needSwap = true;
    }

    // Convert based on data type
    if (dtype.contains("f4")) {
        // 32-bit float
        const float* data = reinterpret_cast<const float*>(binary.data());
        if (!needSwap) {
            std::memcpy(result.data(), data, numElements * sizeof(float));
        } else {
            for (int i = 0; i < numElements; ++i) {
                result[i] = byteSwap(data[i]);
            }
        }
    }
    else if (dtype.contains("f8")) {
        const double* data = reinterpret_cast<const double*>(binary.data());
        for (int i = 0; i < numElements; ++i) {
            double val = needSwap ? byteSwap(data[i]) : data[i];
            result[i] = static_cast<float>(val);
        }
    }
    else {
        m_lastError = QString("Unsupported dtype for float conversion: %1").arg(dtype);
        qWarning() << m_lastError;
        return QVector<float>();
    }

    return result;
}

QVector<double> ZarrChunkReader::binaryToDoubles(
    const QByteArray& binary,
    const QString& dtype)
{
    m_lastError.clear();

    if (binary.isEmpty()) {
        m_lastError = "Empty binary data";
        return QVector<double>();
    }

    int bytesPerElem = bytesPerElement(dtype);
    if (bytesPerElem == 0) {
        m_lastError = QString("Unknown dtype: %1").arg(dtype);
        qWarning() << m_lastError;
        return QVector<double>();
    }

    int numElements = binary.size() / bytesPerElem;

    QVector<double> result;
    result.resize(numElements);

    bool needSwap = false;
    bool systemIsLittleEndian = (QSysInfo::ByteOrder == QSysInfo::LittleEndian);
    bool dataIsLittleEndian = isLittleEndian(dtype);

    if (systemIsLittleEndian != dataIsLittleEndian) {
        needSwap = true;
    }

    if (dtype.contains("f4")) {
        const float* data = reinterpret_cast<const float*>(binary.data());
        for (int i = 0; i < numElements; ++i) {
            float val = needSwap ? byteSwap(data[i]) : data[i];
            result[i] = static_cast<double>(val);
        }
    }
    else if (dtype.contains("f8")) {
        const double* data = reinterpret_cast<const double*>(binary.data());
        if (!needSwap) {
            std::memcpy(result.data(), data, numElements * sizeof(double));
        } else {
            for (int i = 0; i < numElements; ++i) {
                result[i] = byteSwap(data[i]);
            }
        }
    }
    else {
        m_lastError = QString("Unsupported dtype for double conversion: %1").arg(dtype);
        qWarning() << m_lastError;
        return QVector<double>();
    }

    return result;
}

// ==================== Private Helper Methods ====================

QString ZarrChunkReader::buildChunkPath(
    const QString& zarrPath,
    const QString& datasetName,
    const QVector<int>& coords) const
{
    QDir zarrDir(zarrPath);

    // Build chunk filename from coordinates
    QString chunkName;
    for (int i = 0; i < coords.size(); ++i) {
        if (i > 0) chunkName += ".";
        chunkName += QString::number(coords[i]);
    }

    // Full path
    QString fullPath = zarrDir.filePath(datasetName + "/" + chunkName);

    return fullPath;
}


bool ZarrChunkReader::isLittleEndian(const QString& dtype) const
{
    return dtype.startsWith("<") || dtype.startsWith("|");
}

bool ZarrChunkReader::isBigEndian(const QString& dtype) const
{
    return dtype.startsWith(">");
}

bool ZarrChunkReader::isFloatType(const QString& dtype) const
{
    return dtype.contains("f");
}

int ZarrChunkReader::bytesPerElement(const QString& dtype) const
{
    if (dtype.contains("f4") || dtype.contains("i4") || dtype.contains("u4")) {
        return 4;
    } else if (dtype.contains("f8") || dtype.contains("i8") || dtype.contains("u8")) {
        return 8;
    } else if (dtype.contains("i2") || dtype.contains("u2")) {
        return 2;
    } else if (dtype.contains("i1") || dtype.contains("u1")) {
        return 1;
    }

    qWarning() << "Unknown dtype:" << dtype << "- defaulting to 4 bytes";
    return 4;
}

void ZarrChunkReader::byteSwapIfNeeded(QByteArray& data, const QString& dtype)
{
    bool systemIsLittleEndian = (QSysInfo::ByteOrder == QSysInfo::LittleEndian);
    bool dataIsLittleEndian = isLittleEndian(dtype);

    if (systemIsLittleEndian == dataIsLittleEndian) {
        return;
    }

    int bytesPerElem = bytesPerElement(dtype);
    int numElements = data.size() / bytesPerElem;

    char* ptr = data.data();

    for (int i = 0; i < numElements; ++i) {
        char* elem = ptr + (i * bytesPerElem);

        // Reverse bytes in this element
        for (int j = 0; j < bytesPerElem / 2; ++j) {
            std::swap(elem[j], elem[bytesPerElem - 1 - j]);
        }
    }
}

} // namespace core
} // namespace Map_Spec
