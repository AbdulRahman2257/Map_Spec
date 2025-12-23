# Developer Guide

Guide for developers who want to understand, modify, or contribute to Map_Spec.

## Table of Contents

- [Architecture Overview](#architecture-overview)
- [Code Organization](#code-organization)
- [Core Components](#core-components)
- [UI Components](#ui-components)
- [Data Flow](#data-flow)
- [Threading Model](#threading-model)
- [Testing](#testing)
- [Contributing](#contributing)
- [Coding Standards](#coding-standards)

---

## Architecture Overview

### Design Philosophy

Map_Spec follows a **layered architecture** with clear separation of concerns:

```
+-------------------------------------------+
|           UI Layer (Qt Widgets)           |
|  MainWindow, HeatmapWidget, SpectrumWidget|
+-------------------------------------------+
|         Core Layer (Data & Logic)         |
|   ZarrManager, HeatmapLoadWorker          |
+-------------------------------------------+
|       Infrastructure Layer                |
|   ZarrChunkReader, Blosc, QCustomPlot     |
+-------------------------------------------+
```

**Key principles:**
- **Separation of UI and Logic** - Core components don't depend on Qt Widgets
- **Asynchronous Processing** - Heavy computations in worker threads
- **Progressive Loading** - Chunked data loading for responsive UI
- **Caching** - Intelligent data caching to minimize disk I/O

---

## Code Organization

### Directory Structure

```
Map_Spec/
+-- src/
|   +-- core/                    # Business logic (no UI dependencies)
|   |   +-- ZarrChunkReader.cpp  # Low-level Zarr I/O
|   |   +-- ZarrManager.cpp      # High-level data management
|   |   +-- HeatmapLoadWorker.cpp # Async heatmap calculation
|   |
|   +-- ui/                      # UI components
|       +-- HeatmapWidget.cpp    # Heatmap visualization
|       +-- SpectrumWidget.cpp   # Spectrum plotting
|       +-- VoltageLineEdit.cpp  # Custom input widget
|       +-- Polygon.cpp          # Custom QCustomPlot item
|
+-- include/
|   +-- Map_Spec/
|       +-- core/                # Core headers (public API)
|       |   +-- ZarrMetadata.h
|       |   +-- ZarrChunkReader.h
|       |   +-- ZarrManager.h
|       |   +-- HeatmapLoadWorker.h
|       |
|       +-- ui/                  # UI headers
|           +-- HeatmapWidget.h
|           +-- SpectrumWidget.h
|           +-- VoltageLineEdit.h
|           +-- Polygon.h
|
+-- tests/
|   +-- core/                    # Unit tests
|       +-- test_ZarrMetadata.cpp
|       +-- test_ZarrChunkReader.cpp
|       +-- test_ZarrManager.cpp
|       +-- test_HeatmapLoadWorker.cpp
|
+-- external/
|   +-- qcustomplot/             # Third-party dependencies
|       +-- qcustomplot.cpp
|       +-- qcustomplot.h
|       +-- GPL.txt
|
+-- docs/                        # Documentation
+-- main.cpp                     # Application entry point
+-- mainwindow.cpp               # Main window implementation
+-- CMakeLists.txt               # Build configuration
```

### Namespace Organization

All Map_Spec code is organized under namespaces:

```cpp
namespace Map_Spec {
    namespace core {
        // Data management classes
        class ZarrManager;
        class ZarrChunkReader;
        class HeatmapLoadWorker;
    }
    
    namespace ui {
        // UI widget classes
        class HeatmapWidget;
        class SpectrumWidget;
        class VoltageLineEdit;
    }
}
```

**Usage:**
```cpp
using namespace Map_Spec::core;
using namespace Map_Spec::ui;
```

---

## Core Components

### ZarrMetadata (Data Structures)

**File:** `include/Map_Spec/core/ZarrMetadata.h`

**Purpose:** Plain data structures for Zarr metadata.

**Key structures:**
```cpp
struct ZarrArrayInfo {
    QVector<qint64> shape;      // Array dimensions
    QVector<qint64> chunks;     // Chunk dimensions
    QString dtype;              // Data type (e.g., "<f4")
    QString compressor;         // Compression codec
    // ... helper methods
};

struct ZarrAttributes {
    double startVoltageX, endVoltageX;
    double startVoltageY, endVoltageY;
    double stepX, stepY;
    QString measurementName;
    // ... voltage calculations
};

struct ZarrMetadata {
    ZarrArrayInfo intensitiesInfo;
    ZarrArrayInfo wavelengthInfo;
    ZarrAttributes attrs;
    QVector<double> wavelengths;
    // ... validation methods
};

struct GridInfo {
    int rows, cols, nWavelengths;
    double startVoltageX, endVoltageX;
    double startVoltageY, endVoltageY;
    double stepX, stepY;
    // ... coordinate conversion
};
```

**Design notes:**
- Header-only (no .cpp file)
- No Qt dependencies except containers
- Suitable for unit testing

---

### ZarrChunkReader (Low-Level I/O)

**Files:** `include/Map_Spec/core/ZarrChunkReader.h`, `src/core/ZarrChunkReader.cpp`

**Purpose:** Read and decompress Zarr chunk files.

**Responsibilities:**
1. Build file paths from chunk coordinates
2. Read binary chunk data from disk
3. Detect and decompress Blosc-compressed data
4. Convert binary data to float/double arrays
5. Handle endianness conversion

**Key methods:**
```cpp
class ZarrChunkReader {
public:
    // Read chunk file
    QByteArray readChunkFile(const QString& zarrPath,
                            const QString& datasetName,
                            const QVector<int>& chunkCoords);
    
    // Decompress Blosc data
    QByteArray decompressBlosc(const QByteArray& compressed);
    
    // Convert binary to typed arrays
    QVector<float> binaryToFloats(const QByteArray& binary, const QString& dtype);
    QVector<double> binaryToDoubles(const QByteArray& binary, const QString& dtype);
    
    // Error handling
    QString lastError() const;
};
```

**Usage example:**
```cpp
ZarrChunkReader reader;

// Read chunk at coordinates (row=5, col=10, wavelength=0)
QByteArray compressed = reader.readChunkFile(
    "data.zarr", "intensities", {5, 10, 0});

// Decompress
QByteArray raw = reader.decompressBlosc(compressed);

// Convert to floats
QVector<float> spectrum = reader.binaryToFloats(raw, "<f4");
```

**Thread safety:** Safe to use from multiple threads (no shared state).

---

### ZarrManager (High-Level Data Management)

**Files:** `include/Map_Spec/core/ZarrManager.h`, `src/core/ZarrManager.cpp`

**Purpose:** Manage Zarr file loading and data access.

**Responsibilities:**
1. Load Zarr files and validate structure
2. Parse metadata files (.zarray, .zattrs)
3. Provide high-level data access (spectra, pixels)
4. Cache frequently accessed chunks
5. Create worker threads for async operations

**Key methods:**
```cpp
class ZarrManager : public QObject {
    Q_OBJECT
public:
    // File operations
    bool load(const QString& zarrPath);
    void close();
    bool isLoaded() const;
    
    // Metadata access
    QVector<double> getWavelengths() const;
    QVector<qint64> getShape() const;
    GridInfo getGridInfo() const;
    
    // Data access
    QPair<QVector<double>, QVector<float>> getSpectrum(int x, int y);
    QVector<float> getPixelSpectrum(int row, int col);
    
    // Worker creation
    HeatmapLoadWorker* createHeatmapWorker(double wlMin, double wlMax, int chunkSize = 10);
    HeatmapWithBackgroundLoadWorker* createHeatmapWithBackgroundWorker(
        double wlMin, double wlMax, int bgX, int bgY, int chunkSize = 2);
    
    // Validation
    bool validateIndices(int x, int y) const;
    bool validateWavelengthRange(double wlMin, double wlMax) const;
};
```

**Caching strategy:**
```cpp
// LRU-style cache (evicts oldest 20% when full)
QMap<QString, QVector<float>> m_chunkCache;  // key = "row_col"
int m_maxCacheSize = 1000;
```

**Thread safety:** Must be used from main thread (creates QObjects).

---

### HeatmapLoadWorker (Async Processing)

**Files:** `include/Map_Spec/core/HeatmapLoadWorker.h`, `src/core/HeatmapLoadWorker.cpp`

**Purpose:** Calculate heatmaps asynchronously without blocking UI.

**Key classes:**

#### HeatmapLoadWorker
```cpp
class HeatmapLoadWorker : public QThread {
    Q_OBJECT
public:
    HeatmapLoadWorker(ZarrManager* zarrManager,
                     double wlMin, double wlMax,
                     int chunkSize, QObject* parent = nullptr);
    
    void cancel();
    bool isCancelled() const;

signals:
    void progress(int percent);
    void chunkReady(QVector<float> chunkData, int startRow, int rowCount);
    void finished(QVector<float> finalHeatmap);
    void error(QString errorMsg);

protected:
    void run() override;  // QThread entry point
};
```

#### HeatmapWithBackgroundLoadWorker
```cpp
class HeatmapWithBackgroundLoadWorker : public QThread {
    // Same interface as HeatmapLoadWorker
    // Calculates: (Signal/Background - 1) for each pixel
};
```

**Progressive loading:**
1. Process data in chunks (e.g., 10 rows at a time)
2. Emit `chunkReady()` after each chunk
3. UI updates incrementally
4. Emit `finished()` when complete

**Cancellation:**
```cpp
// From main thread:
worker->cancel();    // Set flag
worker->wait();      // Wait for thread to exit
```

**Design pattern:**
- Worker owns no UI objects
- Communicates via signals/slots
- Deletes itself after completion (`deleteLater()`)

---

## UI Components

### MainWindow (Application Controller)

**Files:** `mainwindow.h`, `mainwindow.cpp`

**Purpose:** Coordinate UI components and user interactions.

**Key responsibilities:**
1. Menu and toolbar creation
2. Coordinate heatmap <-> spectrum synchronization
3. Manage mode switching (View/Draw, Raw/Contrast)
4. Handle file operations
5. Progress dialog management

**State management:**
```cpp
// Current modes
SpectrumMode m_spectrumMode;  // Raw, Background, Contrast
HeatmapMode m_heatmapMode;    // Raw, Contrast

// Selection state
struct BackgroundState {
    bool isSelected;
    int x, y;
    QVector<float> spectrum;
    double voltageX, voltageY;
} m_background;

struct LastClickedPixel {
    int x, y;
    double voltageX, voltageY;
} m_lastClicked;

// Caching
struct HeatmapCache {
    QVector<float> rawData;
    QVector<float> contrastData;
    int bgX, bgY;
} m_heatmapCache;
```

**Signal/slot connections:**
```cpp
// Pixel clicked on heatmap -> update spectrum
connect(m_heatmapWidget, &HeatmapWidget::pixelClicked,
        this, &MainWindow::onPixelClicked);

// Wavelength filter changed -> reload heatmap
connect(m_spectrumWidget, &SpectrumWidget::wavelengthRangeChanged,
        this, &MainWindow::onWavelengthRangeChanged);

// Worker progress -> update progress dialog
connect(m_heatmapWorker, &HeatmapLoadWorker::progress,
        this, &MainWindow::onHeatmapProgress);
```

---

### HeatmapWidget (Heatmap Visualization)

**Files:** `include/Map_Spec/ui/HeatmapWidget.h`, `src/ui/HeatmapWidget.cpp`

**Purpose:** Display 2D heatmap with interactive features.

**Built on:** QCustomPlot library (QCPColorMap)

**Features:**
- Progressive loading (chunks received incrementally)
- Crosshair overlay
- Selection rectangle
- ROI drawing (line, rectangle, polygon)
- Voltage-based axis labels

**Key methods:**
```cpp
class HeatmapWidget : public QWidget {
    Q_OBJECT
public:
    // Progressive loading
    void startProgressiveLoad(int rows, int cols, 
                             double minVx, double maxVx,
                             double minVy, double maxVy);
    void updateProgressiveChunk(const QVector<float>& chunkData,
                               int startRow, int rowCount);
    void finalizeProgressiveLoad();
    void cancelProgressiveLoad();
    
    // Drawing mode
    void setDrawingMode(bool enabled, const QString& tool = "");
    void clearSelection();
    void undoLastShape();
    
    // Export
    void exportSelectionToCSV(const QString& filepath);
    QSet<QPair<int, int>> getTotalSelection() const;

signals:
    void pixelClicked(int x, int y);
    void selectionChanged(int numPixels);
};
```

**Drawing implementation:**
```cpp
struct Shape {
    enum Type { Rectangle, Line, Polygon };
    Type type;
    QVector<QPointF> vertices;
    QSet<QPair<int, int>> selectedPixels;  // Pre-calculated
    QCPAbstractItem* visualItem;           // QCustomPlot overlay
};

QVector<Shape> m_shapes;  // All drawn shapes
```

**ROI selection algorithm:**
- Rectangle: Simple bounds check
- Line: Bresenham's line algorithm
- Polygon: Point-in-polygon ray casting

---

### SpectrumWidget (Spectrum Display)

**Files:** `include/Map_Spec/ui/SpectrumWidget.h`, `src/ui/SpectrumWidget.cpp`

**Purpose:** Plot and interact with 1D spectra.

**Built on:** QCustomPlot (QCPGraph)

**Features:**
- Multiple plot modes (Raw, Background, Contrast)
- Wavelength filter with drag handles
- Interactive region selection
- Zoom/pan controls

**Key methods:**
```cpp
class SpectrumWidget : public QWidget {
    Q_OBJECT
public:
    // Plotting
    void plotSpectrum(int x, int y,
                     const QVector<double>& wavelengths,
                     const QVector<float>& intensities,
                     const QString& mode);
    void clearPlot();
    
    // Filter state
    bool isFilterActive() const;
    double getCurrentMinWl() const;
    double getCurrentMaxWl() const;

signals:
    void wavelengthRangeChanged(double minWl, double maxWl);
};
```

**Interactive filter:**
```cpp
// QCustomPlot items for visual feedback
QCPItemLine* m_minWlLine;    // Left edge
QCPItemLine* m_maxWlLine;    // Right edge
QCPItemRect* m_filterRegion; // Shaded area

// Mouse interaction
void handleMousePress(QMouseEvent* event);   // Detect grab
void handleMouseMove(QMouseEvent* event);    // Drag
void handleMouseRelease(QMouseEvent* event); // Release
```

---

## Data Flow

### Loading a Zarr File

```
User clicks "Open"
       |
       v
MainWindow::onOpenFile()
       |
       v
MainWindow::loadZarrFile(path)
       |
       v
ZarrManager::load(path) -----------+
       |                            |
  Read metadata files               |
  (.zarray, .zattrs)                |
       |                            |
  Validate structure                |
       |                            |
  Load wavelength array             |
       |                            |
  Return success/failure <----------+
       |
       v
MainWindow::loadHeatmapAsync()
       |
       v
Create HeatmapLoadWorker
       |
       v
Worker::start() (in background thread)
       |
       v
  +------------------------+
  | Worker Thread:         |
  | - Load chunks          |
  | - Calculate heatmap    |
  | - Emit progress        |
  | - Emit chunkReady      | ---> HeatmapWidget::updateProgressiveChunk()
  | - Emit finished        | ---> MainWindow::onHeatmapFinished()
  +------------------------+
       |
       v
HeatmapWidget::finalizeProgressiveLoad()
       |
       v
Display complete heatmap
```

---

### Viewing a Spectrum

```
User clicks pixel (x, y)
       |
       v
HeatmapWidget detects mouse click
       |
       v
emit pixelClicked(x, y)
       |
       v
MainWindow::onPixelClicked(x, y)
       |
       v
Store m_lastClicked = {x, y}
       |
       v
Check current spectrum mode
       |
       v
  +-----------------+------------------+-------------------+
  | Raw             | Background       | Contrast          |
  v                 v                  v                   
ZarrManager::      Display stored     Calculate           
getSpectrum(x,y)   background         (Signal/BG - 1)     
  |                spectrum           |                   
  v                                   v
SpectrumWidget::plotSpectrum(...)     
  +-----------------+------------------+-------------------+
       |
       v
Display spectrum plot
```

---

### Drawing ROI and Exporting

```
User enters Draw mode
       |
       v
MainWindow sets drawing mode
       |
       v
HeatmapWidget::setDrawingMode(true, "polygon")
       |
       v
User clicks vertices
       |
       v
HeatmapWidget::handleDrawingClick()
       |
       v
Build m_tempVertices list
       |
       v
User double-clicks to finish
       |
       v
HeatmapWidget::finalizeCurrentShape()
       |
       v
  +--------------------------+
  | Calculate selected       |
  | pixels using             |
  | point-in-polygon test    |
  +--------------------------+
       |
       v
Create Shape object with:
  - vertices
  - selectedPixels (set)
  - visualItem (QCPItem)
       |
       v
Add to m_shapes vector
       |
       v
emit selectionChanged(numPixels)
       |
       v
User clicks Export
       |
       v
HeatmapWidget::exportSelectionToCSV(path)
       |
       v
  +--------------------------+
  | For each pixel in        |
  | getTotalSelection():     |
  |  - Get coordinates       |
  |  - Get voltage           |
  |  - Get intensity         |
  |  - Write CSV row         |
  +--------------------------+
       |
       v
CSV file saved
```

---

## Threading Model

### Main Thread (UI Thread)
- Runs Qt event loop
- Handles all UI updates
- Creates/destroys worker threads
- Receives signals from workers

### Worker Threads
- Extend `QThread`
- Run heavy computations
- No UI object access
- Communicate via signals

**Thread safety rules:**
1. **Never access UI from worker threads**
2. **Use signals/slots for cross-thread communication**
3. **Use atomic flags for cancellation**
4. **Call `deleteLater()` for cleanup**

**Example:**
```cpp
// WRONG - crashes
void HeatmapLoadWorker::run() {
    m_progressDialog->setValue(50);  // UI access from worker!
}

// CORRECT
void HeatmapLoadWorker::run() {
    emit progress(50);  // Signal to main thread
}

// In main thread:
connect(worker, &Worker::progress, progressDialog, &QProgressDialog::setValue);
```

---

## Testing

### Test Structure

```
tests/
+-- core/
    +-- test_ZarrMetadata.cpp      # Struct validation
    +-- test_ZarrChunkReader.cpp   # I/O and decompression
    +-- test_ZarrManager.cpp       # High-level data access
    +-- test_HeatmapLoadWorker.cpp # Async processing
```

### Test Framework

**Qt Test** - Built-in testing framework

**Test class structure:**
```cpp
class TestZarrManager : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();     // Run once before all tests
    void init();             // Run before each test
    void cleanup();          // Run after each test
    void cleanupTestCase();  // Run once after all tests
    
    // Actual tests
    void test_load_validZarr();
    void test_getSpectrum_validPixel();
    // ...
};

QTEST_MAIN(TestZarrManager)
#include "test_ZarrManager.moc"
```

### Running Tests

**Windows:**
```powershell
.\build_and_test.ps1
```

**Linux:**
```bash
cd build
ctest --output-on-failure
```

**Individual test:**
```bash
./test_ZarrManager -v2  # Verbose output
./test_ZarrManager test_load_validZarr  # Single test
```

### Writing Tests

**Example test:**
```cpp
void TestZarrManager::test_getSpectrum_validPixel() {
    // Arrange
    CreateCompleteZarrFile();  // Helper method
    QVERIFY(manager_->load(test_zarr_path_));
    
    // Act
    auto result = manager_->getSpectrum(5, 5);
    
    // Assert
    QVERIFY(!result.first.isEmpty());
    QVERIFY(!result.second.isEmpty());
    QCOMPARE(result.first.size(), kTestWavelengths);
    QCOMPARE(result.second.size(), kTestWavelengths);
}
```

---

## Contributing

### Getting Started

1. **Fork the repository**
2. **Create a feature branch**
   ```bash
   git checkout -b feature/my-new-feature
   ```
3. **Make your changes**
4. **Write tests** for new functionality
5. **Run all tests** to ensure nothing breaks
6. **Commit with clear messages**
   ```bash
   git commit -m "Add wavelength export feature"
   ```
7. **Push to your fork**
8. **Open a Pull Request**

### What to Contribute

**Good first issues:**
- Documentation improvements
- Bug fixes with reproducible test cases
- Additional unit tests
- UI polish (tooltips, error messages)

**Feature ideas:**
- Additional export formats (HDF5, MATLAB .mat)
- More ROI drawing tools (ellipse, freehand)
- Batch processing capabilities
- Command-line interface
- More colormap options

**Please discuss large changes in an issue first!**

---

## Coding Standards

### C++ Style

**Follow Qt conventions:**
- `camelCase` for methods and variables
- `PascalCase` for classes
- `m_` prefix for member variables
- `k` prefix for constants

**Example:**
```cpp
class MyClass {
public:
    void calculateValue();

private:
    int m_memberVariable;
    static const int kMaxSize = 100;
};
```

### Naming Conventions

**Files:**
- Headers: `ClassName.h`
- Implementation: `ClassName.cpp`
- Tests: `test_ClassName.cpp`

**Classes:**
- Descriptive names: `ZarrManager`, not `Manager`
- No abbreviations unless standard: `UI` ok, `Mgr` not ok

**Methods:**
- Verbs for actions: `loadFile()`, `calculateHeatmap()`
- `get/set` for accessors: `getValue()`, `setValue()`
- `is/has` for booleans: `isLoaded()`, `hasData()`

### Code Organization

**Header structure:**
```cpp
#ifndef Map_Spec_CORE_ZARRMANAGER_H
#define Map_Spec_CORE_ZARRMANAGER_H

// System includes
#include <QObject>
#include <QString>

// Project includes
#include "Map_Spec/core/ZarrMetadata.h"

namespace Map_Spec {
namespace core {

class ZarrManager : public QObject {
    Q_OBJECT

public:
    // Constructors
    // Public methods
    
signals:
    // Signals
    
private:
    // Private methods
    // Private members
};

} // namespace core
} // namespace Map_Spec

#endif // Map_Spec_CORE_ZARRMANAGER_H
```

### Comments and Documentation

**Use Doxygen-style comments for public API:**
```cpp
/**
 * @brief Load a Zarr file from disk
 * @param zarrPath Path to .zarr directory
 * @return true if successful, false otherwise
 * 
 * Reads metadata files, validates structure, and loads
 * wavelength array. Heatmap data is loaded on demand.
 */
bool load(const QString& zarrPath);
```

**Inline comments for complex logic:**
```cpp
// Calculate contrast: (Signal/Background) - 1
// Handle division by zero gracefully
float contrast = (std::abs(bg) < 1e-10f) ? 0.0f : (signal / bg) - 1.0f;
```

### Error Handling

**Use Qt's error patterns:**
```cpp
// Store last error
QString m_lastError;

bool someOperation() {
    if (error_condition) {
        m_lastError = "Description of what went wrong";
        return false;
    }
    m_lastError.clear();
    return true;
}

QString lastError() const { return m_lastError; }
```

**Use qDebug/qWarning/qCritical appropriately:**
```cpp
qDebug() << "Loading file:" << path;      // Informational
qWarning() << "Cache miss for chunk:" << key;  // Warning
qCritical() << "Failed to load:" << error;     // Critical
```

### Git Commit Messages

**Format:**
```
[Component] Brief description (50 chars or less)

More detailed explanation if needed. Wrap at 72 characters.
Explain what and why, not how.

- Bullet points are okay
- Use imperative mood: "Add feature" not "Added feature"
```

**Examples:**
```
[Core] Add wavelength validation to ZarrManager

Validates that wavelength array is monotonically increasing
and has reasonable values (300-1200 nm). Prevents crashes
from malformed data files.
```

```
[UI] Fix crosshair position after zoom reset

The crosshair wasn't updating its position correctly after
a zoom reset. Now explicitly recalculates coordinates based
on current axis ranges.
```

---

## Build System Notes

### CMake Structure

**Main CMakeLists.txt:**
- Detects Qt, Blosc, QCustomPlot
- Configures include paths
- Adds executables and libraries
- Sets up tests (if enabled)

**Adding a new source file:**
```cmake
qt_add_executable(Map_Spec
    # ... existing files ...
    src/core/MyNewFile.cpp
    include/Map_Spec/core/MyNewFile.h
)
```

**Adding a new test:**
```cmake
# In tests/core/CMakeLists.txt
add_qt_test(test_MyNewClass
    test_MyNewClass.cpp
    ${CMAKE_SOURCE_DIR}/src/core/MyNewClass.cpp
    ${CMAKE_SOURCE_DIR}/include/Map_Spec/core/MyNewClass.h
)
```

---


## Resources

### Qt Documentation
- [Qt 6 Docs](https://doc.qt.io/qt-6/)
- [QCustomPlot](https://www.qcustomplot.com/documentation/index.html)

### C++ References
- [cppreference.com](https://en.cppreference.com/)

### Zarr Format
- [Zarr Specification](https://zarr-specs.readthedocs.io/)
- [Python Zarr](https://zarr.readthedocs.io/)

### Testing
- [Qt Test Tutorial](https://doc.qt.io/qt-6/qtest-tutorial.html)

---

**Questions?** Open an issue or discussion on GitHub!