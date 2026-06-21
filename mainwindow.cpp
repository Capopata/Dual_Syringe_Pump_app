#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <limits>
#include <QChartView>
#include <QDateTime>
#include <QTableWidget>
#include <QHeaderView>
#include <QVBoxLayout>
#include <QSplitter>
#include <qserialportinfo.h>
#include <QFileDialog>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QJsonObject>

MainWindow::MainWindow(QWidget *parent)
    :QMainWindow(parent), ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    // ===================== 1. KHỞI TẠO GIAO DIỆN & THÀNH PHẦN ĐỒ HỌA =====================
    //Khởi tạo Giao diện
    spinFlow[0] = ui->spinBox_flow_ch0;
    spinFlow[1] = ui->spinBox_flow_ch1;
    spinVol[0]  = ui->spinBox_vol_ch0;
    spinVol[1]  = ui->spinBox_vol_ch1;

    //Thiết lập kích thước splitter chia cột UI
    ui->splitter_main->setStretchFactor(0, 0);
    ui->splitter_main->setStretchFactor(1, 0);
    ui->splitter_main->setStretchFactor(2, 0);
    ui->splitter_main->setStretchFactor(3, 1);
    ui->splitter_main->setSizes({80, 180, 160, 99999});

    //Thiết lập đường dẫn mặc định nạp firmware
    ui->lineEdit_firmware->setText(
        "D:\\pc\\Documents\\Micropump\\Newversion\\idf\\Dual_Syringe_pump_idf\\build");
    firmwarePath = ui->lineEdit_firmware->text();

    //Lấy thời gian bắt đầu
    t0 = QDateTime::currentMSecsSinceEpoch();

    // Khởi tạo bảng,syringe và Chart
    setupTable();
    setupSyringes();
    setupChart();

    // Dò tìm cổng COM và đưa vào comboBox
    for(auto &infor : QSerialPortInfo::availablePorts())
        ui->comboBox_port->addItem(infor.portName());


    //===================== 2. KHỞI TẠO TIẾN TRÌNH & LUỒNG PHỤ =====================
    workerThread = new QThread(this);
    worker = new SerialWorker();
    worker->moveToThread(workerThread);

    //Giải phóng bộ nhớ worker khi luồng phụ kết thúc
    connect(workerThread, &QThread::finished,
            worker, &QObject::deleteLater);
    //Khởi động luồng phụ
    workerThread->start();

    //===================== 3. KẾT NỐI TÍN HIỆU TỪ LUỒNG SERIAL(Worker) --> GIAO DIỆN=====================
    //Nhận dữ liệu từ serial thread
    connect(worker, &SerialWorker::dataReady,
            this,   &MainWindow::onDataReady);
    //Nhận cảnh báo lỗi cổng COM
    connect(worker, &SerialWorker::errorOccurred,
            this, [this](const QString &msg){
                ui->label_status->setText("Error: " + msg);
                ui->label_status->setStyleSheet("color: orange; font-weight:bold;");
                ui->btn_connect->setChecked(false);
            });
    //Nhận báo thiết bị ESP32 sẵn sàng
    connect(worker, &SerialWorker::deviceReady,
        this, [this](){
            ui->label_status->setText("Connected");
            ui->label_status->setStyleSheet("color: green; font-weight: bold;");
        });
    
    //=================== 4. KẾT NỐI SỰ KIỆN ĐIỀU KHIỂN GIAO DIỆN (UI Events)==================
    // Nút Connect / Disconnect
    connect(ui->btn_connect, &QPushButton::toggled, this, [this](bool checked){
        if (checked) {
            QString port = ui->comboBox_port->currentText();
            int     baud = ui->comboBox_baud->currentText().toInt();
            QMetaObject::invokeMethod(worker, "start",
                                      Qt::QueuedConnection,
                                      Q_ARG(QString, port),
                                      Q_ARG(int, baud));
            //  Quay về connected ngay, bỏ "Connecting..."
            ui->label_status->setText("Connected");
            ui->label_status->setStyleSheet("color: green; font-weight: bold;");
            ui->btn_connect->setText("Disconnect");
            openLogFile();
        } else {
            QMetaObject::invokeMethod(worker, "stop", Qt::QueuedConnection);
            ui->label_status->setText("Disconnected");
            ui->label_status->setStyleSheet("color: red; font-weight: bold;");
            ui->btn_connect->setText("Connect");
            closeLogFile();
        }
    });
    
    //Chọn file firmware
    connect(ui->btn_browse, &QPushButton::clicked, this, [this]{
        firmwarePath = QFileDialog::getOpenFileName(
            this, "Chọn firmware", "",
            "Firmware (*.hex *.bin);;All files (*)");
        if (!firmwarePath.isEmpty())
            ui->lineEdit_firmware->setText(firmwarePath);
    });
    connect(ui->btn_flash, &QPushButton::clicked,
            this, &MainWindow::onFlashClicked);
    // Chuyển đổi Mode hoạt động
    connect(ui->comboBox_mode, QOverload<int>::of(&QComboBox::currentIndexChanged),
            ui->stackedWidget_mode, &QStackedWidget::setCurrentIndex);

    // Nút "START" điều khiển bơm
    connect(ui->btn_start_ch0,    &QPushButton::clicked, this, &MainWindow::onStartClicked);
    connect(ui->btn_start_ch1,    &QPushButton::clicked, this, &MainWindow::onStartClicked);
    connect(ui->btn_start_seq,    &QPushButton::clicked, this, &MainWindow::onStartClicked);
    connect(ui->btn_start_all,    &QPushButton::clicked, this, &MainWindow::onStartClicked);
    connect(ui->btn_start_homing, &QPushButton::clicked, this, &MainWindow::onStartClicked);

    // Nút "STOP" điều khiển bơm
    connect(ui->btn_stop_ch0,    &QPushButton::clicked, this, [this]{ onStopChannel(0);  });
    connect(ui->btn_stop_ch1,    &QPushButton::clicked, this, [this]{ onStopChannel(1);  });
    connect(ui->btn_stop_seq,    &QPushButton::clicked, this, [this]{ onStopChannel(-1); });
    connect(ui->btn_stop_all,    &QPushButton::clicked, this, [this]{ onStopChannel(-1); });
    connect(ui->btn_stop_homing, &QPushButton::clicked, this, [this]{ onStopChannel(-1); });

    //======================= 5.KHỞI CHẠY TIMER CẬP NHẬT ĐỒ HỌA ===============================
    refreshTimer = new QTimer(this);
    connect(refreshTimer, &QTimer::timeout, this, &MainWindow::refreshUI);
    refreshTimer->start(30);
}

MainWindow::~MainWindow()
{
    QMetaObject::invokeMethod(worker, "stop", Qt::BlockingQueuedConnection);
    workerThread ->quit();
    workerThread->wait();
    closeLogFile();
    delete ui;
}



void MainWindow::setupTable(){

    auto *table = ui->tableWidget;
    QStringList headers = {"CH", "Flow (mL/h)", "Vol (mL)", "Target (mL)",
                           "Steps", "State", "Time Run (s)", "Kp", "Ki", "Kd"};

    table->setColumnCount(headers.size());
    table->setRowCount(MAX_CHANNELS);
    table->setHorizontalHeaderLabels(headers);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);

    for (int r = 0; r < MAX_CHANNELS; ++r)
        for (int c = 0; c < headers.size(); ++c)
            table->setItem(r, c, new QTableWidgetItem("—"));
}
// mainwindow.cpp - updateTable bỏ 2 cột Deg:
void MainWindow::updateTable(const PumpData &d){
    int row = qBound(0, d.ch, MAX_CHANNELS - 1);
    auto *table = ui->tableWidget;
    table->item(row, 0)->setText(QString::number(d.ch));
    table->item(row, 1)->setText(QString::number(d.flow_actual, 'f', 3));
    table->item(row, 2)->setText(QString::number(d.vol_calc,  'f', 4));
    table->item(row, 3)->setText(QString::number(d.vol_target,'f', 4));
    table->item(row, 4)->setText(QString::number(d.steps));
    table->item(row, 5)->setText(d.state == 1 ? "RUN" : "STOP");
    table->item(row, 6)->setText(QString::number(d.time_run,  'f', 1));
    table->item(row, 7)->setText(QString::number(d.kp, 'f', 2));
    table->item(row, 8)->setText(QString::number(d.ki, 'f', 2));
    table->item(row, 9)->setText(QString::number(d.kd, 'f', 2));
}
void MainWindow::setupSyringes()
{
    // Trong Qt Designer: thêm QWidget đặt tên "syringeContainer"
    // giữa tableWidget và chartContainer, height ~160px
    auto *layout = new QVBoxLayout(ui->syringeContainer);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(4);

    for (int ch = 0; ch < MAX_CHANNELS; ++ch) {
        m_syringe[ch] = new SyringeWidget(ch, ui->syringeContainer);
        layout->addWidget(m_syringe[ch]);
    }
}
void MainWindow::setupChart()
{
    chart = new QChart();
    chart->setTitle("Flow Rate - Real-time");
    chart->legend()->setVisible(true);
    chart->setAnimationOptions(QChart::NoAnimation);

    // ── 1. Tạo Axis TRƯỚC ──
    axisX = new QValueAxis();
    axisX->setTitleText("Time (s)");
    axisX->setRange(0, 10);

    axisY = new QValueAxis();
    axisY->setTitleText("Flow (mL/h)");
    axisY->setRange(0, 100);

    chart->addAxis(axisX, Qt::AlignBottom);
    chart->addAxis(axisY, Qt::AlignLeft);

    // ── 2. Tạo Series SAU rồi mới attachAxis ──
    static const QColor colors[] = {Qt::blue, Qt::red, Qt::green, Qt::magenta};
    for(int ch = 0; ch < MAX_CHANNELS; ++ch) {
        // Flow actual — nét liền
        flowActualSeries[ch] = new QLineSeries();
        flowActualSeries[ch]->setName(QString("CH%1 Flow Actual").arg(ch + 1));
        flowActualSeries[ch]->setColor(colors[ch]);
        chart->addSeries(flowActualSeries[ch]);
        flowActualSeries[ch]->attachAxis(axisX);
        flowActualSeries[ch]->attachAxis(axisY);

        // Flow setpoint — nét đứt, cùng màu nhưng nhạt hơn
        flowSetpointSeries[ch] = new QLineSeries();
        flowSetpointSeries[ch]->setName(QString("CH%1 Setpoint").arg(ch + 1));
        QPen spPen(colors[ch].lighter(160));
        spPen.setStyle(Qt::DashLine);
        spPen.setWidth(1);
        flowSetpointSeries[ch]->setPen(spPen);
        chart->addSeries(flowSetpointSeries[ch]);
        flowSetpointSeries[ch]->attachAxis(axisX);
        flowSetpointSeries[ch]->attachAxis(axisY);

        // Vol — ẩn mặc định
        volSeries[ch] = new QLineSeries();
        volSeries[ch]->setName(QString("CH%1 Vol").arg(ch + 1));
        volSeries[ch]->setColor(colors[ch]);
        volSeries[ch]->setVisible(false);
        chart->addSeries(volSeries[ch]);
        volSeries[ch]->attachAxis(axisX);
        volSeries[ch]->attachAxis(axisY);
    }

    // ── 3. ChartView ──
    auto *chartView = new QChartView(chart, this);
    chartView->setRenderHint(QPainter::Antialiasing, false);

    auto *layout = new QVBoxLayout(ui->chartContainer);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(chartView);

    fpsTimer.start();
}

void MainWindow::onFlashClicked()
{
    if (firmwarePath.isEmpty()) {
        ui->label_flashStatus->setText(" Chưa chọn thư mục build!");
        return;
    }

    // Ngắt serial nếu đang kết nối
    if (ui->btn_connect->isChecked()) {
        ui->btn_connect->setChecked(false);
    }

    // Đợi 500ms không block UI, rồi mới flash
    QTimer::singleShot(500, this, [this](){
        QString port = ui->comboBox_port->currentText();
        QString batPath = QCoreApplication::applicationDirPath() + "/flash_esp32.bat";

        if (!QFile::exists(batPath)) {
            ui->label_flashStatus->setText(" Không tìm thấy flash_esp32.bat!");
            ui->btn_flash->setEnabled(true);
            return;
        }

        flashProcess = new QProcess(this);
        flashProcess->setProcessChannelMode(QProcess::MergedChannels);
        connect(flashProcess, &QProcess::readyReadStandardOutput,
                this, &MainWindow::onFlashOutput);
        connect(flashProcess,
                QOverload<int,QProcess::ExitStatus>::of(&QProcess::finished),
                this, &MainWindow::onFlashFinished);

        ui->btn_flash->setEnabled(false);
        ui->label_flashStatus->setText(" Đang nạp firmware...");
        flashProcess->start("cmd.exe", { "/c", batPath, port, firmwarePath });
    });
}

void MainWindow::onFlashOutput()
{
    QString out = flashProcess->readAllStandardOutput();
    // Hiển thị dòng cuối cùng lên label (hoặc append vào QTextEdit nếu có)
    QStringList lines = out.split('\n', Qt::SkipEmptyParts);
    if (!lines.isEmpty())
        ui->label_flashStatus->setText(lines.last().trimmed());
}

void MainWindow::onFlashFinished(int exitCode, QProcess::ExitStatus)
{
    ui->btn_flash->setEnabled(true);
    if (exitCode == 0) {
        ui->label_flashStatus->setText(" Nạp thành công!");
        ui->label_flashStatus->setStyleSheet("color: green; font-weight: bold;");
    } else {
        ui->label_flashStatus->setText(
            QString(" Nạp thất bại (exit %1)").arg(exitCode));
        ui->label_flashStatus->setStyleSheet("color: red; font-weight: bold;");
        QTimer::singleShot(3000, this, [this]() {
            // Đặt lại trạng thái ban đầu sau khi đã quan sát xong lỗi
            ui->label_flashStatus->setText("Sẵn sàng nạp...");
            ui->label_flashStatus->setStyleSheet("color: black; font-weight: normal;");
        });
    }
    flashProcess->deleteLater();
    flashProcess = nullptr;
}
void MainWindow::openLogFile()
{
    // Hỏi người dùng chọn thư mục
    QString dir = QFileDialog::getExistingDirectory(
        this, "Chọn thư mục lưu log", QDir::homePath());
    if (dir.isEmpty()) return; // người dùng bấm Cancel → không log

    QString timestamp = QDateTime::currentDateTime()
                            .toString("yyyyMMdd_HHmmss");
    QString path = dir + "/log_" + timestamp + ".csv";

    logFile   = new QFile(path, this);
    logStream = nullptr;

    if (!logFile->open(QIODevice::WriteOnly | QIODevice::Text)) {
        delete logFile; logFile = nullptr;
        ui->label_status->setText("Không tạo được file log!");
        return;
    }

    logStream = new QTextStream(logFile);
    *logStream << "timestamp_ms,time_s,ch,flow_actual,flow_setpoint,"
                  "vol_calc,vol_target,steps,state,time_run,kp,ki,kd\n";
    logStream->flush();
}

void MainWindow::closeLogFile()
{
    if (logStream) { logStream->flush(); delete logStream; logStream = nullptr; }
    if (logFile)   { logFile->close();   delete logFile;   logFile   = nullptr; }
}

void MainWindow::writeLogLine(const PumpData &d, double t_sec)
{
    if (!logStream) return;
    *logStream << d.timestamp_ms                           << ','
               << QString::number(t_sec,        'f', 3)   << ','
               << d.ch                                     << ','
               << QString::number(d.flow_actual,'f', 4)   << ','
               << QString::number(d.flow_setpoint,'f',4)  << ','
               << QString::number(d.vol_calc,   'f', 5)   << ','
               << QString::number(d.vol_target, 'f', 4)   << ','
               << d.steps                                  << ','
               << d.state                                  << ','
               << QString::number(d.time_run,   'f', 2)   << ','
               << QString::number(d.kp,         'f', 2)   << ','
               << QString::number(d.ki,         'f', 2)   << ','
               << QString::number(d.kd,         'f', 2)   << '\n';
    logStream->flush();
}
void MainWindow::sendJson(const QJsonObject &obj) {
    // Thêm \n vào cuối để ESP32 nhận biết kết thúc gói tin
    QByteArray data = QJsonDocument(obj).toJson(QJsonDocument::Compact) ;

    // Thêm dòng này để kiểm tra xem khi bấm nút, lệnh có hiện ra ở tab "Application Output" không
    qDebug() << "Gửi lệnh Serial:" << data;

    QMetaObject::invokeMethod(worker, "sendCommand",
                              Qt::QueuedConnection, Q_ARG(QByteArray, data));
}

void MainWindow::onStartClicked() {
    QPushButton *clickedBtn = qobject_cast<QPushButton*>(sender());
    if (!ui->btn_connect->isChecked()) {
        ui->label_status->setText("Lỗi: Chưa kết nối cổng Serial!");
        ui->label_status->setStyleSheet("color: red; font-weight: bold;");
        return;
    }

    QJsonObject cmd;

    if (clickedBtn == ui->btn_start_ch0) {
        cmd["cmd"]  = "START";
        cmd["mode"] = "INDEP";
        cmd["ch"]   = 0;
        cmd["flow"] = ui->spinBox_flow_ch0->value();
        cmd["vol"]  = ui->spinBox_vol_ch0->value();
    }
    else if (clickedBtn == ui->btn_start_ch1) {
        cmd["cmd"]  = "START";
        cmd["mode"] = "INDEP";   // ✅ thêm
        cmd["ch"]   = 1;
        cmd["flow"] = ui->spinBox_flow_ch1->value();
        cmd["vol"]  = ui->spinBox_vol_ch1->value();
    }
    else if (clickedBtn == ui->btn_start_all) {
        cmd["cmd"]  = "START";
        cmd["mode"] = "SIMUL";
        cmd["flow"] = ui->spinBox_flow_simul->value();
        cmd["vol"]  = ui->spinBox_vol_simul->value();
    }
    else if (clickedBtn == ui->btn_start_seq) {
        cmd["cmd"]      = "START";
        cmd["mode"]     = "SEQ";
        cmd["ch0_flow"] = ui->spinBox_flow_seq_ch0->value();
        cmd["ch0_vol"]  = ui->spinBox_vol_seq_ch0->value();
        cmd["ch1_flow"] = ui->spinBox_flow_seq_ch1->value();
        cmd["ch1_vol"]  = ui->spinBox_vol_seq_ch1->value();
    }
    else if (clickedBtn == ui->btn_start_homing) {
        cmd["cmd"] = "HOME";
        // ✅ dùng findChild — nhất quán với cách tạo widget bằng code
        auto *combo = findChild<QComboBox*>("comboBox_homing_ch");
        int homingCh = combo ? combo->currentIndex() : 0;
        if (homingCh == 1) cmd["ch"] = 0;
        else if (homingCh == 2) cmd["ch"] = 1;
        // homingCh == 0 → không thêm "ch" → firmware home all
    }

    if (!cmd.isEmpty())
        sendJson(cmd);
}

void MainWindow::onStopChannel(int ch) {
    QJsonObject cmd;
    cmd["cmd"] = "STOP";
    if (ch >= 0)      //  ch=-1 → không gửi field "ch" → firmware stop all
        cmd["ch"] = ch;
    sendJson(cmd);
}
//---Nhân data từ serial thread----
void MainWindow::onDataReady(const PumpData &data){

    //Kiểm tra kênh hợp lệ
    int ch = qBound(0, data.ch, MAX_CHANNELS - 1);
    latestData[ch] = data; //lưu gói dữ liệu mới nhận được vào mảng latestData
    hasData[ch] = true;

    // Tính toán thời gian
    double t_sec = (data.timestamp_ms - t0) / 1000.0;
    writeLogLine(data, t_sec);//Ghi data vào log file

    //cập nhật dữ liệu vào chart
    flowActualSeries[ch]->append(t_sec, data.flow_actual);
    flowSetpointSeries[ch]->append(t_sec, data.flow_setpoint);
    volSeries[ch]->append(t_sec, data.vol_calc);

    // Giới hạn số điểm hiển thị trên chart
    if(flowActualSeries[ch]->count()   > CHART_HISTORY) flowActualSeries[ch]->remove(0);
    if(flowSetpointSeries[ch]->count() > CHART_HISTORY) flowSetpointSeries[ch]->remove(0);
    if(volSeries[ch]->count()          > CHART_HISTORY) volSeries[ch]->remove(0);

    //tăng biến đếm gói tin
    packetCount++;
    // báo hiệu có dữ liệu mới cần cập nhật
    dataDirty = true;
}
void MainWindow::refreshUI()
{
    if(!dataDirty) return;
    dataDirty = false;

    for(int ch= 0; ch<MAX_CHANNELS; ++ch)
        if(hasData[ch]) updateTable(latestData[ch]);

    //Tự động cuộn theo trục X theo thời gian thực
    if(axisX){
        double now = (QDateTime::currentMSecsSinceEpoch()-t0)/1000.0;
        axisX->setRange(qMax(0.0, now -15.0), now);
    }
    if(axisY){
        double yMin = std::numeric_limits<double>::max();
        double yMax = std::numeric_limits<double>::lowest();

        for(int ch = 0; ch < MAX_CHANNELS; ++ch){
            if(!flowActualSeries[ch] || flowActualSeries[ch]->count() == 0) continue;
            for(const QPointF &pt : flowActualSeries[ch]->points()){
                yMin = qMin(yMin, pt.y());
                yMax = qMax(yMax, pt.y());
            }
            if (hasData[ch])
                m_syringe[ch]->setProgress(
                    latestData[ch].vol_calc,
                    latestData[ch].vol_target,
                    latestData[ch].flow_actual,
                    latestData[ch].state);

        }

        if(yMax > yMin){
            double margin = (yMax - yMin) * 0.4;   // 20% padding
            if(margin < 0.2) margin = 0.2;        // tránh margin = 0 khi flat line
            axisY->setRange(qMax(0.0, yMin - margin), yMax + margin);
        }
    }
    // ── Đếm fps và packet ──
    frameCount++;
    ui->label_packetCount->setText(QString("Packets: %1").arg(packetCount));
    if (fpsTimer.elapsed() >= 1000) {
        ui->label_fps->setText(QString("UI: %1 fps").arg(frameCount));
        frameCount = 0;
        fpsTimer.restart();
    }

}