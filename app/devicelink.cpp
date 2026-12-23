#include "devicelink.h"

#include <QJsonDocument>
#include <QJsonParseError>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QDebug>

DeviceLink::DeviceLink(quint16 port, QObject *parent) : QObject(parent), m_port(port)
{
    m_server = new QTcpServer(this);
    connect(m_server, &QTcpServer::newConnection, this, &DeviceLink::onNewConnection);

    m_watchdog = new QTimer(this);
    connect(m_watchdog, &QTimer::timeout, this, &DeviceLink::onWatchdog);
    m_watchdog->setInterval(1000);

    m_timeoutCheck = new QTimer(this);
    connect(m_timeoutCheck, &QTimer::timeout, this, [this]() {
        const QDateTime now = QDateTime::currentDateTime();
        QList<int> expired;
        for (auto it = m_pendingSent.begin(); it != m_pendingSent.end(); ++it) {
            if (it.value().msecsTo(now) > m_commandTimeoutMs)
                expired.append(it.key());
        }
        for (int seq : expired) {
            emit commandTimeout(seq, m_pending.value(seq));
            m_pending.remove(seq);
            m_pendingSent.remove(seq);
        }
    });
    m_timeoutCheck->setInterval(500);
}

DeviceLink::~DeviceLink()
{
    stopListen();
}

bool DeviceLink::startListen()
{
    if (!m_server->listen(QHostAddress::LocalHost, m_port)) {
        qWarning() << "listen failed:" << m_server->errorString();
        return false;
    }
    m_listening = true;
    m_watchdog->start();
    m_timeoutCheck->start();
    emit listeningChanged(true);
    return true;
}

void DeviceLink::stopListen()
{
    m_listening = false;
    m_watchdog->stop();
    m_timeoutCheck->stop();
    if (m_client) {
        m_client->disconnectFromHost();
        m_client->deleteLater();
        m_client = nullptr;
    }
    m_server->close();
    emit listeningChanged(false);
}

bool DeviceLink::isDeviceConnected() const
{
    return m_client && m_client->state() == QAbstractSocket::ConnectedState;
}

void DeviceLink::onNewConnection()
{
    if (m_client) {
        // 单设备接入：拒绝多余连接
        QTcpSocket *extra = m_server->nextPendingConnection();
        extra->disconnectFromHost();
        extra->deleteLater();
        return;
    }
    m_client = m_server->nextPendingConnection();
    connect(m_client, &QTcpSocket::readyRead, this, &DeviceLink::onReadyRead);
    connect(m_client, &QTcpSocket::disconnected, this, &DeviceLink::onClientDisconnected);

    m_peerAddress = m_client->peerAddress().toString();
    m_buffer.clear();
    m_deviceId.clear();
    m_lastHeartbeat = QDateTime::currentDateTime();
    emit deviceConnected(m_deviceId, m_peerAddress);
    emit rawMessage("SYS", QString("设备接入: %1").arg(m_peerAddress));
}

void DeviceLink::onReadyRead()
{
    if (!m_client)
        return;
    m_buffer.append(m_client->readAll());
    int idx;
    while ((idx = m_buffer.indexOf('\n')) >= 0) {
        QByteArray line = m_buffer.left(idx).trimmed();
        m_buffer.remove(0, idx + 1);
        if (line.isEmpty())
            continue;
        emit rawMessage("RX", QString::fromUtf8(line));
        QJsonParseError err;
        QJsonDocument doc = QJsonDocument::fromJson(line, &err);
        if (err.error != QJsonParseError::NoError || !doc.isObject()) {
            emit rawMessage("ERR", "无法解析的消息: " + QString::fromUtf8(line.left(120)));
            continue;
        }
        dispatchMessage(doc.object());
    }
}

void DeviceLink::onClientDisconnected()
{
    if (!m_client)
        return;
    QString id = m_deviceId;
    m_deviceId.clear();
    emit rawMessage("SYS", QString("设备断开: %1").arg(m_peerAddress));
    m_client->deleteLater();
    m_client = nullptr;
    m_peerAddress.clear();
    emit deviceDisconnected(id);
}

void DeviceLink::onWatchdog()
{
    if (m_client && m_lastHeartbeat.isValid()) {
        qint64 idle = m_lastHeartbeat.msecsTo(QDateTime::currentDateTime());
        if (idle > m_watchdogMs) {
            emit rawMessage("SYS", QString("心跳超时 %1ms，判定设备离线").arg(idle));
            emit deviceOffline(m_deviceId);
        }
    }
}

void DeviceLink::dispatchMessage(const QJsonObject &obj)
{
    QString deviceId = obj.value("device_id").toString();
    if (m_deviceId.isEmpty() && !deviceId.isEmpty()) {
        m_deviceId = deviceId;
        emit deviceConnected(deviceId, m_peerAddress);
    }
    QString type = obj.value("msg_type").toString();

    if (type == "telemetry") {
        m_lastTelemetry = obj.value("payload").toObject();
        m_lastHeartbeat = QDateTime::currentDateTime();
        emit telemetryReceived(obj);
    } else if (type == "heartbeat") {
        m_lastHeartbeat = QDateTime::currentDateTime();
        emit heartbeatReceived(obj);
    } else if (type == "event") {
        m_lastHeartbeat = QDateTime::currentDateTime();
        emit eventReceived(obj);
    } else if (type == "response") {
        m_lastHeartbeat = QDateTime::currentDateTime();
        int cmdSeq = obj.value("cmd_seq").toInt(-1);
        if (cmdSeq >= 0) {
            m_pending.remove(cmdSeq);
            m_pendingSent.remove(cmdSeq);
        }
        emit responseReceived(obj);
    }
}

bool DeviceLink::sendCommand(const QString &command, const QJsonObject &params)
{
    if (!isDeviceConnected())
        return false;
    int seq = ++m_seq;
    QJsonObject obj;
    obj.insert("device_id", m_deviceId.isEmpty() ? "feeder-001" : m_deviceId);
    obj.insert("command", command);
    obj.insert("params", params);
    obj.insert("seq", seq);
    sendJson(obj);
    m_pending.insert(seq, command);
    m_pendingSent.insert(seq, QDateTime::currentDateTime());
    return true;
}

void DeviceLink::sendJson(const QJsonObject &obj)
{
    if (!m_client)
        return;
    QByteArray data = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    m_client->write(data);
    m_client->write("\n");
    m_client->flush();
    emit rawMessage("TX", QString::fromUtf8(data));
}
