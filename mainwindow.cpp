#include "mainwindow.h"
#include "Map_Spec/ui/HeatmapWidget.h"
#include "Map_Spec/ui/SpectrumWidget.h"
#include "Map_Spec/core/HeatmapLoadWorker.h"
#include <QMenuBar>
#include <QMenu>
#include <QToolBar>
#include <QStatusBar>
#include <QFileDialog>
#include <QMessageBox>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QFile>
#include <QApplication>
#include <QDebug>
#include <QRadioButton>
#include <QButtonGroup>
#include <QSplitter>
#include <QDir>
#include <algorithm>
#include <QScreen>
#include <QGuiApplication>
#include <QStyleFactory>
#include <QTimer>
#include <QCoreApplication>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_zarrManager(nullptr)
    , m_currentMode("view")
    , m_displayMode("same")
    , m_heatmapWorker(nullptr)
    , m_backgroundWorker(nullptr)
    , m_contrastWorker(nullptr)
    , m_progressDialog(nullptr)
    , m_spectrumModeGroup(nullptr)
    , m_rawSpectrumRadio(nullptr)
    , m_backgroundSpectrumRadio(nullptr)
    , m_contrastSpectrumRadio(nullptr)
    , m_heatmapModeGroup(nullptr)
    , m_rawHeatmapRadio(nullptr)
    , m_contrastHeatmapRadio(nullptr)
    , m_selectBackgroundBtn(nullptr)
    , m_spectrumMode(SpectrumMode::Raw)
    , m_heatmapMode(HeatmapMode::Raw)
{
    setWindowTitle("MapSpec");
    loadStyleSheet();
    QScreen* screen = QGuiApplication::primaryScreen();
    QRect screenGeometry = screen->availableGeometry();
    int width = static_cast<int>(screenGeometry.width() * 0.8);
    int height = static_cast<int>(screenGeometry.height() * 0.8);
    resize(width, height);

    move(screenGeometry.center() - rect().center());



    m_zarrManager = new Map_Spec::core::ZarrManager(this);

    setupMenuBar();
    setupToolBar();
    setupCentralWidget();
    setupStatusBar();
    setupKeyboardShortcuts();
}


MainWindow::~MainWindow()
{
    if (m_heatmapWorker) {
        m_heatmapWorker->cancel();
        m_heatmapWorker->wait();
        delete m_heatmapWorker;
    }

    if (m_backgroundWorker) {
        m_backgroundWorker->cancel();
        m_backgroundWorker->wait();
        delete m_backgroundWorker;
    }

    if (m_contrastWorker) {
        m_contrastWorker->cancel();
        m_contrastWorker->wait();
        delete m_contrastWorker;
    }

    if (m_progressDialog) {
        delete m_progressDialog;
    }

    if (m_zarrManager) {
        m_zarrManager->close();
    }
}

void MainWindow::setupMenuBar()
{
    QMenuBar* menuBar = this->menuBar();

    QMenu* fileMenu = menuBar->addMenu("&File");

    QAction* openAction = fileMenu->addAction("&Open Zarr File");
    openAction->setShortcut(QKeySequence::StandardKey::Open);
    connect(openAction, &QAction::triggered, this, &MainWindow::onOpenFile);

    QAction* closeAction = fileMenu->addAction("&Close Zarr File");
    closeAction->setShortcut(QKeySequence("Ctrl+W"));
    connect(closeAction, &QAction::triggered, this, &MainWindow::onCloseFile);

    fileMenu->addSeparator();

    QAction* exitAction = fileMenu->addAction("E&xit");
    exitAction->setShortcut(QKeySequence::StandardKey::Quit);
    connect(exitAction, &QAction::triggered, this, &QWidget::close);

    QMenu* viewMenu = menuBar->addMenu("&View");

    QAction* toggleSpectrumAction = viewMenu->addAction("Toggle &Spectrum Panel");
    toggleSpectrumAction->setShortcut(QKeySequence("Ctrl+T"));
    connect(toggleSpectrumAction, &QAction::triggered, [this]() {
        if (m_spectrumWidget->isVisible()) {
            m_spectrumWidget->hide();
            statusBar()->showMessage("Spectrum panel hidden");
        } else {
            m_spectrumWidget->show();
            statusBar()->showMessage("Spectrum panel shown");
        }
    });

    QMenu* helpMenu = menuBar->addMenu("&Help");

    QAction* aboutAction = helpMenu->addAction("&About");
    connect(aboutAction, &QAction::triggered, this, &MainWindow::onAbout);
}

void MainWindow::setupToolBar()
{
    QToolBar* toolbar = addToolBar("Main Toolbar");
    toolbar->setMovable(false);
    toolbar->setIconSize(QSize(20, 20));
    toolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);

    // spectrum widget in new window to implement later!!!!
    // ========== Display Spectrum In (Same/New Window) ==========
    /*
    toolbar->addWidget(new QLabel("  Display spectrum in: "));

    m_sameWindowBtn = new QRadioButton("Same");
    m_newWindowBtn = new QRadioButton("New");
    m_sameWindowBtn->setChecked(true);

    m_displayGroup = new QButtonGroup(this);
    m_displayGroup->addButton(m_sameWindowBtn);
    m_displayGroup->addButton(m_newWindowBtn);

    connect(m_sameWindowBtn, &QRadioButton::toggled, this,
            [this](bool checked) { if (checked) onDisplayModeChanged(true); });
    connect(m_newWindowBtn, &QRadioButton::toggled, this,
            [this](bool checked) { if (checked) onDisplayModeChanged(false); });

    toolbar->addWidget(m_sameWindowBtn);
    toolbar->addWidget(m_newWindowBtn);
    toolbar->addSeparator();
    */

    // ========== Spectrum Mode Selector ==========
    QWidget* spectrumModeWidget = new QWidget();
    QHBoxLayout* spectrumLayout = new QHBoxLayout(spectrumModeWidget);
    spectrumLayout->setContentsMargins(5, 0, 5, 0);

    QLabel* spectrumLabel = new QLabel("Spectrum:");
    spectrumLabel->setStyleSheet("font-weight: bold; color: #88C0D0;");

    m_rawSpectrumRadio = new QRadioButton("Raw");
    m_backgroundSpectrumRadio = new QRadioButton("BG");
    m_contrastSpectrumRadio = new QRadioButton("Contrast");

    m_rawSpectrumRadio->setChecked(true);
    m_backgroundSpectrumRadio->setEnabled(false);
    m_contrastSpectrumRadio->setEnabled(false);

    m_spectrumModeGroup = new QButtonGroup(this);
    m_spectrumModeGroup->addButton(m_rawSpectrumRadio, (int)SpectrumMode::Raw);
    m_spectrumModeGroup->addButton(m_backgroundSpectrumRadio, (int)SpectrumMode::Background);
    m_spectrumModeGroup->addButton(m_contrastSpectrumRadio, (int)SpectrumMode::Contrast);

    connect(m_spectrumModeGroup, QOverload<int>::of(&QButtonGroup::idClicked),
            this, &MainWindow::onSpectrumModeChanged);

    spectrumLayout->addWidget(spectrumLabel);
    spectrumLayout->addWidget(m_rawSpectrumRadio);
    spectrumLayout->addWidget(m_backgroundSpectrumRadio);
    spectrumLayout->addWidget(m_contrastSpectrumRadio);

    toolbar->addWidget(spectrumModeWidget);
    toolbar->addSeparator();

    // ========== Heatmap Mode Selector ==========
    QWidget* heatmapModeWidget = new QWidget();
    QHBoxLayout* heatmapLayout = new QHBoxLayout(heatmapModeWidget);
    heatmapLayout->setContentsMargins(5, 0, 5, 0);

    QLabel* heatmapLabel = new QLabel("Heatmap:");
    heatmapLabel->setStyleSheet("font-weight: bold; color: #BF616A;");

    m_rawHeatmapRadio = new QRadioButton("Raw");
    m_contrastHeatmapRadio = new QRadioButton("Contrast");

    m_rawHeatmapRadio->setChecked(true);
    m_contrastHeatmapRadio->setEnabled(false);

    m_heatmapModeGroup = new QButtonGroup(this);
    m_heatmapModeGroup->addButton(m_rawHeatmapRadio, (int)HeatmapMode::Raw);
    m_heatmapModeGroup->addButton(m_contrastHeatmapRadio, (int)HeatmapMode::Contrast);

    connect(m_heatmapModeGroup, QOverload<int>::of(&QButtonGroup::idClicked),
            this, &MainWindow::onHeatmapModeChanged);

    heatmapLayout->addWidget(heatmapLabel);
    heatmapLayout->addWidget(m_rawHeatmapRadio);
    heatmapLayout->addWidget(m_contrastHeatmapRadio);

    toolbar->addWidget(heatmapModeWidget);
    toolbar->addSeparator();

    // ========== Select Background Button ==========
    m_selectBackgroundBtn = new QPushButton("Select BG");
    m_selectBackgroundBtn->setEnabled(false);
    m_selectBackgroundBtn->setStyleSheet(R"(
        QPushButton {
            background-color: #5E81AC;
            color: white;
            border: none;
            padding: 5px 10px;
            border-radius: 3px;
            font-weight: bold;
        }
        QPushButton:hover {
            background-color: #81A1C1;
        }
        QPushButton:pressed {
            background-color: #4C566A;
        }
        QPushButton:disabled {
            background-color: #3B4252;
            color: #4C566A;
        }
    )");

    connect(m_selectBackgroundBtn, &QPushButton::clicked,
            this, &MainWindow::onSelectBackgroundClicked);

    toolbar->addWidget(m_selectBackgroundBtn);
    toolbar->addSeparator();

    // ========== Mode: View / Draw ==========
    toolbar->addWidget(new QLabel("  Mode: "));

    m_viewModeBtn = new QRadioButton("View");
    m_drawingModeBtn = new QRadioButton("Draw");
    m_viewModeBtn->setChecked(true);

    m_modeGroup = new QButtonGroup(this);
    m_modeGroup->addButton(m_viewModeBtn);
    m_modeGroup->addButton(m_drawingModeBtn);

    connect(m_viewModeBtn, &QRadioButton::toggled, this, &MainWindow::onViewModeChanged);
    connect(m_drawingModeBtn, &QRadioButton::toggled, this, &MainWindow::onDrawingModeChanged);

    toolbar->addWidget(m_viewModeBtn);
    toolbar->addWidget(m_drawingModeBtn);
    toolbar->addSeparator();

    // ========== Drawing Tools (Hidden Initially) ==========
    m_drawingToolsWidget = new QWidget();
    QHBoxLayout* drawingLayout = new QHBoxLayout(m_drawingToolsWidget);
    drawingLayout->setContentsMargins(0, 0, 0, 0);

    QFrame* vline1 = new QFrame();
    vline1->setFrameShape(QFrame::Shape::VLine);
    vline1->setFrameShadow(QFrame::Shadow::Sunken);

    drawingLayout->addWidget(vline1);
    drawingLayout->addWidget(new QLabel("Tools:"));

    m_lineToolBtn = new QToolButton();
    m_lineToolBtn->setText("Line");
    m_lineToolBtn->setCheckable(true);
    m_lineToolBtn->setToolTip("Draw line selection");
    connect(m_lineToolBtn, &QToolButton::clicked,
            this, [this]() { onToolSelected("line"); });

    m_polygonToolBtn = new QToolButton();
    m_polygonToolBtn->setText("Polygon");
    m_polygonToolBtn->setCheckable(true);
    m_polygonToolBtn->setToolTip("Draw polygon selection");
    connect(m_polygonToolBtn, &QToolButton::clicked,
            this, [this]() { onToolSelected("polygon"); });

    m_rectToolBtn = new QToolButton();
    m_rectToolBtn->setText("Rect");
    m_rectToolBtn->setCheckable(true);
    m_rectToolBtn->setToolTip("Draw rectangle selection");
    connect(m_rectToolBtn, &QToolButton::clicked,
            this, [this]() { onToolSelected("rectangle"); });

    drawingLayout->addWidget(m_lineToolBtn);
    drawingLayout->addWidget(m_polygonToolBtn);
    drawingLayout->addWidget(m_rectToolBtn);

    QFrame* vline2 = new QFrame();
    vline2->setFrameShape(QFrame::Shape::VLine);
    vline2->setFrameShadow(QFrame::Shadow::Sunken);
    drawingLayout->addWidget(vline2);

    m_clearSelectionBtn = new QToolButton();
    m_clearSelectionBtn->setText("Clear");
    m_clearSelectionBtn->setToolTip("Clear all selections");
    connect(m_clearSelectionBtn, &QToolButton::clicked,
            this, &MainWindow::onClearSelection);

    m_undoBtn = new QToolButton();
    m_undoBtn->setText("Undo");
    m_undoBtn->setToolTip("Undo last shape");
    connect(m_undoBtn, &QToolButton::clicked,
            this, &MainWindow::onUndoLastShape);

    m_exportBtn = new QToolButton();
    m_exportBtn->setText("Export");
    m_exportBtn->setToolTip("Export selected region");
    connect(m_exportBtn, &QToolButton::clicked,
            this, &MainWindow::onExportSelection);

    drawingLayout->addWidget(m_clearSelectionBtn);
    drawingLayout->addWidget(m_undoBtn);
    drawingLayout->addWidget(m_exportBtn);
    drawingLayout->addStretch();

    toolbar->addWidget(m_drawingToolsWidget);
    m_drawingToolsWidget->hide();

    // ========== Spacer (Push Everything to Left) ==========
    QWidget* spacer = new QWidget();
    spacer->setSizePolicy(QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Preferred);
    toolbar->addWidget(spacer);
}


void MainWindow::onToolSelected(const QString& tool)
{
    qDebug() << "Tool selected:" << tool;

    if (tool != "line") m_lineToolBtn->setChecked(false);
    if (tool != "polygon") m_polygonToolBtn->setChecked(false);
    if (tool != "rectangle") m_rectToolBtn->setChecked(false);

    m_heatmapWidget->setDrawingMode(true, tool);
}

void MainWindow::onClearSelection()
{
    qDebug() << "Clear selection";
    m_heatmapWidget->clearSelection();
}

void MainWindow::onUndoLastShape()
{
    qDebug() << "Undo last shape";
    m_heatmapWidget->undoLastShape();
}

void MainWindow::onExportSelection()
{
    qDebug() << "Export selection";
    if (m_heatmapWidget->getTotalSelection().isEmpty()) {
        QMessageBox::information(this, "No Selection",
                                 "Please draw a selection first before exporting.");
        return;
    }

    QString filepath = QFileDialog::getSaveFileName(
        this,
        "Export Selection to CSV",
        QDir::homePath() + "/selection.csv",
        "CSV Files (*.csv);;All Files (*)"
        );

    if (filepath.isEmpty()) {
        return;
    }
    if (!filepath.endsWith(".csv", Qt::CaseInsensitive)) {
        filepath += ".csv";
    }

    m_heatmapWidget->exportSelectionToCSV(filepath);
}

void MainWindow::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape) {
        if (m_drawingModeBtn->isChecked()) {
            m_heatmapWidget->cancelCurrentShape();
            statusBar()->showMessage("Drawing cancelled", 2000);
        }
    }

    QMainWindow::keyPressEvent(event);
}

void MainWindow::setupCentralWidget()
{
    m_splitter = new QSplitter(Qt::Orientation::Horizontal, this);

    m_heatmapWidget = new Map_Spec::ui::HeatmapWidget(this);
    m_spectrumWidget = new Map_Spec::ui::SpectrumWidget(this);

    connect(m_heatmapWidget, &Map_Spec::ui::HeatmapWidget::pixelClicked,
            this, &MainWindow::onPixelClicked);

    connect(m_spectrumWidget, &Map_Spec::ui::SpectrumWidget::wavelengthRangeChanged,
            this, &MainWindow::onWavelengthRangeChanged);

    // Connect double-click for polygon closing
    connect(m_heatmapWidget->getCustomPlot(), &QCustomPlot::mouseDoubleClick,
            this, [this](QMouseEvent* event) {
                if (m_drawingModeBtn->isChecked()) {
                    m_heatmapWidget->handleDrawingDoubleClick(event);
                }
            });
    connect(m_heatmapWidget, &Map_Spec::ui::HeatmapWidget::selectionChanged,
            this, [this](int numPixels) {
                if (numPixels > 0) {
                    statusBar()->showMessage(
                        QString("Selection: %1 pixel%2")
                            .arg(numPixels)
                            .arg(numPixels == 1 ? "" : "s"),
                        5000);
                } else {
                    statusBar()->showMessage("Selection cleared", 2000);
                }
            });

    m_splitter->addWidget(m_heatmapWidget);
    m_splitter->addWidget(m_spectrumWidget);

    QList<int> sizes;
    sizes << 300 << 300;
    m_splitter->setSizes(sizes);

    m_splitter->setChildrenCollapsible(false);

    setCentralWidget(m_splitter);

    qDebug() << "Central widget setup - spectrum widget visible:" << m_spectrumWidget->isVisible();
}

void MainWindow::setupStatusBar()
{
    statusBar()->showMessage("Ready - No file loaded");
}

void MainWindow::loadStyleSheet()
{
    QStringList paths = {
        ":/dark_theme.qss",
        QApplication::applicationDirPath() + "/dark_theme.qss",
        QApplication::applicationDirPath() + "/../../../dark_theme.qss"
    };

    for (const QString& path : paths) {
        QFile file(path);
        if (file.open(QFile::ReadOnly | QFile::Text)) {
            QString styleSheet = QLatin1String(file.readAll());
            qApp->setStyleSheet(styleSheet);
            qDebug() << "Dark theme loaded from:" << path;
            return;
        }
    }

    qWarning() << "Could not load dark_theme.qss";
}

void MainWindow::onSpectrumModeChanged(int id)
{
    m_spectrumMode = static_cast<SpectrumMode>(id);

    qDebug() << "Spectrum mode changed to:" << id;

    if (m_lastClicked.x >= 0 && m_lastClicked.y >= 0) {
        switch (m_spectrumMode) {
        case SpectrumMode::Raw:
            displayRawSpectrum(m_lastClicked.x, m_lastClicked.y);
            statusBar()->showMessage("Switched to Raw spectrum mode", 2000);
            break;

        case SpectrumMode::Background:
            displayBackgroundSpectrum();
            statusBar()->showMessage("Showing background spectrum", 2000);
            break;

        case SpectrumMode::Contrast:
            displayContrastSpectrum(m_lastClicked.x, m_lastClicked.y);
            statusBar()->showMessage("Switched to Contrast spectrum mode", 2000);
            break;
        }
    }
}

void MainWindow::onHeatmapModeChanged(int id)
{
    m_heatmapMode = static_cast<HeatmapMode>(id);

    qDebug() << "Heatmap mode changed to:" << (id == 0 ? "Raw" : "Contrast");

    if (!m_zarrManager->isLoaded()) {
        qDebug() << "No file loaded";
        return;
    }

    if (m_heatmapMode == HeatmapMode::Contrast) {
        if (!m_background.isSelected) {
            QMessageBox::warning(this, "No Background Selected",
                                 "Please select a background pixel first (Ctrl+B).");
            m_rawHeatmapRadio->setChecked(true);
            return;
        }

        bool needsRecalculation =
            m_heatmapCache.contrastData.isEmpty() ||
            m_heatmapCache.bgX != m_background.x ||
            m_heatmapCache.bgY != m_background.y;

        if (needsRecalculation) {
            qDebug() << "Calculating contrast heatmap...";
            loadContrastHeatmapAsync();
        } else {
            qDebug() << "Using cached contrast heatmap";
            displayCachedContrastHeatmap();
        }

    } else {
        qDebug() << "Displaying raw heatmap";
        displayRawHeatmap();
    }
}


void MainWindow::displayRawHeatmap()
{
    if (!m_zarrManager->isLoaded()) {
        qWarning() << "Cannot display raw heatmap: no file loaded";
        return;
    }

    m_heatmapWidget->setColormapMode(false);

    statusBar()->showMessage("Displaying raw heatmap");

    qDebug() << "Switched to raw heatmap display mode";
}

void MainWindow::displayCachedContrastHeatmap()
{
    if (m_heatmapCache.contrastData.isEmpty()) {
        qWarning() << "No cached contrast heatmap";
        QMessageBox::information(this, "No Cache",
                                 "Contrast heatmap not yet calculated. It will be calculated now.");
        loadContrastHeatmapAsync();
        return;
    }

    m_heatmapWidget->setColormapMode(true);  // true = contrast mode

    statusBar()->showMessage(
        QString("Displaying cached contrast heatmap (background: %1, %2)")
            .arg(m_heatmapCache.bgX).arg(m_heatmapCache.bgY)
        );

    qDebug() << "Using cached contrast heatmap";
}

void MainWindow::loadContrastHeatmapAsync()
{
    if (!m_zarrManager->isLoaded() || !m_background.isSelected) {
        qWarning() << "Cannot load contrast heatmap: preconditions not met";
        return;
    }

    // Cancel existing workers
    if (m_heatmapWorker && m_heatmapWorker->isRunning()) {
        m_heatmapWorker->cancel();
        m_heatmapWorker->wait();
        m_heatmapWorker->deleteLater();
        m_heatmapWorker = nullptr;
    }

    if (m_contrastWorker && m_contrastWorker->isRunning()) {
        m_contrastWorker->cancel();
        m_contrastWorker->wait();
        m_contrastWorker->deleteLater();
        m_contrastWorker = nullptr;
    }

    double minWl, maxWl;
    if (m_spectrumWidget->isFilterActive()) {
        minWl = m_spectrumWidget->getCurrentMinWl();
        maxWl = m_spectrumWidget->getCurrentMaxWl();
    } else {
        auto wavelengths = m_zarrManager->getWavelengths();
        minWl = *std::min_element(wavelengths.begin(), wavelengths.end());
        maxWl = *std::max_element(wavelengths.begin(), wavelengths.end());
    }

    qDebug() << "Creating contrast heatmap worker for wavelength range:"
             << minWl << "-" << maxWl << "nm";

    auto* contrastWorker = m_zarrManager->createHeatmapWithBackgroundWorker(
        minWl, maxWl,
        m_background.x, m_background.y,
        2
        );

    if (!contrastWorker) {
        QMessageBox::warning(this, "Error", "Failed to create contrast heatmap worker");
        return;
    }

    // Show progress dialog
    m_progressDialog = new QProgressDialog(
        "Calculating contrast heatmap...",
        "Cancel",
        0, 100,
        this
        );
    m_progressDialog->setWindowTitle("Processing");
    m_progressDialog->setWindowModality(Qt::WindowModal);
    m_progressDialog->setMinimumDuration(0);
    m_progressDialog->setValue(0);

    // Start progressive load in heatmap widget
    auto grid = m_zarrManager->getGridInfo();
    m_heatmapWidget->startProgressiveLoad(
        grid.rows, grid.cols,
        grid.startVoltageX, grid.endVoltageX,
        grid.startVoltageY, grid.endVoltageY
        );

    m_heatmapWidget->setColormapMode(true);

    connect(contrastWorker, &Map_Spec::core::HeatmapWithBackgroundLoadWorker::progress,
            this, &MainWindow::onHeatmapProgress);

    connect(contrastWorker, &Map_Spec::core::HeatmapWithBackgroundLoadWorker::chunkReady,
            m_heatmapWidget, &Map_Spec::ui::HeatmapWidget::updateProgressiveChunk);

    connect(contrastWorker, &Map_Spec::core::HeatmapWithBackgroundLoadWorker::finished,
            this, &MainWindow::onContrastHeatmapFinished);

    connect(contrastWorker, &Map_Spec::core::HeatmapWithBackgroundLoadWorker::error,
            this, &MainWindow::onHeatmapError);

    if (m_progressDialog) {
        connect(m_progressDialog, &QProgressDialog::canceled,
                this, &MainWindow::onLoadCancelled);
    }

    m_contrastWorker = contrastWorker;

    qDebug() << "Starting contrast heatmap calculation...";
    contrastWorker->start();
}

void MainWindow::onContrastHeatmapFinished(QVector<float> finalHeatmap)
{
    qDebug() << "Contrast heatmap finished";

    if (m_progressDialog) {
        disconnect(m_progressDialog, &QProgressDialog::canceled,
                   this, &MainWindow::onLoadCancelled);
        m_progressDialog->close();
        m_progressDialog->deleteLater();
        m_progressDialog = nullptr;
    }

    if (m_contrastWorker) {
        m_contrastWorker->blockSignals(true);
        disconnect(m_contrastWorker, nullptr, this, nullptr);
        disconnect(m_contrastWorker, nullptr, m_heatmapWidget, nullptr);
    }

    m_heatmapWidget->finalizeProgressiveLoad();

    m_heatmapCache.contrastData = finalHeatmap;
    m_heatmapCache.bgX = m_background.x;
    m_heatmapCache.bgY = m_background.y;

    statusBar()->showMessage(
        QString("Contrast heatmap ready (background: %1, %2)")
            .arg(m_background.x).arg(m_background.y)
        );

    if (m_contrastWorker) {
        m_contrastWorker->deleteLater();
        m_contrastWorker = nullptr;
    }

    qDebug() << "Contrast heatmap complete";
}



void MainWindow::onSelectBackgroundClicked()
{
    if (m_lastClicked.x < 0 || m_lastClicked.y < 0) {
        QMessageBox::warning(this, "No Pixel Selected",
                             "Please click a pixel on the heatmap first.");
        return;
    }

    if (m_background.isSelected) {
        auto reply = QMessageBox::question(this, "Change Background",
                                           QString("Background is currently at Pixel (%1, %2).\n\n"
                                                   "Change to Pixel (%3, %4)?")
                                               .arg(m_background.x).arg(m_background.y)
                                               .arg(m_lastClicked.x).arg(m_lastClicked.y),
                                           QMessageBox::Yes | QMessageBox::No,
                                           QMessageBox::No);

        if (reply != QMessageBox::Yes) {
            return;
        }

        m_heatmapCache.contrastData.clear();
    }

    // Store background
    m_background.isSelected = true;
    m_background.x = m_lastClicked.x;
    m_background.y = m_lastClicked.y;
    m_background.voltageX = m_lastClicked.voltageX;
    m_background.voltageY = m_lastClicked.voltageY;

    // Get spectrum
    auto result = m_zarrManager->getSpectrum(m_lastClicked.x, m_lastClicked.y);
    if (result.first.isEmpty()) {
        QMessageBox::warning(this, "Error", "Could not retrieve background spectrum.");
        m_background.isSelected = false;
        return;
    }
    m_background.spectrum = result.second;

    m_heatmapWidget->setBackgroundPixel(m_background.x, m_background.y);

    enableBackgroundModes(true);

    updateStatusBarInfo();

    QMessageBox::information(this, "Background Selected",
                             QString("Background set to Pixel (%1, %2)")
                                 .arg(m_background.x).arg(m_background.y));
}

void MainWindow::enableBackgroundModes(bool enable)
{
    m_backgroundSpectrumRadio->setEnabled(enable);
    m_contrastSpectrumRadio->setEnabled(enable);
    m_contrastHeatmapRadio->setEnabled(enable);

    if (!enable) {
        m_rawSpectrumRadio->setChecked(true);
        m_rawHeatmapRadio->setChecked(true);
    }
}

void MainWindow::updateStatusBarInfo()
{
    QString status = "Ready";

    if (!m_zarrManager->isLoaded()) {
        status = "No file loaded";
    }

    if (m_background.isSelected) {
        status += QString(" | Background: Pixel (%1, %2)")
        .arg(m_background.x).arg(m_background.y);
    }

    if (m_lastClicked.x >= 0) {
        status += QString(" | Last: Pixel (%1, %2)")
        .arg(m_lastClicked.x).arg(m_lastClicked.y);
    }

    statusBar()->showMessage(status);
}

void MainWindow::displayRawSpectrum(int x, int y)
{
    auto result = m_zarrManager->getSpectrum(x, y);
    if (result.first.isEmpty()) {
        qWarning() << "Could not get spectrum at" << x << y;
        return;
    }

    m_spectrumWidget->plotSpectrum(x, y, result.first, result.second, "Raw");
    qDebug() << "Displayed raw spectrum at (" << x << "," << y << ")";
}

void MainWindow::displayBackgroundSpectrum()
{
    if (!m_background.isSelected) {
        qWarning() << "No background selected";
        return;
    }

    m_spectrumWidget->plotSpectrum(
        m_background.x, m_background.y,
        m_zarrManager->getWavelengths(), m_background.spectrum, "Background");

    qDebug() << "Displayed background spectrum";
}

void MainWindow::displayContrastSpectrum(int x, int y)
{
    if (!m_background.isSelected) {
        qWarning() << "No background selected";
        return;
    }

    auto result = m_zarrManager->getSpectrum(x, y);
    if (result.first.isEmpty()) {
        qWarning() << "Could not get spectrum at" << x << y;
        return;
    }

    QVector<double> wavelengths = result.first;
    QVector<float> signal = result.second;

    // Calculate contrast: (Signal/Background) - 1
    QVector<float> contrast;
    contrast.reserve(signal.size());
  
    for (int i = 0; i < signal.size(); ++i) {
        float bg = m_background.spectrum[i];

        if (std::abs(signal[i]) < 1e-10f && std::abs(bg) < 1e-10f) {
            contrast.append(0.0f);  // Both zero = no contrast
        } else if (std::abs(bg) < 1e-10f) {
            contrast.append(1.0f);  // Signal present, no BG = 100% increase
        } else {
            contrast.append((signal[i] / bg) - 1.0f);
        }
    }

    m_spectrumWidget->plotSpectrum(x, y, wavelengths, contrast, "Contrast");
    qDebug() << "Displayed contrast spectrum at (" << x << "," << y << ")";
}

void MainWindow::setupKeyboardShortcuts()
{
    QShortcut* rawShortcut = new QShortcut(QKeySequence("R"), this);
    connect(rawShortcut, &QShortcut::activated, [this]() {
        m_rawSpectrumRadio->setChecked(true);
    });

    QShortcut* bgShortcut = new QShortcut(QKeySequence("B"), this);
    connect(bgShortcut, &QShortcut::activated, [this]() {
        if (m_backgroundSpectrumRadio->isEnabled()) {
            m_backgroundSpectrumRadio->setChecked(true);
        } else {
            statusBar()->showMessage("Background not available - select a background first", 2000);
        }
    });

    QShortcut* contrastShortcut = new QShortcut(QKeySequence("C"), this);
    connect(contrastShortcut, &QShortcut::activated, [this]() {
        if (m_contrastSpectrumRadio->isEnabled()) {
            m_contrastSpectrumRadio->setChecked(true);
        } else {
            statusBar()->showMessage("Contrast not available - select a background first", 2000);
        }
    });

    QShortcut* selectBgShortcut = new QShortcut(QKeySequence("Ctrl+B"), this);
    connect(selectBgShortcut, &QShortcut::activated, this, &MainWindow::onSelectBackgroundClicked);
}

void MainWindow::onOpenFile()
{
    QString filePath = QFileDialog::getExistingDirectory(
        this,
        "Select Zarr Directory",
        QDir::homePath(),
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks
        );

    if (filePath.isEmpty()) {
        return;
    }

    loadZarrFile(filePath);
}

void MainWindow::onCloseFile()
{
    closeZarrFile();
}

void MainWindow::onAbout()
{
    QString aboutText = R"(
        <h2>Map_Spec v1.0.0</h2>
        <p>Hyperspectral data viewer and analysis tool for Zarr format.</p>

        <h3>Key Features:</h3>
        <ul>
            <li>Interactive heatmaps with background correction</li>
            <li>Spectrum analysis with wavelength filtering</li>
            <li>ROI selection and coordinate export</li>
            <li>Support for reflection, PL, and absorption spectroscopy</li>
            <li>Progressive loading for large datasets</li>
        </ul>

        <h3>Keyboard Shortcuts:</h3>
        <p><b>File:</b> Ctrl+O (Open), Ctrl+W (Close), Ctrl+Q (Quit)<br>
        <b>Spectrum:</b> R (Raw), B (Background), C (Contrast)<br>
        <b>Background:</b> Ctrl+B (Set)<br>
        <b>View:</b> Ctrl+T (Toggle spectrum), Esc (Cancel drawing)</p>

        <h3>Built With:</h3>
        <p>Qt 6 • C++17 • QCustomPlot • Blosc</p>

        <p><b>License:</b> GPL v3</p>
        <p><a href="https://github.com/AbdulRahman2257/Map_Spec">github.com/AbdulRahman2257/Map_Spec</a></p>
    )";

    QMessageBox::about(this, "About Map_Spec", aboutText);
}

void MainWindow::onViewModeChanged()
{
    if (m_viewModeBtn->isChecked()) {
        m_currentMode = "view";
        m_drawingToolsWidget->hide();

        m_heatmapWidget->setDrawingMode(false);

        m_lineToolBtn->setChecked(false);
        m_polygonToolBtn->setChecked(false);
        m_rectToolBtn->setChecked(false);

        statusBar()->showMessage("View Mode - Click pixels to view spectrum");
        qDebug() << "Entered VIEW mode";
    }
}

void MainWindow::onDrawingModeChanged()
{
    if (m_drawingModeBtn->isChecked()) {
        m_currentMode = "drawing";

        if (!m_zarrManager->isLoaded()) {
            QMessageBox::warning(
                this,
                "No Data Loaded",
                "Please load a zarr file before using drawing mode"
                );
            m_viewModeBtn->setChecked(true);
            return;
        }

        m_drawingToolsWidget->show();
        statusBar()->showMessage("Drawing Mode - Select a tool to draw ROI");
        qDebug() << "Entered DRAWING mode";

    }
}


void MainWindow::onPixelClicked(int x, int y)
{
    qDebug() << "Pixel clicked:" << x << "," << y;

    m_lastClicked.x = x;
    m_lastClicked.y = y;

    auto voltages = m_zarrManager->getVoltage(x, y);
    m_lastClicked.voltageX = voltages.first;
    m_lastClicked.voltageY = voltages.second;

    m_selectBackgroundBtn->setEnabled(true);

    switch (m_spectrumMode) {
    case SpectrumMode::Raw:
        displayRawSpectrum(x, y);
        break;

    case SpectrumMode::Background:
        displayBackgroundSpectrum();
        break;

    case SpectrumMode::Contrast:
        displayContrastSpectrum(x, y);
        break;
    }

    updateStatusBarInfo();
}

void MainWindow::onWavelengthRangeChanged(double minWl, double maxWl)
{
    qDebug() << "Wavelength range changed:" << minWl << "-" << maxWl << "nm";

    if (!m_zarrManager->isLoaded()) {
        return;
    }

    if (m_heatmapWorker && m_heatmapWorker->isRunning()) {
        m_heatmapWorker->cancel();
        m_heatmapWorker->wait();
        m_heatmapWorker->deleteLater();
        m_heatmapWorker = nullptr;
    }

    loadHeatmapAsyncFiltered(minWl, maxWl);
}

void MainWindow::loadHeatmapAsyncFiltered(double minWl, double maxWl)
{
    auto shape = m_zarrManager->getShape();
    auto metadata = m_zarrManager->getMetadata();

    int rows = shape[0];
    int cols = shape[1];
    double minVx = metadata["start_voltage_x"].toDouble();
    double maxVx = metadata["end_voltage_x"].toDouble();
    double minVy = metadata["start_voltage_y"].toDouble();
    double maxVy = metadata["end_voltage_y"].toDouble();

    m_heatmapWidget->startProgressiveLoad(rows, cols, minVx, maxVx, minVy, maxVy);

    m_heatmapWorker = m_zarrManager->createHeatmapWorker(minWl, maxWl, 10);

    if (!m_heatmapWorker) {
        return;
    }

    connect(m_heatmapWorker, &Map_Spec::core::HeatmapLoadWorker::chunkReady,
            m_heatmapWidget, &Map_Spec::ui::HeatmapWidget::updateProgressiveChunk);

    connect(m_heatmapWorker, &Map_Spec::core::HeatmapLoadWorker::finished,
            this, [this, minWl, maxWl](QVector<float> /*heatmap*/) {
                m_heatmapWidget->finalizeProgressiveLoad();
                statusBar()->showMessage(
                    QString("Heatmap updated: %1-%2 nm").arg(minWl, 0, 'f', 1).arg(maxWl, 0, 'f', 1)
                    );
                if (m_heatmapWorker) {
                    m_heatmapWorker->deleteLater();
                    m_heatmapWorker = nullptr;
                }
            });

    statusBar()->showMessage(QString("Updating heatmap: %1-%2 nm...").arg(minWl, 0, 'f', 1).arg(maxWl, 0, 'f', 1));
    m_heatmapWorker->start();
}


void MainWindow::loadZarrFile(const QString& path)
{
    statusBar()->showMessage(QString("Loading: %1...").arg(path));

    m_progressDialog = new QProgressDialog(
        "Loading zarr file...",
        "Cancel",
        0, 100,
        this
        );
    m_progressDialog->setWindowTitle("Loading");
    m_progressDialog->setWindowModality(Qt::WindowModality::WindowModal);
    m_progressDialog->setMinimumDuration(0);
    m_progressDialog->setValue(0);

    bool success = m_zarrManager->load(path);

    if (!success) {
        if (m_progressDialog) {
            m_progressDialog->close();
            delete m_progressDialog;
            m_progressDialog = nullptr;
        }

        QMessageBox::critical(
            this,
            "Error Loading File",
            QString("Failed to load zarr file:\n\n%1").arg(m_zarrManager->lastError())
            );
        statusBar()->showMessage("Failed to load file");
        return;
    }

    m_progressDialog->setLabelText("Calculating heatmap...");
    m_progressDialog->setValue(0);

    loadHeatmapAsync();
}

void MainWindow::loadHeatmapAsync()
{
    if (!m_zarrManager || !m_zarrManager->isLoaded()) {
        return;
    }

    auto wavelengths = m_zarrManager->getWavelengths();
    if (wavelengths.isEmpty()) {
        if (m_progressDialog) {
            m_progressDialog->close();
            delete m_progressDialog;
            m_progressDialog = nullptr;
        }
        return;
    }

    double minWl = *std::min_element(wavelengths.begin(), wavelengths.end());
    double maxWl = *std::max_element(wavelengths.begin(), wavelengths.end());

    auto shape = m_zarrManager->getShape();
    auto metadata = m_zarrManager->getMetadata();

    int rows = shape[0];
    int cols = shape[1];
    double minVx = metadata["start_voltage_x"].toDouble();
    double maxVx = metadata["end_voltage_x"].toDouble();
    double minVy = metadata["start_voltage_y"].toDouble();
    double maxVy = metadata["end_voltage_y"].toDouble();

    m_heatmapWidget->setZarrManager(m_zarrManager);
    m_heatmapWidget->startProgressiveLoad(rows, cols, minVx, maxVx, minVy, maxVy);

    int chunkSize = 10;
    m_heatmapWorker = m_zarrManager->createHeatmapWorker(minWl, maxWl, chunkSize);

    if (!m_heatmapWorker) {
        if (m_progressDialog) {
            m_progressDialog->close();
            delete m_progressDialog;
            m_progressDialog = nullptr;
        }
        QMessageBox::warning(this, "Error", "Failed to create heatmap worker");
        return;
    }

    connect(m_heatmapWorker, &Map_Spec::core::HeatmapLoadWorker::progress,
            this, &MainWindow::onHeatmapProgress);

    connect(m_heatmapWorker, &Map_Spec::core::HeatmapLoadWorker::chunkReady,
            m_heatmapWidget, &Map_Spec::ui::HeatmapWidget::updateProgressiveChunk);

    connect(m_heatmapWorker, &Map_Spec::core::HeatmapLoadWorker::finished,
            this, &MainWindow::onHeatmapFinished);

    connect(m_heatmapWorker, &Map_Spec::core::HeatmapLoadWorker::error,
            this, &MainWindow::onHeatmapError);

    if (m_progressDialog) {
        connect(m_progressDialog, &QProgressDialog::canceled,
                this, &MainWindow::onLoadCancelled);
    }

    qDebug() << "Starting async heatmap load...";
    m_heatmapWorker->start();
}

void MainWindow::onHeatmapProgress(int percent)
{
    if (m_progressDialog) {
        m_progressDialog->setValue(percent);
    }
    statusBar()->showMessage(QString("Loading heatmap... %1%").arg(percent));
}

void MainWindow::onHeatmapFinished(QVector<float> /*finalHeatmap*/)
{
    qDebug() << "onHeatmapFinished START";

    if (m_progressDialog) {
        disconnect(m_progressDialog, &QProgressDialog::canceled,
                   this, &MainWindow::onLoadCancelled);
        m_progressDialog->close();
        m_progressDialog->deleteLater();
        m_progressDialog = nullptr;
    }

    if (m_heatmapWorker) {
        m_heatmapWorker->blockSignals(true);
        disconnect(m_heatmapWorker, nullptr, this, nullptr);
        disconnect(m_heatmapWorker, nullptr, m_heatmapWidget, nullptr);
    }

    m_heatmapWidget->finalizeProgressiveLoad();

    auto gridInfo = m_zarrManager->getGridInfo();
    auto shape = m_zarrManager->getShape();
    auto wavelengths = m_zarrManager->getWavelengths();
    m_heatmapWidget->updateMetadataDisplay(gridInfo, shape, wavelengths);

    showLoadSuccessDialog();
    statusBar()->showMessage("Ready");

    if (m_heatmapWorker) {
        m_heatmapWorker->deleteLater();
        m_heatmapWorker = nullptr;
    }

    qDebug() << "onHeatmapFinished END";
}

void MainWindow::showLoadSuccessDialog()
{
    auto shape = m_zarrManager->getShape();
    auto wavelengths = m_zarrManager->getWavelengths();
    auto gridInfo = m_zarrManager->getGridInfo();

    QString infoMsg = QString(
                          "Zarr File Loaded Successfully!\n\n"
                          "Measurement: %1\n"
                          "Shape: %2 × %3 × %4\n"
                          "Wavelengths: %5 - %6 nm\n\n"
                          "Voltage X: %7 to %8 V (step %9)\n"
                          "Voltage Y: %10 to %11 V (step %12)\n\n"
                          "Click on the heatmap to view spectra"
                          ).arg(gridInfo.measurementName)
                          .arg(shape[0]).arg(shape[1]).arg(shape[2])
                          .arg(wavelengths.first(), 0, 'f', 1)
                          .arg(wavelengths.last(), 0, 'f', 1)
                          .arg(gridInfo.startVoltageX, 0, 'f', 1)
                          .arg(gridInfo.endVoltageX, 0, 'f', 1)
                          .arg(gridInfo.stepX, 0, 'f', 3)
                          .arg(gridInfo.startVoltageY, 0, 'f', 1)
                          .arg(gridInfo.endVoltageY, 0, 'f', 1)
                          .arg(gridInfo.stepY, 0, 'f', 3);

    QMessageBox::information(this, "File Loaded", infoMsg);
}

void MainWindow::onHeatmapError(QString errorMsg)
{
    qWarning() << "Heatmap error:" << errorMsg;

    if (m_progressDialog) {
        disconnect(m_progressDialog, &QProgressDialog::canceled,
                   this, &MainWindow::onLoadCancelled);
        m_progressDialog->close();
        m_progressDialog->deleteLater();
        m_progressDialog = nullptr;
    }

    QMessageBox::critical(this, "Heatmap Error",
                          QString("Error loading heatmap:\n\n%1").arg(errorMsg));

    statusBar()->showMessage("Error loading heatmap");

    if (m_heatmapWorker) {
        m_heatmapWorker->blockSignals(true);
        disconnect(m_heatmapWorker, nullptr, nullptr, nullptr);
        m_heatmapWorker->deleteLater();
        m_heatmapWorker = nullptr;
    }
}

void MainWindow::onLoadCancelled()
{
    qDebug() << "Loading cancelled by user";

    if (m_heatmapWorker) {
        disconnect(m_heatmapWorker, nullptr, this, nullptr);
        disconnect(m_heatmapWorker, nullptr, m_heatmapWidget, nullptr);

        m_heatmapWorker->cancel();

        if (!m_heatmapWorker->wait(2000)) {
            qWarning() << "Worker didn't stop, forcing termination";
            m_heatmapWorker->terminate();
            m_heatmapWorker->wait();
        }

        m_heatmapWorker->deleteLater();
        m_heatmapWorker = nullptr;
    }

    if (m_backgroundWorker) {
        disconnect(m_backgroundWorker, nullptr, this, nullptr);

        m_backgroundWorker->cancel();

        if (!m_backgroundWorker->wait(2000)) {
            m_backgroundWorker->terminate();
            m_backgroundWorker->wait();
        }

        m_backgroundWorker->deleteLater();
        m_backgroundWorker = nullptr;
    }

    if (m_progressDialog) {
        m_progressDialog->close();
        m_progressDialog->deleteLater();
        m_progressDialog = nullptr;
    }

    m_heatmapWidget->cancelProgressiveLoad();

    statusBar()->showMessage("Loading cancelled");
}

void MainWindow::closeZarrFile()
{
    if (m_zarrManager->isLoaded()) {
        m_zarrManager->close();

        m_heatmapWidget->clearHeatmap();
        m_spectrumWidget->clearPlot();

        statusBar()->showMessage("File closed");
        qDebug() << "Zarr file closed";
    } else {
        statusBar()->showMessage("No file to close");
    }
}