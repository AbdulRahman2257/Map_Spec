# Architecture Documentation

Technical overview of Map_Spec's design, components, and data flow.

---

## Table of Contents

- [System Overview](#system-overview)
- [Architecture Layers](#architecture-layers)
- [Core Components](#core-components)
- [UI Components](#ui-components)
- [Data Flow](#data-flow)
- [Threading Model](#threading-model)
- [Memory Management](#memory-management)
- [Design Patterns](#design-patterns)
- [Future Extensibility](#future-extensibility)

---

## System Overview

Map_Spec is a Qt-based desktop application for analyzing hyperspectral data stored in Zarr format. The architecture follows a layered design separating data handling (core) from presentation (UI).

```
+------------------------------------------+
|         User Interface Layer             |
|  (HeatmapWidget, SpectrumWidget, etc.)   |
+------------------+-----------------------+
                   |
                   v
+------------------------------------------+
|          Core Data Layer                 |
|  (ZarrManager, ZarrChunkReader, etc.)    |
+------------------+-----------------------+
                   |
                   v
+------------------------------------------+
|        External Libraries                |
|   (Qt, QCustomPlot, Blosc, filesystem)   |
+------------------------------------------+
```

---

## Architecture Layers

### 1. User Interface Layer (`ui/`)

**Responsibilities:**
- User interaction and event handling
- Data visualization (heatmaps, spectra, plots)
- UI controls and widgets
- User feedback (progress bars, status messages)

**Key Components:**
- `HeatmapWidget`: Interactive 2D intensity map
- `SpectrumWidget`: 1D spectrum plotting
- `VoltageLineEdit`: Custom input widget
- `Polygon`: Custom QCustomPlot item for ROI drawing

**Dependencies:**
- Qt Widgets (QWidget, QLabel, QPushButton, etc.)
- QCustomPlot (plotting library)
- Core layer (ZarrManager)

### 2. Core Data Layer (`core/`)

**Responsibilities:**
- Zarr file I/O and parsing
- Data decompression (Blosc)
- Metadata management
- Chunk loading and caching
- Data processing (wavelength filtering, background correction)

**Key Components:**
- `ZarrManager`: High-level Zarr API
- `ZarrChunkReader`: Low-level file reading
- `ZarrMetadata`: Metadata structures
- `HeatmapLoadWorker`: Asynchronous loading

**Dependencies:**
- Qt Core (QObject, QString, QVector, etc.)
- Blosc (compression library)
- C++ STL (memory management, algorithms)

### 3. External Libraries

#### Qt 6
**Usage**: GUI framework, event system, data structures  
**License**: LGPL v3  
**Integration**: System-installed or via Qt installer

#### QCustomPlot v2.1.1
**Usage**: Scientific plotting widget (heatmaps, line plots, custom items)  
**License**: GPL v3
**Integration**: **Vendored** in `external/qcustomplot/`

#### c-blosc
**Usage**: High-performance compression library  
**License**: BSD 3-Clause  
**Integration**: **vcpkg** package manager


#### C++ STL
**Usage**: Standard containers and algorithms  
**License**: Part of compiler toolchain  
**Integration**: Built-in

---

## Core Components

### ZarrManager

**Purpose**: High-level API for Zarr dataset access

**Key Methods:**
```cpp
bool load(const QString& zarrPath);
QVector<double> getWavelengths() const;
QPair<QVector<double>, QVector<float>> getSpectrum(int x, int y);
HeatmapLoadWorker* createHeatmapWorker(double wlMin, double wlMax);
```

**Design:**
- **Singleton-like usage**: One instance per loaded dataset
- **Lazy loading**: Wavelength data cached, intensities loaded on-demand
- **Chunk caching**: LRU cache for recently accessed chunks
- **Signal/slot**: Emits progress and error signals


### ZarrChunkReader

**Purpose**: Low-level chunk file reading and decompression

**Key Methods:**
```cpp
QByteArray readChunkFile(const QString& zarrPath,
                         const QString& datasetName,
                         const QVector<int>& chunkCoords);
QByteArray decompressBlosc(const QByteArray& compressed);
QVector<float> binaryToFloats(const QByteArray& binary, const QString& dtype);
```

**Design:**
- **Stateless**: No internal state, pure functions
- **Error reporting**: Returns empty data + sets error string
- **Endianness handling**: Converts big/little endian as needed
- **Type agnostic**: Supports float32, float64, int types

**Blosc Integration:**
```cpp
QByteArray ZarrChunkReader::decompressBlosc(const QByteArray& compressed) {
    // Check Blosc magic bytes (0x02, 0x01)
    if (!isBloscCompressed(compressed)) {
        return compressed;  // Already decompressed
    }
    
    // Get decompressed size from Blosc header
    size_t decompressedSize;
    blosc_cbuffer_sizes(compressed.data(), nullptr, nullptr, &decompressedSize);
    
    // Allocate and decompress
    QByteArray decompressed(decompressedSize, 0);
    blosc_decompress(compressed.data(), decompressed.data(), decompressedSize);
    
    return decompressed;
}
```

### ZarrMetadata

**Purpose**: Type-safe metadata structures

**Key Structures:**
```cpp
struct ZarrArrayInfo {
    QVector<qint64> shape;      // [rows, cols, wavelengths]
    QVector<qint64> chunks;     // [chunkRows, chunkCols, chunkWl]
    QString dtype;              // "<f4", ">f8", etc.
    QString compressor;         // "blosc", "zlib", "none"
};

struct ZarrAttributes {
    double startVoltageX, startVoltageY;
    double endVoltageX, endVoltageY;
    double stepX, stepY;
    QString measurementName;
};

struct ZarrMetadata {
    QString zarrRootPath;
    ZarrArrayInfo intensitiesInfo;
    ZarrArrayInfo wavelengthInfo;
    ZarrAttributes attrs;
    QVector<double> wavelengths;  // Cached
};
```

**Design:**
- **Plain old data (POD)**: Simple structs, no complex logic
- **Validation methods**: `isValid()`, `hasVoltageInfo()`
- **Helper methods**: Coordinate conversions, summaries

### HeatmapLoadWorker

**Purpose**: Asynchronous heatmap loading with progress updates

**Design Pattern**: Worker thread pattern

**Key Features:**
- **Chunked loading**: Processes N rows at a time (configurable)
- **Progress updates**: Emits `progress(int percent)` signal
- **Cancellable**: `cancel()` stops at next chunk boundary
- **Progressive display**: Emits partial data as it loads

**Usage:**
```cpp
// Create worker
auto* worker = zarrManager->createHeatmapWorker(400.0, 600.0, chunkSize=10);

// Connect signals
connect(worker, &HeatmapLoadWorker::chunkReady,
        this, &HeatmapWidget::updateProgressiveChunk);
connect(worker, &HeatmapLoadWorker::progress,
        progressBar, &QProgressBar::setValue);
connect(worker, &HeatmapLoadWorker::finished,
        this, &HeatmapWidget::finalizeProgressiveLoad);

// Start in background thread
worker->start();

// Later: cancel if needed
worker->cancel();
```

**Threading Model:**
```
Main Thread                     Worker Thread
    |                                |
    +-- Create worker                |
    +-- Connect signals              |
    +-- worker->start() ------------>|
    |                                +-- Load chunk 0
    |<----- chunkReady(data, 0, 10) -+
    +-- Update UI                    +-- Load chunk 1
    |<----- chunkReady(data, 10, 10)-+
    |                                +-- Load chunk 2
    |<----- finished(fullData) ------+
    +-- Finalize                     |
    +-- worker->deleteLater()        | (thread exits)
```

---

## UI Components

### HeatmapWidget

**Purpose**: Interactive 2D heatmap visualization

**Key Features:**
- **QCustomPlot-based**: Uses QCPColorMap for rendering
- **Crosshair**: Visual indicator at mouse position
- **Voltage display**: Shows X/Y voltages at cursor
- **ROI drawing**: Rectangle, line, polygon selection tools
- **Progressive loading**: Updates as chunks arrive
- **Colormap switching**: Viridis, diverging schemes

**Component Structure:**
```cpp
class HeatmapWidget {
    // Plot components
    QCustomPlot* m_customPlot;
    QCPColorMap* m_colorMap;
    QCPColorScale* m_colorScale;
    QCPItemLine* m_vLine;  // Crosshair vertical
    QCPItemLine* m_hLine;  // Crosshair horizontal
    
    // UI controls
    QCheckBox* m_crosshairCheck;
    QComboBox* m_colorSchemeCombo;
    VoltageLineEdit* m_voltageXLineEdit;
    
    // Data
    QVector<float> m_currentHeatmapData;
    int m_dataRows, m_dataCols;
    
    // Drawing system
    QVector<Shape> m_shapes;
    Shape m_currentShape;
};
```

**Event Handling:**
```cpp
void HeatmapWidget::handleMousePress(QMouseEvent* event) {
    // Get click position in data coordinates
    double x = m_customPlot->xAxis->pixelToCoord(event->pos().x());
    double y = m_customPlot->yAxis->pixelToCoord(event->pos().y());
    
    if (m_isDrawingMode) {
        handleDrawingClick(event);  // Add vertex to shape
    } else {
        // Emit signal for spectrum display
        int cellX = qRound(x);
        int cellY = qRound(y);
        emit pixelClicked(cellX, cellY);
    }
}
```

### SpectrumWidget

**Purpose**: 1D spectrum plotting and wavelength filtering

**Key Features:**
- **Interactive plot**: QCustomPlot line graph
- **Wavelength range selector**: Draggable region indicators
- **Filter controls**: Min/max wavelength spinboxes
- **Visual feedback**: Shaded region shows selected range

**Wavelength Filtering:**
```cpp
void SpectrumWidget::updateLinearRegion() {
    // Create/update visual region
    if (!m_filterRegion) {
        m_filterRegion = new QCPItemRect(m_customPlot);
        m_filterRegion->setBrush(QBrush(QColor(100, 100, 255, 50)));
    }
    
    // Position at wavelength bounds
    m_filterRegion->topLeft->setCoords(m_currentMinWl, 1.0);
    m_filterRegion->bottomRight->setCoords(m_currentMaxWl, 0.0);
    
    // Add draggable lines
    m_minWlLine->start->setCoords(m_currentMinWl, 0.0);
    m_minWlLine->end->setCoords(m_currentMinWl, 1.0);
    // ... similar for m_maxWlLine
}
```

---

## Data Flow

### Loading Zarr File

```
User: File -> Open Zarr
    |
    v
MainWindow::onOpenZarr()
    |
    v
ZarrManager::load("path/to/data.zarr")
    |
    v
+--------------------------------------+
| 1. Read metadata                     |
|    - Parse .zarray (intensities)     |
|    - Parse .zarray (wavelength)      |
|    - Parse .zattrs (voltages)        |
| 2. Validate structure                |
|    - Check shape compatibility       |
|    - Verify compressor support       |
| 3. Load wavelength array             |
|    - Read chunk file(s)              |
|    - Decompress if needed            |
|    - Cache in memory                 |
+--------------------------------------+
    |
    v
emit loadFinished()
    |
    v
MainWindow updates UI
```

### Displaying Heatmap

```
User: Set wavelength range -> Load Heatmap
    |
    v
HeatmapWidget::loadHeatmap(minWl, maxWl)
    |
    v
Create HeatmapLoadWorker
    |
    v
Worker thread starts
    |
    v
+--------------------------------------+
| For each row chunk:                  |
|   1. Identify wavelength indices     |
|   2. Load required chunks            |
|   3. Extract row data                |
|   4. Integrate over wavelengths      |
|   5. Emit chunkReady signal          |
+--------------------------------------+
    | (signals emitted periodically)
    v
HeatmapWidget::updateProgressiveChunk()
    |
    v
Update QCPColorMap data
    |
    v
m_customPlot->replot()
    | (all chunks processed)
    v
HeatmapWidget::finalizeProgressiveLoad()
    |
    v
Complete heatmap displayed
```

### Displaying Spectrum

```
User: Click pixel (50, 50)
    |
    v
HeatmapWidget::handleMousePress()
    |
    v
emit pixelClicked(50, 50)
    |
    v
MainWindow::onPixelClicked(50, 50)
    |
    v
ZarrManager::getSpectrum(50, 50)
    |
    v
+--------------------------------------+
| 1. Convert (x,y) to chunk coords     |
|    chunkRow = 50 / chunkSize         |
|    chunkCol = 50 / chunkSize         |
| 2. For each wavelength chunk:        |
|    - Check cache                     |
|    - Load if not cached              |
|    - Extract pixel intensity         |
| 3. Build intensity array             |
+--------------------------------------+
    |
    v
Return (wavelengths, intensities)
    |
    v
SpectrumWidget::plotSpectrum(x, y, wl, int)
    |
    v
Create QCPGraph and plot data
```

---

## Threading Model

### Main Thread

**Responsibilities:**
- UI rendering and event handling
- User input processing
- Progress updates
- Final data display

**Qt Event Loop:**
```
+-------------------+
|  Event Queue      |
|  +-------------+  |
|  | MouseEvent  |  |
|  | KeyEvent    |  |
|  | Signal      |  |
|  | Timer       |  |
|  +-------------+  |
+--------+----------+
         |
         v
   Process Event
         |
         v
    Update UI
         |
         v
   Return to loop
```

### Worker Threads

**Purpose**: Background data loading without blocking UI

**QThread Subclasses:**
- `HeatmapLoadWorker`: Loads 2D heatmap data
- `HeatmapWithBackgroundLoadWorker`: Loads with background correction

**Communication:**
```
Main Thread          Worker Thread
    |                     |
    +-- Start worker ---->|
    |                     +-- Process data
    |                     +-- emit chunkReady()
    |<--- Signal received-+
    +-- Update UI         |
    |                     +-- Process more
    |                     +-- emit progress()
    |<--- Signal received-+
    +-- Update progress   |
    |                     +-- Finish
    |                     +-- emit finished()
    |<--- Signal received-+
    +-- Finalize          |
    +-- deleteLater() --->|
    |                     +-- (thread exits)
```

**Thread Safety:**
- Workers do NOT share mutable data with main thread
- All communication via signals
- Each worker owns its data during execution
- ZarrManager operations are NOT thread-safe (use from single thread)

---

## Memory Management

### Qt Object Ownership

```cpp
// Parent-child ownership
auto* widget = new HeatmapWidget(parent);  // Parent deletes when destroyed
auto* layout = new QVBoxLayout(widget);    // Widget owns layout

// Manual ownership
auto* worker = new HeatmapLoadWorker(...);
worker->start();
connect(worker, &QThread::finished, worker, &QObject::deleteLater);
```

### Chunk Caching

```cpp
class ZarrManager {
private:
    QMap<QString, QVector<float>> m_chunkCache;
    int m_maxCacheSize = 100;  // Max cached chunks
    
    void clearCache() {
        m_chunkCache.clear();
    }
    
    QString getChunkCacheKey(int chunkRow, int chunkCol) const {
        return QString("%1_%2").arg(chunkRow).arg(chunkCol);
    }
};
```

**Cache Policy:**
- LRU (Least Recently Used) eviction
- Size limit: 100 chunks (configurable)
- Cache cleared on file close

---

## Design Patterns

### 1. Model-View Pattern (Qt MVC)

```
Model (Core):              View (UI):
ZarrManager    <--------->  HeatmapWidget
    |                           |
    +-- Data access             +-- Visualization
    +-- logic                   +-- User interaction
    +-- State management        +-- Visual feedback
```

### 2. Observer Pattern (Signals/Slots)

```cpp
// Subject (Observable)
class ZarrManager : public QObject {
signals:
    void loadProgress(int percent);
    void loadFinished();
    void loadError(const QString& message);
};

// Observer
class MainWindow : public QMainWindow {
private slots:
    void onLoadProgress(int percent) { /* Update UI */ }
    void onLoadFinished() { /* Enable controls */ }
    void onLoadError(const QString& msg) { /* Show error */ }
};
```

### 3. Worker Pattern (Async Processing)

```cpp
// Long-running operation in worker thread
class HeatmapLoadWorker : public QThread {
protected:
    void run() override {
        for (int row = 0; row < totalRows; row += chunkSize) {
            if (m_isCancelled) break;
            
            // Process chunk
            QVector<float> chunk = loadChunk(row);
            
            // Notify main thread (thread-safe)
            emit chunkReady(chunk, row, chunkSize);
        }
        emit finished(fullData);
    }
};
```


---

## Future Extensibility

### Plugin System

```cpp
// Future: Abstract plugin interface
class IAnalysisPlugin {
public:
    virtual QString name() const = 0;
    virtual void process(const QVector<float>& data) = 0;
    virtual QWidget* configWidget() = 0;
};

// Plugins could provide:
// - Peak fitting algorithms
// - Custom colormaps
// - Export formats
// - Analysis tools
```

### Alternative Data Formats

```cpp
// Future: Abstract data source
class IDataSource {
public:
    virtual bool load(const QString& path) = 0;
    virtual QVector<double> getWavelengths() const = 0;
    virtual QVector<float> getSpectrum(int x, int y) = 0;
};

class ZarrDataSource : public IDataSource { /* ... */ };
class HDF5DataSource : public IDataSource { /* ... */ };
class TiffDataSource : public IDataSource { /* ... */ };
```
---

## Performance Considerations

### Bottlenecks

1. **File I/O**: Reading many small chunk files
   - **Mitigation**: Chunk caching, batch loading

2. **Decompression**: Blosc decompression CPU-intensive
   - **Mitigation**: Worker threads, progressive loading

3. **UI Updates**: Frequent replot() calls slow
   - **Mitigation**: Batch updates, throttle replot frequency

### Optimization Strategies

```cpp
// 1. Chunk size tuning
const int OPTIMAL_CHUNK_SIZE = 10;  // Balance I/O vs progress updates

// 2. Selective loading
// Don't load entire dataset, only visible wavelength range
QVector<int> wlIndices = findWavelengthIndices(minWl, maxWl);

// 3. Progressive display
// Show partial data immediately
emit chunkReady(partialData, rowStart, rowCount);

// 4. Cache invalidation
// Clear cache when switching datasets
m_chunkCache.clear();
```

---

## Conclusion

Map_Spec's architecture balances:
- **Simplicity**: Clear separation of concerns
- **Performance**: Async loading, caching, progressive display
- **Maintainability**: Well-defined components, minimal coupling
- **Extensibility**: Plugin-ready design, abstract interfaces

The layered architecture allows:
- Independent testing of core vs UI
- Easy addition of new data formats
- Plugin development without core changes
- Cross-platform deployment

**Key Design Decisions:**
- Vendor simple dependencies (QCustomPlot), package-manage complex ones (Blosc)
- Qt-based threading for UI responsiveness
- LRU caching strategy for memory efficiency
- Progressive loading for large dataset handling

---

**See Also:**
- [BUILD.md](BUILD.md) - Build system details
- [THIRD_PARTY_NOTICES.txt](../THIRD_PARTY_NOTICES.txt) - License information