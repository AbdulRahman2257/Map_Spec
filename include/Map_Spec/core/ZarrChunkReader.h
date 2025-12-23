#ifndef Map_Spec_CORE_ZARRCHUNKREADER_H
#define Map_Spec_CORE_ZARRCHUNKREADER_H

#include <QString>
#include <QByteArray>
#include <QVector>
#include <QObject>

namespace Map_Spec {
namespace core {

/**
 * @brief Low-level Zarr chunk file reader and decompressor
 *
 * Handles:
 * - Reading chunk files from disk (0.0.0, 0.1.0, 1.0.0, etc.)
 * - Blosc decompression
 * - Binary data conversion (bytes → floats/doubles)
 * - Endianness handling
 *
 * This class isolates all Blosc dependencies.
 */
class ZarrChunkReader : public QObject {
    Q_OBJECT

public:
    explicit ZarrChunkReader(QObject* parent = nullptr);
    ~ZarrChunkReader();

    /**
     * @brief Read a chunk file from disk
     *
     * Reads binary chunk file like "intensities/0.0.0" or "wavelength/0"
     *
     * @param zarrPath Root zarr directory (e.g., "data.zarr")
     * @param datasetName Dataset name ("intensities", "wavelength")
     * @param chunkCoords Chunk coordinates as vector [row, col] or [index]
     * @return Raw binary data (may be compressed or uncompressed)
     */
    QByteArray readChunkFile(const QString& zarrPath,
                             const QString& datasetName,
                             const QVector<int>& chunkCoords);

    /**
     * @brief Decompress Blosc-compressed data
     *
     * @param compressed Compressed binary data
     * @return Decompressed binary data
     * @throws Returns empty QByteArray on error
     */
    QByteArray decompressBlosc(const QByteArray& compressed);

    /**
     * @brief Check if data is Blosc-compressed
     *
     * Blosc data starts with specific magic bytes (0x02, 0x01)
     *
     * @param data Binary data to check
     * @return true if data appears to be Blosc-compressed
     */
    bool isBloscCompressed(const QByteArray& data) const;

    /**
     * @brief Convert binary data to float array
     *
     * @param binary Raw bytes
     * @param dtype Data type string ("<f4", ">f4", "<f8", etc.)
     * @return Vector of floats
     */
    QVector<float> binaryToFloats(const QByteArray& binary,
                                  const QString& dtype);

    /**
     * @brief Convert binary data to double array
     *
     * @param binary Raw bytes
     * @param dtype Data type string ("<f4", ">f4", "<f8", etc.)
     * @return Vector of doubles
     */
    QVector<double> binaryToDoubles(const QByteArray& binary,
                                    const QString& dtype);

    /**
     * @brief Get last error message
     */
    QString lastError() const { return m_lastError; }

    /**
     * @brief Clear last error
     */
    void clearError() { m_lastError.clear(); }

private:
    // Helper methods

    /**
     * @brief Build chunk file path from coordinates
     *
     * Examples:
     * - [0, 0] → "intensities/0.0"
     * - [2, 3] → "intensities/2.3"
     * - [5] → "wavelength/5"
     */
    QString buildChunkPath(const QString& zarrPath,
                           const QString& datasetName,
                           const QVector<int>& coords) const;

    /**
     * @brief Check if dtype is little-endian
     */
    bool isLittleEndian(const QString& dtype) const;

    /**
     * @brief Check if dtype is big-endian
     */
    bool isBigEndian(const QString& dtype) const;

    /**
     * @brief Check if dtype is floating point
     */
    bool isFloatType(const QString& dtype) const;

    /**
     * @brief Get bytes per element from dtype
     */
    int bytesPerElement(const QString& dtype) const;

    /**
     * @brief Byte-swap array if needed (for endianness)
     */
    void byteSwapIfNeeded(QByteArray& data, const QString& dtype);

    /**
     * @brief Swap bytes of a value (endianness conversion)
     */
    template<typename T>
    T byteSwap(T value) const {
        T result;
        char* src = reinterpret_cast<char*>(&value);
        char* dst = reinterpret_cast<char*>(&result);
        for (size_t i = 0; i < sizeof(T); ++i) {
            dst[i] = src[sizeof(T) - 1 - i];
        }
        return result;
    }

    QString m_lastError;
};

} // namespace core
} // namespace Map_Spec

#endif // Map_Spec_CORE_ZARRCHUNKREADER_H
