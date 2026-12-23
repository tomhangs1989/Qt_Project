#include "weatherservice.h"

#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QUrl>
#include <QUrlQuery>
#include <QJsonDocument>
#include <QJsonParseError>

WeatherService::WeatherService(QObject *parent) : QObject(parent)
{
    m_nam = new QNetworkAccessManager(this);
    connect(m_nam, &QNetworkAccessManager::finished, this, &WeatherService::onFinished);
}

void WeatherService::fetchWeather()
{
    // Open-Meteo 免费接口，无需 API Key；坐标为广东省（取自 MSN 天气 loc 参数）
    QUrl url("https://api.open-meteo.com/v1/forecast");
    QUrlQuery q;
    q.addQueryItem("latitude", "22.9395");
    q.addQueryItem("longitude", "113.8707");
    q.addQueryItem("current", "temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m");
    q.addQueryItem("daily", "temperature_2m_max,temperature_2m_min,weather_code");
    q.addQueryItem("timezone", "Asia/Shanghai");
    q.addQueryItem("forecast_days", "5");
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, "PetFeederApp/1.0");
    m_nam->get(req);
}

void WeatherService::onFinished(QNetworkReply *reply)
{
    reply->deleteLater();
    if (reply->error() != QNetworkReply::NoError) {
        m_lastError = reply->errorString();
        emit weatherError(m_lastError);
        return;
    }
    QByteArray data = reply->readAll();
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        m_lastError = "天气数据解析失败";
        emit weatherError(m_lastError);
        return;
    }
    emit weatherUpdated(doc.object());
}
