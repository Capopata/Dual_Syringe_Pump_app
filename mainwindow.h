#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QThread>
#include <QTimer>
#include <QVector>
#include <QLineSeries>
#include <QChartView>
#include <QValueAxis>
#include <QSerialPort>
#include <QElapsedTimer>
#include <QProcess>
#include <QFileDialog>
#include <QFile>
#include <QTextStream>
#include <QDoubleSpinBox>
#include "serialworker.h"
#include "syringewidget.h"

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

static constexpr int MAX_CHANNELS = 2;
static constexpr int CHART_HISTORY = 200;


class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void onDataReady(const PumpData &data);
    void refreshUI();
    void onBrowseFirmware();
    void onFlashClicked();
    void onFlashOutput();
    void onFlashFinished(int exitCode, QProcess::ExitStatus);
    void onStartClicked();
    void onStopChannel(int ch);   // gọi từ SyringeWidget STOP button

private:
    SyringeWidget *m_syringe[MAX_CHANNELS] = {};

    void setupChart();
    void setupTable();
    void updateTable(const PumpData &data);
    void setupSyringes();

    Ui::MainWindow *ui;
    //--- Serial thread ---
    QThread        *workerThread = nullptr;
    SerialWorker   *worker       = nullptr;

    //--- the latest data form each channel ---
    PumpData       latestData[MAX_CHANNELS];
    bool           hasData[MAX_CHANNELS] = {};

    //---Chart---
    QChart         *chart = nullptr;

    QLineSeries    *flowActualSeries[MAX_CHANNELS]   = {};
    QLineSeries    *flowSetpointSeries[MAX_CHANNELS] = {};
    QLineSeries    *volSeries[MAX_CHANNELS] = {};

    // QLineSeries    *setpointSeries[MAX_CHANNELS] = {};
    QValueAxis     *axisX = nullptr;
    QValueAxis     *axisY = nullptr;
    qint64          t0 = 0;

    //---Refresh timer---
    QTimer         *refreshTimer = nullptr;
    bool           dataDirty = false;

    int            packetCount = 0;
    int            frameCount  = 0;
    QElapsedTimer  fpsTimer;

    // ── Logging ──
    QFile        *logFile   = nullptr;
    QTextStream  *logStream = nullptr;
    void          openLogFile();
    void          closeLogFile();
    void          writeLogLine(const PumpData &d, double t_sec);

    QProcess *flashProcess = nullptr;
    QString   firmwarePath;
    void sendJson(const QJsonObject &obj);
    int  currentMode = 0;  // 0=independent,1=simul,2=seq,3=homing
    int selectedChannel = 0;
    QDoubleSpinBox *spinFlow[2] = {};
    QDoubleSpinBox *spinVol[2]  = {};
};

#endif