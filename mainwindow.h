#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSplitter>
#include <QToolBar>
#include <QRadioButton>
#include <QButtonGroup>
#include <QToolButton>
#include <QFileDialog>
#include <QKeyEvent>
#include <qprogressdialog.h>
#include "Map_Spec/core/ZarrManager.h"

namespace Map_Spec {
namespace ui {
class HeatmapWidget;
class SpectrumWidget;
}
}

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    // Menu actions
    void onOpenFile();
    void onCloseFile();
    void onAbout();

    // Toolbar actions
    void onViewModeChanged();
    void onDrawingModeChanged();
    //void onDisplayModeChanged(bool sameWindow);

    // Widget interactions
    void onPixelClicked(int x, int y);
    void onWavelengthRangeChanged(double minWl, double maxWl);

    // drawing tool slots
    void onToolSelected(const QString& tool);
    void onClearSelection();
    void onUndoLastShape();
    void onExportSelection();
    void onHeatmapProgress(int percent);
    void onHeatmapFinished(QVector<float> finalHeatmap);
    void onContrastHeatmapFinished(QVector<float> finalHeatmap);
    void onHeatmapError(QString errorMsg);
    void onLoadCancelled();

    void onSpectrumModeChanged(int id);
    void onHeatmapModeChanged(int id);
    void onSelectBackgroundClicked();

private:
    void setupMenuBar();
    void setupToolBar();
    void createDrawingToolsSection(QToolBar* toolbar);
    void setupCentralWidget();
    void setupStatusBar();
    void loadStyleSheet();

    void loadZarrFile(const QString& path);
    void closeZarrFile();
    void loadHeatmap(double minWl, double maxWl);
    void loadHeatmapAsync();
    void loadHeatmapAsyncFiltered(double minWl, double maxWl);
    void loadContrastHeatmapAsync();
    void displayCachedContrastHeatmap();
    void displayRawHeatmap();
    void showLoadSuccessDialog();

    enum class SpectrumMode { Raw = 0, Background = 1, Contrast = 2 };
    enum class HeatmapMode { Raw = 0, Contrast = 1 };

    // Spectrum display methods
    void displayRawSpectrum(int x, int y);
    void displayBackgroundSpectrum();
    void displayContrastSpectrum(int x, int y);

    // Helper methods
    void updateStatusBarInfo();
    void enableBackgroundModes(bool enable);
    void setupKeyboardShortcuts();

    // UI Components
    QSplitter* m_splitter;
    Map_Spec::ui::HeatmapWidget* m_heatmapWidget;
    Map_Spec::ui::SpectrumWidget* m_spectrumWidget;

    // Toolbar widgets
    QRadioButton* m_viewModeBtn;
    QRadioButton* m_drawingModeBtn;
    QRadioButton* m_sameWindowBtn;
    QRadioButton* m_newWindowBtn;
    QButtonGroup* m_modeGroup;
    QButtonGroup* m_displayGroup;

    // Drawing toolbar widgets
    QWidget* m_drawingToolsWidget;
    QToolButton* m_lineToolBtn;
    QToolButton* m_polygonToolBtn;
    QToolButton* m_rectToolBtn;
    QToolButton* m_clearSelectionBtn;
    QToolButton* m_undoBtn;
    QToolButton* m_exportBtn;

    // Data
    Map_Spec::core::ZarrManager* m_zarrManager;
    QString m_currentMode;
    QString m_displayMode;

    // Worker threads for async operations
    Map_Spec::core::HeatmapLoadWorker* m_heatmapWorker;
    Map_Spec::core::HeatmapWithBackgroundLoadWorker* m_backgroundWorker;
    Map_Spec::core::HeatmapWithBackgroundLoadWorker* m_contrastWorker;

    // Progress tracking
    QProgressDialog* m_progressDialog;

    // Mode control widgets
    QButtonGroup* m_spectrumModeGroup;
    QRadioButton* m_rawSpectrumRadio;
    QRadioButton* m_backgroundSpectrumRadio;
    QRadioButton* m_contrastSpectrumRadio;

    QButtonGroup* m_heatmapModeGroup;
    QRadioButton* m_rawHeatmapRadio;
    QRadioButton* m_contrastHeatmapRadio;

    QPushButton* m_selectBackgroundBtn;

    // State tracking
    SpectrumMode m_spectrumMode;
    HeatmapMode m_heatmapMode;

    struct BackgroundState {
        bool isSelected = false;
        int x = -1;
        int y = -1;
        QVector<float> spectrum;
        double voltageX = 0.0;
        double voltageY = 0.0;
    } m_background;

    struct LastClickedPixel {
        int x = -1;
        int y = -1;
        double voltageX = 0.0;
        double voltageY = 0.0;
    } m_lastClicked;

    struct HeatmapCache {
        QVector<float> rawData;
        QVector<float> contrastData;
        int bgX = -1;
        int bgY = -1;
        double minWl = 0.0;
        double maxWl = 0.0;
    } m_heatmapCache;


protected:
    void keyPressEvent(QKeyEvent* event) override;

};

#endif // MAINWINDOW_H
