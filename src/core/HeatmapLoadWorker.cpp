#include "Map_Spec/core/HeatmapLoadWorker.h"
#include "Map_Spec/core/ZarrManager.h"
#include <QDebug>
#include <algorithm>

namespace Map_Spec {
namespace core {

// ==================== HeatmapLoadWorker ====================

HeatmapLoadWorker::HeatmapLoadWorker(
    ZarrManager* zarrManager,
    double wlMin,
    double wlMax,
    int chunkSize,
    QObject* parent)
    : QThread(parent)
    , m_zarrManager(zarrManager)
    , m_wlMin(wlMin)
    , m_wlMax(wlMax)
    , m_chunkSize(chunkSize)
    , m_isCancelled(false)
{
}

HeatmapLoadWorker::~HeatmapLoadWorker()
{
    if (isRunning()) {
        cancel();
        wait();
    }
}

void HeatmapLoadWorker::cancel()
{
    m_isCancelled.store(true);
}

void HeatmapLoadWorker::run()
{
    if (!m_zarrManager || !m_zarrManager->isLoaded()) {
        emit error("ZarrManager not loaded");
        return;
    }

    try {
        qDebug() << "HeatmapLoadWorker: Starting progressive load";
        qDebug() << "  Wavelength range:" << m_wlMin << "-" << m_wlMax << "nm";
        qDebug() << "  Chunk size:" << m_chunkSize << "rows";

        // Get shape
        QVector<qint64> shape = m_zarrManager->getShape();
        int rows = static_cast<int>(shape[0]);
        int cols = static_cast<int>(shape[1]);

        qDebug() << "  Grid size:" << rows << "x" << cols;

        // Find wavelength indices for range
        QVector<double> wavelengths = m_zarrManager->getWavelengths();
        QVector<int> wlIndices;

        for (int i = 0; i < wavelengths.size(); ++i) {
            if (wavelengths[i] >= m_wlMin && wavelengths[i] <= m_wlMax) {
                wlIndices.append(i);
            }
        }

        if (wlIndices.isEmpty()) {
            emit error(QString("No wavelengths in range %1-%2 nm").arg(m_wlMin).arg(m_wlMax));
            return;
        }

        qDebug() << "  Found" << wlIndices.size() << "wavelengths in range";

        // Initialize result
        QVector<float> heatmap(rows * cols, 0.0f);

        // Process in chunks
        int totalChunks = (rows + m_chunkSize - 1) / m_chunkSize;

        for (int chunkIdx = 0; chunkIdx < totalChunks; ++chunkIdx) {
            // Check cancellation
            if (m_isCancelled.load()) {
                qDebug() << "HeatmapLoadWorker: Cancelled at chunk" << chunkIdx;
                return;
            }

            // Calculate row range
            int rowStart = chunkIdx * m_chunkSize;
            int rowEnd = qMin(rowStart + m_chunkSize, rows);
            int rowCount = rowEnd - rowStart;

            // Process chunk
            QVector<float> chunkData(rowCount * cols, 0.0f);

            for (int localRow = 0; localRow < rowCount; ++localRow) {
                int globalRow = rowStart + localRow;

                for (int col = 0; col < cols; ++col) {
                    // Get spectrum for this pixel
                    QVector<float> spectrum = m_zarrManager->getPixelSpectrum(globalRow, col);

                    if (!spectrum.isEmpty()) {
                        // Sum intensities in wavelength range
                        float sum = 0.0f;
                        int count = 0;

                        for (int wlIdx : wlIndices) {
                            if (wlIdx < spectrum.size()) {
                                sum += spectrum[wlIdx];
                                count++;
                            }
                        }

                        float value = (count > 0) ? (sum / count) : 0.0f;

                        int localIdx = localRow * cols + col;
                        int globalIdx = globalRow * cols + col;

                        chunkData[localIdx] = value;
                        heatmap[globalIdx] = value;
                    }
                }
            }

            // Emit chunk ready
            emit chunkReady(chunkData, rowStart, rowCount);

            // Emit progress
            int percent = (int)(((chunkIdx + 1) * 100.0) / totalChunks);
            emit progress(percent);

            qDebug() << "  Chunk" << chunkIdx + 1 << "/" << totalChunks
                     << "(" << percent << "%) - rows" << rowStart << "to" << rowEnd - 1;
        }

        // Emit final result
        if (!m_isCancelled.load()) {
            qDebug() << "HeatmapLoadWorker: Complete!";
            emit finished(heatmap);
        }

    } catch (const std::exception& e) {
        emit error(QString("Exception in HeatmapLoadWorker: %1").arg(e.what()));
    } catch (...) {
        emit error("Unknown exception in HeatmapLoadWorker");
    }
}


// ==================== HeatmapWithBackgroundLoadWorker ====================

HeatmapWithBackgroundLoadWorker::HeatmapWithBackgroundLoadWorker(
    ZarrManager* zarrManager,
    double wlMin,
    double wlMax,
    int bgX,
    int bgY,
    int chunkSize,
    QObject* parent)
    : QThread(parent)
    , m_zarrManager(zarrManager)
    , m_wlMin(wlMin)
    , m_wlMax(wlMax)
    , m_bgX(bgX)
    , m_bgY(bgY)
    , m_chunkSize(chunkSize)
    , m_isCancelled(false)
{
}

HeatmapWithBackgroundLoadWorker::~HeatmapWithBackgroundLoadWorker()
{
    if (isRunning()) {
        cancel();
        wait();
    }
}

void HeatmapWithBackgroundLoadWorker::cancel()
{
    m_isCancelled.store(true);
}

void HeatmapWithBackgroundLoadWorker::run()
{
    qDebug() << "=== HeatmapWithBackgroundLoadWorker START (CONTRAST) ===";

    if (!m_zarrManager || !m_zarrManager->isLoaded()) {
        emit error("ZarrManager not ready");
        return;
    }

    auto shape = m_zarrManager->getShape();
    if (shape.size() != 3) {
        emit error("Invalid data shape");
        return;
    }

    int rows = shape[0];
    int cols = shape[1];
    auto wavelengths = m_zarrManager->getWavelengths();

    // Get background spectrum
    QVector<float> bgSpectrum = m_zarrManager->getPixelSpectrum(m_bgY, m_bgX);

    if (bgSpectrum.isEmpty()) {
        emit error("Failed to get background spectrum");
        return;
    }

    qDebug() << "Background spectrum loaded:" << bgSpectrum.size() << "points";
    qDebug() << "Processing" << rows << "×" << cols << "grid with contrast";

    QVector<float> fullHeatmap;
    fullHeatmap.reserve(rows * cols);

    int processedRows = 0;

    // Process in chunks
    for (int startRow = 0; startRow < rows; startRow += m_chunkSize) {
        if (m_isCancelled.load()) {
            qDebug() << "Worker cancelled at row" << startRow;
            return;
        }

        int rowCount = qMin(m_chunkSize, rows - startRow);
        QVector<float> chunkData;
        chunkData.reserve(rowCount * cols);

        // Process each row in chunk
        for (int localRow = 0; localRow < rowCount; ++localRow) {
            int globalRow = startRow + localRow;

            for (int col = 0; col < cols; ++col) {
                if (m_isCancelled.load()) {
                    return;
                }

                // Get spectrum at this pixel
                QVector<float> spectrum = m_zarrManager->getPixelSpectrum(globalRow, col);

                if (spectrum.isEmpty()) {
                    chunkData.append(0.0f);
                    continue;
                }

                // Calculate CONTRAST: (Signal/Background - 1) integrated over wavelength range
                float contrastSum = 0.0f;
                int count = 0;

                for (int i = 0; i < wavelengths.size() && i < spectrum.size() && i < bgSpectrum.size(); ++i) {
                    if (wavelengths[i] >= m_wlMin && wavelengths[i] <= m_wlMax) {
                        float signal = spectrum[i];
                        float bg = bgSpectrum[i];

                        // Handle division by zero
                        if (std::abs(bg) < 1e-10f) {
                            bg = 1.0f;
                        }

                        float contrast = (signal / bg) - 1.0f;
                        contrastSum += contrast;
                        count++;
                    }
                }

                float intensity = (count > 0) ? contrastSum : 0.0f;
                chunkData.append(intensity);
            }
        }

        fullHeatmap.append(chunkData);

        // Emit chunk
        emit chunkReady(chunkData, startRow, rowCount);

        // Update progress
        processedRows += rowCount;
        int percent = (processedRows * 100) / rows;
        emit progress(percent);
    }

    qDebug() << "=== HeatmapWithBackgroundLoadWorker COMPLETE (CONTRAST) ===";
    emit finished(fullHeatmap);
}

} // namespace core
} // namespace Map_Spec
