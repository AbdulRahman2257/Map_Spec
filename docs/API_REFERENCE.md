# API Reference

Complete reference for Map_Spec's core classes and public interfaces.

## Table of Contents

- [Core Classes](#core-classes)
  - [ZarrMetadata](#zarrmetadata)
  - [ZarrChunkReader](#zarrchunkreader)
  - [ZarrManager](#zarrmanager)
  - [HeatmapLoadWorker](#heatmaploadworker)
  - [HeatmapWithBackgroundLoadWorker](#heatmapwithbackgroundloadworker)
- [UI Classes](#ui-classes)
  - [HeatmapWidget](#heatmapwidget)
  - [SpectrumWidget](#spectrumwidget)
  - [VoltageLineEdit](#voltagelineedit)
  - [Polygon](#polygon)

---

## Core Classes

### ZarrMetadata

**Namespace:** `Map_Spec::core`  
**Header:** `Map_Spec/core/ZarrMetadata.h`  
**Type:** Header-only data structures

Plain C++ structs for storing Zarr metadata. No Qt dependencies except containers.

#### ZarrArrayInfo

Represents metadata for a Zarr array.

```cpp
struct ZarrArrayInfo {
    QVector<qint64> shape;
    QVector<qint64> chunks;
    QString dtype;
    QString order;
    QString compressor;
    QString compressorCodec;
    int compressorLevel;
    int fillValue;
};
```

**Methods:**

```cpp
// Check if array info is valid
bool isValid() const;

// Get total number of elements
qint64 totalElements() const;

// Get number of chunks in each dimension
QVector<qint64> numChunks() const;

// Get bytes per element based on dtype
int bytesPerElement() const;

// Check endianness
bool isLittleEndian() const;
bool isBigEndian() const;

// Check data type
bool isFloat() const;
```

**Example:**
```cpp
ZarrArrayInfo info;
info.shape = {100, 100, 500};
info.chunks = {1, 1, 500};
info.dtype = "<f4";

if (info.isValid()) {
    qDebug() << "Total elements:" << info.totalElements();
    qDebug() << "Bytes per element:" << info.bytesPerElement();
}
```

---

#### ZarrAttributes

Represents Zarr file attributes (voltage ranges, metadata).

```cpp
struct ZarrAttributes {
    double startVoltageX;
    double endVoltageX;
    double startVoltageY;
    double endVoltageY;
    double stepX;
    double stepY;
    QString measurementName;
    QString zarrPath;
    QString singleConfigState;
    QJsonObject additionalAttrs;
};
```

**Methods:**

```cpp
// Check if voltage info is available
bool hasVoltageInfo() const;

// Get voltage ranges
double voltageRangeX() const;
double voltageRangeY() const;
```

**Example:**
```cpp
ZarrAttributes attrs;
attrs.startVoltageX = -1.0;
attrs.endVoltageX = 1.0;

if (attrs.hasVoltageInfo()) {
    qDebug() << "X range:" << attrs.voltageRangeX() << "V";
}
```

---

#### ZarrMetadata

Complete metadata for a Zarr file.

```cpp
struct ZarrMetadata {
    QString zarrRootPath;
    QString intensitiesPath;
    QString wavelengthPath;
    
    ZarrArrayInfo intensitiesInfo;
    ZarrArrayInfo wavelengthInfo;
    ZarrAttributes attrs;
    
    QVector<double> wavelengths;
};
```

**Methods:**

```cpp
// Get grid dimensions
int rows() const;
int cols() const;
int nWavelengths() const;

// Check if metadata is valid
bool isValid() const;

// Get wavelength range
QPair<double, double> wavelengthRange() const;

// Get formatted summary
QString summary() const;
```

**Example:**
```cpp
ZarrMetadata meta;
// ... populate from file ...

if (meta.isValid()) {
    qDebug() << "Grid:" << meta.rows() << "x" << meta.cols();
    auto wlRange = meta.wavelengthRange();
    qDebug() << "Wavelengths:" << wlRange.first << "-" << wlRange.second;
}
```

---

#### GridInfo

Information about the measurement grid with coordinate conversion.

```cpp
struct GridInfo {
    int rows, cols, nWavelengths;
    double startVoltageX, endVoltageX;
    double startVoltageY, endVoltageY;
    double stepX, stepY;
    QString measurementName;
    QString zarrPath;
};
```

**Methods:**

```cpp
// Convert pixel to voltage
QPair<double, double> pixelToVoltage(int x, int y) const;

// Convert voltage to pixel
QPair<int, int> voltageToPixel(double vx, double vy) const;

// Validate coordinates
bool isValidPixel(int x, int y) const;
bool isValidVoltage(double vx, double vy) const;
```

**Example:**
```cpp
GridInfo grid = zarrManager->getGridInfo();

// Pixel (50, 25) to voltage
auto voltages = grid.pixelToVoltage(50, 25);
qDebug() << "Voltage:" << voltages.first << "," << voltages.second;

// Voltage (0.5, -1.0) to pixel
auto pixels = grid.voltageToPixel(0.5, -1.0);
qDebug() << "Pixel:" << pixels.first << "," << pixels.second;
```

---

### ZarrChunkReader

**Namespace:** `Map_Spec::core`  
**Header:** `Map_Spec/core/ZarrChunkReader.h`

Low-level Zarr chunk file reader with Blosc decompression.

#### Constructor

```cpp
ZarrChunkReader(QObject* parent = nullptr);
~ZarrChunkReader();
```

#### Public Methods

##### readChunkFile()

Read a chunk file from disk.

```cpp
QByteArray readChunkFile(
    const QString& zarrPath,
    const QString& datasetName,
    const QVector<int>& chunkCoords);
```

**Parameters:**
- `zarrPath` - Path to .zarr directory
- `datasetName` - Name of array ("intensities", "wavelength")
- `chunkCoords` - Chunk coordinates (e.g., {0, 5, 0})

**Returns:** Binary data (compressed or uncompressed)

**Example:**
```cpp
ZarrChunkReader reader;
QByteArray data = reader.readChunkFile(
    "data.zarr",
    "intensities",
    {10, 20, 0}  // row 10, col 20, wavelength chunk 0
);
```

---

##### isBloscCompressed()

Check if data is Blosc-compressed.

```cpp
bool isBloscCompressed(const QByteArray& data) const;
```

**Returns:** `true` if data has Blosc header signature

---

##### decompressBlosc()

Decompress Blosc-compressed data.

```cpp
QByteArray decompressBlosc(const QByteArray& compressed);
```

**Returns:** Decompressed binary data  
**Note:** If input is not compressed, returns input unchanged

**Example:**
```cpp
QByteArray compressed = reader.readChunkFile(...);
QByteArray raw = reader.decompressBlosc(compressed);
```

---

##### binaryToFloats()

Convert binary data to float array.

```cpp
QVector<float> binaryToFloats(
    const QByteArray& binary,
    const QString& dtype);
```

**Parameters:**
- `binary` - Raw binary data
- `dtype` - Data type string (e.g., "<f4", ">f8")

**Supported dtypes:** `<f4`, `>f4`, `<f8`, `>f8`

**Example:**
```cpp
QVector<float> floats = reader.binaryToFloats(raw, "<f4");
```

---

##### binaryToDoubles()

Convert binary data to double array.

```cpp
QVector<double> binaryToDoubles(
    const QByteArray& binary,
    const QString& dtype);
```

**Example:**
```cpp
QVector<double> doubles = reader.binaryToDoubles(raw, "<f8");
```

---

##### Error Handling

```cpp
QString lastError() const;
void clearError();
```

**Example:**
```cpp
QByteArray data = reader.readChunkFile(...);
if (data.isEmpty()) {
    qWarning() << "Error:" << reader.lastError();
}
```

---

### ZarrManager

**Namespace:** `Map_Spec::core`  
**Header:** `Map_Spec/core/ZarrManager.h`  
**Inherits:** `QObject`

High-level Zarr file manager with caching and worker creation.

#### Constructor

```cpp
ZarrManager(QObject* parent = nullptr);
~ZarrManager();
```

---

#### File Operations

##### load()

Load a Zarr file from disk.

```cpp
bool load(const QString& zarrPath);
```

**Parameters:**
- `zarrPath` - Path to .zarr directory

**Returns:** `true` on success, `false` on error

**Side effects:**
- Reads all metadata files
- Loads wavelength array
- Prepares for data access
- Clears any previous data

**Example:**
```cpp
ZarrManager manager;
if (manager.load("data.zarr")) {
    qDebug() << "Loaded successfully";
} else {
    qWarning() << "Error:" << manager.lastError();
}
```

---

##### close()

Close the current Zarr file and free resources.

```cpp
void close();
```

**Side effects:**
- Clears all cached data
- Resets metadata
- Sets `isLoaded()` to `false`

---

##### isLoaded()

Check if a Zarr file is currently loaded.

```cpp
bool isLoaded() const;
```

---

##### clearCache()

Clear the chunk cache to free memory.

```cpp
void clearCache();
```

---

#### Metadata Access

##### getWavelengths()

Get wavelength array.

```cpp
QVector<double> getWavelengths() const;
```

**Returns:** Wavelength values in nm  
**Note:** Empty if not loaded

---

##### getShape()

Get intensities array shape.

```cpp
QVector<qint64> getShape() const;
```

**Returns:** `[rows, cols, wavelengths]`

---

##### getGridInfo()

Get grid information with coordinate helpers.

```cpp
GridInfo getGridInfo() const;
```

**Example:**
```cpp
GridInfo grid = manager.getGridInfo();
qDebug() << "Grid size:" << grid.rows << "x" << grid.cols;
qDebug() << "Voltage range X:" << grid.startVoltageX << "to" << grid.endVoltageX;
```

---

##### getMetadata()

Get all metadata as a map.

```cpp
QMap<QString, QVariant> getMetadata() const;
```

**Returns:** Map with keys like `"rows"`, `"cols"`, `"wavelength_min"`, etc.

---

##### getSummary()

Get formatted metadata summary string.

```cpp
QString getSummary() const;
```

**Returns:** Multi-line text summary for display

---

#### Data Access

##### getSpectrum()

Get spectrum at a pixel (X, Y coordinates).

```cpp
QPair<QVector<double>, QVector<float>> getSpectrum(int x, int y);
```

**Parameters:**
- `x` - X coordinate (column index)
- `y` - Y coordinate (row index)

**Returns:** Pair of (wavelengths, intensities)  
**Note:** Both vectors empty on error

**Example:**
```cpp
auto spectrum = manager.getSpectrum(50, 25);
if (!spectrum.first.isEmpty()) {
    for (int i = 0; i < spectrum.first.size(); ++i) {
        qDebug() << spectrum.first[i] << "nm:" << spectrum.second[i];
    }
}
```

---

##### getPixelSpectrum()

Get spectrum at a pixel (row, col indices directly).

```cpp
QVector<float> getPixelSpectrum(int row, int col);
```

**Note:** Uses internal row/col convention (may differ from X/Y)

---

##### getVoltage()

Convert pixel coordinates to voltage.

```cpp
QPair<double, double> getVoltage(int x, int y) const;
```

**Returns:** `(voltageX, voltageY)` in volts

---

#### Worker Creation

##### createHeatmapWorker()

Create a worker for async heatmap calculation.

```cpp
HeatmapLoadWorker* createHeatmapWorker(
    double wlMin,
    double wlMax,
    int chunkSize = 10);
```

**Parameters:**
- `wlMin` - Minimum wavelength (nm)
- `wlMax` - Maximum wavelength (nm)
- `chunkSize` - Rows to process per chunk (default: 10)

**Returns:** Worker object (caller owns, use `deleteLater()`)  
**Returns:** `nullptr` on error

**Example:**
```cpp
HeatmapLoadWorker* worker = manager.createHeatmapWorker(400, 700, 10);
if (worker) {
    connect(worker, &HeatmapLoadWorker::finished,
            this, &MyClass::onHeatmapReady);
    worker->start();
}
```

---

##### createHeatmapWithBackgroundWorker()

Create a worker for background-corrected heatmap.

```cpp
HeatmapWithBackgroundLoadWorker* createHeatmapWithBackgroundWorker(
    double wlMin,
    double wlMax,
    int bgX,
    int bgY,
    int chunkSize = 2);
```

**Parameters:**
- `wlMin`, `wlMax` - Wavelength range
- `bgX`, `bgY` - Background pixel coordinates
- `chunkSize` - Rows per chunk

**Calculation:** `(Signal/Background - 1)` for each pixel

---

#### Validation

##### validateIndices()

Check if pixel coordinates are valid.

```cpp
bool validateIndices(int x, int y) const;
```

---

##### validateWavelengthRange()

Check if wavelength range is valid.

```cpp
bool validateWavelengthRange(double wlMin, double wlMax) const;
```

**Checks:**
- Range has overlap with data
- `wlMin < wlMax`

---

#### Error Handling

```cpp
QString lastError() const;
```

**Example:**
```cpp
if (!manager.load(path)) {
    QMessageBox::critical(this, "Error", manager.lastError());
}
```

---

### HeatmapLoadWorker

**Namespace:** `Map_Spec::core`  
**Header:** `Map_Spec/core/HeatmapLoadWorker.h`  
**Inherits:** `QThread`

Background worker for progressive heatmap loading.

#### Constructor

```cpp
HeatmapLoadWorker(
    ZarrManager* zarrManager,
    double wlMin,
    double wlMax,
    int chunkSize,
    QObject* parent = nullptr);
```

**Parameters:**
- `zarrManager` - Pointer to ZarrManager (must remain valid)
- `wlMin`, `wlMax` - Wavelength range for integration
- `chunkSize` - Number of rows to process per chunk

---

#### Public Methods

##### cancel()

Request worker cancellation.

```cpp
void cancel();
```

**Note:** Non-blocking. Call `wait()` to ensure thread exits.

**Example:**
```cpp
worker->cancel();
worker->wait(2000);  // Wait up to 2 seconds
```

---

##### isCancelled()

Check if cancellation was requested.

```cpp
bool isCancelled() const;
```

---

#### Signals

##### progress()

Emitted periodically during processing.

```cpp
void progress(int percent);
```

**Parameters:** `percent` - Progress percentage (0-100)

---

##### chunkReady()

Emitted when a chunk is processed.

```cpp
void chunkReady(
    QVector<float> chunkData,
    int startRow,
    int rowCount);
```

**Parameters:**
- `chunkData` - Intensity values for this chunk
- `startRow` - First row of chunk
- `rowCount` - Number of rows in chunk

**Data layout:** Row-major, `chunkData[localRow * cols + col]`

---

##### finished()

Emitted when all processing is complete.

```cpp
void finished(QVector<float> finalHeatmap);
```

**Parameters:** `finalHeatmap` - Complete heatmap data (row-major)

---

##### error()

Emitted on error.

```cpp
void error(QString errorMsg);
```

---

#### Usage Example

```cpp
// Create worker
HeatmapLoadWorker* worker = manager->createHeatmapWorker(400, 700);

// Connect signals
connect(worker, &HeatmapLoadWorker::progress,
        progressBar, &QProgressBar::setValue);

connect(worker, &HeatmapLoadWorker::chunkReady,
        this, &MyWidget::updateChunk);

connect(worker, &HeatmapLoadWorker::finished,
        this, &MyWidget::displayFinalHeatmap);

connect(worker, &HeatmapLoadWorker::finished,
        worker, &QObject::deleteLater);

// Start processing
worker->start();

// Later... cancel if needed
worker->cancel();
worker->wait();
```

---

### HeatmapWithBackgroundLoadWorker

**Namespace:** `Map_Spec::core`  
**Header:** `Map_Spec/core/HeatmapLoadWorker.h`  
**Inherits:** `QThread`

Background worker for background-corrected heatmap calculation.

#### Constructor

```cpp
HeatmapWithBackgroundLoadWorker(
    ZarrManager* zarrManager,
    double wlMin,
    double wlMax,
    int bgX,
    int bgY,
    int chunkSize,
    QObject* parent = nullptr);
```

**Additional parameters:**
- `bgX`, `bgY` - Background pixel coordinates

---

#### Calculation

For each pixel:
```
Contrast = (Signal / Background) - 1
```

Where:
- `Signal[wl]` = Intensity at pixel for wavelength `wl`
- `Background[wl]` = Intensity at background pixel for wavelength `wl`
- Integration over wavelength range `[wlMin, wlMax]`

**Result interpretation:**
- `> 0` - Brighter than background
- `= 0` - Same as background
- `< 0` - Dimmer than background

---

#### Signals

Same as `HeatmapLoadWorker`:
- `progress(int percent)`
- `chunkReady(QVector<float>, int, int)`
- `finished(QVector<float>)`
- `error(QString)`

---

## UI Classes

### HeatmapWidget

**Namespace:** `Map_Spec::ui`  
**Header:** `Map_Spec/ui/HeatmapWidget.h`  
**Inherits:** `QWidget`

Interactive heatmap display with ROI drawing.

#### Constructor

```cpp
HeatmapWidget(QWidget* parent = nullptr);
```

---

#### Public Methods

##### setZarrManager()

Set the ZarrManager for data access.

```cpp
void setZarrManager(ZarrManager* manager);
```

---

##### Progressive Loading

```cpp
void startProgressiveLoad(
    int totalRows, int totalCols,
    double minVx, double maxVx,
    double minVy, double maxVy);

void updateProgressiveChunk(
    const QVector<float>& chunkData,
    int startRow, int rowCount);

void finalizeProgressiveLoad();

void cancelProgressiveLoad();
```

**Usage pattern:**
1. Call `startProgressiveLoad()` before worker starts
2. Connect worker's `chunkReady` to `updateProgressiveChunk`
3. Call `finalizeProgressiveLoad()` when worker finishes

---

##### Drawing Mode

```cpp
void setDrawingMode(bool enabled, const QString& tool = "");
void clearSelection();
void undoLastShape();
```

**Tools:** `"line"`, `"rectangle"`, `"polygon"`

---

##### Export

```cpp
void exportSelectionToCSV(const QString& filepath);
QSet<QPair<int, int>> getTotalSelection() const;
```

---

##### Background Indicator

```cpp
void setBackgroundPixel(int x, int y);
```

**Effect:** Shows red box at background pixel

---

##### Colormap

```cpp
void setColormapMode(bool useContrast);
```

**Modes:**
- `false` - Viridis (for raw data)
- `true` - Diverging blue-white-red (for contrast)

---

#### Signals

##### pixelClicked()

```cpp
void pixelClicked(int x, int y);
```

Emitted when user clicks a pixel.

---

##### selectionChanged()

```cpp
void selectionChanged(int numPixels);
```

Emitted when ROI selection changes.

---

### SpectrumWidget

**Namespace:** `Map_Spec::ui`  
**Header:** `Map_Spec/ui/SpectrumWidget.h`  
**Inherits:** `QWidget`

Spectrum plotting with wavelength filtering.

#### Constructor

```cpp
SpectrumWidget(QWidget* parent = nullptr);
```

---

#### Public Methods

##### plotSpectrum()

Display a spectrum.

```cpp
void plotSpectrum(
    int x, int y,
    const QVector<double>& wavelengths,
    const QVector<float>& intensities,
    const QString& mode);
```

**Parameters:**
- `x`, `y` - Pixel coordinates (for display)
- `wavelengths` - X-axis data (nm)
- `intensities` - Y-axis data
- `mode` - Display mode (`"Raw"`, `"Background"`, `"Contrast"`)

---

##### clearPlot()

Clear the spectrum plot.

```cpp
void clearPlot();
```

---

##### Filter State

```cpp
bool isFilterActive() const;
double getCurrentMinWl() const;
double getCurrentMaxWl() const;
```

---

#### Signals

##### wavelengthRangeChanged()

```cpp
void wavelengthRangeChanged(double minWl, double maxWl);
```

Emitted when user applies a new wavelength filter.

---

### VoltageLineEdit

**Namespace:** `Map_Spec::ui`  
**Header:** `Map_Spec/ui/VoltageLineEdit.h`  
**Inherits:** `QLineEdit`

Custom line edit for voltage input with automatic formatting.

#### Constructor

```cpp
VoltageLineEdit(int decimals = 3, QWidget* parent = nullptr);
```

---

#### Public Methods

```cpp
double getValue() const;
void setValue(double value);
```

**Format:** Automatically appends " V" suffix, formats to specified decimals

**Example:**
```cpp
VoltageLineEdit* edit = new VoltageLineEdit(3);
edit->setValue(1.234);  // Displays "1.234 V"
double val = edit->getValue();  // Returns 1.234
```

---

### Polygon

**Namespace:** `Map_Spec::ui`  
**Header:** `Map_Spec/ui/Polygon.h`  
**Inherits:** `QCPAbstractItem`

Custom QCustomPlot item for drawing polygons.

#### Constructor

```cpp
Polygon(QCustomPlot* parentPlot);
```

---

#### Public Methods

```cpp
void addVertex(const QPointF& point);
void setVertices(const QVector<QPointF>& vertices);
void clearVertices();
void setPen(const QPen& pen);
void setBrush(const QBrush& brush);
void setClosed(bool closed);
```

**Example:**
```cpp
Polygon* poly = new Polygon(customPlot);
poly->addVertex(QPointF(10, 20));
poly->addVertex(QPointF(30, 40));
poly->addVertex(QPointF(50, 30));
poly->setClosed(true);
poly->setPen(QPen(Qt::red, 2));
```

---

## Usage Examples

### Complete Workflow Example

```cpp
#include "Map_Spec/core/ZarrManager.h"
#include "Map_Spec/core/HeatmapLoadWorker.h"
#include "Map_Spec/ui/HeatmapWidget.h"
#include "Map_Spec/ui/SpectrumWidget.h"

// 1. Create components
ZarrManager* manager = new ZarrManager(this);
HeatmapWidget* heatmap = new HeatmapWidget(this);
SpectrumWidget* spectrum = new SpectrumWidget(this);

// 2. Load Zarr file
if (!manager->load("data.zarr")) {
    qWarning() << "Load failed:" << manager->lastError();
    return;
}

// 3. Create heatmap worker
auto grid = manager->getGridInfo();
heatmap->startProgressiveLoad(
    grid.rows, grid.cols,
    grid.startVoltageX, grid.endVoltageX,
    grid.startVoltageY, grid.endVoltageY);

HeatmapLoadWorker* worker = manager->createHeatmapWorker(400, 700);

connect(worker, &HeatmapLoadWorker::chunkReady,
        heatmap, &HeatmapWidget::updateProgressiveChunk);

connect(worker, &HeatmapLoadWorker::finished,
        [heatmap](QVector<float>) {
            heatmap->finalizeProgressiveLoad();
        });

connect(worker, &HeatmapLoadWorker::finished,
        worker, &QObject::deleteLater);

worker->start();

// 4. Connect pixel click to spectrum view
connect(heatmap, &HeatmapWidget::pixelClicked,
        [manager, spectrum](int x, int y) {
            auto data = manager->getSpectrum(x, y);
            spectrum->plotSpectrum(x, y, data.first, data.second, "Raw");
        });

// 5. Apply wavelength filter
connect(spectrum, &SpectrumWidget::wavelengthRangeChanged,
        [manager, heatmap](double minWl, double maxWl) {
            // Create new worker for filtered range
            auto worker = manager->createHeatmapWorker(minWl, maxWl);
            // ... connect and start ...
        });
```

---

**See [DEVELOPER_GUIDE.md](DEVELOPER_GUIDE.md) for architecture details and [USER_GUIDE.md](USER_GUIDE.md) for usage instructions.**