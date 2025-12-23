#include "Map_Spec/ui/SpectrumWidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QGridLayout>
#include <QLabel>
#include <algorithm>
#include <QDebug>
#include <QMouseEvent>
#include <cmath>

namespace Map_Spec {
namespace ui {

SpectrumWidget::SpectrumWidget(QWidget* parent)
    : QWidget(parent)
    , m_customPlot(nullptr)
    , m_wavelengthFilterCheck(nullptr)
    , m_minWavelengthSpin(nullptr)
    , m_maxWavelengthSpin(nullptr)
    , m_applyBtn(nullptr)
    , m_resetBtn(nullptr)
    , m_clearBtn(nullptr)
    , m_infoLabel(nullptr)
    , m_filterActive(false)
    , m_currentMinWl(0.0)
    , m_currentMaxWl(0.0)
    , m_currentMode("Raw")
    , m_minWlLine(nullptr)
    , m_maxWlLine(nullptr)
    , m_filterRegion(nullptr)
    , m_isDraggingMinLine(false)
    , m_isDraggingMaxLine(false)
    , m_isDraggingRegion(false)
    , m_regionDragStartX(0.0)
    , m_regionDragStartMin(0.0)
    , m_regionDragStartMax(0.0)
{
    setupUi();
}

SpectrumWidget::~SpectrumWidget()
{
}

void SpectrumWidget::setupUi()
{
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(5);
    mainLayout->setContentsMargins(5, 5, 5, 5);

    createPlotArea();

    mainLayout->addWidget(m_customPlot, 3);
    mainLayout->addWidget(createWavelengthSelector());

    QHBoxLayout* buttonLayout = new QHBoxLayout();
    buttonLayout->addStretch();
    createButtonPanel();
    buttonLayout->addWidget(m_clearBtn);
    mainLayout->addLayout(buttonLayout);
}

void SpectrumWidget::createPlotArea()
{
    // Create QCustomPlot object
    m_customPlot = new QCustomPlot();
    m_customPlot->setMinimumSize(400, 300);

    // DISABLE drag/zoom when we're dragging filter lines
    m_customPlot->setInteractions(QCP::iRangeDrag | QCP::iRangeZoom);

    m_customPlot->setBackground(QBrush(QColor("#000000")));

    // Style axes
    m_customPlot->xAxis->setBasePen(QPen(Qt::white, 1));
    m_customPlot->yAxis->setBasePen(QPen(Qt::white, 1));
    m_customPlot->xAxis->setTickPen(QPen(Qt::white, 1));
    m_customPlot->yAxis->setTickPen(QPen(Qt::white, 1));
    m_customPlot->xAxis->setSubTickPen(QPen(Qt::white, 1));
    m_customPlot->yAxis->setSubTickPen(QPen(Qt::white, 1));
    m_customPlot->xAxis->setTickLabelColor(Qt::white);
    m_customPlot->yAxis->setTickLabelColor(Qt::white);
    m_customPlot->xAxis->setLabelColor(Qt::white);
    m_customPlot->yAxis->setLabelColor(Qt::white);

    // Grid
    m_customPlot->xAxis->grid()->setPen(QPen(QColor(80, 80, 80), 1, Qt::DotLine));
    m_customPlot->yAxis->grid()->setPen(QPen(QColor(80, 80, 80), 1, Qt::DotLine));

    // Set axis labels
    m_customPlot->xAxis->setLabel("Wavelength [nm]");
    m_customPlot->yAxis->setLabel("Intensity [counts]");

    // Connect mouse events for dragging
    connect(m_customPlot, &QCustomPlot::mousePress,
            this, &SpectrumWidget::handleMousePress);
    connect(m_customPlot, &QCustomPlot::mouseMove,
            this, &SpectrumWidget::handleMouseMove);
    connect(m_customPlot, &QCustomPlot::mouseRelease,
            this, &SpectrumWidget::handleMouseRelease);
}

QGroupBox* SpectrumWidget::createWavelengthSelector()
{
    QGroupBox* group = new QGroupBox("Wavelength Range Selection");
    QGridLayout* grid = new QGridLayout(group);

    m_wavelengthFilterCheck = new QCheckBox("Enable Wavelength Filter");
    m_wavelengthFilterCheck->setChecked(false);
    connect(m_wavelengthFilterCheck, &QCheckBox::toggled,
            this, &SpectrumWidget::onWavelengthFilterToggled);
    grid->addWidget(m_wavelengthFilterCheck, 0, 0, 1, 2);

    grid->addWidget(new QLabel("Min:"), 0, 2);
    m_minWavelengthSpin = new QDoubleSpinBox();
    m_minWavelengthSpin->setRange(0, 10000);
    m_minWavelengthSpin->setValue(400);
    m_minWavelengthSpin->setSuffix(" nm");
    m_minWavelengthSpin->setEnabled(false);
    connect(m_minWavelengthSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &SpectrumWidget::onMinSpinChanged);
    grid->addWidget(m_minWavelengthSpin, 0, 3);

    grid->addWidget(new QLabel("Max:"), 0, 4);
    m_maxWavelengthSpin = new QDoubleSpinBox();
    m_maxWavelengthSpin->setRange(0, 10000);
    m_maxWavelengthSpin->setValue(700);
    m_maxWavelengthSpin->setSuffix(" nm");
    m_maxWavelengthSpin->setEnabled(false);
    connect(m_maxWavelengthSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &SpectrumWidget::onMaxSpinChanged);
    grid->addWidget(m_maxWavelengthSpin, 0, 5);

    m_applyBtn = new QPushButton("Apply to Heatmap");
    m_applyBtn->setEnabled(false);
    connect(m_applyBtn, &QPushButton::clicked,
            this, &SpectrumWidget::onApplyWavelengthFilter);
    grid->addWidget(m_applyBtn, 0, 6);

    m_resetBtn = new QPushButton("Reset");
    m_resetBtn->setEnabled(false);
    connect(m_resetBtn, &QPushButton::clicked,
            this, &SpectrumWidget::onResetWavelengthFilter);
    grid->addWidget(m_resetBtn, 0, 7);

    m_infoLabel = new QLabel("Select region on plot or use spinboxes");
    m_infoLabel->setStyleSheet("color: #D8DEE9; font-style: italic; background-color: transparent;");
    grid->addWidget(m_infoLabel, 1, 0, 1, 8);

    return group;
}

void SpectrumWidget::createButtonPanel()
{
    m_clearBtn = new QPushButton("Clear");
    connect(m_clearBtn, &QPushButton::clicked, this, &SpectrumWidget::onClearPlot);
}

// ==================== LINEAR REGION SETUP ====================

void SpectrumWidget::setupLinearRegion()
{
    if (m_wavelengths.isEmpty()) {
        qWarning() << "Cannot setup linear region: no wavelength data";
        return;
    }

    double minWl = m_minWavelengthSpin->value();
    double maxWl = m_maxWavelengthSpin->value();

    // Create shaded region (background)
    if (!m_filterRegion) {
        m_filterRegion = new QCPItemRect(m_customPlot);
        m_filterRegion->setLayer("overlay");

        QBrush brush(QColor(235, 203, 139, 50));  // Gold with alpha=50
        m_filterRegion->setBrush(brush);
        m_filterRegion->setPen(Qt::NoPen);  // No border on the region itself
    }

    if (!m_minWlLine) {
        m_minWlLine = new QCPItemLine(m_customPlot);
        m_minWlLine->setLayer("overlay");

        // Style: solid yellow line
        QPen pen(QColor(235, 203, 139), 2, Qt::SolidLine);  // Gold, 2px
        m_minWlLine->setPen(pen);
    }

    if (!m_maxWlLine) {
        m_maxWlLine = new QCPItemLine(m_customPlot);
        m_maxWlLine->setLayer("overlay");

        // Style: solid yellow line
        QPen pen(QColor(235, 203, 139), 2, Qt::SolidLine);  // Gold, 2px
        m_maxWlLine->setPen(pen);
    }

    updateLinearRegion();

    qDebug() << "Linear region created at" << minWl << "-" << maxWl << "nm";
}

void SpectrumWidget::updateLinearRegion()
{
    if (!m_minWlLine || !m_maxWlLine || !m_filterRegion) {
        return;
    }

    double minWl = m_minWavelengthSpin->value();
    double maxWl = m_maxWavelengthSpin->value();

    // Get Y-axis range for line positioning
    QCPRange yRange = m_customPlot->yAxis->range();

    // Position min wavelength line (left edge)
    m_minWlLine->start->setCoords(minWl, yRange.lower);
    m_minWlLine->end->setCoords(minWl, yRange.upper);

    // Position max wavelength line (right edge)
    m_maxWlLine->start->setCoords(maxWl, yRange.lower);
    m_maxWlLine->end->setCoords(maxWl, yRange.upper);

    // Position shaded region
    m_filterRegion->topLeft->setCoords(minWl, yRange.upper);
    m_filterRegion->bottomRight->setCoords(maxWl, yRange.lower);

    m_customPlot->replot();
}

void SpectrumWidget::removeLinearRegion()
{
    if (m_minWlLine) {
        m_customPlot->removeItem(m_minWlLine);
        m_minWlLine = nullptr;
    }

    if (m_maxWlLine) {
        m_customPlot->removeItem(m_maxWlLine);
        m_maxWlLine = nullptr;
    }

    if (m_filterRegion) {
        m_customPlot->removeItem(m_filterRegion);
        m_filterRegion = nullptr;
    }

    m_customPlot->replot();

    qDebug() << "Linear region removed";
}

// ==================== MOUSE HANDLING FOR DRAGGING ====================

bool SpectrumWidget::isNearLine(double xCoord, QCPItemLine* line, double threshold)
{
    if (!line) {
        return false;
    }

    double lineX = line->start->coords().x();

    // Check if mouse X is within threshold pixels of the line
    double pixelThreshold = threshold;
    double coordThreshold = m_customPlot->xAxis->pixelToCoord(pixelThreshold) -
                           m_customPlot->xAxis->pixelToCoord(0);

    bool isNear = std::abs(xCoord - lineX) < std::abs(coordThreshold);

    return isNear;
}

bool SpectrumWidget::isInsideRegion(double xCoord)
{
    if (!m_filterRegion) {
        return false;
    }

    double minWl = m_minWavelengthSpin->value();
    double maxWl = m_maxWavelengthSpin->value();

    // Check if mouse X is between the two lines (with small margin away from edges)
    double edgeThreshold = qAbs(m_customPlot->xAxis->pixelToCoord(10.0) -
                                m_customPlot->xAxis->pixelToCoord(0));

    bool isInside = (xCoord > (minWl + edgeThreshold)) &&
                    (xCoord < (maxWl - edgeThreshold));
    return isInside;
}

void SpectrumWidget::handleMousePress(QMouseEvent* event)
{
    if (!m_wavelengthFilterCheck->isChecked() || m_wavelengths.isEmpty()) {
        return;
    }

    if (event->button() != Qt::LeftButton) {
        return;
    }

    double x = m_customPlot->xAxis->pixelToCoord(event->pos().x());

    if (isNearLine(x, m_minWlLine, 10.0)) {
        m_isDraggingMinLine = true;
        m_isDraggingMaxLine = false;
        m_isDraggingRegion = false;
        m_customPlot->setCursor(Qt::SizeHorCursor);

        m_customPlot->setInteractions(QCP::iNone);

        qDebug() << "Started dragging min wavelength line";
        event->accept();
    }
    else if (isNearLine(x, m_maxWlLine, 10.0)) {
        m_isDraggingMaxLine = true;
        m_isDraggingMinLine = false;
        m_isDraggingRegion = false;
        m_customPlot->setCursor(Qt::SizeHorCursor);

        m_customPlot->setInteractions(QCP::iNone);

        qDebug() << "Started dragging max wavelength line";
        event->accept();
    }
    else if (isInsideRegion(x)) {
        m_isDraggingRegion = true;
        m_isDraggingMinLine = false;
        m_isDraggingMaxLine = false;
        m_customPlot->setCursor(Qt::ClosedHandCursor);

        m_regionDragStartX = x;
        m_regionDragStartMin = m_minWavelengthSpin->value();
        m_regionDragStartMax = m_maxWavelengthSpin->value();

        m_customPlot->setInteractions(QCP::iNone);

        qDebug() << "Started dragging region at" << x
                 << ", range:" << m_regionDragStartMin << "-" << m_regionDragStartMax;
        event->accept();
    }
}

void SpectrumWidget::handleMouseMove(QMouseEvent* event)
{
    if (!m_wavelengthFilterCheck->isChecked() || m_wavelengths.isEmpty()) {
        return;
    }

    double x = m_customPlot->xAxis->pixelToCoord(event->pos().x());

    if (m_isDraggingRegion) {
        double deltaX = x - m_regionDragStartX;

        double newMinWl = m_regionDragStartMin + deltaX;
        double newMaxWl = m_regionDragStartMax + deltaX;

        double minDataWl = *std::min_element(m_wavelengths.begin(), m_wavelengths.end());
        double maxDataWl = *std::max_element(m_wavelengths.begin(), m_wavelengths.end());

        double regionWidth = m_regionDragStartMax - m_regionDragStartMin;

        // If new position would go out of bounds, clamp it
        if (newMinWl < minDataWl) {
            newMinWl = minDataWl;
            newMaxWl = minDataWl + regionWidth;
        }
        if (newMaxWl > maxDataWl) {
            newMaxWl = maxDataWl;
            newMinWl = maxDataWl - regionWidth;
        }

        // Update spinboxes
        m_minWavelengthSpin->blockSignals(true);
        m_maxWavelengthSpin->blockSignals(true);
        m_minWavelengthSpin->setValue(newMinWl);
        m_maxWavelengthSpin->setValue(newMaxWl);
        m_minWavelengthSpin->blockSignals(false);
        m_maxWavelengthSpin->blockSignals(false);

        // Update visual
        updateLinearRegion();

        // Update info label
        m_infoLabel->setText(QString("Range: %1 - %2 nm")
            .arg(newMinWl, 0, 'f', 1)
            .arg(newMaxWl, 0, 'f', 1));

        event->accept();
    }
    else if (m_isDraggingMinLine || m_isDraggingMaxLine) {
        double minDataWl = *std::min_element(m_wavelengths.begin(), m_wavelengths.end());
        double maxDataWl = *std::max_element(m_wavelengths.begin(), m_wavelengths.end());
        x = qBound(minDataWl, x, maxDataWl);

        if (m_isDraggingMinLine) {
            double maxWl = m_maxWavelengthSpin->value();
            x = qMin(x, maxWl - 1.0);

            m_minWavelengthSpin->blockSignals(true);
            m_minWavelengthSpin->setValue(x);
            m_minWavelengthSpin->blockSignals(false);

            updateLinearRegion();

            m_infoLabel->setText(QString("Range: %1 - %2 nm")
                .arg(x, 0, 'f', 1)
                .arg(maxWl, 0, 'f', 1));
        }
        else if (m_isDraggingMaxLine) {
            double minWl = m_minWavelengthSpin->value();
            x = qMax(x, minWl + 1.0);

            m_maxWavelengthSpin->blockSignals(true);
            m_maxWavelengthSpin->setValue(x);
            m_maxWavelengthSpin->blockSignals(false);

            updateLinearRegion();

            m_infoLabel->setText(QString("Range: %1 - %2 nm")
                .arg(minWl, 0, 'f', 1)
                .arg(x, 0, 'f', 1));
        }

        event->accept();
    }
    else {
        if (isNearLine(x, m_minWlLine, 10.0) || isNearLine(x, m_maxWlLine, 10.0)) {
            m_customPlot->setCursor(Qt::SizeHorCursor);
        } else if (isInsideRegion(x)) {
            m_customPlot->setCursor(Qt::OpenHandCursor);
        } else {
            m_customPlot->setCursor(Qt::ArrowCursor);
        }
    }
}

void SpectrumWidget::handleMouseRelease(QMouseEvent* event)
{
    Q_UNUSED(event);

    if (m_isDraggingMinLine || m_isDraggingMaxLine || m_isDraggingRegion) {
        qDebug() << "Finished dragging, range:"
                 << m_minWavelengthSpin->value() << "-"
                 << m_maxWavelengthSpin->value() << "nm";

        m_customPlot->setInteractions(QCP::iRangeDrag | QCP::iRangeZoom);
    }

    m_isDraggingMinLine = false;
    m_isDraggingMaxLine = false;
    m_isDraggingRegion = false;

    m_customPlot->setCursor(Qt::ArrowCursor);

    event->accept();
}

// ==================== SLOT IMPLEMENTATIONS ====================

void SpectrumWidget::onWavelengthFilterToggled(bool checked)
{
    m_minWavelengthSpin->setEnabled(checked);
    m_maxWavelengthSpin->setEnabled(checked);
    m_applyBtn->setEnabled(checked);
    m_resetBtn->setEnabled(checked);

    if (checked) {
        setupLinearRegion();
        m_infoLabel->setText("Drag region edges to adjust range");
    } else {
        removeLinearRegion();
        m_infoLabel->setText("Select region on plot or use spinboxes");
        onResetWavelengthFilter();
    }
}

void SpectrumWidget::onMinSpinChanged(double value)
{
    if (m_wavelengthFilterCheck->isChecked()) {
        updateLinearRegion();

        m_infoLabel->setText(QString("Range: %1 - %2 nm")
            .arg(value, 0, 'f', 1)
            .arg(m_maxWavelengthSpin->value(), 0, 'f', 1));
    }
}

void SpectrumWidget::onMaxSpinChanged(double value)
{
    if (m_wavelengthFilterCheck->isChecked()) {
        updateLinearRegion();

        m_infoLabel->setText(QString("Range: %1 - %2 nm")
            .arg(m_minWavelengthSpin->value(), 0, 'f', 1)
            .arg(value, 0, 'f', 1));
    }
}

void SpectrumWidget::onApplyWavelengthFilter()
{
    double minWl = m_minWavelengthSpin->value();
    double maxWl = m_maxWavelengthSpin->value();

    if (minWl >= maxWl) {
        m_infoLabel->setText("Error: Min must be less than Max!");
        return;
    }

    m_filterActive = true;
    m_currentMinWl = minWl;
    m_currentMaxWl = maxWl;

    emit wavelengthRangeChanged(minWl, maxWl);

    m_infoLabel->setText(QString("Applied: %1 - %2 nm").arg(minWl, 0, 'f', 1).arg(maxWl, 0, 'f', 1));
    qDebug() << "Wavelength filter applied:" << minWl << "-" << maxWl << "nm";
}

void SpectrumWidget::onResetWavelengthFilter()
{
    m_filterActive = false;
    m_currentMinWl = 0;
    m_currentMaxWl = 0;

    if (!m_wavelengths.isEmpty()) {
        double minWl = *std::min_element(m_wavelengths.begin(), m_wavelengths.end());
        double maxWl = *std::max_element(m_wavelengths.begin(), m_wavelengths.end());

        m_minWavelengthSpin->setValue(minWl);
        m_maxWavelengthSpin->setValue(maxWl);

        emit wavelengthRangeChanged(minWl, maxWl);

        m_infoLabel->setText("Reset to full range");
        qDebug() << "Wavelength filter reset:" << minWl << "-" << maxWl << "nm";
    }
}

void SpectrumWidget::onClearPlot()
{
    clearPlot();
}

// ==================== PLOTTING ====================

void SpectrumWidget::plotSpectrum(int x, int y,
                                  const QVector<double>& wavelengths,
                                  const QVector<float>& intensities,
                                  const QString& mode)
{
    qDebug() << "   Plotting spectrum at pixel (" << x << "," << y << ")";
    qDebug() << "   Wavelengths:" << wavelengths.size() << "points";
    qDebug() << "   Intensities:" << intensities.size() << "points";

    if (wavelengths.isEmpty() || intensities.isEmpty()) {
        qWarning() << " Empty data received";
        return;
    }

    if (wavelengths.size() != intensities.size()) {
        qWarning() << " Data size mismatch:" << wavelengths.size() << "vs" << intensities.size();
        return;
    }

    m_wavelengths = wavelengths;
    m_rawData = intensities;

    if (!wavelengths.isEmpty()) {
        double minWl = *std::min_element(wavelengths.begin(), wavelengths.end());
        double maxWl = *std::max_element(wavelengths.begin(), wavelengths.end());

        m_minWavelengthSpin->setRange(minWl, maxWl);
        m_maxWavelengthSpin->setRange(minWl, maxWl);

        if (!m_filterActive) {
            m_minWavelengthSpin->setValue(minWl);
            m_maxWavelengthSpin->setValue(maxWl);
        }
    }

    m_currentMode = mode;
    updatePlot();

    if (m_wavelengthFilterCheck->isChecked()) {
        if (m_filterActive) {
            updateLinearRegion();
        } else {
            setupLinearRegion();
        }
    }

    qDebug() << "Spectrum plotted successfully";
}

void SpectrumWidget::updatePlot()
{
    if (m_wavelengths.isEmpty() || m_rawData.isEmpty()) {
        qDebug() << "No data to plot";
        return;
    }

    m_customPlot->clearGraphs();

    QVector<double> intensitiesDouble;
    intensitiesDouble.reserve(m_rawData.size());
    for (float val : m_rawData) {
        intensitiesDouble.append(static_cast<double>(val));
    }

    QCPGraph* graph = m_customPlot->addGraph();
    graph->setData(m_wavelengths, intensitiesDouble);

    QColor lineColor;
    if (m_currentMode == "Raw") {
        lineColor = QColor(88, 166, 255);  // Cyan
    } else if (m_currentMode == "Background") {
        lineColor = QColor(191, 97, 106);  // Red
    } else if (m_currentMode == "Contrast") {
        lineColor = QColor(235, 203, 139);  // Yellow/Gold
    } else {
        lineColor = QColor(88, 166, 255);  // Default cyan
    }

    QPen pen;
    pen.setColor(lineColor);
    pen.setWidth(2);
    graph->setPen(pen);

    m_customPlot->xAxis->setLabel("Wavelength [nm]");
    m_customPlot->yAxis->setLabel("Intensity [counts]");

    m_customPlot->xAxis->setRange(m_wavelengths.first(), m_wavelengths.last());
    m_customPlot->yAxis->rescale();

    QCPRange yRange = m_customPlot->yAxis->range();
    double padding = yRange.size() * 0.1;
    m_customPlot->yAxis->setRange(yRange.lower - padding, yRange.upper + padding);

    m_customPlot->replot();

    qDebug() << "   X range:" << m_wavelengths.first() << "-" << m_wavelengths.last() << "nm";
    qDebug() << "   Y range:" << yRange.lower << "-" << yRange.upper;
}

void SpectrumWidget::clearPlot()
{
    m_customPlot->clearGraphs();
    m_customPlot->replot();

    m_wavelengths.clear();
    m_rawData.clear();

    m_filterActive = false;
    m_currentMinWl = 0.0;
    m_currentMaxWl = 0.0;

    m_wavelengthFilterCheck->setChecked(false);
    removeLinearRegion();

    qDebug() << "Spectrum plot cleared";
}

} // namespace ui
} // namespace Map_Spec
