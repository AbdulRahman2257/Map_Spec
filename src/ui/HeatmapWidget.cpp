#include "Map_Spec/ui/HeatmapWidget.h"
#include "Map_Spec/ui/VoltageLineEdit.h"
#include "Map_Spec/core/ZarrManager.h"
#include "qcustomplot.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QCheckBox>
#include <QComboBox>
#include <QTextEdit>
#include <QMouseEvent>
#include <QDebug>
#include <QFile>
#include <QTextStream>
#include <QMessageBox>

namespace Map_Spec {
namespace ui {

HeatmapWidget::HeatmapWidget(QWidget* parent)
    : QWidget(parent)
    , m_crosshairCheck(nullptr)
    , m_snapCheck(nullptr)
    , m_colorCombo(nullptr)
    , m_styleCombo(nullptr)
    , m_colorSchemeCombo(nullptr)
    , m_resetBtn(nullptr)
    , m_coordLabel(nullptr)
    , m_valueLabel(nullptr)
    , m_voltageXLineEdit(nullptr)
    , m_voltageYLineEdit(nullptr)
    , m_setVoltageBtn(nullptr)
    , m_customPlot(nullptr)
    , m_colorMap(nullptr)
    , m_colorScale(nullptr)
    , m_vLine(nullptr)
    , m_hLine(nullptr)
    , m_metadataText(nullptr)
    , m_zarrManager(nullptr)
    , m_dataRows(0)
    , m_dataCols(0)
    , m_isProgressiveLoading(false)
    , m_progressiveTotalRows(0)
    , m_progressiveTotalCols(0)
    , m_progressiveMinVx(0.0)
    , m_progressiveMaxVx(0.0)
    , m_progressiveMinVy(0.0)
    , m_progressiveMaxVy(0.0)
    , m_selectionRect(nullptr)
    , m_backgroundRect(nullptr)

{
    setupUi();
}
HeatmapWidget::~HeatmapWidget()
{

}
bool HeatmapWidget::eventFilter(QObject* obj, QEvent* event)
{
    if (obj == m_customPlot && event->type() == QEvent::MouseButtonDblClick) {
        QMouseEvent* mouseEvent = static_cast<QMouseEvent*>(event);
        if (m_isDrawingMode && m_currentTool == "polygon" && m_isDrawingActive) {
            handleDrawingDoubleClick(mouseEvent);
            return true;
        }
    }

    return QWidget::eventFilter(obj, event);
}
void HeatmapWidget::setupUi()
{
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(5, 5, 5, 5);

    // Create control panel widget and add controls to it
    QWidget* controlWidget = new QWidget();
    QHBoxLayout* controlLayout = new QHBoxLayout(controlWidget);
    controlLayout->setContentsMargins(0, 0, 0, 0);

    createControlPanel(controlLayout);

    // Add control panel to main layout
    mainLayout->addWidget(controlWidget);

    // Create and add plot area
    createPlotArea();
    mainLayout->addWidget(m_customPlot, 1);  // Stretch factor 1 for plot

    // Create coordinate panel
    QWidget* coordPanel = createCoordinatePanel();
    mainLayout->addWidget(coordPanel);

    // Create voltage panel
    QWidget* voltagePanel = createVoltagePanel();
    mainLayout->addWidget(voltagePanel);

    // Create and add metadata panel
    createMetadataPanel();
    mainLayout->addWidget(m_metadataText);
}

void HeatmapWidget::createControlPanel(QHBoxLayout* controlLayout)
{
    // Crosshair controls
    m_crosshairCheck = new QCheckBox("Crosshair");
    m_crosshairCheck->setChecked(true);
    connect(m_crosshairCheck, &QCheckBox::toggled,
            this, &HeatmapWidget::handleCrosshairToggled);

    // Color controls
    m_colorCombo = new QComboBox();
    m_colorCombo->addItems({"Red", "Green", "Blue", "White"});
    connect(m_colorCombo, &QComboBox::currentTextChanged,
            this, &HeatmapWidget::handleColorChanged);

    m_styleCombo = new QComboBox();
    m_styleCombo->addItems({"Solid", "Dashed", "Dotted"});

    // Color scheme
    m_colorSchemeCombo = new QComboBox();
    m_colorSchemeCombo->addItems({"Viridis", "Hot", "Cool", "Grayscale"});
    connect(m_colorSchemeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &HeatmapWidget::handleColorSchemeChanged);

    // Reset button
    m_resetBtn = new QPushButton("Reset View");
    connect(m_resetBtn, &QPushButton::clicked,
            this, &HeatmapWidget::handleResetView);



    // Add all widgets to the layout
    controlLayout->addWidget(m_crosshairCheck);

    controlLayout->addWidget(new QLabel("Color:"));
    controlLayout->addWidget(m_colorCombo);
    controlLayout->addWidget(new QLabel("Style:"));
    controlLayout->addWidget(m_styleCombo);
    controlLayout->addWidget(new QLabel("Scheme:"));
    controlLayout->addWidget(m_colorSchemeCombo);
    controlLayout->addWidget(m_resetBtn);

    controlLayout->addStretch();
}

void HeatmapWidget::createPlotArea()
{
    m_customPlot = new QCustomPlot(this);
    m_customPlot->setInteractions(QCP::iRangeDrag | QCP::iRangeZoom);
    m_customPlot->installEventFilter(this);
    // Create color map
    m_colorMap = new QCPColorMap(m_customPlot->xAxis, m_customPlot->yAxis);

    // Create color scale
    m_colorScale = new QCPColorScale(m_customPlot);
    m_customPlot->plotLayout()->addElement(0, 1, m_colorScale);
    m_customPlot->setBackground(QBrush(QColor("#000000")));

    m_colorScale->setType(QCPAxis::atRight);
    m_colorMap->setColorScale(m_colorScale);

    QList<QCPAxis*> axes = {m_customPlot->xAxis, m_customPlot->yAxis,
                             m_customPlot->xAxis2, m_customPlot->yAxis2};
    for (QCPAxis* axis : axes) {
        axis->setBasePen(QPen(Qt::white, 1));
        axis->setTickPen(QPen(Qt::white, 1));
        axis->setSubTickPen(QPen(Qt::white, 1));
        axis->setTickLabelColor(Qt::white);
        axis->setLabelColor(Qt::white);
    }


    m_colorScale->axis()->setBasePen(QPen(Qt::white, 1));
    m_colorScale->axis()->setTickPen(QPen(Qt::white, 1));
    m_colorScale->axis()->setSubTickPen(QPen(Qt::white, 1));
    m_colorScale->axis()->setTickLabelColor(Qt::white);
    m_colorScale->axis()->setLabelColor(Qt::white);

    m_colorScale->axis()->setLabel("Intensity [counts]");

    m_customPlot->installEventFilter(this);

    setupColorMap();

    // crosshair lines
    m_vLine = new QCPItemLine(m_customPlot);
    m_hLine = new QCPItemLine(m_customPlot);

    m_vLine->setLayer("overlay");
    m_hLine->setLayer("overlay");

    // Initialize crosshair positions to center
    m_vLine->start->setCoords(0, 0);
    m_vLine->end->setCoords(0, 1);
    m_hLine->start->setCoords(0, 0);
    m_hLine->end->setCoords(1, 0);

    // Set crosshair appearance
    QPen crosshairPen(Qt::white, 1, Qt::SolidLine);
    m_vLine->setPen(crosshairPen);
    m_hLine->setPen(crosshairPen);

    // Hide by default (will show if checkbox is checked)
    m_vLine->setVisible(true);
    m_hLine->setVisible(true);

    m_selectionRect = new QCPItemRect(m_customPlot);
    m_selectionRect->setLayer("overlay");

    QPen selectionPen(QColor(88, 166, 255), 3, Qt::SolidLine);  // Blue, 3px thick
    m_selectionRect->setPen(selectionPen);
    m_selectionRect->setBrush(Qt::NoBrush);  // No fill, just border

    // Hide initially (will show on first click)
    m_selectionRect->setVisible(false);
    // Connect mouse events
    connect(m_customPlot, &QCustomPlot::mouseMove,
            this, &HeatmapWidget::handleMouseMove);
    connect(m_customPlot, &QCustomPlot::mousePress,
            this, &HeatmapWidget::handleMousePress);
    connect(m_customPlot->xAxis, SIGNAL(rangeChanged(QCPRange)),
            this, SLOT(onXAxisRangeChanged(QCPRange)));
}


void HeatmapWidget::createMetadataPanel()
{
    m_metadataText = new QTextEdit();
    m_metadataText->setReadOnly(true);
    m_metadataText->setMaximumHeight(100);
    m_metadataText->setText("No data loaded");
}


void HeatmapWidget::updateMetadataDisplay(const Map_Spec::core::GridInfo& gridInfo,
                                          const QVector<qint64>& shape,
                                          const QVector<double>& wavelengths)
{
    if (!m_metadataText) {
        return;
    }

    // Calculate min/max wavelengths
    double minWl = wavelengths.isEmpty() ? 0.0 : *std::min_element(wavelengths.begin(), wavelengths.end());
    double maxWl = wavelengths.isEmpty() ? 0.0 : *std::max_element(wavelengths.begin(), wavelengths.end());

    // Truncate path if too long (show last 50 characters)
    QString displayPath = gridInfo.zarrPath;
    if (displayPath.length() > 50) {
        displayPath = "..." + displayPath.right(47);
    }

    QString html = QString(R"(
        <style>
            body {
                font-family: 'Consolas', 'Monaco', monospace;
                font-size: 9pt;
                line-height: 1.4;
            }
        </style>

        <span style="color: #88C0D0; font-weight: bold; font-size: 11pt;">Zarr File Metadata</span><br><br>

        <span style="color: #EBCB8B;">Measurement:</span> <span style="color: #A3BE8C;">%1</span><br>
        <span style="color: #EBCB8B;">Shape:</span> <span style="color: #A3BE8C;">(%2, %3, %4)</span><br>
        <span style="color: #D8DEE9; margin-left: 20px;">  - Spatial: <span style="color: #A3BE8C;">%5 × %6</span></span><br>
        <span style="color: #D8DEE9; margin-left: 20px;">  - Spectral: <span style="color: #A3BE8C;">%7 wavelengths</span></span><br><br>

        <span style="color: #EBCB8B;">Wavelength Range:</span> <span style="color: #88C0D0; font-weight: bold;">%8 - %9</span> <span style="color: #D8DEE9;">nm</span><br><br>

        <span style="color: #EBCB8B; font-weight: bold;">Voltage Ranges:</span><br>
        <span style="color: #D8DEE9; margin-left: 20px;">  - X: <span style="color: #88C0D0;">%10</span> to <span style="color: #88C0D0;">%11</span> V</span><br>
        <span style="color: #D8DEE9; margin-left: 20px;">  - Y: <span style="color: #88C0D0;">%12</span> to <span style="color: #88C0D0;">%13</span> V</span><br><br>

        <span style="color: #EBCB8B; font-weight: bold;">Step Sizes:</span><br>
        <span style="color: #D8DEE9; margin-left: 20px;">  - X: <span style="color: #A3BE8C;">%14</span> V</span><br>
        <span style="color: #D8DEE9; margin-left: 20px;">  - Y: <span style="color: #A3BE8C;">%15</span> V</span><br><br>

        <span style="color: #EBCB8B;">File:</span><br>
        <span style="color: #81A1C1; font-style: italic;">%16</span>
    )")
                       .arg(gridInfo.measurementName.isEmpty() ? "Unknown" : gridInfo.measurementName)
                       .arg(shape[0]).arg(shape[1]).arg(shape[2])
                       .arg(shape[0]).arg(shape[1])
                       .arg(shape[2])
                       .arg(minWl, 0, 'f', 2).arg(maxWl, 0, 'f', 2)
                       .arg(gridInfo.startVoltageX, 0, 'f', 3).arg(gridInfo.endVoltageX, 0, 'f', 3)
                       .arg(gridInfo.startVoltageY, 0, 'f', 3).arg(gridInfo.endVoltageY, 0, 'f', 3)
                       .arg(gridInfo.stepX, 0, 'f', 3)
                       .arg(gridInfo.stepY, 0, 'f', 3)
                       .arg(gridInfo.zarrPath);

    m_metadataText->setHtml(html);

    qDebug() << "Metadata display updated";
}

QWidget* HeatmapWidget::createCoordinatePanel()
{
    QWidget* panel = new QWidget();
    QHBoxLayout* layout = new QHBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);

    // Coordinate display
    m_coordLabel = new QLabel("Position: -");
    m_coordLabel->setStyleSheet(
        "color: #A3BE8C;"
        "font-weight: bold;"
        "letter-spacing: 1px;"
        );
    m_valueLabel = new QLabel("Value: -");
    m_valueLabel->setStyleSheet(
        "color: #A3BE8C;"
        "font-weight: bold;"
        "letter-spacing: 1px;"
        );

    layout->addWidget(new QLabel("Coords:"));
    layout->addWidget(m_coordLabel);
    layout->addWidget(new QLabel("|"));
    layout->addWidget(m_valueLabel);
    layout->addStretch();

    return panel;
}

QWidget* HeatmapWidget::createVoltagePanel()
{
    QWidget* panel = new QWidget();
    QHBoxLayout* layout = new QHBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);

    // Create voltage controls
    m_voltageXLineEdit = new VoltageLineEdit();
    m_voltageYLineEdit = new VoltageLineEdit();
    m_setVoltageBtn = new QToolButton();
    m_setVoltageBtn->setText("Set Voltage");
    connect(m_setVoltageBtn, &QToolButton::clicked,
            this, &HeatmapWidget::handleSetVoltageClicked);
    // old code
    // redundant now but keeping for reference
    // Background selection button
    //m_selectBackgroundBtn = new QToolButton();
    //m_selectBackgroundBtn->setText("Select Background");
    //connect(m_selectBackgroundBtn, &QToolButton::clicked,
    //        this, &HeatmapWidget::handleSelectBackgroundClicked);

    //m_selectedBackgroundLabel = new QLabel("No background");

    layout->addWidget(new QLabel("Voltage X:"));
    layout->addWidget(m_voltageXLineEdit);
    layout->addWidget(new QLabel("Y:"));
    layout->addWidget(m_voltageYLineEdit);
    layout->addWidget(m_setVoltageBtn);
    // redundant now but keeping for reference
    //layout->addWidget(new QLabel("BG:"));
    //layout->addWidget(m_selectedBackgroundLabel);
    //layout->addWidget(m_selectBackgroundBtn);
    layout->addStretch();

    return panel;
}

void HeatmapWidget::setupColorMap()
{
    // Default colormap
    QCPColorGradient gradient;
    gradient.loadPreset(QCPColorGradient::gpJet);
    m_colorMap->setGradient(gradient);
    m_colorMap->setInterpolate(false);
    m_colorMap->setTightBoundary(true);
}

void HeatmapWidget::setZarrManager(Map_Spec::core::ZarrManager* manager)
{
    m_zarrManager = manager;
}

void HeatmapWidget::setBackgroundPixel(int x, int y)
{
    if (!m_backgroundRect) {
        m_backgroundRect = new QCPItemRect(m_customPlot);
        m_backgroundRect->setLayer("overlay");
        QPen bgPen(QColor(191, 97, 106), 3, Qt::SolidLine);  // Red
        m_backgroundRect->setPen(bgPen);
        m_backgroundRect->setBrush(Qt::NoBrush);
    }

    double left = x - 0.5;
    double right = x + 0.5;
    double bottom = y - 0.5;
    double top = y + 0.5;

    m_backgroundRect->topLeft->setCoords(left, top);
    m_backgroundRect->bottomRight->setCoords(right, bottom);
    m_backgroundRect->setVisible(true);

    m_customPlot->replot();

    qDebug() << "Background pixel indicator at (" << x << "," << y << ")";
}

void HeatmapWidget::loadHeatmap(double minWl, double maxWl)
{
    if (!m_zarrManager || !m_zarrManager->isLoaded()) {
        qWarning() << "Cannot load heatmap: ZarrManager not ready";
        return;
    }

    qDebug() << "HeatmapWidget::loadHeatmap" << minWl << "-" << maxWl;
}

void HeatmapWidget::clearHeatmap()
{
    if (m_colorMap) {
        m_colorMap->data()->clear();
        m_customPlot->replot();
    }
    m_currentHeatmapData.clear();
    m_dataRows = 0;
    m_dataCols = 0;
}

void HeatmapWidget::setDrawingMode(bool enabled, const QString& tool)
{
    qDebug() << "=== SET DRAWING MODE ===" << enabled << tool;

    m_isDrawingMode = enabled;
    m_currentTool = tool.toLower();

    if (!enabled) {
        // Exit drawing mode - cancel any active drawing
        cancelCurrentShape();
        m_currentTool.clear();
    }

    // Update cursor
    if (m_isDrawingMode) {
        m_customPlot->setCursor(Qt::CrossCursor);
    } else {
        m_customPlot->setCursor(Qt::ArrowCursor);
    }

    qDebug() << "Drawing mode:" << (m_isDrawingMode ? "ENABLED" : "DISABLED");
    qDebug() << "Tool:" << m_currentTool;
}


void HeatmapWidget::startProgressiveLoad(int totalRows, int totalCols,
                                         double minVx, double maxVx,
                                         double minVy, double maxVy)
{
    qDebug() << "=== START PROGRESSIVE LOAD ===";
    qDebug() << "Grid size:" << totalRows << "×" << totalCols;
    qDebug() << "Voltage ranges: X [" << minVx << "to" << maxVx
             << "], Y [" << minVy << "to" << maxVy << "]";

    m_isProgressiveLoading = true;
    m_progressiveTotalRows = totalRows;
    m_progressiveTotalCols = totalCols;
    m_progressiveMinVx = minVx;
    m_progressiveMaxVx = maxVx;
    m_progressiveMinVy = minVy;
    m_progressiveMaxVy = maxVy;

    // Initialize empty heatmap data
    m_currentHeatmapData.resize(totalRows * totalCols);
    m_currentHeatmapData.fill(0.0f);

    m_dataRows = totalRows;
    m_dataCols = totalCols;

    // Setup color map dimensions
    m_colorMap->data()->setSize(totalCols, totalRows);

    qDebug() << "Color map size set to:" << totalCols << "×" << totalRows;

    // Set color map data range to actual pixel coordinates
    m_colorMap->data()->setRange(
        QCPRange(0, totalCols - 1),
        QCPRange(0, totalRows - 1)
        );

    // Initialize with zeros
    for (int y = 0; y < totalRows; ++y) {
        for (int x = 0; x < totalCols; ++x) {
            m_colorMap->data()->setCell(x, y, 0.0);
        }
    }

    // Calculate axis ranges to show ALL pixels including their full extent
    double xMin = -0.5;
    double xMax = (totalCols - 1) + 0.5;
    double yMin = -0.5;
    double yMax = (totalRows - 1) + 0.5;

    qDebug() << "Calculated pixel extents: X [" << xMin << "to" << xMax
             << "], Y [" << yMin << "to" << yMax << "]";

    // Set axis ranges FIRST
    m_customPlot->xAxis->setRange(xMin, xMax);
    m_customPlot->yAxis->setRange(yMin, yMax);



    //m_customPlot->axisRect()->setRatio(ratio);
    // Lock aspect ratio
    // keep square pixels
    m_customPlot->yAxis->setScaleRatio(m_customPlot->xAxis, 1.0);

    qDebug() << "Aspect ratio locked to 1:1";

    // Setup voltage axis labels
    setupVoltageAxisLabels();

    qDebug() << "Voltage labels configured";

    // Replot
    m_customPlot->replot();

    QCPRange actualXRange = m_customPlot->xAxis->range();
    QCPRange actualYRange = m_customPlot->yAxis->range();

    qDebug() << "ACTUAL axis ranges after replot:";
    qDebug() << "  X: [" << actualXRange.lower << "to" << actualXRange.upper << "]";
    qDebug() << "  Y: [" << actualYRange.lower << "to" << actualYRange.upper << "]";
    qDebug() << "=== END START PROGRESSIVE LOAD ===";
}


void HeatmapWidget::cancelProgressiveLoad()
{
    qDebug() << "Progressive load cancelled";

    // Reset state
    m_progressiveTotalRows = 0;
    m_progressiveTotalCols = 0;
    m_currentHeatmapData.clear();

    if (m_customPlot && m_colorMap) {
        m_customPlot->replot(QCustomPlot::rpQueuedReplot);
    }
}

void HeatmapWidget::updateProgressiveChunk(const QVector<float>& chunkData,
                                          int startRow, int rowCount)
{
    if (!m_isProgressiveLoading) {
        qWarning() << "updateProgressiveChunk called but not in progressive mode";
        return;
    }

    qDebug() << "Updating chunk: rows" << startRow << "to" << (startRow + rowCount - 1);

    // Update the color map with this chunk
    for (int localRow = 0; localRow < rowCount; ++localRow) {
        int globalRow = startRow + localRow;

        for (int col = 0; col < m_progressiveTotalCols; ++col) {
            int localIdx = localRow * m_progressiveTotalCols + col;
            int globalIdx = globalRow * m_progressiveTotalCols + col;

            if (localIdx < chunkData.size() && globalIdx < m_currentHeatmapData.size()) {
                float value = chunkData[localIdx];
                m_currentHeatmapData[globalIdx] = value;
                m_colorMap->data()->setCell(col, globalRow, value);
            }
        }
    }

    // Update color scale range dynamically
    m_colorMap->rescaleDataRange(true);
    m_customPlot->replot();
}

void HeatmapWidget::finalizeProgressiveLoad()
{
    qDebug() << "=== FINALIZE PROGRESSIVE LOAD ===";

    m_isProgressiveLoading = false;

    // Final rescale of DATA range (colors only)
    m_colorMap->rescaleDataRange(true);

    qDebug() << "Data range rescaled";

    // Set axis ranges
    double xMin = -0.5;
    double xMax = (m_progressiveTotalCols - 1) + 0.5;
    double yMin = -0.5;
    double yMax = (m_progressiveTotalRows - 1) + 0.5;

    qDebug() << "Setting final axis ranges: X [" << xMin << "to" << xMax
             << "], Y [" << yMin << "to" << yMax << "]";

    m_customPlot->xAxis->setRange(xMin, xMax);
    m_customPlot->yAxis->setRange(yMin, yMax);

    // Re-lock aspect ratio
    m_customPlot->yAxis->setScaleRatio(m_customPlot->xAxis, 1.0);

    qDebug() << "Aspect ratio re-locked";

    m_customPlot->replot();

    // Verify actual ranges
    QCPRange actualXRange = m_customPlot->xAxis->range();
    QCPRange actualYRange = m_customPlot->yAxis->range();

    qDebug() << "ACTUAL final axis ranges:";
    qDebug() << "  X: [" << actualXRange.lower << "to" << actualXRange.upper << "]";
    qDebug() << "  Y: [" << actualYRange.lower << "to" << actualYRange.upper << "]";
    qDebug() << "=== END FINALIZE ===";
}

void HeatmapWidget::setupVoltageAxisLabels()
{
    if (m_progressiveTotalCols == 0 || m_progressiveTotalRows == 0) {
        return;
    }

    QSharedPointer<QCPAxisTickerText> xTicker(new QCPAxisTickerText);
    QSharedPointer<QCPAxisTickerText> yTicker(new QCPAxisTickerText);

    int xTickCount = qMin(10, m_progressiveTotalCols);  // Max 10 ticks
    for (int i = 0; i < xTickCount; ++i) {
        double pixelPos = i * (m_progressiveTotalCols - 1) / (double)(xTickCount - 1);
        double voltage = m_progressiveMinVx +
                         (pixelPos / (m_progressiveTotalCols - 1)) *
                             (m_progressiveMaxVx - m_progressiveMinVx);
        xTicker->addTick(pixelPos, QString::number(voltage, 'f', 2));
    }

    int yTickCount = qMin(10, m_progressiveTotalRows);  // Max 10 ticks
    for (int i = 0; i < yTickCount; ++i) {
        double pixelPos = i * (m_progressiveTotalRows - 1) / (double)(yTickCount - 1);
        double voltage = m_progressiveMinVy +
                         (pixelPos / (m_progressiveTotalRows - 1)) *
                             (m_progressiveMaxVy - m_progressiveMinVy);
        yTicker->addTick(pixelPos, QString::number(voltage, 'f', 2));
    }

    m_customPlot->xAxis->setTicker(xTicker);
    m_customPlot->yAxis->setTicker(yTicker);

    qDebug() << "Voltage labels: X [" << m_progressiveMinVx << "to" << m_progressiveMaxVx << "]";
    qDebug() << "Voltage labels: Y [" << m_progressiveMinVy << "to" << m_progressiveMaxVy << "]";
}

void HeatmapWidget::renderHeatmap(const QVector<float>& data, int rows, int cols)
{
    m_currentHeatmapData = data;
    m_dataRows = rows;
    m_dataCols = cols;

    // Fill color map
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < cols; ++x) {
            int idx = y * cols + x;
            if (idx < data.size()) {
                m_colorMap->data()->setCell(x, y, data[idx]);
            }
        }
    }

    m_colorMap->rescaleDataRange(true);
    m_customPlot->rescaleAxes();
    m_customPlot->replot();
}


void HeatmapWidget::setColormapMode(bool useContrast)
{
    m_isContrastMode = useContrast;

    if (useContrast) {
        setupDivergingColormap();
    } else {
        setupViridisColormap();
    }

    m_customPlot->replot();

    qDebug() << "Colormap mode:" << (useContrast ? "CONTRAST (diverging)" : "RAW (viridis)");
}

void HeatmapWidget::setupViridisColormap()
{
    QCPColorGradient gradient;
    gradient.loadPreset(QCPColorGradient::gpJet);
    m_colorMap->setGradient(gradient);
    m_colorMap->rescaleDataRange(true);
}

void HeatmapWidget::setupDivergingColormap()
{
    QCPColorGradient diverging;
    diverging.clearColorStops();

    // Blue -> White -> Red (for negative -> zero -> positive contrast)
    diverging.setColorStopAt(0.0,  QColor(59, 76, 192));    // Dark blue
    diverging.setColorStopAt(0.25, QColor(144, 178, 254));  // Light blue
    diverging.setColorStopAt(0.5,  QColor(255, 255, 255));  // White (zero)
    diverging.setColorStopAt(0.75, QColor(254, 144, 144));  // Light red
    diverging.setColorStopAt(1.0,  QColor(192, 59, 59));    // Dark red

    m_colorMap->setGradient(diverging);

    m_colorMap->rescaleDataRange(true);

    QCPRange dataRange = m_colorMap->dataRange();
    double maxAbs = qMax(qAbs(dataRange.lower), qAbs(dataRange.upper));
    m_colorMap->setDataRange(QCPRange(-maxAbs, maxAbs));

    qDebug() << "Diverging colormap set with symmetric range: ±" << maxAbs;
}

void HeatmapWidget::updateCrosshairPosition(double x, double y)
{
    if (!m_vLine || !m_hLine || !m_customPlot) {
        qWarning() << "updateCrosshairPosition: null pointer detected";
        return;
    }

    if (!m_customPlot->xAxis || !m_customPlot->yAxis) {
        qWarning() << "updateCrosshairPosition: axes not initialized";
        return;
    }

    // Update vertical line
    m_vLine->start->setCoords(x, m_customPlot->yAxis->range().lower);
    m_vLine->end->setCoords(x, m_customPlot->yAxis->range().upper);

    // Update horizontal line
    m_hLine->start->setCoords(m_customPlot->xAxis->range().lower, y);
    m_hLine->end->setCoords(m_customPlot->xAxis->range().upper, y);

    m_customPlot->replot();
}

void HeatmapWidget::updateCrosshairVisibility()
{
    bool visible = m_crosshairCheck->isChecked();
    m_vLine->setVisible(visible);
    m_hLine->setVisible(visible);
    m_customPlot->replot();
}

QColor HeatmapWidget::getCrosshairColor() const
{
    QString color = m_colorCombo->currentText();
    if (color == "Red") return Qt::red;
    if (color == "Green") return Qt::green;
    if (color == "Blue") return Qt::blue;
    return Qt::white;
}

Qt::PenStyle HeatmapWidget::getCrosshairStyle() const
{
    QString style = m_styleCombo->currentText();
    if (style == "Dashed") return Qt::DashLine;
    if (style == "Dotted") return Qt::DotLine;
    return Qt::SolidLine;
}

void HeatmapWidget::updateVoltageDisplays(int cellX, int cellY)
{
    // Check if we have progressive load data
    if (m_progressiveTotalCols == 0 || m_progressiveTotalRows == 0) {
        return;  // No data loaded yet
    }

    // Convert cell indices to voltage values
    // cellX maps to voltage X range
    double voltageX = m_progressiveMinVx +
                      (cellX / (double)(m_progressiveTotalCols - 1)) *
                          (m_progressiveMaxVx - m_progressiveMinVx);

    // cellY maps to voltage Y range
    double voltageY = m_progressiveMinVy +
                      (cellY / (double)(m_progressiveTotalRows - 1)) *
                          (m_progressiveMaxVy - m_progressiveMinVy);

    // Update the voltage line edits
    if (m_voltageXLineEdit && m_voltageYLineEdit) {
        m_voltageXLineEdit->setText(QString::number(voltageX, 'f', 3));
        m_voltageYLineEdit->setText(QString::number(voltageY, 'f', 3));
    }

    qDebug() << "Updated voltages: X =" << voltageX << "V, Y =" << voltageY << "V";
}

void HeatmapWidget::updateSelectionRectangle(int cellX, int cellY)
{
    if (!m_selectionRect) {
        qWarning() << "Selection rectangle not initialized";
        return;
    }

    // Calculate pixel boundaries
    // Pixel at (cellX, cellY) extends from:
    // X: [cellX - 0.5, cellX + 0.5]
    // Y: [cellY - 0.5, cellY + 0.5]

    double left = cellX - 0.5;
    double right = cellX + 0.5;
    double bottom = cellY - 0.5;
    double top = cellY + 0.5;

    // Set rectangle corners
    m_selectionRect->topLeft->setCoords(left, top);
    m_selectionRect->bottomRight->setCoords(right, bottom);

    // Make visible
    m_selectionRect->setVisible(true);

    // Replot to show the rectangle
    m_customPlot->replot();

    qDebug() << "Selection rectangle updated: cell (" << cellX << "," << cellY
             << ") -> coords [" << left << "," << right << "] × [" << bottom << "," << top << "]";
}


// ==================== SLOT IMPLEMENTATIONS ====================

void HeatmapWidget::onXAxisRangeChanged(const QCPRange& newRange)
{
    Q_UNUSED(newRange);

    // Only enforce if we have data
    if (m_progressiveTotalCols == 0 || m_progressiveTotalRows == 0) {
        return;
    }

    m_customPlot->yAxis->setScaleRatio(m_customPlot->xAxis, 1.0);
}

void HeatmapWidget::handleCrosshairToggled(bool checked)
{
    qDebug() << "Crosshair toggled:" << checked;
    updateCrosshairVisibility();
    emit onCrosshairToggled(checked);
}

void HeatmapWidget::handleSnapToggled(bool checked)
{
    qDebug() << "Snap toggled:" << checked;
    emit onSnapToggled(checked);
}

void HeatmapWidget::handleColorChanged(const QString& color)
{
    qDebug() << "Color changed:" << color;

    QColor crosshairColor = getCrosshairColor();
    QPen pen(crosshairColor, 1, getCrosshairStyle());

    m_vLine->setPen(pen);
    m_hLine->setPen(pen);
    m_customPlot->replot();

    emit onColorChanged(color);
}

void HeatmapWidget::handleResetView()
{
    qDebug() << "Reset view";

    if (m_progressiveTotalCols > 0 && m_progressiveTotalRows > 0) {
        double margin = 0.1;  // Match other methods

        m_customPlot->xAxis->setRange(
            -0.5 - margin,
            (m_progressiveTotalCols - 1) + 0.5 + margin
            );

        m_customPlot->yAxis->setRange(
            -0.5 - margin,
            (m_progressiveTotalRows - 1) + 0.5 + margin
            );

        // Re-lock aspect ratio
        m_customPlot->yAxis->setScaleRatio(m_customPlot->xAxis, 1.0);
    } else {
        // Fallback if no data
        m_customPlot->rescaleAxes();
    }

    m_customPlot->replot();
    emit onResetView();
}


void HeatmapWidget::handleSetVoltageClicked()
{
    qDebug() << "Set voltage clicked";
    // TODO: Implement voltage setting
    emit onSetVoltageClicked();
}

void HeatmapWidget::handleMouseMove(QMouseEvent* event)
{
    if (m_isDrawingMode && m_isDrawingActive) {
        handleDrawingMove(event);
    }

    if (!m_customPlot || !m_colorMap || !m_colorMap->data()) {
        return;
    }

    if (!m_customPlot->xAxis || !m_customPlot->yAxis) {
        return;
    }

    double x = m_customPlot->xAxis->pixelToCoord(event->pos().x());
    double y = m_customPlot->yAxis->pixelToCoord(event->pos().y());

    //Convert pixel coordinates to VOLTAGE for display
    double voltageX = m_progressiveMinVx +
                     (x / (m_progressiveTotalCols - 1)) *
                     (m_progressiveMaxVx - m_progressiveMinVx);
    double voltageY = m_progressiveMinVy +
                     (x / (m_progressiveTotalRows - 1)) *
                     (m_progressiveMaxVy - m_progressiveMinVy);

    // Update crosshair (with safety checks inside)
    if (m_crosshairCheck && m_crosshairCheck->isChecked()) {
        updateCrosshairPosition(x, y);
    }

    // Get cell indices
    int cellX = 0;
    int cellY = 0;

    m_colorMap->data()->coordToCell(x, y, &cellX, &cellY);

    // Check if the cell indices are valid
    bool hasValue = false;
    double value = 0.0;

    if (cellX >= 0 && cellX < m_colorMap->data()->keySize() &&
        cellY >= 0 && cellY < m_colorMap->data()->valueSize()) {
        value = m_colorMap->data()->cell(cellX, cellY);
        hasValue = true;
    }

    if (m_coordLabel) {
        m_coordLabel->setStyleSheet(
            "color: #A3BE8C;"
            "font-weight: bold;"
            "letter-spacing: 1px;"
            );
        if (hasValue) {
            m_coordLabel->setText(QString("Position: (%1, %2) [%3, %4]")
                .arg(voltageX, 0, 'f', 3).arg(voltageY, 0, 'f', 3)
                .arg(cellX).arg(cellY));
        } else {
            m_coordLabel->setText(QString("Position: (%1, %2)")
                .arg(voltageX, 0, 'f', 3).arg(voltageY, 0, 'f', 3));
        }
    }

    if (m_valueLabel) {
        if (hasValue) {
            m_valueLabel->setText(QString("Value: %1").arg(value, 0, 'e', 3));
        } else {
            m_valueLabel->setText("Value: -");
        }
    }

    emit onMouseMove(event);
}

void HeatmapWidget::handleMousePress(QMouseEvent* event)
{
    if (m_isDrawingMode && !m_currentTool.isEmpty()) {
        handleDrawingClick(event);
        return;
    }
    if (!m_customPlot || !m_colorMap || !m_colorMap->data()) {
        return;
    }

    if (!m_customPlot->xAxis || !m_customPlot->yAxis) {
        return;
    }

    double x = m_customPlot->xAxis->pixelToCoord(event->pos().x());
    double y = m_customPlot->yAxis->pixelToCoord(event->pos().y());
    // Get cell indices
    int cellX = 0;
    int cellY = 0;

    // colorMap data method to convert coords to cell indices
    m_colorMap->data()->coordToCell(x, y, &cellX, &cellY);

    if (cellX >= 0 && cellX < m_colorMap->data()->keySize() &&
        cellY >= 0 && cellY < m_colorMap->data()->valueSize()) {
        qDebug() << "Clicked cell:" << cellX << cellY;
        updateSelectionRectangle(cellX, cellY);
        updateVoltageDisplays(cellX, cellY);
        emit pixelClicked(cellX, cellY);
    }

    emit onMousePress(event);
}

void HeatmapWidget::handleColorSchemeChanged(int index)
{
    qDebug() << "Color scheme changed to index:" << index;

    QCPColorGradient gradient;
    switch (index) {
        case 0: // Viridis -> use Jet as approximation
            gradient.loadPreset(QCPColorGradient::gpJet);
            break;
        case 1: // Hot
            gradient.loadPreset(QCPColorGradient::gpHot);
            break;
        case 2: // Cool
            gradient.loadPreset(QCPColorGradient::gpCold);
            break;
        case 3: // Grayscale
            gradient.loadPreset(QCPColorGradient::gpGrayscale);
            break;
        default:
            gradient.loadPreset(QCPColorGradient::gpJet);
    }

    m_colorMap->setGradient(gradient);
    m_customPlot->replot();

    emit onColorSchemeChanged(index);
}

void HeatmapWidget::handleDrawingClick(QMouseEvent* event)
{
    double x = m_customPlot->xAxis->pixelToCoord(event->pos().x());
    double y = m_customPlot->yAxis->pixelToCoord(event->pos().y());

    QPointF clickPoint(x, y);

    qDebug() << "Drawing click at:" << clickPoint << "Tool:" << m_currentTool;

    if (m_currentTool == "rectangle") {
        if (!m_isDrawingActive) {
            // First click - start rectangle
            m_isDrawingActive = true;
            m_tempVertices.clear();
            m_tempVertices.append(clickPoint);

            // Create preview rectangle
            if (!m_previewRect) {
                m_previewRect = new QCPItemRect(m_customPlot);
                m_previewRect->setLayer("overlay");
                QPen pen(QColor(88, 166, 255), 2, Qt::DashLine);
                m_previewRect->setPen(pen);
                m_previewRect->setBrush(QBrush(QColor(88, 166, 255, 30)));
            }

            m_previewRect->topLeft->setCoords(clickPoint);
            m_previewRect->bottomRight->setCoords(clickPoint);
            m_previewRect->setVisible(true);

            qDebug() << "Rectangle started at" << clickPoint;

        } else {
            // Second click - finalize rectangle
            m_tempVertices.append(clickPoint);
            finalizCurrentShape();
        }

    } else if (m_currentTool == "line") {
        if (!m_isDrawingActive) {
            // First click - start line
            m_isDrawingActive = true;
            m_tempVertices.clear();
            m_tempVertices.append(clickPoint);

            // Create preview line
            if (!m_previewLine) {
                m_previewLine = new QCPItemLine(m_customPlot);
                m_previewLine->setLayer("overlay");
                QPen pen(QColor(163, 190, 140), 2, Qt::DashLine);
                m_previewLine->setPen(pen);
            }

            m_previewLine->start->setCoords(clickPoint);
            m_previewLine->end->setCoords(clickPoint);
            m_previewLine->setVisible(true);

            qDebug() << "Line started at" << clickPoint;

        } else {
            // Second click - finalize line
            m_tempVertices.append(clickPoint);
            finalizCurrentShape();
        }

    } else if (m_currentTool == "polygon") {
        if (!m_isDrawingActive) {
            // First click - start polygon
            m_isDrawingActive = true;
            m_tempVertices.clear();
            m_tempVertices.append(clickPoint);

            // Create preview polygon
            if (!m_previewPolygon) {
                m_previewPolygon = new Polygon(m_customPlot);
                m_previewPolygon->setLayer("overlay");
                QPen pen(QColor(235, 203, 139), 2, Qt::DashLine);
                m_previewPolygon->setPen(pen);
                m_previewPolygon->setBrush(QBrush(QColor(235, 203, 139, 30)));
            }

            m_previewPolygon->clearVertices();
            m_previewPolygon->addVertex(clickPoint);
            m_previewPolygon->setClosed(false);
            m_previewPolygon->setVisible(true);

            qDebug() << "Polygon started at" << clickPoint;

        } else {
            // Additional vertex
            QPointF firstVertex = m_tempVertices.first();
            double distanceToFirst = QLineF(clickPoint, firstVertex).length();

            // Check if clicking near first vertex to close polygon (threshold: 10 plot units)
            if (m_tempVertices.size() >= 3 && distanceToFirst < 0.5) {
                qDebug() << "Polygon closed by clicking near first vertex";
                finalizCurrentShape();
            } else {
                // Add vertex
                m_tempVertices.append(clickPoint);
                m_previewPolygon->addVertex(clickPoint);
                qDebug() << "Added polygon vertex" << m_tempVertices.size() << "at" << clickPoint;
            }
        }
    }

    m_customPlot->replot();
}

void HeatmapWidget::handleDrawingMove(QMouseEvent* event)
{
    if (!m_isDrawingActive || m_tempVertices.isEmpty()) {
        return;
    }

    double x = m_customPlot->xAxis->pixelToCoord(event->pos().x());
    double y = m_customPlot->yAxis->pixelToCoord(event->pos().y());
    QPointF currentPos(x, y);

    if (m_currentTool == "rectangle" && m_previewRect) {
        // Update rectangle preview
        m_previewRect->bottomRight->setCoords(currentPos);
        m_customPlot->replot(QCustomPlot::rpQueuedReplot);

    } else if (m_currentTool == "line" && m_previewLine) {
        // Update line preview
        m_previewLine->end->setCoords(currentPos);
        m_customPlot->replot(QCustomPlot::rpQueuedReplot);

    } else if (m_currentTool == "polygon" && m_previewPolygon) {
        // Update polygon preview - show line to cursor
        QVector<QPointF> previewVertices = m_tempVertices;
        previewVertices.append(currentPos);

        m_previewPolygon->clearVertices();
        for (const QPointF& v : previewVertices) {
            m_previewPolygon->addVertex(v);
        }

        m_customPlot->replot(QCustomPlot::rpQueuedReplot);
    }
}

void HeatmapWidget::handleDrawingDoubleClick(QMouseEvent* event)
{
    Q_UNUSED(event);

    // Double-click closes polygon
    if (m_currentTool == "polygon" && m_isDrawingActive && m_tempVertices.size() >= 3) {
        qDebug() << "Polygon closed by double-click";
        finalizCurrentShape();
    }
}

void HeatmapWidget::finalizCurrentShape()
{
    if (!m_isDrawingActive || m_tempVertices.isEmpty()) {
        return;
    }

    qDebug() << "=== FINALIZING SHAPE ===" << m_currentTool;
    qDebug() << "Vertices:" << m_tempVertices.size();

    Shape shape;
    shape.vertices = m_tempVertices;

    if (m_currentTool == "rectangle") {
        shape.type = Shape::Rectangle;

        // Create permanent rectangle
        QCPItemRect* rect = new QCPItemRect(m_customPlot);
        rect->setLayer("overlay");
        QPen pen(QColor(88, 166, 255), 3, Qt::SolidLine);
        rect->setPen(pen);
        rect->setBrush(QBrush(QColor(88, 166, 255, 40)));

        rect->topLeft->setCoords(m_tempVertices[0]);
        rect->bottomRight->setCoords(m_tempVertices[1]);

        shape.visualItem = rect;

        // Hide preview
        if (m_previewRect) {
            m_previewRect->setVisible(false);
        }

    } else if (m_currentTool == "line") {
        shape.type = Shape::Line;

        // Create permanent line
        QCPItemLine* line = new QCPItemLine(m_customPlot);
        line->setLayer("overlay");
        QPen pen(QColor(163, 190, 140), 3, Qt::SolidLine);
        line->setPen(pen);

        line->start->setCoords(m_tempVertices[0]);
        line->end->setCoords(m_tempVertices[1]);

        shape.visualItem = line;

        // Hide preview
        if (m_previewLine) {
            m_previewLine->setVisible(false);
        }

    } else if (m_currentTool == "polygon") {
        shape.type = Shape::Polygon;

        // Create permanent polygon
        Polygon* polygon = new Polygon(m_customPlot);
        polygon->setLayer("overlay");
        QPen pen(QColor(235, 203, 139), 3, Qt::SolidLine);
        polygon->setPen(pen);
        polygon->setBrush(QBrush(QColor(235, 203, 139, 40)));

        polygon->setVertices(m_tempVertices);
        polygon->setClosed(true);

        shape.visualItem = polygon;

        // Hide preview
        if (m_previewPolygon) {
            m_previewPolygon->setVisible(false);
        }
    }

    // Calculate which pixels are selected by this shape
    calculateShapeSelection(shape);

    // Add to shapes list
    m_shapes.append(shape);

    qDebug() << "Shape finalized, selected pixels:" << shape.selectedPixels.size();

    // Emit selection changed
    QSet<QPair<int, int>> totalSelection = getTotalSelection();
    emit selectionChanged(totalSelection.size());

    // Reset drawing state
    m_isDrawingActive = false;
    m_tempVertices.clear();

    m_customPlot->replot();
}

void HeatmapWidget::cancelCurrentShape()
{
    qDebug() << "Canceling current shape";

    m_isDrawingActive = false;
    m_tempVertices.clear();

    // Hide all preview items
    if (m_previewRect) {
        m_previewRect->setVisible(false);
    }
    if (m_previewLine) {
        m_previewLine->setVisible(false);
    }
    if (m_previewPolygon) {
        m_previewPolygon->setVisible(false);
    }

    m_customPlot->replot();
}

void HeatmapWidget::calculateShapeSelection(Shape& shape)
{
    shape.selectedPixels.clear();

    if (m_progressiveTotalRows == 0 || m_progressiveTotalCols == 0) {
        qWarning() << "Cannot calculate selection: no data loaded";
        return;
    }

    qDebug() << "Calculating selection for shape type:" << shape.type;

    if (shape.type == Shape::Rectangle) {
        // Rectangle: simple bounds check
        QPointF p1 = shape.vertices[0];
        QPointF p2 = shape.vertices[1];

        // Convert to cell coordinates
        int cellX1, cellY1, cellX2, cellY2;
        m_colorMap->data()->coordToCell(p1.x(), p1.y(), &cellX1, &cellY1);
        m_colorMap->data()->coordToCell(p2.x(), p2.y(), &cellX2, &cellY2);

        int minX = qMin(cellX1, cellX2);
        int maxX = qMax(cellX1, cellX2);
        int minY = qMin(cellY1, cellY2);
        int maxY = qMax(cellY1, cellY2);

        qDebug() << "Rectangle bounds: X [" << minX << "-" << maxX << "], Y [" << minY << "-" << maxY << "]";

        for (int y = minY; y <= maxY; ++y) {
            for (int x = minX; x <= maxX; ++x) {
                if (x >= 0 && x < m_progressiveTotalCols &&
                    y >= 0 && y < m_progressiveTotalRows) {
                    shape.selectedPixels.insert(qMakePair(x, y));
                }
            }
        }

    } else if (shape.type == Shape::Line) {
        shape.selectedPixels = getLinePixels(shape.vertices[0], shape.vertices[1]);

    } else if (shape.type == Shape::Polygon) {
        for (int y = 0; y < m_progressiveTotalRows; ++y) {
            for (int x = 0; x < m_progressiveTotalCols; ++x) {
                // Check pixel center
                QPointF pixelCenter(x, y);

                if (isPointInPolygon(pixelCenter, shape.vertices)) {
                    shape.selectedPixels.insert(qMakePair(x, y));
                }
            }
        }
    }

    qDebug() << "Selected" << shape.selectedPixels.size() << "pixels";
}

bool HeatmapWidget::isPointInPolygon(const QPointF& point, const QVector<QPointF>& polygon) const
{
    if (polygon.size() < 3) {
        return false;
    }

    int intersections = 0;

    for (int i = 0; i < polygon.size(); ++i) {
        QPointF p1 = polygon[i];
        QPointF p2 = polygon[(i + 1) % polygon.size()];

        if ((p1.y() > point.y()) != (p2.y() > point.y())) {
            double xIntersect = (p2.x() - p1.x()) * (point.y() - p1.y()) /
                                    (p2.y() - p1.y()) + p1.x();

            if (point.x() < xIntersect) {
                intersections++;
            }
        }
    }

    return (intersections % 2) == 1;
}

QSet<QPair<int, int>> HeatmapWidget::getLinePixels(const QPointF& start, const QPointF& end) const
{
    QSet<QPair<int, int>> pixels;

    int x0, y0, x1, y1;
    m_colorMap->data()->coordToCell(start.x(), start.y(), &x0, &y0);
    m_colorMap->data()->coordToCell(end.x(), end.y(), &x1, &y1);

    // Bresenham's line algorithm
    int dx = qAbs(x1 - x0);
    int dy = qAbs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;

    int x = x0;
    int y = y0;

    while (true) {
        if (x >= 0 && x < m_progressiveTotalCols &&
            y >= 0 && y < m_progressiveTotalRows) {
            pixels.insert(qMakePair(x, y));
        }

        if (x == x1 && y == y1) {
            break;
        }

        int e2 = 2 * err;
        if (e2 > -dy) {
            err -= dy;
            x += sx;
        }
        if (e2 < dx) {
            err += dx;
            y += sy;
        }
    }

    return pixels;
}

QSet<QPair<int, int>> HeatmapWidget::getTotalSelection() const
{
    QSet<QPair<int, int>> total;

    for (const Shape& shape : m_shapes) {
        total.unite(shape.selectedPixels);
    }

    return total;
}

void HeatmapWidget::undoLastShape()
{
    if (m_shapes.isEmpty()) {
        qDebug() << "No shapes to undo";
        return;
    }

    Shape lastShape = m_shapes.takeLast();

    // Remove visual item
    if (lastShape.visualItem) {
        m_customPlot->removeItem(lastShape.visualItem);
    }

    m_customPlot->replot();

    qDebug() << "Undid last shape, remaining shapes:" << m_shapes.size();

    // Emit updated selection count
    QSet<QPair<int, int>> totalSelection = getTotalSelection();
    emit selectionChanged(totalSelection.size());
}

void HeatmapWidget::clearSelection()
{
    qDebug() << "Clearing all shapes";

    // Remove all visual items
    for (const Shape& shape : m_shapes) {
        if (shape.visualItem) {
            m_customPlot->removeItem(shape.visualItem);
        }
    }

    m_shapes.clear();

    m_customPlot->replot();

    emit selectionChanged(0);
}

void HeatmapWidget::exportSelectionToCSV(const QString& filepath)
{
    qDebug() << "=== EXPORTING SELECTION TO CSV ===" << filepath;

    QSet<QPair<int, int>> selectedPixels = getTotalSelection();

    if (selectedPixels.isEmpty()) {
        QMessageBox::warning(this, "Export Error", "No pixels selected!");
        return;
    }

    QFile file(filepath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::critical(this, "Export Error", "Could not open file for writing!");
        return;
    }

    QTextStream out(&file);

    // Write header
    out << "pixel_x,pixel_y,voltage_x,voltage_y,intensity,selected\n";

    // Write only selected pixels
    for (const auto& pixel : selectedPixels) {
        int x = pixel.first;
        int y = pixel.second;

        // Calculate voltages
        double voltageX = m_progressiveMinVx +
                          (x / (double)(m_progressiveTotalCols - 1)) *
                              (m_progressiveMaxVx - m_progressiveMinVx);

        double voltageY = m_progressiveMinVy +
                          (y / (double)(m_progressiveTotalRows - 1)) *
                              (m_progressiveMaxVy - m_progressiveMinVy);

        // Get intensity value
        double intensity = 0.0;
        if (x >= 0 && x < m_colorMap->data()->keySize() &&
            y >= 0 && y < m_colorMap->data()->valueSize()) {
            intensity = m_colorMap->data()->cell(x, y);
        }

        // Write row
        out << x << ","
            << y << ","
            << QString::number(voltageX, 'f', 6) << ","
            << QString::number(voltageY, 'f', 6) << ","
            << QString::number(intensity, 'e', 6) << ","
            << "true\n";
    }

    file.close();

    qDebug() << "Exported" << selectedPixels.size() << "pixels to" << filepath;

    QMessageBox::information(this, "Export Success",
                             QString("Exported %1 pixels to CSV").arg(selectedPixels.size()));
}


} // namespace ui
} // namespace Map_Spec
