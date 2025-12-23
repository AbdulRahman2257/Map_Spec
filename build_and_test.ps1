
param(
    [switch]$Clean = $false,
    [string]$Config = "Debug",
    [string]$TestFilter = "",
    [switch]$Verbose = $false,
    [switch]$SkipBuild = $false
)

$ColorHeader = "Cyan"
$ColorSuccess = "Green"
$ColorWarning = "Yellow"
$ColorError = "Red"
$ColorInfo = "White"

function Write-Header {
    param([string]$Message)
    Write-Host ""
    Write-Host "=========================================" -ForegroundColor $ColorHeader
    Write-Host $Message -ForegroundColor $ColorHeader
    Write-Host "=========================================" -ForegroundColor $ColorHeader
    Write-Host ""
}

function Write-Step {
    param([string]$Message)
    Write-Host ""
    Write-Host $Message -ForegroundColor $ColorWarning
}

function Write-Success {
    param([string]$Message)
    Write-Host $Message -ForegroundColor $ColorSuccess
}

function Write-Error {
    param([string]$Message)
    Write-Host $Message -ForegroundColor $ColorError
}

function Write-Info {
    param([string]$Message)
    Write-Host $Message -ForegroundColor $ColorInfo
}

Write-Header "Building and Running Map_Spec C++ Tests"

$ProjectRoot = Split-Path -Parent $MyInvocation.MyCommand.Path

if (-not (Test-Path "$ProjectRoot\CMakeLists.txt")) {
    Write-Error "ERROR: Run this script from your project root directory"
    Write-Error "       (The directory containing your main CMakeLists.txt)"
    exit 1
}

if (-not (Test-Path "$ProjectRoot\tests")) {
    Write-Error "ERROR: tests\ directory not found"
    Write-Error "       Please set up the test structure first"
    exit 1
}

Set-Location $ProjectRoot

Write-Step "Configuration:"
Write-Info "  Project Root: $ProjectRoot"
Write-Info "  Build Type:   $Config"
Write-Info "  Clean Build:  $Clean"
Write-Info "  Test Filter:  $(if ($TestFilter) { $TestFilter } else { 'All tests' })"
Write-Info "  Verbose:      $Verbose"

# Step 1: Generate test data
Write-Step "Checking test data..."

if (Test-Path "$ProjectRoot\generate_test_data.py") {
    if (Get-Command python -ErrorAction SilentlyContinue) {
        try {
            $null = python -c "import zarr, numpy" 2>&1
            if ($LASTEXITCODE -eq 0) {
                Write-Info "  Generating Zarr test data..."
                New-Item -ItemType Directory -Force -Path "tests\data" | Out-Null
                python generate_test_data.py tests\data\sample_small.zarr
                if ($LASTEXITCODE -eq 0) {
                    Write-Success "  Test data generated successfully"
                } else {
                    Write-Warning "  WARNING: Test data generation failed"
                }
            } else {
                Write-Warning "  WARNING: zarr/numpy not installed (skip data generation)"
                Write-Info "           Install with: pip install zarr numpy"
            }
        } catch {
            Write-Warning "  WARNING: Could not generate test data"
        }
    } else {
        Write-Warning "  WARNING: Python not found (skip data generation)"
    }
} else {
    Write-Info "  No test data generator found (using built-in test data)"
}

# Step 2: Create/clean build directory
if (-not $SkipBuild) {
    Write-Step "Configuring build environment..."

    if ($Clean -and (Test-Path "build")) {
        Write-Info "  Cleaning build directory..."
        Remove-Item -Recurse -Force build
    }

    New-Item -ItemType Directory -Force -Path "build" | Out-Null
    Set-Location build

    # Step 3: Run CMake
    Write-Step "Running CMake..."

    $CMakeArgs = @(
        ".."
        "-DBUILD_TESTING=ON"
        "-DCMAKE_BUILD_TYPE=$Config"
    )

    & cmake $CMakeArgs

    if ($LASTEXITCODE -ne 0) {
        Write-Header "CMake Configuration Failed"
        Write-Error "ERROR: CMake configuration failed"
        Write-Info ""
        Write-Info "Common fixes:"
        Write-Info "  1. Check Qt6 is installed and in PATH"
        Write-Info "  2. Verify BLOSC_LIBRARY path in CMakeLists.txt"
        Write-Info "  3. Check vcpkg integration if using vcpkg"
        Write-Info "  4. Ensure tests\CMakeLists.txt exists with correct configuration"
        exit 1
    }

    Write-Success "  CMake configuration successful"

    # Step 4: Build tests
    Write-Step "Building test executables..."

    $TestTargets = @(
        "test_ZarrMetadata",
        "test_ZarrChunkReader",
        "test_ZarrManager",
        "test_HeatmapLoadWorker"
    )

    if ($TestFilter) {
        $TestTargets = $TestTargets | Where-Object { $_ -like "*$TestFilter*" }
    }

    Write-Info "  Building targets: $($TestTargets -join ', ')"

    $BuildArgs = @(
        "--build", ".",
        "--config", $Config,
        "--target"
    ) + $TestTargets

    & cmake $BuildArgs

    if ($LASTEXITCODE -ne 0) {
        Write-Header "Build Failed"
        Write-Error "ERROR: Build failed"
        Write-Info ""
        Write-Info "Check for compilation errors above"
        Write-Info "Common issues:"
        Write-Info "  1. Missing Blosc library (check BLOSC_LIBRARY in CMake)"
        Write-Info "  2. Qt6 Test module not found"
        Write-Info "  3. Include path issues"
        exit 1
    }

    Write-Success "  Build successful!"
} else {
    Write-Step "Skipping build (using existing binaries)..."
    if (-not (Test-Path "build")) {
        Write-Error "ERROR: Build directory not found. Cannot skip build."
        exit 1
    }
    Set-Location build
}

# Step 5: Run tests with CTest
Write-Step "Setting up test environment..."

# Auto-detect Qt path
$QtPath = $null
$PossibleQtPaths = @(
    "C:/Qt/6.9.3/msvc2022_64/bin",
    "C:/Qt/6.8.0/msvc2022_64/bin",
    "C:/Qt/6.7.0/msvc2022_64/bin"
)

$QtWildcards = @(
    "C:/Qt/*/msvc2022_64/bin",
    "$env:USERPROFILE/Qt/*/msvc2022_64/bin"
)

foreach ($path in $PossibleQtPaths) {
    if (Test-Path $path) {
        $QtPath = $path
        break
    }
}

if (-not $QtPath) {
    foreach ($pattern in $QtWildcards) {
        $resolved = Get-Item $pattern -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($resolved) {
            $QtPath = $resolved.FullName
            break
        }
    }
}

if ($QtPath) {
    $env:Path = "$QtPath;" + $env:Path
    Write-Info "  Added Qt to PATH: $QtPath"
} else {
    Write-Warning "  WARNING: Qt bin directory not found - tests may fail to run"
    Write-Info "           Qt is typically in: C:/Qt/6.x.x/msvc2022_64/bin"
}

# Auto-detect vcpkg path
$VcpkgPath = $null
$PossibleVcpkgPaths = @(
    "C:/vcpkg/installed/x64-windows/bin",
    "$env:VCPKG_ROOT/installed/x64-windows/bin",
    "$env:USERPROFILE/vcpkg/installed/x64-windows/bin"
)

foreach ($path in $PossibleVcpkgPaths) {
    if ($path -and (Test-Path $path)) {
        $VcpkgPath = $path
        break
    }
}

if ($VcpkgPath) {
    $env:Path = "$VcpkgPath;" + $env:Path
    Write-Info "  Added vcpkg to PATH: $VcpkgPath"
} else {
    Write-Warning "  WARNING: vcpkg bin directory not found - Blosc DLL may not be found"
    Write-Info "           vcpkg is typically in: C:/vcpkg/installed/x64-windows/bin"
}

Write-Header "Running Tests"

$CTestArgs = @(
    "-C", $Config,
    "--output-on-failure"
)

if ($Verbose) {
    $CTestArgs += "--verbose"
}

if ($TestFilter) {
    $CTestArgs += @("-R", $TestFilter)
}

& ctest $CTestArgs

$TestResult = $LASTEXITCODE

# Step 6: Display results
Write-Host ""

if ($TestResult -eq 0) {
    Write-Header "All Tests Passed!"
    Write-Success "All tests completed successfully"
} else {
    Write-Header "Some Tests Failed"
    Write-Error "Some tests failed - see output above"
}

# Step 7: Show test executables and usage
Write-Step "Test Executables:"

$TestExePath = Join-Path (Get-Location).Path "tests\core\$Config"
$TestExecutables = @(
    "test_ZarrMetadata.exe",
    "test_ZarrChunkReader.exe",
    "test_ZarrManager.exe",
    "test_HeatmapLoadWorker.exe"
)

foreach ($exe in $TestExecutables) {
    $fullPath = Join-Path $TestExePath $exe
    if (Test-Path $fullPath) {
        Write-Info "  $fullPath"
    }
}

Write-Step "Run Individual Tests:"
Write-Info "  cd build\$Config"
Write-Info ""
Write-Info "  # Run all tests in a suite with verbose output"
Write-Info "  .\test_ZarrMetadata.exe -v2"
Write-Info ""
Write-Info "  # Run specific test case"
Write-Info "  .\test_ZarrChunkReader.exe test_decompressBlosc_validData"
Write-Info ""
Write-Info "  # List all test cases"
Write-Info "  .\test_ZarrManager.exe -functions"

Write-Step "Run All Tests Again:"
Write-Info "  # From project root"
Write-Info "  .\build_and_test.ps1"
Write-Info ""
Write-Info "  # Clean build"
Write-Info "  .\build_and_test.ps1 -Clean"
Write-Info ""
Write-Info "  # Release build"
Write-Info "  .\build_and_test.ps1 -Config Release"
Write-Info ""
Write-Info "  # Run only specific tests"
Write-Info "  .\build_and_test.ps1 -TestFilter ZarrChunk"
Write-Info ""
Write-Info "  # Skip build, just run tests"
Write-Info "  .\build_and_test.ps1 -SkipBuild"

Write-Step "Test Statistics:"

# Count test executables
$ExeCount = 0
foreach ($exe in $TestExecutables) {
    $fullPath = Join-Path $TestExePath $exe
    if (Test-Path $fullPath) {
        $ExeCount++
    }
}

Write-Info "  Test suites built: $ExeCount"

if (Test-Path (Join-Path $TestExePath "test_ZarrMetadata.exe")) {
    try {
        $output = & (Join-Path $TestExePath "test_ZarrMetadata.exe") -functions 2>&1
        $testCount = ($output | Select-String "test_" | Measure-Object).Count
        Write-Info "  ZarrMetadata tests: $testCount"
    } catch {}
}

Write-Host ""

Set-Location $ProjectRoot

exit $TestResult
