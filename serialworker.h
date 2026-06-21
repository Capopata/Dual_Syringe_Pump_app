#ifndef SERIALWORKER_H
#define SERIALWORKER_H
#include <QObject>
#include<QSerialPort>

struct PumpData{
    int ch;
    double vol_calc;
    double vol_target;
    double flow_actual;
    double flow_setpoint;
    double time_run;
    double time_total;
    int state;
    int steps;
    qint64 timestamp_ms; // thêm timestamp để vẽ chart
    float kp;
    float ki;
    float kd;

};

class SerialWorker :public QObject{
    //
    Q_OBJECT
public:
    // explicit - khởi tạo con trỏ
    explicit SerialWorker(QObject *parent = nullptr);
    ~SerialWorker();

//từ khóa slots
public slots:
    // sử dụng biến truyền vào là const
    Q_INVOKABLE void start(const QString &portName, int bauRate);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void sendCommand(const QByteArray &cmd);

//Từ khóa signals
signals:
    void dataReady(const PumpData &data);
    void errorOccurred(const QString &msg);
    void deviceReady();
private slots:
    void onReadyRead();
private:
    QSerialPort *serial = nullptr;
    QByteArray buffer;
    void parseJson(const QByteArray &line);
};

#endif // SERIALWORKER_H
