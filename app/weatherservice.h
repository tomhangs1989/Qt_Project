#ifndef WEATHERSERVICE_H
#define WEATHERSERVICE_H

#include <QObject>
#include <QJsonObject>

class QNetworkAccessManager;
class QNetworkReply;

// 真实天气服务：通过 QNetworkAccessManager 拉取 Open-Meteo 免费天气接口，
// 返回当前位置（广东省）的实时温湿度/风速与 5 日预报。
class WeatherService : public QObject
{
    Q_OBJECT
public:
    explicit WeatherService(QObject *parent = nullptr);

    void fetchWeather();
    QString lastError() const { return m_lastError; }

signals:
    void weatherUpdated(const QJsonObject &data);
    void weatherError(const QString &msg);

private slots:
    void onFinished(QNetworkReply *reply);

private:
    QNetworkAccessManager *m_nam = nullptr;
    QString m_lastError;
};

#endif // WEATHERSERVICE_H
