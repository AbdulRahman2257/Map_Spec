#ifndef Map_Spec_CORE_HEATMAPLOADWORKER_H
#define Map_Spec_CORE_HEATMAPLOADWORKER_H

#include <QThread>
#include <QVector>
#include <QString>
#include <atomic>

namespace Map_Spec {
namespace core {

class ZarrManager;

/**
 * @brief Worker thread for progressive heatmap loading
 *
 * Loads heatmap data in chunks to keep UI responsive during large file operations.
 * Emits signals as each chunk is processed for progressive display.
 */
class HeatmapLoadWorker : public QThread
{
    Q_OBJECT

public:
    /**
     * @brief Worker for raw heatmap loading
     *
     * @param zarrManager Pointer to ZarrManager
     * @param wlMin Minimum wavelength [nm]
     * @param wlMax Maximum wavelength [nm]
     * @param chunkSize Number of rows to process per chunk (default: 10)
     * @param parent Parent QObject
     */
    explicit HeatmapLoadWorker(
        ZarrManager* zarrManager,
        double wlMin,
        double wlMax,
        int chunkSize = 10,
        QObject* parent = nullptr
        );

    ~HeatmapLoadWorker() override;

    /**
     * @brief Cancel the loading operation
     *
     * Sets cancellation flag. Worker will stop at next chunk boundary.
     */
    void cancel();

    /**
     * @brief Check if worker was cancelled
     */
    bool isCancelled() const { return m_isCancelled.load(); }

signals:
    /**
     * @brief Emitted when a chunk has been processed
     *
     * @param chunkData Processed chunk data (rowCount × cols)
     * @param rowStart Starting row index
     * @param rowCount Number of rows in chunk
     */
    void chunkReady(QVector<float> chunkData, int rowStart, int rowCount);

    /**
     * @brief Emitted to report progress
     *
     * @param percent Progress percentage (0-100)
     */
    void progress(int percent);

    /**
     * @brief Emitted when loading is complete
     *
     * @param finalHeatmap Complete heatmap data (rows × cols)
     */
    void finished(QVector<float> finalHeatmap);

    /**
     * @brief Emitted on error
     *
     * @param errorMessage Description of error
     */
    void error(QString errorMessage);

protected:
    /**
     * @brief Thread execution function
     *
     * Loads heatmap in chunks and emits signals for progressive display.
     */
    void run() override;

private:
    ZarrManager* m_zarrManager;
    double m_wlMin;
    double m_wlMax;
    int m_chunkSize;
    std::atomic<bool> m_isCancelled;
};


/**
 * @brief Worker thread for background-corrected heatmap loading
 *
 * Similar to HeatmapLoadWorker but applies background contrast correction:
 * contrast = (pixel / background) - 1
 */
class HeatmapWithBackgroundLoadWorker : public QThread
{
    Q_OBJECT

public:
    /**
     * @brief Worker for background-corrected heatmap
     *
     * @param zarrManager Pointer to ZarrManager
     * @param wlMin Minimum wavelength [nm]
     * @param wlMax Maximum wavelength [nm]
     * @param bgX Background pixel X coordinate
     * @param bgY Background pixel Y coordinate
     * @param chunkSize Number of rows per chunk (default: 2)
     * @param parent Parent QObject
     */
    explicit HeatmapWithBackgroundLoadWorker(
        ZarrManager* zarrManager,
        double wlMin,
        double wlMax,
        int bgX,
        int bgY,
        int chunkSize = 2,
        QObject* parent = nullptr
        );

    ~HeatmapWithBackgroundLoadWorker() override;

    void cancel();
    bool isCancelled() const { return m_isCancelled.load(); }

signals:
    void chunkReady(QVector<float> chunkData, int rowStart, int rowCount);
    void progress(int percent);
    void finished(QVector<float> finalHeatmap);
    void error(QString errorMessage);

protected:
    void run() override;

private:
    ZarrManager* m_zarrManager;
    double m_wlMin;
    double m_wlMax;
    int m_bgX;
    int m_bgY;
    int m_chunkSize;
    std::atomic<bool> m_isCancelled;
};

} // namespace core
} // namespace Map_Spec

#endif // Map_Spec_CORE_HEATMAPLOADWORKER_H
