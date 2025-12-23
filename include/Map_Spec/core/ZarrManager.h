#ifndef Map_Spec_CORE_ZARRMANAGER_H
#define Map_Spec_CORE_ZARRMANAGER_H

#include "ZarrMetadata.h"
#include "ZarrChunkReader.h"
#include <QObject>
#include <QString>
#include <QVector>
#include <QMap>
#include <QPair>
#include <memory>

namespace Map_Spec {
namespace core {

class HeatmapLoadWorker;
class HeatmapWithBackgroundLoadWorker;

/**
 * @brief High-level Zarr file manager
 *
 *  API for loading and accessing Zarr hyperspectral data.
 *
 * Usage:
 *   ZarrManager manager;
 *   if (manager.load("data.zarr")) {
 *       auto wavelengths = manager.getWavelengths();
 *       auto spectrum = manager.getSpectrum(50, 50);
 *   }
 */
class ZarrManager : public QObject {
    Q_OBJECT

public:
    explicit ZarrManager(QObject* parent = nullptr);
    ~ZarrManager();

    // ==================== File Operations ====================

    /**
     * @brief Load Zarr file (synchronous)
     *
     * This method:
     * 1. Parses .zarray and .zattrs metadata files
     * 2. Validates structure (intensities + wavelength arrays)
     * 3. Loads wavelength data into memory
     * 4. Caches metadata
     *
     * @param zarrPath Path to .zarr directory
     * @return true if successful, false on error
     */
    bool load(const QString& zarrPath);

    /**
     * @brief Close Zarr file and cleanup
     */
    void close();

    /**
     * @brief Check if Zarr file is loaded
     */
    bool isLoaded() const { return m_isLoaded; }

    // ==================== Metadata Access ====================

    /**
     * @brief Get wavelength array
     * @return Cached wavelength array (empty if not loaded)
     */
    QVector<double> getWavelengths() const;

    /**
     * @brief Get data shape [rows, cols, wavelengths]
     * @return [rows, cols, n_wavelengths]
     */
    QVector<qint64> getShape() const;

    /**
     * @brief Get grid/voltage information
     * @return GridInfo structure with voltage ranges and dimensions
     */
    GridInfo getGridInfo() const;

    /**
     * @brief Get all metadata as key-value map
     * @return Map of metadata attributes
     */
    QMap<QString, QVariant> getMetadata() const;

    /**
     * @brief Get summary string (for debugging)
     */
    QString getSummary() const;

    // ==================== Data Access ====================

    /**
     * @brief Get spectrum at pixel position (x, y)
     *
     * @param x X pixel coordinate (column)
     * @param y Y pixel coordinate (row)
     * @return Pair of (wavelengths, intensities), empty on error
     */
    QPair<QVector<double>, QVector<float>> getSpectrum(int x, int y);

    /**
     * @brief Get spectrum at pixel (row, col) - used by workers
     *
     * @param row Row index
     * @param col Column index
     * @return Intensity array for all wavelengths
     */
    QVector<float> getPixelSpectrum(int row, int col);

    /**
     * @brief Get voltage at pixel position
     *
     * @param x X pixel coordinate
     * @param y Y pixel coordinate
     * @return Pair of (voltage_x, voltage_y)
     */
    QPair<double, double> getVoltage(int x, int y) const;

    // ==================== Worker ====================

    /**
     * @brief Worker for async heatmap loading
     *
     * @param wlMin Minimum wavelength [nm]
     * @param wlMax Maximum wavelength [nm]
     * @param chunkSize Number of rows per chunk (default: 10)
     * @return Worker instance (caller takes ownership)
     */
    HeatmapLoadWorker* createHeatmapWorker(double wlMin, double wlMax,
                                           int chunkSize = 10);

    /**
     * @brief Worker for background-corrected heatmap
     *
     * @param wlMin Minimum wavelength [nm]
     * @param wlMax Maximum wavelength [nm]
     * @param bgX Background pixel X coordinate
     * @param bgY Background pixel Y coordinate
     * @param chunkSize Number of rows per chunk (default: 2)
     * @return Worker instance (caller takes ownership)
     */
    HeatmapWithBackgroundLoadWorker* createHeatmapWithBackgroundWorker(
        double wlMin, double wlMax, int bgX, int bgY, int chunkSize = 2);

    // ==================== Validation ====================

    /**
     * @brief Validate pixel indices are in bounds
     */
    bool validateIndices(int x, int y) const;

    /**
     * @brief Validate wavelength range
     */
    bool validateWavelengthRange(double wlMin, double wlMax) const;

    HeatmapLoadWorker* createContrastHeatmapWorker(
        double minWl, double maxWl,
        int bgX, int bgY,
        int chunkSize = 1
        );

    // ==================== Error Handling ====================

    /**
     * @brief Get last error message
     */
    QString lastError() const { return m_lastError; }

signals:
    /**
     * @brief Emitted during load() for progress tracking
     */
    void loadProgress(int percent);

    /**
     * @brief Emitted when load() completes successfully
     */
    void loadFinished();

    /**
     * @brief Emitted if load() fails
     */
    void loadError(const QString& message);

private:
    // ==================== Internal Methods ====================

    // Metadata reading
    bool readMetadata();
    bool parseZarrayFile(const QString& path, ZarrArrayInfo& info);
    bool parseZattrsFile(const QString& path, ZarrAttributes& attrs);
    bool readWavelengthData();
    bool validateStructure();

    // Data access helpers
    QVector<int> findWavelengthIndices(double wlMin, double wlMax) const;

    // Chunk management
    QVector<float> loadChunk(int chunkRow, int chunkCol, int chunkWl);
    QString getChunkCacheKey(int chunkRow, int chunkCol) const;
    void clearCache();

    // ==================== Member Variables ====================

    bool m_isLoaded;
    QString m_lastError;

    // Core data
    ZarrMetadata m_metadata;

    // Utilities
    std::unique_ptr<ZarrChunkReader> m_chunkReader;

    // Chunk cache
    QMap<QString, QVector<float>> m_chunkCache;
    int m_maxCacheSize;  // Max cached chunks (default: 100)
};

} // namespace core
} // namespace Map_Spec

#endif // Map_Spec_CORE_ZARRMANAGER_H
