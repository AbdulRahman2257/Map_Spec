# Map_Spec User Guide

Complete guide to using Map_Spec for hyperspectral data analysis.

## Table of Contents

- [Getting Started](#getting-started)
- [Loading Data](#loading-data)
- [Interface Overview](#interface-overview)
- [Viewing Spectra](#viewing-spectra)
- [Wavelength Filtering](#wavelength-filtering)
- [Background Correction](#background-correction)
- [Drawing ROIs](#drawing-rois)
- [Exporting Data](#exporting-data)
- [Tips and Best Practices](#tips-and-best-practices)

---

## Getting Started

### Launching Map_Spec

**Windows:**
- Double-click the desktop shortcut, or
- Run `run.bat` from the installation directory

**Linux:**
```bash
./Map_Spec
```

### First Launch

On first launch, you'll see:
- Empty heatmap panel (left side)
- Spectrum panel (right side)
- Toolbar with mode controls
- Status bar at the bottom

---

## Loading Data

### Preparing Your Data

Map_Spec expects data in **Zarr format** with this structure:

```
your_data.zarr/
+-- .zarray              # Root metadata
+-- .zattrs              # Attributes (voltage ranges, etc.)
+-- intensities/         # 3D array (rows x cols x wavelengths)
|   +-- .zarray
|   +-- 0.0.0            # Chunk files
|   +-- 0.1.0
|   +-- ...
+-- wavelength/          # 1D array (wavelength values)
    +-- .zarray
    +-- 0
```

**See [ZARR_FORMAT.md](ZARR_FORMAT.md) for detailed format specification.**

### Loading a Zarr File

1. **File -> Open Zarr File** (or press `Ctrl+O`)
2. Navigate to your `.zarr` directory
3. Select the directory and click "Select Folder" '<folder_name>.zarr'
4. Wait for the loading progress dialog
   - Status shows: "Loading zarr file..."
   - Then: "Calculating heatmap..."
   - Progress bar indicates completion percentage

### What Happens During Load

Map_Spec performs these steps:
1. Reads metadata (`.zarray`, `.zattrs`)
2. Validates data structure
3. Loads wavelength array
4. Progressively loads heatmap data in chunks
5. Displays initial visualization

**Loading time depends on:**
- Dataset size (rows x cols x wavelengths)
- Chunk size configuration
- Disk I/O speed
- Compression settings

### After Loading

A success dialog appears showing:
- Measurement name
- Grid dimensions (rows x cols x wavelengths)
- Wavelength range (min - max nm)
- Voltage ranges (X and Y)
- Step sizes

The main window displays:
- Heatmap with default wavelength range
- Voltage-labeled axes
- Metadata panel at bottom

---

## Interface Overview

### Main Window Layout

![Main Window](docs/images/main-window.png)


### Toolbar Controls

**Spectrum Mode:**
- **Raw** - Display raw spectrum at clicked pixel
- **BG** - Display background spectrum
- **Contrast** - Display contrast spectrum (Signal/BG - 1)

**Heatmap Mode:**
- **Raw** - Show raw intensity heatmap
- **Contrast** - Show contrast heatmap (requires background)

**Select BG Button:**
- Click after selecting a pixel to set it as background

**Mode:**
- **View** - Click pixels to view spectra
- **Draw** - Draw ROIs with selection tools

---

## Viewing Spectra

### Basic Spectrum View

1. Ensure **View mode** is active
2. Click any pixel on the heatmap
3. The spectrum panel updates to show:
   - Wavelength (nm) on X-axis
   - Intensity (counts) on Y-axis
   - Line plot of the spectrum

### Navigation

**Heatmap:**
- **Click** - View spectrum at pixel
- **Drag** - Pan the heatmap
- **Mouse wheel** - Zoom in/out
- **Right-click drag** - Zoom to region

**Spectrum:**
- **Drag** - Pan the plot
- **Mouse wheel** - Zoom in/out
- **Double-click** - Reset zoom

### Coordinate Display

The coordinate panel shows:
- **Position:** Voltage coordinates (V) and pixel indices
- **Value:** Intensity at cursor position

Example: `Position: (-0.500, 1.250) [10, 25] | Value: 1.234e+04`

---

## Wavelength Filtering

### Applying a Wavelength Filter

1. In the spectrum panel, check **"Enable Wavelength Filter"**
![Enable Wavelength Filter](docs/images/Wavelength-filter-enabled.png)
2. Two vertical lines and a shaded region appear
3. **Drag the lines** to adjust the wavelength range
   - Left line = minimum wavelength
   - Right line = maximum wavelength
4. **Or use the spinboxes** to enter exact values
5. Click **"Apply to Heatmap"**
![Apply Wavelength Filter](docs/images/Wavelength-filter-applied.png)

The heatmap updates to show integrated intensity only within the selected wavelength range.

### Interactive Region Adjustment

- **Click and drag** the left/right edge lines
- **Click and drag** the middle of the shaded region to move both edges together
- The info label shows the current range in real-time

### Resetting the Filter

Click **"Reset"** to return to the full wavelength range.

### Use Cases

**Isolating spectral features:**
```
Example: Focus on 650-680 nm to analyze a specific emission peak
```

**Removing noise regions:**
```
Example: Exclude <400 nm and >900 nm where detector sensitivity is low
```

---

## Background Correction

### Why Use Background Correction?

Background correction is useful for:
- Removing substrate contributions
- Normalizing for illumination variations
- Highlighting relative intensity changes

### Setting a Background Pixel

1. Click a pixel that represents your background (e.g., substrate, dark region)
2. Click **"Select BG"** button (or press `Ctrl+B`)
3. A red box appears on the heatmap marking the background pixel
4. Background-dependent modes are now enabled

### Viewing Background Spectrum

1. Select **Spectrum: BG**
2. The spectrum panel shows the background spectrum
3. This remains constant regardless of which pixel you click

### Viewing Contrast Spectrum

1. Select **Spectrum: Contrast**
2. Click any pixel on the heatmap
3. The spectrum panel shows: **(Signal / Background) - 1**
   - Positive values = signal brighter than background
   - Negative values = signal dimmer than background
   - Zero = same as background

### Contrast Heatmap Mode

1. Set a background pixel first
2. Select **Heatmap: Contrast** mode
3. The heatmap recalculates showing contrast values
4. Colormap changes to **diverging** (blue -> white -> red)
   - Blue = dimmer than background
   - White = same as background
   - Red = brighter than background

**Note:** First time may take a moment to calculate. The result is cached for faster switching.

---

## Drawing ROIs

### Entering Drawing Mode

1. Click **Mode: Draw** in the toolbar
2. Drawing tools appear: Line, Polygon, Rect
3. The status bar shows: "Drawing Mode - Select a tool to draw ROI"

### Selection Tools

#### Rectangle Tool
1. Click **Rect**
2. Click first corner on the heatmap
3. Click second corner
4. Rectangle appears with blue border

#### Line Tool
1. Click **Line**
2. Click starting point
3. Click ending point
4. Line appears (all pixels along the line are selected)

#### Polygon Tool
1. Click **Polygon**
2. Click to place vertices (at least 3 points)
3. **Double-click** or **click near the first vertex** to close
4. Polygon appears with yellow/gold border

**Tip:** Press `Esc` to cancel the current drawing.

### Managing Selections

**Multiple shapes:**
- You can draw multiple shapes
- All selected pixels are combined
- Status bar shows total pixel count

**Undo:**
- Click **Undo** to remove the last shape

**Clear:**
- Click **Clear** to remove all shapes

### Selection Information

The status bar displays:
```
Selection: 1247 pixels
```

This updates in real-time as you draw.

---

## Exporting Data

### Exporting Selected ROI

1. Draw one or more ROIs in Drawing mode
2. Click **Export** button
3. Choose save location and filename
4. File saves as CSV

### CSV Format

The exported CSV contains:
```csv
pixel_x,pixel_y,voltage_x,voltage_y,intensity,selected
0,5,-1.000,-0.800,1234.56,true
1,5,-0.950,-0.800,1456.78,true
...
```

**Columns:**
- `pixel_x` - X pixel index (column)
- `pixel_y` - Y pixel index (row)
- `voltage_x` - X voltage coordinate (V)
- `voltage_y` - Y voltage coordinate (V)
- `intensity` - Integrated intensity value
- `selected` - Always "true" (only selected pixels are exported)
---

## Keyboard Shortcuts

### General
- `Ctrl+O` - Open Zarr file
- `Ctrl+W` - Close file
- `Ctrl+Q` - Quit application
- `Ctrl+T` - Toggle spectrum panel visibility

### Background
- `Ctrl+B` - Set clicked pixel as background

### Drawing
- `Esc` - Cancel current drawing

### Navigation
- `Mouse wheel` - Zoom in/out
- `Click + Drag` - Pan view
- `Double-click` - Reset zoom (spectrum panel)



---

## Tips and Best Practices

### Data Preparation

**Optimize chunk sizes:**
- Recommended: `(1, 1, n_wavelengths)` for spatial analysis
- Or: `(10, 10, n_wavelengths)` for faster loading

**Use compression:**
- Blosc with zstd codec (clevel 5) provides good balance
- Reduces file size and improves I/O performance

**Organize files:**
```
project/
+-- raw_data.zarr/
+-- processed_data.zarr/
+-- exported_rois/
    +-- roi1.csv
    +-- roi2.csv
```

### Analysis Workflow

**Start broad, then narrow:**
1. Load full dataset
2. Explore with full wavelength range
3. Identify regions of interest
4. Apply wavelength filter to focus
5. Set background and use contrast mode
6. Draw precise ROIs
7. Export for quantitative analysis

**Use multiple backgrounds:**
- For different substrate regions
- To compare different normalization points
- Export separate CSVs for each


### Common Mistakes

**Wrong coordinate system:**
- Remember: Clicking uses voltage coordinates
- CSV exports include both pixel indices and voltages

**Forgetting to apply filter:**
- After adjusting wavelength range, click "Apply to Heatmap"
- Otherwise, heatmap shows old range

**Drawing without background:**
- Contrast modes require setting a background first
- You'll see a warning if you try to enable them

---

## Troubleshooting

### Heatmap appears blank
- Check if data loaded successfully (see metadata panel)
- Try adjusting colormap scheme
- Verify wavelength range includes actual data

### Spectrum shows flat line
- Pixel may have zero/NaN values
- Check wavelength filter settings
- Try a different pixel location

### Background mode unavailable
- You must select a background pixel first
- Click any pixel, then click "Select BG"

### Export button grayed out
- You must draw at least one ROI first
- Switch to Draw mode and create a selection

### Slow performance
- Reduce number of active selections
- Use simpler ROI shapes (rectangles > polygons)
- Close and reopen file to clear cache

---

## Example Workflows

### Workflow 1: Identify Bright Spots

1. Load data
2. View full wavelength range heatmap
3. Click bright spots to view their spectra
4. Identify characteristic wavelength range
5. Apply wavelength filter to that range
6. Draw rectangle ROIs around clusters
7. Export for statistical analysis

### Workflow 2: Compare Sample vs Substrate

1. Load data
2. Click substrate region, set as background
3. Switch to Contrast heatmap mode
4. Identify regions brighter/dimmer than substrate
5. Switch to Contrast spectrum mode
6. Click various regions to compare spectra
7. Draw polygon around sample region
8. Export contrast data

### Workflow 3: Spectral Feature Mapping

1. Load data
2. Identify wavelength range of interest (e.g., 650-680 nm)
3. Apply wavelength filter
4. View integrated intensity heatmap
5. Draw ROIs at different intensity levels
6. Export each ROI separately
7. Analyze wavelength dependence in external tools

---

## Next Steps

- See [TROUBLESHOOTING.md](TROUBLESHOOTING.md) for common issues
- See [DEVELOPER_GUIDE.md](DEVELOPER_GUIDE.md) to understand the code

---

**Need help?** Open an issue on [GitHub Issues](https://github.com/AbdulRahman2257/Map_Spec/issues)