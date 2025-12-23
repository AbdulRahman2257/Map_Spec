#include "Map_Spec/core/ZarrManager.h"
#include "Map_Spec/core/HeatmapLoadWorker.h"
#include <QFile>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDebug>
#include <QPair>


namespace Map_Spec {
namespace core {

ZarrManager::ZarrManager(QObject* parent)
    : QObject(parent)
    , m_isLoaded(false)
    , m_maxCacheSize(1000)
{
    m_chunkReader = std::make_unique<ZarrChunkReader>(this);
}

ZarrManager::~ZarrManager()
{
    close();
}

// ==================== File Operations ====================

bool ZarrManager::load(const QString& zarrPath)
{
    m_lastError.clear();

    qDebug() << "======================================";
    qDebug() << "Loading Zarr file:" << zarrPath;
    qDebug() << "======================================";

    // Validate path exists
    QDir zarrDir(zarrPath);
    if (!zarrDir.exists()) {
        m_lastError = QString("Zarr directory not found: %1").arg(zarrPath);
        qWarning() << m_lastError;
        return false;
    }

    // Store root path
    m_metadata.zarrRootPath = zarrPath;
    m_metadata.intensitiesPath = zarrPath + "/intensities";
    m_metadata.wavelengthPath = zarrPath + "/wavelength";

    // Read metadata
    if (!readMetadata()) {
        m_lastError = "Failed to read metadata";
        close();
        return false;
    }

    // Validate structure
    if (!validateStructure()) {
        m_lastError = "Invalid Zarr structure";
        close();
        return false;
    }

    // Read wavelength data
    if (!readWavelengthData()) {
        m_lastError = "Failed to read wavelength data";
        close();
        return false;
    }

    m_isLoaded = true;

    qDebug() << "\nZarr file loaded successfully!";
    qDebug() << "Shape:" << m_metadata.rows() << "x" << m_metadata.cols()
             << "x" << m_metadata.nWavelengths();
    qDebug() << "Wavelengths:" << m_metadata.wavelengths.size()
             << "values from" << m_metadata.wavelengths.first()
             << "to" << m_metadata.wavelengths.last() << "nm";
    qDebug() << "======================================\n";

    return true;
}

void ZarrManager::close()
{
    if (!m_isLoaded) {
        return;
    }

    qDebug() << "Closing Zarr file...";

    m_isLoaded = false;
    m_metadata = ZarrMetadata();
    clearCache();

    qDebug() << "Zarr file closed";
}

void ZarrManager::clearCache()
{
    m_chunkCache.clear();
}

// ==================== Metadata Access ====================

QVector<double> ZarrManager::getWavelengths() const
{
    if (!m_isLoaded) {
        qWarning() << "Cannot get wavelengths: no file loaded";
        return QVector<double>();
    }

    return m_metadata.wavelengths;
}

QVector<qint64> ZarrManager::getShape() const
{
    if (!m_isLoaded) {
        qWarning() << "Cannot get shape: no file loaded";
        return QVector<qint64>();
    }

    return m_metadata.intensitiesInfo.shape;
}

GridInfo ZarrManager::getGridInfo() const
{
    GridInfo info;

    if (!m_isLoaded) {
        qWarning() << "Cannot get grid info: no file loaded";
        return info;
    }

    info.rows = m_metadata.rows();
    info.cols = m_metadata.cols();
    info.nWavelengths = m_metadata.nWavelengths();

    info.startVoltageX = m_metadata.attrs.startVoltageX;
    info.endVoltageX = m_metadata.attrs.endVoltageX;
    info.startVoltageY = m_metadata.attrs.startVoltageY;
    info.endVoltageY = m_metadata.attrs.endVoltageY;
    info.stepX = m_metadata.attrs.stepX;
    info.stepY = m_metadata.attrs.stepY;

    info.measurementName = m_metadata.attrs.measurementName;
    info.zarrPath = m_metadata.zarrRootPath;

    return info;
}

QMap<QString, QVariant> ZarrManager::getMetadata() const
{
    QMap<QString, QVariant> meta;

    if (!m_isLoaded) {
        return meta;
    }

    meta["rows"] = m_metadata.rows();
    meta["cols"] = m_metadata.cols();
    meta["n_wavelengths"] = m_metadata.nWavelengths();

    meta["start_voltage_x"] = m_metadata.attrs.startVoltageX;
    meta["end_voltage_x"] = m_metadata.attrs.endVoltageX;
    meta["start_voltage_y"] = m_metadata.attrs.startVoltageY;
    meta["end_voltage_y"] = m_metadata.attrs.endVoltageY;
    meta["step_x"] = m_metadata.attrs.stepX;
    meta["step_y"] = m_metadata.attrs.stepY;

    meta["measurement_name"] = m_metadata.attrs.measurementName;
    meta["zarr_path"] = m_metadata.zarrRootPath;

    if (!m_metadata.wavelengths.isEmpty()) {
        meta["wavelength_min"] = m_metadata.wavelengths.first();
        meta["wavelength_max"] = m_metadata.wavelengths.last();
    }

    return meta;
}

QString ZarrManager::getSummary() const
{
    if (!m_isLoaded) {
        return "No Zarr file loaded";
    }

    return m_metadata.summary();
}

// ==================== Data Access ====================

QPair<QVector<double>, QVector<float>> ZarrManager::getSpectrum(int x, int y)
{
    if (!m_isLoaded) {
        m_lastError = "No Zarr file loaded";
        qWarning() << m_lastError;
        return QPair<QVector<double>, QVector<float>>();
    }

    // Validate
    if (!validateIndices(x, y)) {
        m_lastError = QString("Pixel (%1, %2) out of bounds").arg(x).arg(y);
        qWarning() << m_lastError;
        return QPair<QVector<double>, QVector<float>>();
    }

    QVector<float> intensities = getPixelSpectrum(y, x);

    if (intensities.isEmpty()) {
        m_lastError = QString("Failed to read spectrum at (%1, %2)").arg(x).arg(y);
        qWarning() << m_lastError;
        return QPair<QVector<double>, QVector<float>>();
    }

    return {m_metadata.wavelengths, intensities};
}

QVector<float> ZarrManager::getPixelSpectrum(int row, int col)
{
    if (!m_isLoaded) {
        return QVector<float>();
    }

    int chunkRow = row / m_metadata.intensitiesInfo.chunks[0];
    int chunkCol = col / m_metadata.intensitiesInfo.chunks[1];
    int chunkWl = 0;  // Wavelength dimension not chunked

    // Check cache first
    QString cacheKey = getChunkCacheKey(chunkRow, chunkCol);
    if (m_chunkCache.contains(cacheKey)) {
        return m_chunkCache[cacheKey];
    }

    // Load chunk from disk
    QVector<float> spectrum = loadChunk(chunkRow, chunkCol, chunkWl);

    if (spectrum.isEmpty()) {
        return QVector<float>();
    }

    // Cache it
    m_chunkCache[cacheKey] = spectrum;

    // cache eviction (remove 20% when full)
    if (m_chunkCache.size() > m_maxCacheSize) {
        int toRemove = m_maxCacheSize / 5;  // Remove oldest 20%
        auto keys = m_chunkCache.keys();
        for (int i = 0; i < toRemove && i < keys.size(); ++i) {
            m_chunkCache.remove(keys[i]);
        }
    }

    return spectrum;
}

QPair<double, double> ZarrManager::getVoltage(int x, int y) const
{
    if (!m_isLoaded) {
        return {0.0, 0.0};
    }

    GridInfo grid = getGridInfo();
    return grid.pixelToVoltage(x, y);
}

// ==================== Worker Creation ====================

HeatmapLoadWorker* ZarrManager::createHeatmapWorker(double wlMin, double wlMax, int chunkSize)
{
    if (!isLoaded()) {
        qWarning() << "Cannot create worker: no file loaded";
        return nullptr;
    }

    qDebug() << "Creating HeatmapLoadWorker for" << wlMin << "-" << wlMax << "nm";
    qDebug() << "  Chunk size:" << chunkSize << "rows";

    return new HeatmapLoadWorker(this, wlMin, wlMax, chunkSize);
}

HeatmapWithBackgroundLoadWorker* ZarrManager::createHeatmapWithBackgroundWorker(
    double wlMin, double wlMax, int bgX, int bgY, int chunkSize)
{
    if (!isLoaded()) {
        qWarning() << "Cannot create worker: no file loaded";
        return nullptr;
    }

    if (!validateIndices(bgX, bgY)) {
        qWarning() << "Background pixel" << bgX << bgY << "out of bounds";
        return nullptr;
    }

    qDebug() << "Creating HeatmapWithBackgroundLoadWorker";
    qDebug() << "  Wavelengths:" << wlMin << "-" << wlMax << "nm";
    qDebug() << "  Background: (" << bgX << "," << bgY << ")";
    qDebug() << "  Chunk size:" << chunkSize << "rows";

    return new HeatmapWithBackgroundLoadWorker(this, wlMin, wlMax, bgX, bgY, chunkSize);
}



// ==================== Validation ====================

bool ZarrManager::validateIndices(int x, int y) const
{
    if (!m_isLoaded) {
        return false;
    }

    int rows = m_metadata.rows();
    int cols = m_metadata.cols();

    return (x >= 0 && x < cols && y >= 0 && y < rows);
}

bool ZarrManager::validateWavelengthRange(double wlMin, double wlMax) const
{
    if (!m_isLoaded || m_metadata.wavelengths.isEmpty()) {
        return false;
    }

    double dataMin = m_metadata.wavelengths.first();
    double dataMax = m_metadata.wavelengths.last();

    bool hasOverlap = (wlMin <= dataMax) && (wlMax >= dataMin);
    bool isOrdered = (wlMin < wlMax);

    return hasOverlap && isOrdered;
}

// ==================== Private Methods ====================

bool ZarrManager::readMetadata()
{
    qDebug() << "\n--- Reading Metadata ---";

    // Read intensities/.zarray
    QString intensitiesZarrayPath = m_metadata.intensitiesPath + "/.zarray";
    if (!parseZarrayFile(intensitiesZarrayPath, m_metadata.intensitiesInfo)) {
        m_lastError = "Failed to parse intensities/.zarray";
        return false;
    }

    qDebug() << "Intensities metadata:" << m_metadata.intensitiesInfo;

    // Read wavelength/.zarray
    QString wavelengthZarrayPath = m_metadata.wavelengthPath + "/.zarray";
    if (!parseZarrayFile(wavelengthZarrayPath, m_metadata.wavelengthInfo)) {
        m_lastError = "Failed to parse wavelength/.zarray";
        return false;
    }

    qDebug() << "Wavelength metadata:" << m_metadata.wavelengthInfo;

    // Read .zattrs (optional)
    QString zattrsPath = m_metadata.zarrRootPath + "/.zattrs";
    if (!parseZattrsFile(zattrsPath, m_metadata.attrs)) {
        qWarning() << "No .zattrs file found, using defaults";
    } else {
        qDebug() << "Attributes loaded";
    }

    qDebug() << "------------------------\n";

    return true;
}

bool ZarrManager::parseZarrayFile(const QString& path, ZarrArrayInfo& info)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "Failed to open" << path;
        return false;
    }

    QByteArray data = file.readAll();
    file.close();

    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isObject()) {
        qWarning() << "Invalid JSON in" << path;
        return false;
    }

    QJsonObject obj = doc.object();

    info.shape.clear();
    info.chunks.clear();

    // Parse shape
    if (obj.contains("shape")) {
        QJsonArray shapeArray = obj["shape"].toArray();
        for (int i = 0; i < shapeArray.size(); ++i) {
            info.shape.append(shapeArray[i].toInteger());
        }
    }

    // Parse chunks
    if (obj.contains("chunks")) {
        QJsonArray chunksArray = obj["chunks"].toArray();
        for (int i = 0; i < chunksArray.size(); ++i) {
            info.chunks.append(chunksArray[i].toInteger());
        }
    }

    // Parse dtype
    if (obj.contains("dtype")) {
        info.dtype = obj["dtype"].toString();
    }

    // Parse compressor
    if (obj.contains("compressor")) {
        QJsonValue compVal = obj["compressor"];
        if (compVal.isNull()) {
            info.compressor = "none";
        } else if (compVal.isObject()) {
            QJsonObject compObj = compVal.toObject();
            info.compressor = compObj["id"].toString();
            info.compressorCodec = compObj["cname"].toString();
            info.compressorLevel = compObj["clevel"].toInt(5);
        }
    }

    // Parse order
    if (obj.contains("order")) {
        info.order = obj["order"].toString();
    }

    // Parse fill_value
    if (obj.contains("fill_value")) {
        info.fillValue = obj["fill_value"].toInt(0);
    }

    return info.isValid();
}

bool ZarrManager::parseZattrsFile(const QString& path, ZarrAttributes& attrs)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        // .zattrs is optional
        return false;
    }

    QByteArray data = file.readAll();
    file.close();

    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isObject()) {
        qWarning() << "Invalid JSON in" << path;
        return false;
    }

    QJsonObject obj = doc.object();

    // Parse voltage parameters (handle both naming conventions)
    attrs.startVoltageX = obj.value("start_x").toDouble(
        obj.value("start_voltage_x").toDouble(0.0));
    attrs.startVoltageY = obj.value("start_y").toDouble(
        obj.value("start_voltage_y").toDouble(0.0));
    attrs.endVoltageX = obj.value("end_x").toDouble(
        obj.value("end_voltage_x").toDouble(0.0));
    attrs.endVoltageY = obj.value("end_y").toDouble(
        obj.value("end_voltage_y").toDouble(0.0));
    attrs.stepX = obj.value("stepx").toDouble(
        obj.value("step_x").toDouble(0.0));
    attrs.stepY = obj.value("stepy").toDouble(
        obj.value("step_y").toDouble(0.0));

    // Parse measurement info
    attrs.measurementName = obj.value("measurement_name").toString(
        obj.value("measurementname").toString("Unknown"));
    attrs.zarrPath = obj.value("zarr_path").toString();
    attrs.singleConfigState = obj.value("single_config_state").toString();

    // Store additional attributes
    attrs.additionalAttrs = obj;

    return true;
}

bool ZarrManager::readWavelengthData()
{
    qDebug() << "\n--- Reading Wavelength Data ---";

    // Wavelength is typically stored as a single chunk
    QVector<int> chunkCoords = {0};

    // Read chunk file
    QByteArray chunkData = m_chunkReader->readChunkFile(
        m_metadata.zarrRootPath,
        "wavelength",
        chunkCoords
    );

    if (chunkData.isEmpty()) {
        m_lastError = "Failed to read wavelength chunk";
        qWarning() << m_lastError;
        return false;
    }

    qDebug() << "Read wavelength chunk:" << chunkData.size() << "bytes";

    // Decompress if needed
    if (m_metadata.wavelengthInfo.compressor != "none") {
        qDebug() << "Decompressing wavelength data...";
        chunkData = m_chunkReader->decompressBlosc(chunkData);

        if (chunkData.isEmpty()) {
            m_lastError = "Failed to decompress wavelength data";
            qWarning() << m_lastError;
            return false;
        }
    }

    // Convert to doubles
    m_metadata.wavelengths = m_chunkReader->binaryToDoubles(
        chunkData,
        m_metadata.wavelengthInfo.dtype
    );

    if (m_metadata.wavelengths.isEmpty()) {
        m_lastError = "Failed to convert wavelength data";
        qWarning() << m_lastError;
        return false;
    }

    qDebug() << "Loaded" << m_metadata.wavelengths.size() << "wavelengths";
    qDebug() << "Range:" << m_metadata.wavelengths.first()
             << "-" << m_metadata.wavelengths.last() << "nm";
    qDebug() << "-------------------------------\n";

    return true;
}

bool ZarrManager::validateStructure()
{
    // Check intensities structure
    if (!m_metadata.intensitiesInfo.isValid()) {
        qWarning() << "Invalid intensities array info";
        return false;
    }

    // Check wavelength structure
    if (!m_metadata.wavelengthInfo.isValid()) {
        qWarning() << "Invalid wavelength array info";
        return false;
    }

    // Check shape consistency
    if (m_metadata.intensitiesInfo.shape.size() != 3) {
        qWarning() << "Intensities must be 3D array";
        return false;
    }

    return true;
}

QVector<float> ZarrManager::loadChunk(int chunkRow, int chunkCol, int chunkWl)
{
    // For 3D array with chunks (1, 1, n_wavelengths), need 3 coordinates
    QVector<int> chunkCoords = {chunkRow, chunkCol, chunkWl};

    // Read chunk file
    QByteArray chunkData = m_chunkReader->readChunkFile(
        m_metadata.zarrRootPath,
        "intensities",
        chunkCoords
    );

    if (chunkData.isEmpty()) {
        qWarning() << "Failed to read chunk" << chunkRow << chunkCol << chunkWl;
        return QVector<float>();
    }

    // Decompress if needed
    if (m_metadata.intensitiesInfo.compressor != "none") {
        chunkData = m_chunkReader->decompressBlosc(chunkData);

        if (chunkData.isEmpty()) {
            qWarning() << "Failed to decompress chunk" << chunkRow << chunkCol << chunkWl;
            return QVector<float>();
        }
    }

    // Convert to floats
    QVector<float> spectrum = m_chunkReader->binaryToFloats(
        chunkData,
        m_metadata.intensitiesInfo.dtype
    );

    return spectrum;
}

QString ZarrManager::getChunkCacheKey(int chunkRow, int chunkCol) const
{
    return QString("%1_%2").arg(chunkRow).arg(chunkCol);
}

QVector<int> ZarrManager::findWavelengthIndices(double wlMin, double wlMax) const
{
    QVector<int> indices;

    for (int i = 0; i < m_metadata.wavelengths.size(); ++i) {
        double wl = m_metadata.wavelengths[i];
        if (wl >= wlMin && wl <= wlMax) {
            indices.append(i);
        }
    }

    return indices;
}

} // namespace core
} // namespace Map_Spec
