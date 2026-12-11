#pragma once

#include <QObject>
#include <QNetworkAccessManager>
#include <QVariant>
#include <QJsonArray>
#include <QJsonValue>
#include <QTimer>
#include <functional>

class RouterBackend : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString routerUrl READ routerUrl WRITE setRouterUrl NOTIFY settingsChanged)
    Q_PROPERTY(QString password READ password WRITE setPassword NOTIFY settingsChanged)
    Q_PROPERTY(QString salt READ salt WRITE setSalt NOTIFY settingsChanged)
    Q_PROPERTY(QString cellularInterface READ cellularInterface WRITE setCellularInterface NOTIFY settingsChanged)
    Q_PROPERTY(int pollIntervalMs READ pollIntervalMs WRITE setPollIntervalMs NOTIFY settingsChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY pausedChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY statusChanged)
    Q_PROPERTY(QString operatorName READ operatorName NOTIFY statusChanged)
    Q_PROPERTY(QString network READ network NOTIFY statusChanged)
    Q_PROPERTY(QString band READ band NOTIFY statusChanged)
    Q_PROPERTY(QString frequency READ frequency NOTIFY statusChanged)
    Q_PROPERTY(QString ip READ ip NOTIFY statusChanged)
    Q_PROPERTY(QVariant rsrp READ rsrp NOTIFY statusChanged)
    Q_PROPERTY(QVariant sinr READ sinr NOTIFY statusChanged)
    Q_PROPERTY(int bars READ bars NOTIFY statusChanged)
    Q_PROPERTY(QString quality READ quality NOTIFY statusChanged)
    Q_PROPERTY(QString lastUpdate READ lastUpdate NOTIFY statusChanged)

public:
    explicit RouterBackend(QObject *parent = nullptr);

    QString routerUrl() const; void setRouterUrl(const QString &value);
    QString password() const; void setPassword(const QString &value);
    QString salt() const; void setSalt(const QString &value);
    QString cellularInterface() const; void setCellularInterface(const QString &value);
    int pollIntervalMs() const; void setPollIntervalMs(int value);
    bool busy() const; bool paused() const; void setPaused(bool value);
    QString errorMessage() const;
    QString operatorName() const; QString network() const; QString band() const;
    QString frequency() const; QString ip() const; QVariant rsrp() const;
    QVariant sinr() const; int bars() const; QString quality() const; QString lastUpdate() const;

    Q_INVOKABLE void refresh();

signals:
    void settingsChanged();
    void busyChanged();
    void pausedChanged();
    void statusChanged();

private:
    using RpcCallback = std::function<void(bool, const QJsonValue &, const QString &, const QString &)>;
    void loadSettings();
    void saveSettings();
    void poll();
    void ensureSalt(std::function<void(bool)> callback);
    void login(std::function<void(bool)> callback);
    void fetchCellular();
    void rpc(const QString &path, const QString &method, const QJsonArray &params,
             const QString &token, RpcCallback callback);
    void setBusy(bool value);
    void setError(const QString &message);
    QString discoverSalt() const;
    static QString loginHash(const QString &password, const QString &salt, const QString &challenge);
    static int signalBars(const QVariant &rsrp);

    QNetworkAccessManager m_network;
    QString m_routerUrl = QStringLiteral("https://192.168.10.1");
    QString m_password;
    QString m_salt;
    QString m_discoveredSalt;
    QString m_cellularInterface = QStringLiteral("4g");
    QString m_token;
    int m_pollIntervalMs = 5000;
    bool m_busy = false;
    bool m_paused = false;
    QString m_errorMessage;
    QString m_operatorName;
    QString m_networkName;
    QString m_band;
    QString m_frequency;
    QString m_ip;
    QVariant m_rsrp;
    QVariant m_sinr;
    int m_bars = 0;
    QString m_quality = QStringLiteral("Unknown");
    QString m_lastUpdate;
    QTimer *m_timer = nullptr;
};
