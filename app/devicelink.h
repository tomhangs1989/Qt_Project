#ifndef DEVICELINK_H
#define DEVICELINK_H

#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QJsonObject>
#include <QDateTime>
#include <QHash>

// 设备通信层：Qt 端作为 TCP 服务端，接收喂食器模拟器上报，下发控制命令并等待应答。
class DeviceLink : public QObject
{
    Q_OBJECT
public:
    explicit DeviceLink(quint16 port = 8899, QObject *parent = nullptr);
    ~DeviceLink() override;

    bool startListen();
    void stopListen();
    bool isListening() const { return m_listening; }
    bool isDeviceConnected() const;
    QString deviceId() const { return m_deviceId; }
    QString peerAddress() const { return m_peerAddress; }
    QJsonObject currentTelemetry() const { return m_lastTelemetry; }
    QDateTime lastHeartbeat() const { return m_lastHeartbeat; }

    // 下发控制命令；成功返回命令序号 seq（用于与应答/完成事件配对），未连接返回 -1
    int sendCommand(const QString &command, const QJsonObject &params);
    int pendingCommandCount() const { return m_pending.size(); }

signals:
    void listeningChanged(bool listening);
    void deviceConnected(const QString &deviceId, const QString &addr);
    void deviceDisconnected(const QString &deviceId);
    void deviceOffline(const QString &deviceId);
    void telemetryReceived(const QJsonObject &obj);
    void heartbeatReceived(const QJsonObject &obj);
    void eventReceived(const QJsonObject &obj);
    void responseReceived(const QJsonObject &obj);
    void rawMessage(const QString &direction, const QString &text);
    void commandTimeout(int seq, const QString &command);

private slots:
    void onNewConnection();
    void onReadyRead();
    void onClientDisconnected();
    void onWatchdog();

private:
    void dispatchMessage(const QJsonObject &obj);
    void sendJson(const QJsonObject &obj);

    QTcpServer *m_server = nullptr;
    QTcpSocket *m_client = nullptr;
    QByteArray m_buffer;
    QTimer *m_watchdog = nullptr;
    QTimer *m_timeoutCheck = nullptr;

    bool m_listening = false;
    quint16 m_port = 8899;
    int m_seq = 0;
    QString m_deviceId;
    QString m_peerAddress;
    QDateTime m_lastHeartbeat;
    QJsonObject m_lastTelemetry;

    QHash<int, QString> m_pending;       // seq -> command
    QHash<int, QDateTime> m_pendingSent; // seq -> 发送时刻
    int m_watchdogMs = 8000;             // 超过该时长未收到心跳判定离线
    int m_commandTimeoutMs = 3000;       // 命令应答超时
};

#endif // DEVICELINK_H
