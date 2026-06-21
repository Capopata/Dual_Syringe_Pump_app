#include "serialworker.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QDateTime>

SerialWorker::SerialWorker(QObject *parent):QObject(parent){}
SerialWorker::~SerialWorker(){stop();}

void SerialWorker::start(const QString &portName, int baudRate)
{
    // Khởi tạo đối tượng cổng Serial mới
    serial = new QSerialPort(this);
    
    // Cấu hình các thông số truyền thông Serial
    serial->setPortName(portName);                  // Tên cổng COM
    serial->setBaudRate(baudRate);                  // Đặt tốc độ Baud 
    serial->setDataBits(QSerialPort::Data8);        // Độ dài dữ liệu: 8 bit
    serial->setParity(QSerialPort::NoParity);      // Không dùng bit kiểm tra chẵn lẻ
    serial->setStopBits(QSerialPort::OneStop);      // Dùng 1 bit Stop

    // Tắt kiểm soát luồng dữ liệu (Flow Control)
    serial->setFlowControl(QSerialPort::NoFlowControl);
    
    // Thực hiện mở cổng COM ở chế độ cả Đọc và Ghi
    if(!serial->open(QIODevice::ReadWrite)){
        emit errorOccurred(serial->errorString());
        return;
    }
    
    // Tắt các chân tín hiệu bắt tay phần cứng DTR và RTS ngay sau khi mở cổng
    // Việc này ngăn chặn việc board ESP32 bị tự động reset mỗi khi app kết nối
    serial->setDataTerminalReady(false);  // ← tắt ngay sau open
    serial->setRequestToSend(false);      // ← tắt RTS

    // Kết nối sự kiện có dữ liệu mới từ cổng COM tới hàm xử lý đọc buffer
    connect(serial, &QSerialPort::readyRead, this, &SerialWorker::onReadyRead);
}
//Dừng Serial
void SerialWorker::stop(){
    if(serial){
        if(serial->isOpen()) serial->close();
        serial->deleteLater();
        serial = nullptr;
    }
}

// Đọc Serial
void SerialWorker::onReadyRead(){
    buffer.append(serial->readAll());
    int idx;

    // đọc hết tất cả các dòng có trong buffer
    while((idx = buffer.indexOf('\n'))!= -1){
        QByteArray line = buffer.left(idx).trimmed();
        buffer.remove(0, idx +1);
        if(!line.isEmpty())
            parseJson(line);
    }
}
// Gửi dữ liệu từ GUI xuống Serial
void SerialWorker::sendCommand(const QByteArray &cmd) {
    if (serial && serial->isOpen())
        serial->write(cmd + "\n");
}
// Giải mã JSON
void SerialWorker::parseJson(const QByteArray &line){
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(line, &err);
    QJsonObject o = doc.object();
    PumpData d;
    if(err.error != QJsonParseError::NoError || !doc.isObject()) return; // Thêm guard

    if (o.contains("status")) {
        if (o["status"].toString() == "ready")
            emit deviceReady();  // signal mới
        return;
    }

    d.ch          = o["ch"].toInt();
    d.vol_calc    = o["vol_infused"].toDouble();  // đổi từ vol_calc
    d.vol_target  = o["vol_target"].toDouble();
    d.flow_actual = o["flow_measure"].toDouble();
    d.flow_setpoint =o["flow_setpoint"].toDouble();
    d.time_run    = o["time_run"].toDouble();
    d.time_total  = o["time_total"].toDouble();
    d.state       = o["state"].toInt();
    d.steps       = o["steps"].toInt();
    // Xóa delta_deg_cal, delta_deg_meas vì firmware không còn gửi
    d.timestamp_ms = QDateTime::currentMSecsSinceEpoch();
    d.kp = o["kp"].toDouble();
    d.ki = o["ki"].toDouble();
    d.kd = o["kd"].toDouble();
    emit dataReady(d);
}