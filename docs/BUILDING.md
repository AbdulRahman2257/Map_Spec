# Building Map_Spec from Source

This guide provides detailed instructions for building Map_Spec on Windows, Linux.

## Table of Contents

- [Prerequisites](#prerequisites)
- [Windows Build](#windows-build)
- [Linux Build](#linux-build)
- [Build Configuration Options](#build-configuration-options)
- [Troubleshooting](#troubleshooting)

---

## Prerequisites

### All Platforms

- **CMake 3.19 or higher**
- **C++17 compatible compiler**
- **Qt 6.5 or higher** (Widgets, PrintSupport, Test modules)
- **Blosc compression library**

### Platform-Specific Compilers

- **Windows:** MSVC 2019 or newer (recommended), MinGW-w64 (experimental)
- **Linux:** GCC 9+ or Clang 10+

---

## Windows Build

### Method 1: Automated Build (Recommended)

The easiest way to build on Windows is using the provided automated script.

#### Step 1: Install Prerequisites

1. **Install Qt 6**
   - Download from [https://www.qt.io/download-qt-installer](https://www.qt.io/download-qt-installer)
   - During installation, select:
     - Qt 6.5+ for MSVC 2022 64-bit
     - Qt 6.5+ Sources (optional, for debugging)
   - Typical installation path: `C:\Qt\6.x.x\msvc2022_64`

2. **Install Visual Studio 2019/2022**
   - Download Visual Studio Community (free)
   - Select "Desktop development with C++" workload
   - Ensure CMake tools are included

3. **Install vcpkg**
   ```cmd
   git clone https://github.com/Microsoft/vcpkg.git C:\vcpkg
   cd C:\vcpkg
   .\bootstrap-vcpkg.bat
   ```

4. **Install Blosc via vcpkg**
   ```cmd
   C:\vcpkg\vcpkg install blosc:x64-windows
   ```

#### Step 2: Build Map_Spec

```cmd
git clone https://github.com/AbdulRahman2257/Map_Spec.git
cd Map_Spec
build.bat
```

The `build.bat` script will:
- Auto-detect Qt installation
- Auto-detect vcpkg installation
- Configure CMake with correct paths
- Build in Release mode
- Deploy Qt DLLs with `windeployqt`
- Create a desktop shortcut

**Build output location:** `build\Release\Map_Spec.exe`

#### Step 3: Run

Double-click the desktop shortcut or:
```cmd
run.bat
```

---

### Method 2: Manual Build (Advanced)

If the automated script fails or you need more control:

#### Step 1: Set Environment Variables

```cmd
set Qt6_DIR=C:\Qt\6.9.3\msvc2022_64
set VCPKG_ROOT=C:\vcpkg
set PATH=%Qt6_DIR%\bin;%PATH%
```

#### Step 2: Configure with CMake

```cmd
mkdir build
cd build

cmake .. ^
  -DCMAKE_TOOLCHAIN_FILE=%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake ^
  -DCMAKE_PREFIX_PATH=%Qt6_DIR% ^
  -DCMAKE_BUILD_TYPE=Release ^
  -G "Visual Studio 17 2022" ^
  -A x64
```

#### Step 3: Build

```cmd
cmake --build . --config Release
```

#### Step 4: Deploy Qt Dependencies

```cmd
cd Release
%Qt6_DIR%\bin\windeployqt.exe Map_Spec.exe # ensure the correct path to windeployqt
```

#### Step 5: Copy Blosc DLL

```cmd
copy %VCPKG_ROOT%\installed\x64-windows\bin\blosc.dll . # Copy Blosc DLL to build directory
```

---

## Linux Build

### Ubuntu / Debian

#### Step 1: Install Dependencies

```bash
# Update package list
sudo apt update

# Install build tools
sudo apt install build-essential cmake git

# Install Qt 6
sudo apt install qt6-base-dev qt6-tools-dev libqt6printsupport6

# Install Blosc
sudo apt install libblosc-dev
```

**Note:** If Qt 6 is not available in your repositories, you can:
- Install from [Qt Online Installer](https://www.qt.io/download-qt-installer)
- Or build Qt 6 from source

#### Step 2: Clone and Build

```bash
git clone https://github.com/AbdulRahman2257/Map_Spec.git
cd Map_Spec

mkdir build
cd build

cmake .. -DCMAKE_BUILD_TYPE=Release

cmake --build . -j$(nproc)
```

#### Step 3: Run

```bash
./Map_Spec
```

---

## Build Configuration Options

### CMake Options

You can customize the build with these CMake options:

```bash
# Disable testing
cmake .. -DBUILD_TESTING=OFF

# Debug build
cmake .. -DCMAKE_BUILD_TYPE=Debug

# Specify custom Qt installation
cmake .. -DCMAKE_PREFIX_PATH=/path/to/qt6

# Specify custom Blosc installation
cmake .. -DBLOSC_LIBRARY=/path/to/libblosc.so

# Enable verbose output
cmake .. --log-level=VERBOSE
```


---

## Troubleshooting

### Windows

#### Qt not found
**Error:** `Could not find Qt6`

**Solution:**
```cmd
# Set Qt path explicitly
cmake .. -DCMAKE_PREFIX_PATH=C:\Qt\6.9.3\msvc2022_64
```

#### Blosc DLL not found
**Error:** `blosc.dll not found when running`

**Solution:**
```cmd
# Copy DLL manually
copy C:\vcpkg\installed\x64-windows\bin\blosc.dll build\Release\
```

#### vcpkg not detected
**Error:** `VCPKG_ROOT not set`

**Solution:**
```cmd
set VCPKG_ROOT=C:\vcpkg
cmake .. -DCMAKE_TOOLCHAIN_FILE=%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake
```

#### windeployqt fails
**Solution:**
```cmd
# Run manually
C:\Qt\6.9.3\msvc2022_64\bin\windeployqt.exe build\Release\Map_Spec.exe
```

---

### Linux

#### Qt 6 not available in package manager
**Solution:** Install from Qt Online Installer or add PPA (Ubuntu):
```bash
sudo add-apt-repository ppa:okirby/qt6-backports
sudo apt update
sudo apt install qt6-base-dev
```

#### Blosc not found
**Error:** `Could not find Blosc`

**Solution:** Install manually:
```bash
git clone https://github.com/Blosc/c-blosc.git
cd c-blosc
mkdir build && cd build
cmake .. -DCMAKE_INSTALL_PREFIX=/usr/local
make -j$(nproc)
sudo make install
```

#### Missing Qt modules
**Error:** `Qt6::PrintSupport not found`

**Solution:**
```bash
sudo apt install libqt6printsupport6
```

---


## Next Steps

- See [USER_GUIDE.md](USER_GUIDE.md) for usage instructions
- See [DEVELOPER_GUIDE.md](DEVELOPER_GUIDE.md) for contributing

---

**Need help?** Open an issue on [GitHub Issues](https://github.com/AbdulRahman2257/Map_Spec/issues)