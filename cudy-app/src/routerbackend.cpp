#include "routerbackend.h"

#include <QCryptographicHash>
#include <QColor>
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDateTime>
#include <QHash>
#include <QLocale>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QSslError>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>

namespace {
const QString authPath = QStringLiteral("/cgi-bin/luci/rpc/auth");
const QString appPath = QStringLiteral("/cgi-bin/luci/rpc/app");

QVariant numberOrNull(const QJsonValue &value)
{
    if (value.isNull() || value.isUndefined()) return {};
    bool ok = false;
    const double n = value.toVariant().toDouble(&ok);
    return ok && qIsFinite(n) ? QVariant(n) : QVariant();
}

QString rpcError(const QJsonObject &error)
{
    const int code = error.value(QStringLiteral("code")).toInt();
    if (code == -32003) return QStringLiteral("Router rejected authentication");
    if (code == -32601) return QStringLiteral("Not supported by this firmware");
    return QStringLiteral("Router RPC failed (code %1)").arg(code);
}

QString normalizedKey(QString key)
{
    key.remove(QLatin1Char('_'));
    key.remove(QLatin1Char('-'));
    key.remove(QLatin1Char(' '));
    return key.toLower();
}

QString scalarString(const QJsonValue &value)
{
    if (value.isString()) return value.toString().trimmed();
    if (value.isDouble()) return QString::number(value.toDouble());
    return {};
}

QString findJsonField(const QJsonValue &value, const QString &wantedKey, int depth = 0)
{
    if (depth > 8) return {};
    if (value.isObject()) {
        const QJsonObject object = value.toObject();
        for (auto it = object.begin(); it != object.end(); ++it) {
            if (normalizedKey(it.key()) == wantedKey) {
                const QString result = scalarString(it.value());
                if (!result.isEmpty()) return result;
            }
        }
        for (auto it = object.begin(); it != object.end(); ++it) {
            const QString result = findJsonField(it.value(), wantedKey, depth + 1);
            if (!result.isEmpty()) return result;
        }
    } else if (value.isArray()) {
        for (const QJsonValue &item : value.toArray()) {
            const QString result = findJsonField(item, wantedKey, depth + 1);
            if (!result.isEmpty()) return result;
        }
    }
    return {};
}

QString decodeAvahiText(QString value)
{
    QString decoded;
    for (qsizetype i = 0; i < value.size(); ++i) {
        if (value.at(i) == QLatin1Char('\\') && i + 3 < value.size()) {
            bool ok = false;
            const int code = value.mid(i + 1, 3).toInt(&ok, 10);
            if (ok) { decoded.append(QChar(code)); i += 3; continue; }
        }
        decoded.append(value.at(i));
    }
    return decoded;
}
}

RouterBackend::RouterBackend(QObject *parent) : QObject(parent), m_timer(new QTimer(this)),
    m_windowSaveTimer(new QTimer(this))
{
    loadSettings();
    m_timer->setInterval(m_pollIntervalMs);
    connect(m_timer, &QTimer::timeout, this, &RouterBackend::poll);
    m_timer->start();
    m_windowSaveTimer->setSingleShot(true);
    m_windowSaveTimer->setInterval(300);
    connect(m_windowSaveTimer, &QTimer::timeout, this, &RouterBackend::persistWindowSize);
    connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, [this] {
        m_windowSaveTimer->stop();
        persistWindowSize();
    });
    QTimer::singleShot(0, this, &RouterBackend::poll);
}

void RouterBackend::loadSettings()
{
    QSettings s;
    m_routerUrl = s.value("routerUrl", m_routerUrl).toString();
    m_password = s.value("password").toString();
    m_salt = s.value("salt").toString();
    m_cellularInterface = s.value("cellularInterface", m_cellularInterface).toString();
    m_pollIntervalMs = qBound(1000, s.value("pollIntervalMs", m_pollIntervalMs).toInt(), 3600000);
    m_rsrpColor = s.value("rsrpColor", m_rsrpColor).toString();
    m_sinrColor = s.value("sinrColor", m_sinrColor).toString();
    if (!QColor(m_rsrpColor).isValid()) m_rsrpColor = QStringLiteral("#e6b800");
    if (!QColor(m_sinrColor).isValid()) m_sinrColor = QStringLiteral("#3396ff");
    m_windowWidth = qMax(340, s.value("windowWidth", m_windowWidth).toInt());
    m_windowHeight = qMax(250, s.value("windowHeight", m_windowHeight).toInt());
}

void RouterBackend::saveSettings()
{
    QSettings s;
    s.setValue("routerUrl", m_routerUrl);
    s.setValue("password", m_password);
    s.setValue("salt", m_salt);
    s.setValue("cellularInterface", m_cellularInterface);
    s.setValue("pollIntervalMs", m_pollIntervalMs);
    s.setValue("rsrpColor", m_rsrpColor);
    s.setValue("sinrColor", m_sinrColor);
}

QString RouterBackend::routerUrl() const { return m_routerUrl; }
QString RouterBackend::routerModel() const { return m_routerModel; }
QString RouterBackend::firmwareVersion() const { return m_firmwareVersion; }
void RouterBackend::setRouterUrl(const QString &value)
{
    if (m_routerUrl == value) return;
    m_routerUrl = value;
    m_token.clear();
    m_discoveredSalt.clear();
    m_history.clear();
    m_routerModel.clear();
    m_firmwareVersion.clear();
    m_metadataLoaded = false;
    saveSettings();
    emit settingsChanged();
    emit statusChanged();
    emit historyChanged();
}
QString RouterBackend::password() const { return m_password; }
void RouterBackend::setPassword(const QString &value) { if (m_password == value) return; m_password = value; m_token.clear(); saveSettings(); emit settingsChanged(); }
QString RouterBackend::salt() const { return m_salt; }
void RouterBackend::setSalt(const QString &value) { if (m_salt == value) return; m_salt = value; m_token.clear(); m_discoveredSalt.clear(); saveSettings(); emit settingsChanged(); }
QString RouterBackend::cellularInterface() const { return m_cellularInterface; }
void RouterBackend::setCellularInterface(const QString &value)
{
    if (m_cellularInterface == value) return;
    m_cellularInterface = value;
    m_history.clear();
    saveSettings();
    emit settingsChanged();
    emit historyChanged();
}

int RouterBackend::pollIntervalMs() const { return m_pollIntervalMs; }
QString RouterBackend::rsrpColor() const { return m_rsrpColor; }
void RouterBackend::setRsrpColor(const QString &value)
{
    if (!QColor(value).isValid() || m_rsrpColor == value) return;
    m_rsrpColor = value;
    saveSettings();
    emit settingsChanged();
}
QString RouterBackend::sinrColor() const { return m_sinrColor; }
void RouterBackend::setSinrColor(const QString &value)
{
    if (!QColor(value).isValid() || m_sinrColor == value) return;
    m_sinrColor = value;
    saveSettings();
    emit settingsChanged();
}
void RouterBackend::setPollIntervalMs(int value)
{
    value = qBound(1000, value, 3600000);
    if (m_pollIntervalMs == value) return;
    m_pollIntervalMs = value;
    m_timer->setInterval(value);
    saveSettings();
    emit settingsChanged();
}
bool RouterBackend::busy() const { return m_busy; }
bool RouterBackend::paused() const { return m_paused; }
void RouterBackend::setPaused(bool value)
{
    if (m_paused == value) return;
    m_paused = value;
    emit pausedChanged();
    if (!value) poll();
}
QString RouterBackend::errorMessage() const { return m_errorMessage; }
QString RouterBackend::operatorName() const { return m_operatorName; }
QString RouterBackend::network() const { return m_networkName; }
QString RouterBackend::band() const { return m_band; }
QString RouterBackend::frequency() const { return m_frequency; }
QString RouterBackend::ip() const { return m_ip; }
QVariant RouterBackend::rsrp() const { return m_rsrp; }
QVariant RouterBackend::sinr() const { return m_sinr; }
int RouterBackend::bars() const { return m_bars; }
QString RouterBackend::quality() const { return m_quality; }
QString RouterBackend::lastUpdate() const { return m_lastUpdate; }
QVariantList RouterBackend::history() const { return m_history; }

void RouterBackend::setBusy(bool value)
{
    if (m_busy == value) return;
    m_busy = value;
    emit busyChanged();
}
void RouterBackend::setError(const QString &message)
{
    m_errorMessage = message;
    setBusy(false);
    emit statusChanged();
}

QString RouterBackend::loginHash(const QString &password, const QString &salt, const QString &challenge)
{
    auto hash = [](const QByteArray &input) {
        return QCryptographicHash::hash(input, QCryptographicHash::Sha256).toHex();
    };
    return QString::fromLatin1(hash(hash((password + salt).toUtf8()) + challenge.toUtf8()));
}

QString RouterBackend::discoverSalt()
{
    QProcess process;
    process.start(QStringLiteral("avahi-browse"), {QStringLiteral("-rtp"), QStringLiteral("_http._tcp")});
    if (!process.waitForStarted(1500) || !process.waitForFinished(4000)) {
        process.kill();
        return {};
    }
    const QString host = QUrl(m_routerUrl).host();
    const QString output = QString::fromUtf8(process.readAllStandardOutput());
    for (const QString &line : output.split(QLatin1Char('\n'))) {
        if (!line.startsWith(QLatin1Char('='))) continue;
        const QStringList fields = line.split(QLatin1Char(';'));
        if (fields.size() < 10 || fields.at(7) != host) continue;
        const QString joined = fields.mid(9).join(QLatin1Char(';'));
        QString result;
        const QRegularExpression quotedValue(QStringLiteral("\"([^\"]*)\""));
        auto matches = quotedValue.globalMatch(joined);
        while (matches.hasNext()) {
            const QString entry = matches.next().captured(1);
            const qsizetype separator = entry.indexOf(QLatin1Char('='));
            if (separator < 0) continue;
            const QString key = normalizedKey(entry.left(separator).trimmed());
            const QString value = decodeAvahiText(entry.mid(separator + 1));
            if (key == QStringLiteral("salt")) result = value;
            if (m_routerModel.isEmpty()
                && (key == QStringLiteral("model") || key == QStringLiteral("modelname")
                    || key == QStringLiteral("devicemodel") || key == QStringLiteral("product")
                    || key == QStringLiteral("productname"))) {
                m_routerModel = value;
            }
            if (m_firmwareVersion.isEmpty()
                && (key == QStringLiteral("firmware") || key == QStringLiteral("firmwareversion")
                    || key == QStringLiteral("fwversion") || key == QStringLiteral("fwver")
                    || key == QStringLiteral("softwareversion") || key == QStringLiteral("version"))) {
                m_firmwareVersion = value;
            }
        }
        if (!m_routerModel.isEmpty() || !m_firmwareVersion.isEmpty()) emit statusChanged();
        return result;
    }
    return {};
}

void RouterBackend::captureMetadata(const QJsonValue &value)
{
    bool changed = false;
    if (m_routerModel.isEmpty()) {
        const QStringList keys{QStringLiteral("model"), QStringLiteral("modelname"),
                               QStringLiteral("devicemodel"), QStringLiteral("hardwaremodel"),
                               QStringLiteral("productname"), QStringLiteral("product")};
        for (const QString &key : keys) {
            m_routerModel = findJsonField(value, key);
            if (!m_routerModel.isEmpty()) { changed = true; break; }
        }
    }
    if (m_firmwareVersion.isEmpty()) {
        const QStringList keys{QStringLiteral("firmwareversion"), QStringLiteral("fwversion"),
                               QStringLiteral("fwver"), QStringLiteral("softwareversion"),
                               QStringLiteral("firmware"), QStringLiteral("version")};
        for (const QString &key : keys) {
            m_firmwareVersion = findJsonField(value, key);
            if (!m_firmwareVersion.isEmpty()) { changed = true; break; }
        }
    }
    if (changed) emit statusChanged();
}

void RouterBackend::ensureSalt(std::function<void(bool)> callback)
{
    if (!m_salt.trimmed().isEmpty()) { callback(true); return; }
    if (!m_discoveredSalt.isEmpty()) { callback(true); return; }
    m_discoveredSalt = discoverSalt();
    if (m_discoveredSalt.isEmpty()) {
        setError(QStringLiteral("Could not find router login salt. Enter it in Settings or install avahi-utils."));
        callback(false);
        return;
    }
    callback(true);
}

void RouterBackend::rpc(const QString &path, const QString &method, const QJsonArray &params,
                        const QString &token, RpcCallback callback)
{
    QUrl url(m_routerUrl.trimmed());
    url.setPath(url.path().remove(QRegularExpression("/+$")) + path);
    if (!token.isEmpty()) {
        QUrlQuery query(url);
        query.addQueryItem(QStringLiteral("auth"), token);
        url.setQuery(query);
    }
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setTransferTimeout(10000);
    QJsonObject body{{QStringLiteral("method"), method}, {QStringLiteral("params"), params}};
    QNetworkReply *reply = m_network.post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::sslErrors, reply, [reply](const QList<QSslError> &) { reply->ignoreSslErrors(); });
    connect(reply, &QNetworkReply::finished, this, [this, reply, callback = std::move(callback)] {
        const QByteArray data = reply->readAll();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QString setCookie = QString::fromLatin1(reply->rawHeader("Set-Cookie"));
        if (reply->error() != QNetworkReply::NoError && status == 0) {
            callback(false, {}, reply->errorString(), {});
            reply->deleteLater();
            return;
        }
        if (status == 401 || status == 403) {
            callback(false, {}, QStringLiteral("Router rejected authentication"), {});
            reply->deleteLater();
            return;
        }
        if (status < 200 || status >= 300) {
            callback(false, {}, status ? QStringLiteral("Router answered HTTP %1").arg(status)
                                       : reply->errorString(), {});
            reply->deleteLater();
            return;
        }
        QJsonParseError parseError;
        const QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
        if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
            callback(false, {}, QStringLiteral("Router returned invalid JSON"), {});
            reply->deleteLater();
            return;
        }
        const QJsonObject object = doc.object();
        if (object.contains(QStringLiteral("error")) && !object.value(QStringLiteral("error")).isNull()) {
            callback(false, {}, rpcError(object.value(QStringLiteral("error")).toObject()), {});
            reply->deleteLater();
            return;
        }
        captureMetadata(object);
        const QString token = QRegularExpression(QStringLiteral("(?:sysauth|stok)=([^;]+)")).match(setCookie).captured(1);
        callback(true, object.value(QStringLiteral("result")), {}, token);
        reply->deleteLater();
    });
}

void RouterBackend::login(std::function<void(bool)> callback)
{
    rpc(authPath, QStringLiteral("token"), {}, {}, [this, callback](bool ok, const QJsonValue &challenge,
                                                                    const QString &error, const QString &) {
        if (!ok) { setError(error); callback(false); return; }
        const QString challengeString = challenge.toString();
        if (challengeString.isEmpty() || QRegularExpression(QStringLiteral("^0+$")).match(challengeString).hasMatch()) {
            setError(QStringLiteral("Router returned an invalid challenge")); callback(false); return;
        }
        const QString effectiveSalt = m_salt.trimmed().isEmpty() ? m_discoveredSalt : m_salt.trimmed();
        const QString hash = loginHash(m_password, effectiveSalt, challengeString);
        rpc(authPath, QStringLiteral("login"), {QStringLiteral("admin"), hash}, {},
            [this, callback](bool loginOk, const QJsonValue &result, const QString &loginError, const QString &cookie) {
                if (!loginOk) { setError(loginError); callback(false); return; }
                m_token = !cookie.isEmpty() ? cookie : result.toString();
                if (m_token.size() < 10) { m_token.clear(); setError(QStringLiteral("Login failed; check password and salt")); callback(false); return; }
                callback(true);
            });
    });
}

void RouterBackend::poll()
{
    if (m_paused || m_busy) return;
    if (m_routerUrl.trimmed().isEmpty() || m_password.isEmpty()) {
        setError(QStringLiteral("Set router URL and password in Settings"));
        return;
    }
    if (m_cellularInterface.trimmed().isEmpty()) {
        setError(QStringLiteral("Set a cellular interface in Settings"));
        return;
    }
    setBusy(true);
    ensureSalt([this](bool ok) {
        if (!ok) return;
        if (!m_token.isEmpty()) {
            if (m_metadataLoaded) fetchCellular();
            else fetchSystemInfo();
            return;
        }
        login([this](bool loggedIn) { if (loggedIn) fetchSystemInfo(); });
    });
}

void RouterBackend::refresh() { if (m_busy) return; poll(); }

QVariantMap RouterBackend::windowSize() const
{
    return {{QStringLiteral("width"), m_windowWidth}, {QStringLiteral("height"), m_windowHeight}};
}

void RouterBackend::saveWindowSize(int width, int height)
{
    m_windowWidth = qMax(340, width);
    m_windowHeight = qMax(250, height);
    m_windowSaveTimer->start();
}

void RouterBackend::persistWindowSize()
{
    QSettings s;
    s.setValue("windowWidth", m_windowWidth);
    s.setValue("windowHeight", m_windowHeight);
}

void RouterBackend::fetchSystemInfo()
{
    rpc(appPath, QStringLiteral("system.info"), {}, m_token,
        [this](bool ok, const QJsonValue &result, const QString &, const QString &) {
            if (ok) captureMetadata(result);
            m_metadataLoaded = true;
            fetchCellular();
        });
}

void RouterBackend::fetchCellular()
{
    rpc(appPath, QStringLiteral("cellular.getstatus"), {m_cellularInterface.trimmed()}, m_token,
        [this](bool ok, const QJsonValue &result, const QString &error, const QString &) {
            if (!ok) {
                if (error == QStringLiteral("Router rejected authentication")) {
                    m_token.clear();
                    login([this](bool loggedIn) { if (loggedIn) fetchCellular(); });
                    return;
                }
                setError(error);
                return;
            }
            if (!result.isObject()) { setError(QStringLiteral("Unexpected cellular status response")); return; }
            const QJsonObject raw = result.toObject();
            m_operatorName = raw.value(QStringLiteral("reg_status")).toString();
            m_networkName = raw.value(QStringLiteral("net")).toString();
            m_ip = raw.value(QStringLiteral("inetip")).toString();
            m_band = raw.value(QStringLiteral("band")).toString();
            QString bandNumber = m_band;
            if (bandNumber.startsWith(QLatin1Char('B'), Qt::CaseInsensitive)) bandNumber.remove(0, 1);
            static const QHash<QString, QString> frequencies{
                {"1", "2100 MHz"}, {"3", "1800 MHz"}, {"7", "2600 MHz"},
                {"8", "900 MHz"}, {"20", "800 MHz"}, {"28", "700 MHz"},
                {"32", "1500 MHz (downlink only)"}, {"38", "2600 MHz"},
                {"40", "2300 MHz"}, {"41", "2500 MHz"}, {"42", "3500 MHz"}
            };
            m_frequency = frequencies.value(bandNumber);
            m_rsrp = numberOrNull(raw.value(QStringLiteral("rsrp")));
            m_sinr = numberOrNull(raw.value(QStringLiteral("sinr")));
            m_bars = signalBars(m_rsrp);
            static const QStringList levels{QStringLiteral("Very poor"), QStringLiteral("Poor"),
                                            QStringLiteral("Fair"), QStringLiteral("Good"),
                                            QStringLiteral("Excellent")};
            m_quality = m_rsrp.isValid() ? levels.at(m_bars) : QStringLiteral("Unknown");
            const QDateTime updatedAt = QDateTime::currentDateTime();
            const QLocale locale;
            m_lastUpdate = locale.toString(updatedAt.date(), QLocale::ShortFormat)
                           + QLatin1Char(' ')
                           + locale.toString(updatedAt.time(), QStringLiteral("HH:mm:ss"));
            const qint64 sampleTime = updatedAt.toMSecsSinceEpoch();
            QVariantMap sample;
            sample.insert(QStringLiteral("time"), sampleTime);
            sample.insert(QStringLiteral("rsrp"), m_rsrp);
            sample.insert(QStringLiteral("sinr"), m_sinr);
            m_history.append(sample);
            const qint64 oldestAllowed = sampleTime - 10 * 60 * 1000;
            while (!m_history.isEmpty()
                   && m_history.first().toMap().value(QStringLiteral("time")).toLongLong() < oldestAllowed) {
                m_history.removeFirst();
            }
            while (m_history.size() > 600) m_history.removeFirst();
            m_errorMessage.clear();
            setBusy(false);
            emit historyChanged();
            emit statusChanged();
        });
}

int RouterBackend::signalBars(const QVariant &value)
{
    if (!value.isValid()) return 0;
    const double n = value.toDouble();
    if (n >= -85) return 4;
    if (n >= -95) return 3;
    if (n >= -105) return 2;
    if (n >= -115) return 1;
    return 0;
}
