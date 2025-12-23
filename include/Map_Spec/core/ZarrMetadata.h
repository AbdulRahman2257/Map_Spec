#ifndef Map_Spec_CORE_ZARRMETADATA_H
#define Map_Spec_CORE_ZARRMETADATA_H

#include <QString>
#include <QVector>
#include <QJsonObject>
#include <QPair>
#include <QDebug>

namespace Map_Spec {
namespace core {

/**
 * @brief Zarr array metadata from .zarray file
 *
 * Corresponds to the JSON structure in .zarray files.
 * Example:
 * {
 *   "shape": [100, 100, 500],
 *   "chunks": [1, 1, 500],
 *   "dtype": "<f4",
 *   "compressor": {"id": "blosc", "cname": "zstd", "clevel": 5},
 *   "fill_value": 0,
 *   "order": "C"
 * }
 */
struct ZarrArrayInfo {
    QVector<qint64> shape;          // Array dimensions [rows, cols, wavelengths]
    QVector<qint64> chunks;         // Chunk dimensions [chunk_rows, chunk_cols, chunk_wl]
    QString dtype;                   // Data type: "<f4" (little-endian float32), "<f8" (float64)
    QString compressor;              // Compressor name: "blosc", "zlib", "none"
    QString compressorCodec;         // Codec: "zstd", "lz4", "zlib"
    int compressorLevel;             // Compression level: 1-9
    int fillValue;                   // Fill value for empty chunks
    QString order;                   // Array order: "C" (row-major) or "F" (column-major)

    /**
     * @brief Default constructor
     */
    ZarrArrayInfo()
        : compressorLevel(5)
        , fillValue(0)
        , order("C")
    {}

    /**
     * @brief Check if array info is valid
     */
    bool isValid() const {
        return !shape.isEmpty() && !chunks.isEmpty() && !dtype.isEmpty();
    }

    /**
     * @brief Get total number of elements in array
     */
    qint64 totalElements() const {
        qint64 total = 1;
        for (qint64 dim : shape) {
            total *= dim;
        }
        return total;
    }

    /**
     * @brief Get number of chunks in each dimension
     */
    QVector<qint64> numChunks() const {
        QVector<qint64> result;
        for (int i = 0; i < shape.size() && i < chunks.size(); ++i) {
            qint64 nChunks = (shape[i] + chunks[i] - 1) / chunks[i];
            result.append(nChunks);
        }
        return result;
    }

    /**
     * @brief Get bytes per element based on dtype
     */
    int bytesPerElement() const {
        if (dtype.contains("f4") || dtype.contains("i4") || dtype.contains("u4")) {
            return 4;
        } else if (dtype.contains("f8") || dtype.contains("i8") || dtype.contains("u8")) {
            return 8;
        } else if (dtype.contains("i2") || dtype.contains("u2")) {
            return 2;
        } else if (dtype.contains("i1") || dtype.contains("u1")) {
            return 1;
        }
        return 4; // Default to 4 bytes
    }

    /**
     * @brief Check if dtype is little-endian
     */
    bool isLittleEndian() const {
        return dtype.startsWith("<");
    }

    /**
     * @brief Check if dtype is big-endian
     */
    bool isBigEndian() const {
        return dtype.startsWith(">");
    }

    /**
     * @brief Check if dtype is floating point
     */
    bool isFloat() const {
        return dtype.contains("f");
    }
};

/**
 * @brief Zarr group attributes from .zattrs file
 *
 * Contains measurement metadata and voltage/scanning parameters.
 */
struct ZarrAttributes {
    double startVoltageX;
    double startVoltageY;
    double endVoltageX;
    double endVoltageY;
    double stepX;
    double stepY;

    // Measurement information
    QString measurementName;
    QString zarrPath;
    QString singleConfigState;

    // Additional metadata (extensible)
    QJsonObject additionalAttrs;

    /**
     * @brief Default constructor
     */
    ZarrAttributes()
        : startVoltageX(0.0)
        , startVoltageY(0.0)
        , endVoltageX(0.0)
        , endVoltageY(0.0)
        , stepX(0.0)
        , stepY(0.0)
    {}

    /**
     * @brief Check if voltage information is available
     */
    bool hasVoltageInfo() const {
        return stepX != 0.0 && stepY != 0.0;
    }

    /**
     * @brief Get voltage range in X direction
     */
    double voltageRangeX() const {
        return endVoltageX - startVoltageX;
    }

    /**
     * @brief Get voltage range in Y direction
     */
    double voltageRangeY() const {
        return endVoltageY - startVoltageY;
    }
};

/**
 * @brief Complete Zarr dataset metadata
 *
 * Aggregates all metadata about a Zarr hyperspectral dataset.
 * This is the main metadata structure used throughout the application.
 */
struct ZarrMetadata {
    // File paths
    QString zarrRootPath;           // Root .zarr directory
    QString intensitiesPath;        // Path to intensities array
    QString wavelengthPath;         // Path to wavelength array

    // Array metadata
    ZarrArrayInfo intensitiesInfo;  // Intensities array metadata
    ZarrArrayInfo wavelengthInfo;   // Wavelength array metadata

    // Attributes
    ZarrAttributes attrs;           // Group attributes

    // Cached wavelength data
    QVector<double> wavelengths;    // Wavelength array (cached)

    /**
     * @brief Default constructor
     */
    ZarrMetadata() = default;

    /**
     * @brief Get number of rows in intensities array
     */
    int rows() const {
        return intensitiesInfo.shape.value(0, 0);
    }

    /**
     * @brief Get number of columns in intensities array
     */
    int cols() const {
        return intensitiesInfo.shape.value(1, 0);
    }

    /**
     * @brief Get number of wavelengths
     */
    int nWavelengths() const {
        return intensitiesInfo.shape.value(2, 0);
    }

    /**
     * @brief Check if metadata is valid and complete
     */
    bool isValid() const {
        return intensitiesInfo.isValid() &&
               wavelengthInfo.isValid() &&
               !wavelengths.isEmpty() &&
               wavelengths.size() == nWavelengths();
    }

    /**
     * @brief Get wavelength range
     */
    QPair<double, double> wavelengthRange() const {
        if (wavelengths.isEmpty()) {
            return {0.0, 0.0};
        }
        double minWl = *std::min_element(wavelengths.begin(), wavelengths.end());
        double maxWl = *std::max_element(wavelengths.begin(), wavelengths.end());
        return {minWl, maxWl};
    }

    /**
     * @brief Get summary string for debugging
     */
    QString summary() const {
        QString s;
        s += QString("Zarr Metadata Summary:\n");
        s += QString("  Path: %1\n").arg(zarrRootPath);
        s += QString("  Shape: %1 x %2 x %3\n").arg(rows()).arg(cols()).arg(nWavelengths());

        if (!wavelengths.isEmpty()) {
            auto wlRange = wavelengthRange();
            s += QString("  Wavelengths: %1 - %2 nm\n").arg(wlRange.first).arg(wlRange.second);
        }

        if (attrs.hasVoltageInfo()) {
            s += QString("  Voltage X: %1 to %2 V (step %3)\n")
            .arg(attrs.startVoltageX).arg(attrs.endVoltageX).arg(attrs.stepX);
            s += QString("  Voltage Y: %1 to %2 V (step %3)\n")
                     .arg(attrs.startVoltageY).arg(attrs.endVoltageY).arg(attrs.stepY);
        }

        s += QString("  Compression: %1 (%2, level %3)\n")
                 .arg(intensitiesInfo.compressor)
                 .arg(intensitiesInfo.compressorCodec)
                 .arg(intensitiesInfo.compressorLevel);

        return s;
    }
};

/**
 * @brief Grid/voltage coordinate information
 *
 * Helper structure for converting between pixel coordinates
 * and voltage coordinates.
 */
struct GridInfo {
    int rows;
    int cols;
    int nWavelengths;

    double startVoltageX;
    double endVoltageX;
    double startVoltageY;
    double endVoltageY;
    double stepX;
    double stepY;

    QString measurementName;
    QString zarrPath;

    /**
     * @brief Default constructor
     */
    GridInfo()
        : rows(0), cols(0), nWavelengths(0)
        , startVoltageX(0.0), endVoltageX(0.0)
        , startVoltageY(0.0), endVoltageY(0.0)
        , stepX(0.0), stepY(0.0)
    {}

    /**
     * @brief Convert pixel coordinates to voltage
     */
    QPair<double, double> pixelToVoltage(int x, int y) const {
        double vx = startVoltageX + x * stepX;
        double vy = startVoltageY + y * stepY;
        return {vx, vy};
    }

    /**
     * @brief Convert voltage to pixel coordinates
     */
    QPair<int, int> voltageToPixel(double vx, double vy) const {
        int x = qRound((vx - startVoltageX) / stepX);
        int y = qRound((vy - startVoltageY) / stepY);
        return {x, y};
    }

    /**
     * @brief Check if pixel coordinates are valid
     */
    bool isValidPixel(int x, int y) const {
        return x >= 0 && x < cols && y >= 0 && y < rows;
    }

    /**
     * @brief Check if voltage coordinates are valid
     */
    bool isValidVoltage(double vx, double vy) const {
        bool xValid = (vx >= qMin(startVoltageX, endVoltageX) &&
                       vx <= qMax(startVoltageX, endVoltageX));
        bool yValid = (vy >= qMin(startVoltageY, endVoltageY) &&
                       vy <= qMax(startVoltageY, endVoltageY));
        return xValid && yValid;
    }
};

/**
 * @brief Debug output operator for ZarrArrayInfo
 */
inline QDebug operator<<(QDebug debug, const ZarrArrayInfo& info) {
    QDebugStateSaver saver(debug);
    debug.nospace() << "ZarrArrayInfo("
                    << "shape=" << info.shape
                    << ", chunks=" << info.chunks
                    << ", dtype=" << info.dtype
                    << ", compressor=" << info.compressor
                    << ")";
    return debug;
}

/**
 * @brief Debug output operator for ZarrMetadata
 */
inline QDebug operator<<(QDebug debug, const ZarrMetadata& meta) {
    QDebugStateSaver saver(debug);
    debug.nospace() << "ZarrMetadata("
                    << meta.rows() << "x" << meta.cols() << "x" << meta.nWavelengths()
                    << ", wavelengths=" << meta.wavelengths.size()
                    << ", valid=" << meta.isValid()
                    << ")";
    return debug;
}

} // namespace core
} // namespace Map_Spec

#endif // Map_Spec_CORE_ZARRMETADATA_H
