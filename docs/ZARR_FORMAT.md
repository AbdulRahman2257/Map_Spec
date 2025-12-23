# Zarr Format Specification for Map_Spec

This document describes the expected Zarr file structure for hyperspectral data in Map_Spec.

## Table of Contents

- [Overview](#overview)
- [Directory Structure](#directory-structure)
- [Metadata Files](#metadata-files)
- [Data Arrays](#data-arrays)
- [Compression](#compression)
- [Creating Zarr Files](#creating-zarr-files)
- [Validation](#validation)
- [Examples](#examples)

---

## Overview

Map_Spec expects hyperspectral data in **Zarr format** - a chunked, compressed array storage format designed for cloud and parallel computing.

**Key features:**
- Hierarchical directory structure
- JSON metadata files
- Chunked binary data
- Optional compression (Blosc recommended)
- Language-agnostic (Python, C++, Julia, etc.)

**Official specification:** [https://zarr.readthedocs.io/](https://zarr.readthedocs.io/)

---

## Directory Structure

### Required Layout

```
your_data.zarr/                # Root directory
+-- .zarray                    # Root metadata (optional in Map_Spec)
+-- .zattrs                    # Attributes (voltage ranges, etc.)
+-- intensities/               # 3D intensity array
|   +-- .zarray                # Array metadata
|   +-- 0.0.0                  # Chunk files (row.col.wavelength)
|   +-- 0.1.0
|   +-- 1.0.0
|   +-- ...
+-- wavelength/                # 1D wavelength array
    +-- .zarray                # Array metadata
    +-- 0                      # Single chunk
```

### Directory Naming

- Root directory must end with `.zarr`
- Array names: `intensities` and `wavelength` (case-sensitive)
- Chunk files: Named by coordinate indices separated by dots

---

## Metadata Files

### .zarray (Array Metadata)

JSON file describing array properties.

**Example for intensities array:**
```json
{
    "chunks": [1, 1, 500],
    "compressor": {
        "cname": "zstd",
        "clevel": 5,
        "id": "blosc",
        "shuffle": 1
    },
    "dtype": "<f4",
    "fill_value": 0,
    "filters": null,
    "order": "C",
    "shape": [100, 100, 500],
    "zarr_format": 2
}
```

**Required fields:**
- `shape`: Array dimensions `[rows, cols, wavelengths]`
- `chunks`: Chunk dimensions `[chunk_rows, chunk_cols, chunk_wavelengths]`
- `dtype`: Data type (see [Data Types](#data-types))
- `order`: Memory layout (`"C"` for row-major, required)
- `zarr_format`: Must be `2`

**Optional fields:**
- `compressor`: Compression settings (see [Compression](#compression))
- `fill_value`: Value for missing data (default: `0`)
- `filters`: Additional filters (not used by Map_Spec)

---

### .zattrs (Attributes)

JSON file containing measurement metadata.

**Example:**
```json
{
    "start_voltage_x": -1.0,
    "end_voltage_x": 1.0,
    "start_voltage_y": -2.0,
    "end_voltage_y": 2.0,
    "step_x": 0.02,
    "step_y": 0.04,
    "measurement_name": "Sample A - Reflection Map",
    "single_config_state": "default"
}
```

**Supported fields:**

| Field | Type | Description |
|-------|------|-------------|
| `start_voltage_x` | float | Starting X voltage (V) |
| `end_voltage_x` | float | Ending X voltage (V) |
| `start_voltage_y` | float | Starting Y voltage (V) |
| `end_voltage_y` | float | Ending Y voltage (V) |
| `step_x` | float | X step size (V) |
| `step_y` | float | Y step size (V) |
| `measurement_name` | string | Display name |

**Alternative naming conventions:**
```json
{
    "start_x": -1.0,        // Alternative to start_voltage_x
    "end_x": 1.0,           // Alternative to end_voltage_x
    "start_y": -2.0,        // Alternative to start_voltage_y
    "end_y": 2.0,           // Alternative to end_voltage_y
    "stepx": 0.02,          // Alternative to step_x
    "stepy": 0.04           // Alternative to step_y
}
```

Map_Spec supports both naming conventions.

**If .zattrs is missing:**
- Voltage ranges default to pixel indices
- Measurement name shows as "Unknown"

---

## Data Arrays

### Intensities Array

**Shape:** `(rows, cols, wavelengths)`

- `rows`: Number of Y positions (vertical)
- `cols`: Number of X positions (horizontal)
- `wavelengths`: Number of spectral points

**Interpretation:**
- `intensities[y, x, :]` = Spectrum at position (x, y)
- `intensities[:, :, w]` = Spatial map at wavelength w

**Example:**
```
Shape: (100, 200, 500)
= 100 rows (Y positions)
x 200 columns (X positions)
x 500 wavelengths
= 10 million data points
```

---

### Wavelength Array

**Shape:** `(wavelengths,)`

**Content:** Wavelength values in nanometers (nm)

**Requirements:**
- Must be 1D
- Length must match `intensities.shape[2]`
- Values should be monotonically increasing
- Typically in visible/NIR range (300-1200 nm)

**Example:**
```python
# Evenly spaced wavelengths
wavelengths = [400.0, 402.0, 404.0, ..., 800.0]  # 201 points
```

---

## Data Types

### Supported dtypes

| dtype | Description | Size | Endianness |
|-------|-------------|------|------------|
| `<f4` | float32, little-endian | 4 bytes | Little |
| `>f4` | float32, big-endian | 4 bytes | Big |
| `<f8` | float64, little-endian | 8 bytes | Little |
| `>f8` | float64, big-endian | 8 bytes | Big |
- Map_Spec supports only floating-point types for intensities
- Wavelength array should be `<f8` (float64, little-endian) for precision
---

## Compression

### Blosc Compression (Recommended)

**Advantages:**
- Fast decompression
- Good compression ratio
- Multi-threaded
- Designed for numerical data

**Recommended settings:**
```json
"compressor": {
    "id": "blosc",
    "cname": "zstd",
    "clevel": 5,
    "shuffle": 1
}
```

**Parameters:**
- `cname`: Codec name
  - `"zstd"` - Best overall (recommended)
  - `"lz4"` - Fastest, lower compression
  - `"blosclz"` - Good balance
- `clevel`: Compression level (1-9)
  - `5` = Good balance (recommended)
  - `1` = Fastest, least compression
  - `9` = Slowest, most compression
- `shuffle`: Byte shuffle (0 or 1)
  - `1` = Enabled (recommended for numerical data)

**Example compression ratios:**
```
Original: 100x100x500 x 4 bytes = 20 MB
With zstd(5): ~4-8 MB (3-5x compression)
```

---

### No Compression

**For uncompressed data:**
```json
"compressor": null
```

**Use when:**
- Data is already compressed
- Maximum read speed required
- Storage space is not a concern

---

## Chunk Size

### Recommended Chunking

**For spatial analysis (Map_Spec's use case):**
```json
"chunks": [1, 1, 500]
```

**Rationale:**
- Each chunk = one pixel's spectrum
- Efficient for viewing individual spectra
- Good for heatmap calculation

**Alternative chunking strategies:**

**For spectral analysis:**
```json
"chunks": [100, 100, 1]
```
- Each chunk = one wavelength's spatial map
- Efficient for spectral slicing

**Balanced:**
```json
"chunks": [10, 10, 500]
```
- Trade-off between spatial and spectral access
- Faster initial loading

**Guidelines:**
- Chunk size should be 10 KB - 1 MB when compressed
- Avoid very small chunks (< 1 KB)
- Avoid very large chunks (> 10 MB)

---

## Creating Zarr Files

### Using Python (zarr library)

**Installation:**
```bash
pip install zarr numpy
```

**Example - Creating from NumPy array:**
```python
import zarr
import numpy as np

# Your data
intensities = np.random.rand(100, 100, 500).astype(np.float32)
wavelengths = np.linspace(400, 800, 500)

# Create Zarr file
store = zarr.DirectoryStore('my_data.zarr')
root = zarr.group(store=store)

# Save intensities
root.create_dataset(
    'intensities',
    data=intensities,
    chunks=(1, 1, 500),
    compressor=zarr.Blosc(cname='zstd', clevel=5, shuffle=1),
    dtype='<f4'
)

# Save wavelengths
root.create_dataset(
    'wavelength',
    data=wavelengths,
    chunks=(500,),
    compressor=zarr.Blosc(cname='zstd', clevel=5),
    dtype='<f8'
)

# Add attributes
root.attrs['start_voltage_x'] = -1.0
root.attrs['end_voltage_x'] = 1.0
root.attrs['start_voltage_y'] = -2.0
root.attrs['end_voltage_y'] = 2.0
root.attrs['step_x'] = 0.02
root.attrs['step_y'] = 0.04
root.attrs['measurement_name'] = 'My Measurement'

print("Zarr file created successfully!")
```

---

### Using Python (xarray)

**Installation:**
```bash
pip install xarray zarr
```

**Example:**
```python
import xarray as xr
import numpy as np

# Create dataset
ds = xr.Dataset({
    'intensities': (['y', 'x', 'wavelength'], 
                   np.random.rand(100, 100, 500).astype(np.float32)),
    'wavelength': (['wavelength'], np.linspace(400, 800, 500))
})

# Add coordinates
ds = ds.assign_coords({
    'x': np.linspace(-1.0, 1.0, 100),
    'y': np.linspace(-2.0, 2.0, 100)
})

# Save to Zarr
encoding = {
    'intensities': {
        'compressor': zarr.Blosc(cname='zstd', clevel=5, shuffle=1),
        'chunks': (1, 1, 500)
    }
}

ds.to_zarr('my_data.zarr', encoding=encoding)
```

---

## Validation

### Validating Zarr Structure

**Using Python:**
```python
import zarr
import os

def validate_Map_Spec_zarr(path):
    """Validate Zarr file for Map_Spec compatibility."""
    
    # Check directory exists
    if not os.path.exists(path):
        return False, "Directory not found"
    
    # Open Zarr file
    try:
        root = zarr.open(path, mode='r')
    except:
        return False, "Not a valid Zarr file"
    
    # Check for required arrays
    if 'intensities' not in root:
        return False, "Missing 'intensities' array"
    if 'wavelength' not in root:
        return False, "Missing 'wavelength' array"
    
    intensities = root['intensities']
    wavelengths = root['wavelength']
    
    # Check intensities shape
    if len(intensities.shape) != 3:
        return False, f"Intensities must be 3D, got {len(intensities.shape)}D"
    
    # Check wavelength shape
    if len(wavelengths.shape) != 1:
        return False, f"Wavelength must be 1D, got {len(wavelengths.shape)}D"
    
    # Check consistency
    if intensities.shape[2] != wavelengths.shape[0]:
        return False, "Wavelength length doesn't match intensities"
    
    # Check dtype
    valid_dtypes = ['<f4', '>f4', '<f8', '>f8']
    if str(intensities.dtype) not in valid_dtypes:
        return False, f"Unsupported dtype: {intensities.dtype}"
    
    return True, "Valid Map_Spec Zarr file"

# Usage
is_valid, message = validate_Map_Spec_zarr('my_data.zarr')
print(message)
```

---

### Manual Verification

**Check directory structure:**
```bash
tree your_data.zarr/
```

**Check metadata files:**
```bash
cat your_data.zarr/intensities/.zarray | python -m json.tool
cat your_data.zarr/.zattrs | python -m json.tool
```

**Check chunk files exist:**
```bash
ls -lh your_data.zarr/intensities/ | head -20
```

---

## Examples

### Example 1: Small Test Dataset

**Dimensions:** 10x10x100 (10,000 points)

```python
import zarr
import numpy as np

# Create synthetic data
rows, cols, n_wl = 10, 10, 100
intensities = np.random.rand(rows, cols, n_wl).astype(np.float32) * 1000
wavelengths = np.linspace(400, 700, n_wl)

# Save to Zarr
store = zarr.DirectoryStore('test_small.zarr')
root = zarr.group(store=store)

root.create_dataset('intensities', data=intensities, 
                   chunks=(1, 1, n_wl), dtype='<f4',
                   compressor=zarr.Blosc(cname='zstd', clevel=5, shuffle=1))

root.create_dataset('wavelength', data=wavelengths, 
                   chunks=(n_wl,), dtype='<f8')

root.attrs['start_voltage_x'] = -0.5
root.attrs['end_voltage_x'] = 0.5
root.attrs['start_voltage_y'] = -0.5
root.attrs['end_voltage_y'] = 0.5
root.attrs['measurement_name'] = 'Test Data Small'
```

**File size:** ~40 KB compressed

---

### Example 2: Realistic Dataset

**Dimensions:** 100x100x500 (5 million points)

```python
import zarr
import numpy as np

rows, cols, n_wl = 100, 100, 500

# Simulate realistic data with Gaussian peaks
wavelengths = np.linspace(400, 800, n_wl)
intensities = np.zeros((rows, cols, n_wl), dtype=np.float32)

for i in range(rows):
    for j in range(cols):
        # Add multiple Gaussian peaks
        center1 = 500 + (i - rows/2) * 2
        center2 = 650 + (j - cols/2) * 1.5
        
        peak1 = 1000 * np.exp(-((wavelengths - center1) / 20)**2)
        peak2 = 800 * np.exp(-((wavelengths - center2) / 30)**2)
        
        intensities[i, j, :] = peak1 + peak2 + np.random.rand(n_wl) * 50

# Save
store = zarr.DirectoryStore('realistic_data.zarr')
root = zarr.group(store=store)

root.create_dataset('intensities', data=intensities,
                   chunks=(1, 1, n_wl), dtype='<f4',
                   compressor=zarr.Blosc(cname='zstd', clevel=5, shuffle=1))

root.create_dataset('wavelength', data=wavelengths, 
                   chunks=(n_wl,), dtype='<f8')

root.attrs.update({
    'start_voltage_x': -2.0,
    'end_voltage_x': 2.0,
    'start_voltage_y': -1.0,
    'end_voltage_y': 1.0,
    'step_x': 0.04,
    'step_y': 0.02,
    'measurement_name': 'Realistic PL Map'
})
```

**File size:** ~5-8 MB compressed

---

## Best Practices

### Data Organization

1. **Use descriptive names**
   ```
   samples/
   +-- sample_A_PL_650nm.zarr/
   +-- sample_B_reflection.zarr/
   +-- background_substrate.zarr/
   ```

2. **Include metadata**
   - Sample ID
   - Measurement date
   - Instrument settings
   - Calibration info

3. **Version control**
   - Keep raw data separate
   - Document processing steps
   - Use zarr attributes for provenance

### Performance Optimization

1. **Choose appropriate chunk size**
   - Match access pattern
   - Balance memory vs I/O

2. **Use compression**
   - Blosc with zstd for most cases
   - Adjust clevel based on data redundancy

3. **Store on fast storage**
   - SSD for frequently accessed data
   - Network storage for archival

---

## Further Reading

- **Zarr Tutorial:** [https://zarr.readthedocs.io/en/stable/tutorial.html](https://zarr.readthedocs.io/en/stable/tutorial.html)
- **Zarr Specification:** [https://zarr-specs.readthedocs.io/](https://zarr-specs.readthedocs.io/)
- **Blosc Documentation:** [https://www.blosc.org/](https://www.blosc.org/)

---

**Questions?** See [TROUBLESHOOTING.md](TROUBLESHOOTING.md) or open an issue on GitHub.