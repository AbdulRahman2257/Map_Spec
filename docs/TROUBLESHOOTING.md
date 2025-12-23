# Troubleshooting Guide

Solutions to common problems when building and using Map_Spec.

## Table of Contents

- [Build Issues](#build-issues)
- [Runtime Issues](#runtime-issues)
- [Data Loading Issues](#data-loading-issues)
- [UI and Display Issues](#ui-and-display-issues)
- [Performance Issues](#performance-issues)
- [Platform-Specific Issues](#platform-specific-issues)

---

## Build Issues

### CMake Cannot Find Qt

**Symptoms:**
```
CMake Error at CMakeLists.txt:XX (find_package):
  Could not find a package configuration file provided by "Qt6"
```

**Solutions:**

**Option 1: Set Qt path explicitly**
```bash
# Windows
cmake .. -DCMAKE_PREFIX_PATH=C:\Qt\6.9.3\msvc2022_64

# Linux
cmake .. -DCMAKE_PREFIX_PATH=/path/to/qt6
```

**Option 2: Set environment variable**
```bash
# Windows
set Qt6_DIR=C:\Qt\6.9.3\msvc2022_64
set PATH=%Qt6_DIR%\bin;%PATH%

# Linux
export Qt6_DIR=/usr/local/Qt-6.9.3
export PATH=$Qt6_DIR/bin:$PATH
```

**Option 3: Install Qt to standard location**
- Use Qt Online Installer
- Install to default path (C:\Qt on Windows)
- CMake should auto-detect

---

### Blosc Library Not Found

**Symptoms:**
```
CMake Error: Could not find Blosc
BLOSC_LIBRARY not found
```

**Solutions:**

**Windows (vcpkg):**
```cmd
# Install Blosc
C:\vcpkg\vcpkg install blosc:x64-windows

# Set vcpkg toolchain
cmake .. -DCMAKE_TOOLCHAIN_FILE=C:\vcpkg\scripts\buildsystems\vcpkg.cmake
```

**Linux:**
```bash
# Ubuntu/Debian
sudo apt install libblosc-dev


# Or build from source
git clone https://github.com/Blosc/c-blosc.git
cd c-blosc
mkdir build && cd build
cmake .. -DCMAKE_INSTALL_PREFIX=/usr/local
make -j$(nproc)
sudo make install
```

**Manual path specification:**
```bash
cmake .. -DBLOSC_LIBRARY=/path/to/libblosc.so
```

---

### QCustomPlot Not Found

**Symptoms:**
```
fatal error: qcustomplot.h: No such file or directory
```

**Solution:**

QCustomPlot is included in the repository under `external/qcustomplot/`.

**Verify files exist:**
```bash
ls external/qcustomplot/
# Should show: qcustomplot.cpp  qcustomplot.h  GPL.txt
```

**If missing:**
```
# Download QCustomPlot 2.1.1
# Place files in external/qcustomplot/
```

The CMakeLists.txt automatically includes this directory.

---

### Compiler Version Too Old

**Symptoms:**
```
error: #error This file requires compiler and library support for the ISO C++ 2017 standard
```

**Solutions:**

**Windows:**
- Install Visual Studio 2019 or newer
- Use MSVC 2019 (v142) or MSVC 2022 (v143) toolset

**Linux:**
```bash
# Ubuntu - install newer GCC
sudo add-apt-repository ppa:ubuntu-toolchain-r/test
sudo apt update
sudo apt install gcc-11 g++-11

# Set as default
sudo update-alternatives --install /usr/bin/gcc gcc /usr/bin/gcc-11 60
sudo update-alternatives --install /usr/bin/g++ g++ /usr/bin/g++-11 60
```

---

### vcpkg Integration Failed

**Symptoms:**
```
Could not find vcpkg.cmake toolchain file
```

**Solutions:**

**Set VCPKG_ROOT:**
```cmd
set VCPKG_ROOT=C:\vcpkg
cmake .. -DCMAKE_TOOLCHAIN_FILE=%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake
```

**Or install vcpkg:**
```cmd
git clone https://github.com/Microsoft/vcpkg.git C:\vcpkg
cd C:\vcpkg
.\bootstrap-vcpkg.bat
```

---

## Runtime Issues

### Missing DLL Errors (Windows)

**Symptoms:**
```
The code execution cannot proceed because blosc.dll was not found.
```
OR
```
The code execution cannot proceed because Qt6Core.dll was not found.
```

**Solutions:**

**For Blosc DLL:**
```cmd
# Copy DLL to executable directory
copy C:\vcpkg\installed\x64-windows\bin\blosc.dll build\Release\

# Or add to PATH
set PATH=C:\vcpkg\installed\x64-windows\bin;%PATH%
```

**For Qt DLLs:**
```cmd
# Run windeployqt
cd build\Release
C:\Qt\6.9.3\msvc2022_64\bin\windeployqt.exe Map_Spec.exe

# This copies all required Qt DLLs
```

**Permanent solution:**
Add to system PATH:
- `C:\Qt\6.9.3\msvc2022_64\bin`
- `C:\vcpkg\installed\x64-windows\bin`

---

### Application Crashes on Startup

**Symptoms:**
- Application window appears briefly then closes
- No error message displayed

**Diagnosis:**

**Run from terminal to see errors:**
```bash
# Windows
cd build\Release
Map_Spec.exe

# Linux
./Map_Spec
```

**Common causes:**

1. **Missing Qt plugins**
   ```
   qt.qpa.plugin: Could not find the Qt platform plugin "windows"
   ```
   
   **Solution:** Run `windeployqt` (Windows)

2. **Stylesheet not found**
   ```
   Could not load dark_theme.qss
   ```
   
   **Solution:** Copy `dark_theme.qss` to executable directory
   ```bash
   cp dark_theme.qss build/Release/
   ```

3. **Incompatible Qt version**
   - Built with Qt 6.9 but running with Qt 6.5 libraries
   
   **Solution:** Ensure consistent Qt version in PATH

---

### Segmentation Fault / Access Violation

**Symptoms:**
- Crash with "Segmentation fault (core dumped)" (Linux)
- "Access violation" (Windows)

**Common causes:**

1. **Corrupted Zarr file**
   - Invalid chunk files
   - Missing metadata
   
   **Solution:** Validate Zarr structure (see ZARR_FORMAT.md)

2. **Out of bounds access**
   - Clicking outside valid data range
   
   **Solution:** Check grid dimensions in metadata panel

3. **Memory corruption**
   - Large datasets exceeding RAM
   
   **Solution:** Reduce chunk size, close other applications

**Debug steps:**
```bash
# Linux - run with debugger
gdb ./Map_Spec
run
bt  # Print backtrace on crash

# Windows - enable debugging
cmake .. -DCMAKE_BUILD_TYPE=Debug
```

---

## Data Loading Issues

### "Failed to Load Zarr File" Error

**Symptoms:**
- Error dialog: "Failed to load zarr file: [error message]"
- Status bar: "Failed to load file"

**Common causes and solutions:**

**1. Directory not a valid Zarr**
```
Error: Zarr directory not found
```

**Solution:** Select the `.zarr` directory itself, not parent folder

**2. Missing metadata files**
```
Error: Failed to read metadata
```

**Solution:** Verify these files exist:
```
your_data.zarr/
+-- .zarray
+-- .zattrs
+-- intensities/.zarray
+-- wavelength/.zarray
```

**3. Corrupted chunk files**
```
Error: Failed to decompress chunk
```

**Solution:** 
- Regenerate Zarr file from original data
- Check disk for errors
- Verify compression settings

**4. Unsupported data type**
```
Error: Unsupported dtype
```

**Solution:** Map_Spec supports:
- `<f4` (float32, little-endian) - Recommended
- `<f8` (float64, little-endian)
- `>f4` (float32, big-endian)
- `>f8` (float64, big-endian)

**5. Invalid array shape**
```
Error: Invalid Zarr structure
```

**Solution:** Intensities must be 3D: `(rows, cols, wavelengths)`

---

### Heatmap Appears Blank or All Black

**Symptoms:**
- Heatmap loads but shows no variation
- All pixels appear same color

**Diagnosis:**

**Check metadata panel:**
- Are dimensions correct?
- Is wavelength range reasonable?

**Possible causes:**

**1. All zero data**
```python
# Verify in Python
import zarr
z = zarr.open('your_data.zarr', mode='r')
print(z['intensities'][:].min(), z['intensities'][:].max())
# Should show non-zero range
```

**2. Wavelength filter too narrow**
- Reset wavelength filter to full range
- Check "Wavelength Range" in metadata

**3. Colormap scale issue**
- Try different colormap schemes
- Check if data values are extremely small

**Solution:**
- Switch colormap: Toolbar -> Scheme -> Hot/Cool/Grayscale
- Reset view: View -> Reset View
- Reload file

---

### Very Slow Loading

**Symptoms:**
- Progress dialog stuck at low percentage
- Loading takes several minutes

**Causes:**

1. **Large dataset**
   - Many pixels (rows x cols > 10,000)
   - Many wavelengths (> 1000)

2. **Slow disk I/O**
   - HDD instead of SSD
   - Network storage

3. **Inefficient chunk size**
   - Chunks not aligned with access pattern

**Solutions:**

**Short-term:**
- Be patient (loading is one-time)
- Use SSD if available
- Close other disk-intensive applications

**Long-term:**
- Optimize Zarr chunk size (see ZARR_FORMAT.md)
- Use better compression settings
- Downsample large datasets


---

## UI and Display Issues

### Spectrum Panel Not Showing

**Symptoms:**
- Only heatmap visible
- Right side empty

**Solution:**
```
View -> Toggle Spectrum Panel
Or press Ctrl+T
```

---

### Crosshair Not Visible

**Symptoms:**
- Click pixels but no crosshair appears

**Solution:**
- Check "Crosshair" checkbox in toolbar
- Crosshair may be off-screen (zoom out)
- Crosshair color may match background (change color in toolbar)

---

### Text Too Small / Too Large

**Symptoms:**
- UI elements too small on high-DPI display
- UI elements too large on normal display

**Solutions:**

**Windows:**
- Right-click Map_Spec.exe -> Properties -> Compatibility
- Check "Override high DPI scaling behavior"
- Scaling performed by: Application

**Linux:**
```bash
# Set Qt scaling
export QT_AUTO_SCREEN_SCALE_FACTOR=1
./Map_Spec
```

---

### Keyboard Shortcuts Not Working

**Symptoms:**
- Ctrl+B doesn't set background

**Causes:**

1. **Focus not on main window**
   - Click on the Map_Spec window first

2. **Conflicting shortcuts**
   - Desktop environment capturing shortcuts
   - Other applications using same shortcuts

**Solutions:**
- Click main window to give it focus
- Use toolbar buttons as alternative
- Check desktop environment settings

---

## Performance Issues

### Slow Spectrum Display

**Symptoms:**
- Delay when clicking pixels
- Spectrum takes seconds to update

**Causes:**
- Disk I/O bottleneck
- Cache not built up yet
- Very large wavelength array

**Solutions:**

**Enable caching:**
- Click same pixel twice (2nd time is cached)
- Click nearby pixels (same chunk)

**Optimize:**
- Reduce wavelength range with filter
- Close other applications

---

## Still Having Issues?

### Gather Debug Information

**Before reporting an issue, collect:**

1. **System information:**
   - OS version
   - Qt version (`qmake --version`)
   - Compiler version

2. **Build information:**
   - CMake output (full log)
   - Build errors (full text)

3. **Runtime information:**
   - Terminal output when launching
   - Error messages (screenshots)
   - Steps to reproduce

### Report an Issue

**GitHub Issues:**
[https://github.com/AbdulRahman2257/Map_Spec/issues](https://github.com/AbdulRahman2257/Map_Spec/issues)

**Include:**
- Clear description of the problem
- System information (above)
- Minimal reproducible example
- Error messages and logs

**For data loading issues:**
- Zarr file structure (`.zarray` contents)
- Metadata files (`.zattrs`)
- Data dimensions and types

---

## Getting Help

- **Documentation:** [USER_GUIDE.md](USER_GUIDE.md)
- **Build Help:** [BUILDING.md](BUILDING.md)
- **Community:** [GitHub Discussions](https://github.com/AbdulRahman2257/Map_Spec/discussions)
- **Email:** abdulkalar990@gmail.com.com

---

**Most issues are solved by:**
1. Ensuring all dependencies are installed correctly
2. Using matching Qt versions (build vs runtime)
3. Validating Zarr file structure
4. Running from terminal to see error messages