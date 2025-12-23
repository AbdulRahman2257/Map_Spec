#ifndef Map_Spec_UI_HEATMAPWIDGET_H
#define Map_Spec_UI_HEATMAPWIDGET_H

#include "Map_Spec/ui/Polygon.h"
#include "qcustomplot.h"
#include "Map_Spec/core/ZarrMetadata.h"
#include <QWidget>
#include <QCheckBox>
#include <QComboBox>
#include <QPushButton>
#include <QLabel>
#include <QTextEdit>
#include <QToolButton>
#include <QVector>
#include <QPair>

class QCustomPlot;
class QCPColorMap;
class QCPColorScale;
class QCPItemLine;
class QMouseEvent;
class QHBoxLayout;

namespace Map_Spec {
namespace core {
class ZarrManager;
}

namespace ui {

class VoltageLineEdit;

class HeatmapWidget : public QWidget
{
    Q_OBJECT

public:
    explicit HeatmapWidget(QWidget* parent = nullptr);
    ~HeatmapWidget();

    void setZarrManager(core::ZarrManager* manager);
    void loadHeatmap(double minWl, double maxWl);
    void clearHeatmap();

    void setDrawingMode(bool enabled, const QString& tool = "");
    void clearSelection();

    // Progressive loading for large datasets
    void startProgressiveLoad(int totalRows, int totalCols,
                              double minVx, double maxVx,
                              double minVy, double maxVy);
    void updateProgressiveChunk(const QVector<float>& chunkData,
                                int startRow, int rowCount);
    void finalizeProgressiveLoad();
    void cancelProgressiveLoad();
    void setBackgroundPixel(int x, int y);
    void setColormapMode(bool useContrast);
    void updateMetadataDisplay(const Map_Spec::core::GridInfo& gridInfo,
                               const QVector<qint64>& shape,
                               const QVector<double>& wavelengths);

    void undoLastShape();
    void exportSelectionToCSV(const QString& filepath);
    void cancelCurrentShape();
    void handleDrawingDoubleClick(QMouseEvent* event);
    QSet<QPair<int, int>> getTotalSelection() const;
    QCustomPlot* getCustomPlot() const { return m_customPlot; }

signals:
    void pixelClicked(int x, int y);
    void backgroundPixelSelected(int x, int y);
    void selectionChanged(int numPixels);

    // Forwarded signals from internal handlers
    void onCrosshairToggled(bool checked);
    void onSnapToggled(bool checked);
    void onColorChanged(const QString& color);
    void onResetView();
    void onSelectBackgroundClicked();
    void onSetVoltageClicked();
    void onMouseMove(QMouseEvent* event);
    void onMousePress(QMouseEvent* event);
    void onColorSchemeChanged(int index);

private slots:
    // Handlers for UI events
    void handleCrosshairToggled(bool checked);
    void handleSnapToggled(bool checked);
    void handleColorChanged(const QString& color);
    void handleResetView();
    //void handleSelectBackgroundClicked();
    void handleSetVoltageClicked();
    void handleMouseMove(QMouseEvent* event);
    void handleMousePress(QMouseEvent* event);
    void handleColorSchemeChanged(int index);
    void updateVoltageDisplays(int cellX, int cellY);
    void onXAxisRangeChanged(const QCPRange& newRange);

private:
    // UI setup methods
    void setupUi();
    void createControlPanel(QHBoxLayout* controlLayout);
    void createPlotArea();
    QWidget* createCoordinatePanel();
    QWidget* createVoltagePanel();
    void createMetadataPanel();
    void setupColorMap();

    // Heatmap rendering
    void renderHeatmap(const QVector<float>& data, int rows, int cols);

    // Crosshair management
    void updateCrosshairPosition(double x, double y);
    void updateCrosshairVisibility();

    // voltage axis methods
    void setupVoltageAxisLabels();

    // pixel rect
    void updateSelectionRectangle(int cellX, int cellY);

    QColor getCrosshairColor() const;
    Qt::PenStyle getCrosshairStyle() const;

    // === Control panel widgets ===
    QCheckBox* m_crosshairCheck;
    QCheckBox* m_snapCheck;
    QComboBox* m_colorCombo;
    QComboBox* m_styleCombo;
    QComboBox* m_colorSchemeCombo;
    QPushButton* m_resetBtn;


    // === Coordinate panel widgets ===
    QLabel* m_coordLabel;
    QLabel* m_valueLabel;

    // === Voltage panel widgets ===
    VoltageLineEdit* m_voltageXLineEdit;
    VoltageLineEdit* m_voltageYLineEdit;
    QToolButton* m_setVoltageBtn;

    // === QCustomPlot widgets ===
    QCustomPlot* m_customPlot;
    QCPColorMap* m_colorMap;
    QCPColorScale* m_colorScale;
    QCPItemLine* m_vLine;  // Crosshair vertical
    QCPItemLine* m_hLine;  // Crosshair horizontal

    // === Metadata ===
    QTextEdit* m_metadataText;

    // === Data ===
    core::ZarrManager* m_zarrManager;
    int m_dataRows;
    int m_dataCols;
    QVector<float> m_currentHeatmapData;

    // === Progressive loading state ===
    bool m_isProgressiveLoading;
    int m_progressiveTotalRows;
    int m_progressiveTotalCols;
    double m_progressiveMinVx;
    double m_progressiveMaxVx;
    double m_progressiveMinVy;
    double m_progressiveMaxVy;

    // pixel rect
    QCPItemRect* m_selectionRect;
    QCPItemRect* m_backgroundRect;

    void setupViridisColormap();
    void setupDivergingColormap();

    bool m_isContrastMode = false;

    // === Drawing system ===
    struct Shape {
        enum Type { Rectangle, Line, Polygon };

        Type type;
        QVector<QPointF> vertices;
        QCPAbstractItem* visualItem;
        QSet<QPair<int, int>> selectedPixels;  // Cached pixel selection

        Shape() : type(Rectangle), visualItem(nullptr) {}
    };

    bool m_isDrawingMode = false;
    QString m_currentTool;  // "rectangle", "line", "polygon"
    bool m_isDrawingActive = false;  // Currently drawing a shape

    QVector<Shape> m_shapes;
    Shape m_currentShape;
    QVector<QPointF> m_tempVertices;  // Vertices being drawn

    // Preview items (shown during drawing)
    QCPItemRect* m_previewRect = nullptr;
    QCPItemLine* m_previewLine = nullptr;
    Polygon* m_previewPolygon = nullptr;

    // Drawing methods
    void handleDrawingClick(QMouseEvent* event);
    void handleDrawingMove(QMouseEvent* event);
    void finalizCurrentShape();
    void calculateShapeSelection(Shape& shape);
    bool isPointInPolygon(const QPointF& point, const QVector<QPointF>& polygon) const;
    QSet<QPair<int, int>> getLinePixels(const QPointF& start, const QPointF& end) const;

    // Selection management
    void updateSelectionVisual();





protected:
    bool eventFilter(QObject* obj, QEvent* event) override;
};

} // namespace ui
} // namespace Map_Spec

#endif // Map_Spec_UI_HEATMAPWIDGET_H
