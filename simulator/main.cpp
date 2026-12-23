// 智能喂食器设备模拟器
// 作为 TCP 客户端连接 Qt 桌面端服务端，周期上报遥测/心跳，并响应控制命令。
// 消息格式：换行分隔的 JSON（每条消息以 '\n' 结尾）。
#include <QCoreApplication>
#include <QTcpSocket>
#include <QTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QTextStream>
#include <QDateTime>
#include <QHostAddress>
#include <QRandomGenerator>
#include <QDir>
#include <cstdio>
#include <cstdarg>
#include <QVector>
#include <QPair>

class FeederSimulator : public QObject
{
    Q_OBJECT
public:
    FeederSimulator(const QString &host, quint16 port, QObject *parent = nullptr)
        : QObject(parent), m_host(host), m_port(port)
    {
        // 运行日志写入 simulator.log（UTF-8），便于留存通信证据
        QString logPath = QDir::currentPath() + "/simulator.log";
        m_logFile.setFileName(logPath);
        m_logFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);

        m_socket = new QTcpSocket(this);
        connect(m_socket, &QTcpSocket::connected, this, &FeederSimulator::onConnected);
        connect(m_socket, &QTcpSocket::disconnected, this, &FeederSimulator::onDisconnected);
        connect(m_socket, &QTcpSocket::readyRead, this, &FeederSimulator::onReadyRead);
        connect(m_socket, QOverload<QAbstractSocket::SocketError>::of(&QAbstractSocket::error),
                this, &FeederSimulator::onError);

        m_telemetryTimer = new QTimer(this);
        connect(m_telemetryTimer, &QTimer::timeout, this, &FeederSimulator::sendTelemetry);
        m_telemetryTimer->setInterval(2000);

        m_heartbeatTimer = new QTimer(this);
        connect(m_heartbeatTimer, &QTimer::timeout, this, &FeederSimulator::sendHeartbeat);
        m_heartbeatTimer->setInterval(5000);

        m_feedingTimer = new QTimer(this);
        m_feedingTimer->setSingleShot(true);
        connect(m_feedingTimer, &QTimer::timeout, this, &FeederSimulator::completeFeeding);

        m_reconnectTimer = new QTimer(this);
        m_reconnectTimer->setSingleShot(true);
        connect(m_reconnectTimer, &QTimer::timeout, this, &FeederSimulator::connectToHost);
    }

    void start() { connectToHost(); }

private slots:
    void connectToHost()
    {
        out("connecting to %s:%u ...", qPrintable(m_host), m_port);
        m_socket->connectToHost(QHostAddress(m_host), m_port);
    }

    void onConnected()
    {
        out("connected to Qt server.");
        m_telemetryTimer->start();
        m_heartbeatTimer->start();
        // 连接后立即上报一次，便于界面尽快出现数据
        sendHeartbeat();
        sendTelemetry();
    }

    void onDisconnected()
    {
        out("disconnected from server.");
        m_telemetryTimer->stop();
        m_heartbeatTimer->stop();
        m_reconnectTimer->start(2000);
    }

    void onError(QAbstractSocket::SocketError e)
    {
        Q_UNUSED(e);
        out("socket error: %s", qPrintable(m_socket->errorString()));
        m_reconnectTimer->start(2000);
    }

    void onReadyRead()
    {
        m_buffer.append(m_socket->readAll());
        int idx;
        while ((idx = m_buffer.indexOf('\n')) >= 0) {
            QByteArray line = m_buffer.left(idx).trimmed();
            m_buffer.remove(0, idx + 1);
            if (line.isEmpty()) continue;
            QJsonParseError err;
            QJsonDocument doc = QJsonDocument::fromJson(line, &err);
            if (err.error != QJsonParseError::NoError || !doc.isObject()) {
                out("RX (bad json): %s", line.constData());
                continue;
            }
            QJsonObject obj = doc.object();
            out("RX: %s", qPrintable(QString::fromUtf8(doc.toJson(QJsonDocument::Compact))));
            dispatchCommand(obj);
        }
    }

    void sendHeartbeat()
    {
        QJsonObject obj = envelope("heartbeat");
        QJsonObject p; p.insert("status", "online");
        obj.insert("payload", p);
        sendJson(obj);
    }

    void sendTelemetry()
    {
        // 随机游走模拟环境与余量变化
        QRandomGenerator *rng = QRandomGenerator::global();
        m_temperature += (rng->generateDouble() - 0.5) * 0.6;   // ±0.3
        m_humidity    += (rng->generateDouble() - 0.5) * 3.0;   // ±1.5
        if (m_feeding) {
            m_foodLevel -= 0.8;  // 投喂过程中余粮缓慢下降
        } else if (rng->generateDouble() < 0.05) {
            m_waterLevel -= rng->generateDouble() * 0.5; // 偶尔饮水
        }
        m_temperature = qBound(15.0, m_temperature, 40.0);
        m_humidity    = qBound(20.0, m_humidity, 95.0);
        m_foodLevel   = qBound(0.0, m_foodLevel, 100.0);
        m_waterLevel  = qBound(0.0, m_waterLevel, 100.0);

        QJsonObject p;
        p.insert("food_level",  qRound(m_foodLevel * 10.0) / 10.0);
        p.insert("water_level", qRound(m_waterLevel * 10.0) / 10.0);
        p.insert("temperature", qRound(m_temperature * 100.0) / 100.0);
        p.insert("humidity",    qRound(m_humidity * 100.0) / 100.0);
        p.insert("feeding",     m_feeding);

        QJsonObject obj = envelope("telemetry");
        obj.insert("payload", p);
        sendJson(obj);
    }

    void completeFeeding()
    {
        // 容量按 300g 计，amount(g) 对应 amount/3.0 个百分点
        m_foodLevel = qBound(0.0, m_foodLevel - m_pendingFeedAmount / 3.0, 100.0);

        QJsonObject p;
        p.insert("event", "feed_completed");
        p.insert("amount", m_pendingFeedAmount);
        p.insert("cmd_seq", m_pendingFeedSeq); // 回带命令序号，便于 Qt 端配对记录
        p.insert("food_level", qRound(m_foodLevel * 10.0) / 10.0);
        p.insert("result", "ok");
        QJsonObject ev = envelope("event");
        ev.insert("payload", p);
        sendJson(ev);

        // 投喂完成后补发一次遥测，同步余粮；队列中还有任务则继续下一份
        sendTelemetry();
        startNextFeed();
    }

    void dispatchCommand(const QJsonObject &obj)
    {
        QString cmd = obj.value("command").toString();
        QJsonObject params = obj.value("params").toObject();
        int seq = obj.value("seq").toInt(-1);

        if (cmd == "feed") {
            double amount = params.value("amount").toDouble(30.0);
            enqueueFeed(amount, seq);
        } else if (cmd == "set_threshold") {
            m_thresholds = params;
            sendResponse(cmd, seq, true, "阈值已更新");
        } else if (cmd == "get_status") {
            QJsonObject extra;
            extra.insert("food_level", qRound(m_foodLevel * 10.0) / 10.0);
            extra.insert("water_level", qRound(m_waterLevel * 10.0) / 10.0);
            sendResponse(cmd, seq, true, "状态查询成功", extra);
        } else {
            sendResponse(cmd, seq, false, "未知命令: " + cmd);
        }
    }

    // 投喂请求加入队列；空闲则立即开始，忙碌则等待当前投喂完成后依次执行
    void enqueueFeed(double amount, int seq)
    {
        const bool wasIdle = !m_feeding;
        m_feedQueue.append(qMakePair(amount, seq));
        sendResponse("feed", seq, true,
                     wasIdle ? QString("投喂指令已接收，开始投喂 %1g").arg(amount)
                             : QString("投喂指令已接收，已加入投喂队列（前方还有 %1 份）")
                                   .arg(m_feedQueue.size() - 1));
        if (wasIdle)
            startNextFeed();
    }

    void startNextFeed()
    {
        if (m_feedQueue.isEmpty()) {
            m_feeding = false;
            return;
        }
        const QPair<double, int> job = m_feedQueue.takeFirst();
        m_feeding = true;
        m_pendingFeedAmount = job.first;
        m_pendingFeedSeq = job.second;
        m_feedingTimer->start(3000); // 模拟 3 秒投喂过程
    }

    void sendResponse(const QString &command, int cmdSeq, bool ok, const QString &message,
                      const QJsonObject &extra = QJsonObject())
    {
        QJsonObject p;
        p.insert("result", ok ? "ok" : "error");
        p.insert("message", message);
        for (auto it = extra.constBegin(); it != extra.constEnd(); ++it)
            p.insert(it.key(), it.value());

        QJsonObject obj = envelope("response");
        obj.insert("command", command);
        obj.insert("cmd_seq", cmdSeq);
        obj.insert("payload", p);
        sendJson(obj);
    }

    QJsonObject envelope(const QString &msgType)
    {
        QJsonObject obj;
        obj.insert("device_id", "feeder-001");
        obj.insert("msg_type", msgType);
        obj.insert("timestamp", static_cast<qint64>(QDateTime::currentSecsSinceEpoch()));
        obj.insert("seq", ++m_seq);
        return obj;
    }

    void sendJson(const QJsonObject &obj)
    {
        QByteArray data = QJsonDocument(obj).toJson(QJsonDocument::Compact);
        if (m_socket->state() == QAbstractSocket::ConnectedState) {
            m_socket->write(data);
            m_socket->write("\n");
            m_socket->flush();
        }
        out("TX: %s", data.constData());
    }

private:
    void out(const char *fmt, ...)
    {
        char buf[2048];
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(buf, sizeof(buf), fmt, ap);
        va_end(ap);
        QString line = QString("[%1] %2")
                .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"))
                .arg(QString::fromUtf8(buf));
        // 控制台（ASCII 友好）
        std::printf("%s\n", qPrintable(line));
        std::fflush(stdout);
        // 日志文件（UTF-8）
        if (m_logFile.isOpen()) {
            QTextStream ts(&m_logFile);
            ts.setCodec("UTF-8");
            ts << line << "\n";
            ts.flush();
        }
    }

private:
    QTcpSocket *m_socket = nullptr;
    QTimer *m_telemetryTimer = nullptr;
    QTimer *m_heartbeatTimer = nullptr;
    QTimer *m_feedingTimer = nullptr;
    QTimer *m_reconnectTimer = nullptr;
    QFile m_logFile;
    QByteArray m_buffer;

    QString m_host;
    quint16 m_port;

    double m_foodLevel = 72.0;
    double m_waterLevel = 65.0;
    double m_temperature = 26.5;
    double m_humidity = 48.0;
    bool m_feeding = false;
    double m_pendingFeedAmount = 0;
    int m_pendingFeedSeq = -1;
    int m_seq = 0;
    QJsonObject m_thresholds;
    QVector<QPair<double, int> > m_feedQueue; // (份量g, 命令序号) 投喂队列
};

int main(int argc, char *argv[])
{
    QCoreApplication a(argc, argv);

    QString host = "127.0.0.1";
    quint16 port = 8899;
    if (argc >= 2) host = QString::fromLocal8Bit(argv[1]);
    if (argc >= 3) port = static_cast<quint16>(QString::fromLocal8Bit(argv[2]).toUInt());

    FeederSimulator sim(host, port);
    sim.start();
    return a.exec();
}

#include "main.moc"
