# Map_Spec

**Advanced Hyperspectral Imaging Analysis Tool**

[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](https://www.gnu.org/licenses/gpl-3.0)
[![Platform](https://img.shields.io/badge/Platform-Windows%20%7C%20Linux%20%7C%20macOS-lightgrey)](docs/BUILDING.md)
[![Qt](https://img.shields.io/badge/Qt-6.5%2B-41CD52)](https://www.qt.io/)
[![C++](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=c%2B%2B)](https://isocpp.org/)
[![Build & Test](https://github.com/AbdulRahman2257/Map_Spec/actions/workflows/ci.yml/badge.svg)](https://github.com/AbdulRahman2257/Map_Spec/actions/workflows/ci.yml)

## Table of Contents

- [Overview](#overview)
- [Features](#features)
- [Quick Start](#quick-start)
- [Screenshots](#screenshots)
- [Documentation](#documentation)
- [Requirements](#requirements)
- [Typical Workflow](#typical-workflow)
- [Project Structure](#project-structure)
- [Running Tests](#running-tests)
- [Contributing](#contributing)
- [License](#license)

---

## Overview

**Map_Spec** is a desktop application for visualizing and analyzing hyperspectral data stored in **Zarr format**. Designed for researchers working with spectroscopy, photoluminescence (PL), reflection, and absorption measurements.

**Perfect for:**
- Analyzing spatially-resolved spectroscopic data
- Interactive region-of-interest (ROI) selection
- Background correction and contrast analysis
- Exporting selected regions to CSV for further processing

---

## Features

### Interactive Heatmap Visualization
- Real-time rendering with progressive loading for large datasets
- Voltage-based coordinates with automatic pixel-to-voltage mapping
- Customizable colormaps (Viridis, Hot, Cool, Grayscale)
- Background correction mode with diverging colormap for contrast analysis

### Spectrum Analysis
- Click-to-view spectra at any pixel location
- Wavelength filtering with interactive drag handles
- Multiple display modes: Raw spectrum, Background spectrum, Contrast spectrum (Signal/Background - 1)
- Smooth zooming and panning with QCustomPlot integration

### ROI Selection and Export
- Drawing tools: Line, Rectangle, Polygon
- Multi-shape selection with visual feedback
- Pixel counting and selection statistics
- CSV export with coordinates, voltages, and intensities

### Performance
- Chunk-based loading using Blosc compression
- Intelligent caching for frequently accessed data
- Multi-threaded workers for non-blocking UI
- Memory efficient handling of large 3D arrays

---

## Quick Start

### Windows (Recommended)

```batch
# Clone the repository
git clone https://github.com/AbdulRahman2257/Map_Spec.git
cd Map_Spec

# Run the automated build script
build.bat
```

The script will:
- Auto-detect Qt and vcpkg installations
- Configure CMake with correct paths
- Build the project in Release mode
- Deploy Qt dependencies
- Create a desktop shortcut

**Then simply double-click the desktop shortcut or run:**
```batch
run.bat
```

### Linux

```bash
# Install dependencies (Ubuntu/Debian example)
sudo apt install qt6-base-dev libblosc-dev cmake

# Build
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build .

# Run
./Map_Spec
```

**For detailed platform-specific instructions, see [docs/BUILDING.md](docs/BUILDING.md)**

---

## Screenshots

### Main Interface
![Main Window](docs/images/main-window.png)

*Interactive heatmap with real-time spectrum display*

### Spectrum Analysis
![Spectrum Panel](docs/images/spectrum-panel.png)

*Wavelength filtering with draggable region selector*

### ROI Selection
![ROI Drawing](docs/images/roi-selection.png)

*Polygon tool for selecting custom regions*

---

## Documentation

### For Users
- [User Guide](docs/USER_GUIDE.md) - Complete walkthrough from loading data to exporting results
- [Troubleshooting](docs/TROUBLESHOOTING.md) - Common issues and solutions

### For Developers
- [Developer Guide](docs/DEVELOPER_GUIDE.md) - Architecture, code structure, and contributing
- [Building from Source](docs/BUILDING.md) - Platform-specific build instructions
- [Testing Guide](docs/TESTING.md) - Running and writing tests

### Data Format
- [Zarr Format Specification](docs/ZARR_FORMAT.md) - Expected data structure and compression

---

## Requirements

### System Requirements
- **OS:** Windows 10/11, Linux (Ubuntu 20.04+)
- **RAM:** 4 GB minimum (8 GB recommended for large datasets)

### Build Dependencies
- **Qt 6.5+** (Widgets, PrintSupport modules)
- **CMake 3.19+**
- **C++17 compatible compiler** (MSVC 2019+, GCC 9+, Clang 10+)
- **Blosc** (compression library)
- **vcpkg** (recommended for Windows dependency management)

**See [docs/BUILDING.md](docs/BUILDING.md) for detailed installation instructions.**

---

## Typical Workflow

1. **Load Zarr File** - Open a `.zarr` directory containing your hyperspectral data
2. **Explore Heatmap** - Click pixels to view spectra, zoom/pan to navigate
3. **Apply Wavelength Filter** - Drag region handles to focus on specific wavelengths
4. **Select Background** - Click a pixel, press `Ctrl+B` to set as background
5. **Switch to Contrast Mode** - View Signal/Background ratio heatmap
6. **Draw ROI** - Use polygon/rectangle tools to select regions
7. **Export Data** - Save selected pixels to CSV for rescanning or analysis

---

## Project Structure

```
Map_Spec/
+-- src/
|   +-- core/           # Data management (ZarrManager, HeatmapLoadWorker)
|   +-- ui/             # UI widgets (HeatmapWidget, SpectrumWidget)
+-- include/
|   +-- Map_Spec/        # Public headers
+-- tests/
|   +-- core/           # Unit tests (Qt Test framework)
|   +-- ui/             # UI tests (future)
+-- external/
|   +-- qcustomplot/    # Third-party plotting library (GPL v3)
+-- docs/               # Documentation
+-- build.bat           # Automated Windows build script
+-- build_and_test.ps1  # PowerShell test runner
+-- CMakeLists.txt      # CMake configuration
```

---

## Running Tests

### Windows (PowerShell)
```powershell
.\build_and_test.ps1
```

### Linux
```bash
mkdir build && cd build
cmake .. -DBUILD_TESTING=ON
cmake --build .
ctest --output-on-failure
```

**Test Coverage:**
- ZarrMetadata structure validation
- ZarrChunkReader (Blosc decompression, binary conversion)
- ZarrManager (file loading, data access, caching)
- HeatmapLoadWorker (progressive loading, background correction)

will add tests for UI components in future releases.

---

## Contributing

We welcome contributions! Whether it's bug reports and fixes, new features (additional colormaps, export formats), documentation improvements, or more test coverage.

**Please see [docs/DEVELOPER_GUIDE.md](docs/DEVELOPER_GUIDE.md) for:**
- Code architecture overview
- Coding standards

---

## License

This project is licensed under the **GNU General Public License v3.0** - see the [LICENSE](LICENSE) file for details.

### Third-Party Components
- **QCustomPlot** (GPL v3) - Plotting library by Emanuel Eichhammer
- **Blosc** (BSD 3-Clause) - Compression library
- **Qt 6** (LGPL v3) - Application framework

**Full attribution in [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt)**

---

## Acknowledgments

- **QCustomPlot** - For the excellent plotting library
- **Zarr** community - For the flexible array storage format
- **Qt Project** - For the robust cross-platform framework

---

## Contact and Support

- **Issues:** [GitHub Issues](https://github.com/AbdulRahman2257/Map_Spec/issues)
- **Discussions:** [GitHub Discussions](https://github.com/AbdulRahman2257/Map_Spec/discussions)
- **Email:** abdulkalar990@gmail.com

---

Made with care for the scientific community