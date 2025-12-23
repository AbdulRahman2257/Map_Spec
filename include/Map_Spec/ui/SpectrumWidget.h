#ifndef Map_Spec_UI_SPECTRUMWIDGET_H
#define Map_Spec_UI_SPECTRUMWIDGET_H

#include "qcustomplot.h"
#include <QWidget>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QLabel>
#include <QGroupBox>
#include <QVector>

namespace Map_Spec {
namespace ui {

class SpectrumWidget : public QWidget
{
    Q_OBJECT

public:
    explicit SpectrumWidget(QWidget* parent = nullptr);
    ~SpectrumWidget();

    void plotSpectrum(int x, int y,
                      const QVector<double>& wavelengths,
                      const QVector<float>& intensities,
                      const QString& mode = "Raw");
    void clearPlot();

    bool isFilterActive() const { return m_filterActive; }
    double getCurrentMinWl() const { return m_currentMinWl; }
    double getCurrentMaxWl() const { return m_currentMaxWl; }

signals:
    void wavelengthRangeChanged(double minWl, double maxWl);

private slots:
    void onWavelengthFilterToggled(bool checked);
    void onApplyWavelengthFilter();
    void onResetWavelengthFilter();
    void onClearPlot();
    void onMinSpinChanged(double value);
    void onMaxSpinChanged(double value);
    void handleMousePress(QMouseEvent* event);
    void handleMouseMove(QMouseEvent* event);
    void handleMouseRelease(QMouseEvent* event);

private:
    void setupUi();
    void createPlotArea();
    QGroupBox* createWavelengthSelector();
    void createButtonPanel();
    void updatePlot();

    // Linear region methods
    void setupLinearRegion();
    void updateLinearRegion();
    void removeLinearRegion();
    bool isNearLine(double xCoord, QCPItemLine* line, double threshold = 5.0);
    bool isInsideRegion(double xCoord);

    // UI widgets
    QCustomPlot* m_customPlot;
    QCheckBox* m_wavelengthFilterCheck;
    QDoubleSpinBox* m_minWavelengthSpin;
    QDoubleSpinBox* m_maxWavelengthSpin;
    QPushButton* m_applyBtn;
    QPushButton* m_resetBtn;
    QPushButton* m_clearBtn;
    QLabel* m_infoLabel;

    // Data
    QVector<double> m_wavelengths;
    QVector<float> m_rawData;

    // Filter state
    bool m_filterActive;
    double m_currentMinWl;
    double m_currentMaxWl;
    QString m_currentMode;

    // Linear region items
    QCPItemLine* m_minWlLine;      // Left edge (min wavelength)
    QCPItemLine* m_maxWlLine;      // Right edge (max wavelength)
    QCPItemRect* m_filterRegion;   // Shaded area between lines

    // Dragging state
    bool m_isDraggingMinLine;
    bool m_isDraggingMaxLine;
    bool m_isDraggingRegion;       // Dragging the entire region
    double m_regionDragStartX;     // Mouse X when region drag started
    double m_regionDragStartMin;   // Min wavelength when drag started
    double m_regionDragStartMax;   // Max wavelength when drag started
};

} // namespace ui
} // namespace Map_Spec

#endif // Map_Spec_UI_SPECTRUMWIDGET_H
