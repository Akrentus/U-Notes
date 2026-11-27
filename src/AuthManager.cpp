#include "AuthManager.h"

#include <KConfigGroup>
#include <KLocalizedString>
#include <KSharedConfig>
#include <KWallet>

#include <QCryptographicHash>
#include <QDesktopServices>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QTcpSocket>
#include <QUrlQuery>

namespace UNotes {

namespace {
constexpr auto kWalletFolder = "U-Notes";
constexpr auto kWalletKey = "google_oauth_tokens";
constexpr auto kConfigFile = "unotesrc";
constexpr auto kAuthEndpoint = "https://accounts.google.com/o/oauth2/v2/auth";
constexpr auto kTokenEndpoint = "https://oauth2.googleapis.com/token";
constexpr auto kRevokeEndpoint = "https://oauth2.googleapis.com/revoke";
constexpr auto kDriveScope = "https://www.googleapis.com/auth/drive.file";

QString toBase64UrlNoPadding(const QByteArray &bytes)
{
    return QString::fromLatin1(bytes.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
}
} // namespace

AuthManager::AuthManager(QObject *parent, bool enableWallet)
    : QObject(parent)
    , m_enableWallet(enableWallet)
{
    loadConfig();
    if (m_enableWallet) {
        initWallet();
    }
}

AuthManager::~AuthManager()
{
    cancelLogin();
}

bool AuthManager::isAuthenticated() const
{
    return !m_refreshToken.isEmpty() || (!m_accessToken.isEmpty() && m_expiresAt > QDateTime::currentDateTimeUtc());
}

bool AuthManager::isAuthenticating() const
{
    return m_isAuthenticating;
}

bool AuthManager::hasClientCredentials() const
{
    return !m_clientId.trimmed().isEmpty();
}

QString AuthManager::clientId() const
{
    return m_clientId;
}

QString AuthManager::clientSecret() const
{
    return m_clientSecret;
}

QString AuthManager::userEmail() const
{
    return m_userEmail;
}

QString AuthManager::userName() const
{
    return m_userName;
}

QString AuthManager::errorMessage() const
{
    return m_errorMessage;
}

void AuthManager::loadConfig()
{
    const KSharedConfig::Ptr cfg = KSharedConfig::openConfig(QString::fromLatin1(kConfigFile));
    const KConfigGroup group(cfg, QStringLiteral("GoogleDrive"));

    m_clientId = group.readEntry(QStringLiteral("clientId"), QString::fromUtf8(UNOTES_DEFAULT_CLIENT_ID));
    m_clientSecret = group.readEntry(QStringLiteral("clientSecret"), QString::fromUtf8(UNOTES_DEFAULT_CLIENT_SECRET));
    m_userEmail = group.readEntry(QStringLiteral("userEmail"), QString());
    m_userName = group.readEntry(QStringLiteral("userName"), QString());
}

void AuthManager::saveCredentialsToConfig()
{
    const KSharedConfig::Ptr cfg = KSharedConfig::openConfig(QString::fromLatin1(kConfigFile));
    KConfigGroup group(cfg, QStringLiteral("GoogleDrive"));
    group.writeEntry(QStringLiteral("clientId"), m_clientId);
    group.writeEntry(QStringLiteral("clientSecret"), m_clientSecret);
    cfg->sync();
}

void AuthManager::initWallet()
{
    m_wallet = KWallet::Wallet::openWallet(KWallet::Wallet::NetworkWallet(), 0, KWallet::Wallet::Asynchronous);
    if (!m_wallet) {
        qWarning("U-Notes: KWallet unavailable, tokens will stay in memory for this session.");
        return;
    }

    connect(m_wallet, &KWallet::Wallet::walletOpened, this, [this](bool success) {
        if (!success || !m_wallet) {
            qWarning("U-Notes: Failed to open KWallet.");
            return;
        }
        if (!m_wallet->hasFolder(QString::fromLatin1(kWalletFolder))) {
            m_wallet->createFolder(QString::fromLatin1(kWalletFolder));
        }
        m_wallet->setFolder(QString::fromLatin1(kWalletFolder));
        m_walletReady = true;

        if (m_pendingWalletSave) {
            m_pendingWalletSave = false;
            saveTokensToWallet();
        } else {
            readTokensFromWallet();
        }
    });
}

void AuthManager::saveTokensToWallet()
{
    if (!m_enableWallet) {
        return;
    }
    if (!m_walletReady || !m_wallet) {
        m_pendingWalletSave = true;
        return;
    }

    QJsonObject obj;
    obj.insert(QStringLiteral("access_token"), m_accessToken);
    obj.insert(QStringLiteral("refresh_token"), m_refreshToken);
    obj.insert(QStringLiteral("expires_at"), m_expiresAt.toString(Qt::ISODate));

    const QString json = QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    m_wallet->writePassword(QString::fromLatin1(kWalletKey), json);
}

void AuthManager::readTokensFromWallet()
{
    if (!m_walletReady || !m_wallet) {
        return;
    }
    QString raw;
    if (m_wallet->readPassword(QString::fromLatin1(kWalletKey), raw) != 0 || raw.isEmpty()) {
        return;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(raw.toUtf8());
    if (!doc.isObject()) {
        return;
    }
    const QJsonObject obj = doc.object();
    m_accessToken = obj.value(QStringLiteral("access_token")).toString();
    m_refreshToken = obj.value(QStringLiteral("refresh_token")).toString();
    m_expiresAt = QDateTime::fromString(obj.value(QStringLiteral("expires_at")).toString(), Qt::ISODate);
    Q_EMIT authStateChanged();
}

void AuthManager::clearTokensFromWallet()
{
    if (m_walletReady && m_wallet) {
        m_wallet->removeEntry(QString::fromLatin1(kWalletKey));
    }
}

void AuthManager::setError(const QString &message)
{
    if (m_errorMessage != message) {
        m_errorMessage = message;
        Q_EMIT errorMessageChanged();
    }
}

void AuthManager::setClientCredentials(const QString &clientId, const QString &clientSecret)
{
    m_clientId = clientId.trimmed();
    m_clientSecret = clientSecret.trimmed();
    saveCredentialsToConfig();
    setError(QString());
    Q_EMIT credentialsChanged();
}

bool AuthManager::importCredentialsFile(const QUrl &fileUrl)
{
    const QString path = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : fileUrl.toString();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(i18n("Cannot open credentials file: %1", path));
        return false;
    }

    const auto parsed = parseClientSecretsJson(file.readAll());
    if (!parsed) {
        setError(i18n("Invalid Google OAuth client_secret JSON file."));
        return false;
    }

    setClientCredentials(parsed->clientId, parsed->clientSecret);
    return true;
}

void AuthManager::setUserInfo(const QString &name, const QString &email)
{
    if (m_userName == name && m_userEmail == email) {
        return;
    }
    m_userName = name;
    m_userEmail = email;

    const KSharedConfig::Ptr cfg = KSharedConfig::openConfig(QString::fromLatin1(kConfigFile));
    KConfigGroup group(cfg, QStringLiteral("GoogleDrive"));
    group.writeEntry(QStringLiteral("userName"), m_userName);
    group.writeEntry(QStringLiteral("userEmail"), m_userEmail);
    cfg->sync();

    Q_EMIT userInfoChanged();
}

void AuthManager::startLogin()
{
    if (!hasClientCredentials()) {
        setError(i18n("Please configure Google OAuth Client ID first."));
        return;
    }

    cancelLogin();
    setError(QString());

    m_callbackServer = new QTcpServer(this);
    if (!m_callbackServer->listen(QHostAddress::LocalHost, 0)) {
        setError(i18n("Failed to start local OAuth callback server: %1", m_callbackServer->errorString()));
        delete m_callbackServer;
        m_callbackServer = nullptr;
        return;
    }

    connect(m_callbackServer, &QTcpServer::newConnection, this, &AuthManager::handleIncomingCallbackConnection);

    const quint16 port = m_callbackServer->serverPort();
    m_pendingRedirectUri = QStringLiteral("http://127.0.0.1:%1/callback").arg(port);
    m_pendingVerifier = generateCodeVerifier();
    m_pendingState = generateCodeVerifier().left(32);

    QUrl authUrl(QString::fromLatin1(kAuthEndpoint));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("response_type"), QStringLiteral("code"));
    query.addQueryItem(QStringLiteral("client_id"), m_clientId);
    query.addQueryItem(QStringLiteral("redirect_uri"), m_pendingRedirectUri);
    query.addQueryItem(QStringLiteral("scope"), QString::fromLatin1(kDriveScope));
    query.addQueryItem(QStringLiteral("code_challenge"), generateCodeChallengeS256(m_pendingVerifier));
    query.addQueryItem(QStringLiteral("code_challenge_method"), QStringLiteral("S256"));
    query.addQueryItem(QStringLiteral("state"), m_pendingState);
    query.addQueryItem(QStringLiteral("access_type"), QStringLiteral("offline"));
    query.addQueryItem(QStringLiteral("prompt"), QStringLiteral("consent"));
    authUrl.setQuery(query);

    m_isAuthenticating = true;
    Q_EMIT authStateChanged();

    if (!QDesktopServices::openUrl(authUrl)) {
        setError(i18n("Failed to open system browser for Google login."));
        cancelLogin();
    }
}

void AuthManager::cancelLogin()
{
    if (m_callbackServer) {
        m_callbackServer->close();
        m_callbackServer->deleteLater();
        m_callbackServer = nullptr;
    }
    m_pendingVerifier.clear();
    m_pendingState.clear();
    m_pendingRedirectUri.clear();

    if (m_isAuthenticating) {
        m_isAuthenticating = false;
        Q_EMIT authStateChanged();
    }
}

void AuthManager::handleIncomingCallbackConnection()
{
    if (!m_callbackServer) {
        return;
    }
    QTcpSocket *socket = m_callbackServer->nextPendingConnection();
    if (!socket) {
        return;
    }

    connect(socket, &QTcpSocket::readyRead, this, [this, socket]() {
        const QByteArray requestData = socket->readAll();
        const OAuthCallbackResult cb = parseCallbackRequest(requestData);

        if (!cb.valid) {
            return; // Ignore favicon or incomplete requests
        }

        const bool stateOk = (!cb.state.isEmpty() && cb.state == m_pendingState);
        const bool success = stateOk && cb.error.isEmpty() && !cb.code.isEmpty();

        const QString title = success ? i18n("U-Notes Connected") : i18n("Authorization Failed");
        const QString bodyText = success
            ? i18n("Authorization complete. You can close this tab and return to Plasma.")
            : i18n("Authorization was cancelled or failed. You can close this tab.");

        const QByteArray html = QStringLiteral(
            "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>%1</title>"
            "<style>body{font-family:sans-serif;background:#1e1e2e;color:#cdd6f4;display:flex;"
            "justify-content:center;align-items:center;height:100vh;margin:0;}"
            ".card{background:#313244;padding:32px;border-radius:12px;text-align:center;max-width:420px;}"
            "</style></head><body><div class=\"card\"><h2>%1</h2><p>%2</p></div></body></html>")
                                    .arg(title.toHtmlEscaped(), bodyText.toHtmlEscaped())
                                    .toUtf8();

        const QByteArray response =
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: text/html; charset=utf-8\r\n"
            "Connection: close\r\n"
            "Content-Length: " +
            QByteArray::number(html.size()) + "\r\n\r\n" + html;

        socket->write(response);
        socket->flush();
        socket->disconnectFromHost();
        socket->deleteLater();

        const QString redirectUri = m_pendingRedirectUri;
        const QString verifier = m_pendingVerifier;

        if (m_callbackServer) {
            m_callbackServer->close();
            m_callbackServer->deleteLater();
            m_callbackServer = nullptr;
        }

        if (!success) {
            setError(!cb.error.isEmpty() ? cb.error : i18n("OAuth state mismatch or missing authorization code."));
            m_isAuthenticating = false;
            Q_EMIT authStateChanged();
            return;
        }

        m_pendingVerifier = verifier;
        m_pendingRedirectUri = redirectUri;
        exchangeCodeForTokens(cb.code, redirectUri);
    });
}

void AuthManager::exchangeCodeForTokens(const QString &code, const QString &redirectUri)
{
    QUrlQuery params;
    params.addQueryItem(QStringLiteral("code"), code);
    params.addQueryItem(QStringLiteral("client_id"), m_clientId);
    if (!m_clientSecret.isEmpty()) {
        params.addQueryItem(QStringLiteral("client_secret"), m_clientSecret);
    }
    params.addQueryItem(QStringLiteral("redirect_uri"), redirectUri);
    params.addQueryItem(QStringLiteral("code_verifier"), m_pendingVerifier);
    params.addQueryItem(QStringLiteral("grant_type"), QStringLiteral("authorization_code"));

    QNetworkRequest req{QUrl(QString::fromLatin1(kTokenEndpoint))};
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));

    QNetworkReply *reply = m_nam.post(req, params.toString(QUrl::FullyEncoded).toUtf8());
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        const QByteArray payload = reply->readAll();
        m_isAuthenticating = false;
        m_pendingVerifier.clear();
        m_pendingState.clear();
        m_pendingRedirectUri.clear();

        if (reply->error() != QNetworkReply::NoError) {
            setError(i18n("Token exchange failed: %1", QString::fromUtf8(payload)));
            Q_EMIT authStateChanged();
            return;
        }

        const QJsonObject obj = QJsonDocument::fromJson(payload).object();
        const QString accessToken = obj.value(QStringLiteral("access_token")).toString();
        const QString refreshToken = obj.value(QStringLiteral("refresh_token")).toString();
        const int expiresIn = obj.value(QStringLiteral("expires_in")).toInt(3600);

        if (accessToken.isEmpty()) {
            setError(i18n("Google did not return an access token."));
            Q_EMIT authStateChanged();
            return;
        }

        m_accessToken = accessToken;
        if (!refreshToken.isEmpty()) {
            m_refreshToken = refreshToken;
        }
        m_expiresAt = QDateTime::currentDateTimeUtc().addSecs(qMax(60, expiresIn - 60));

        saveTokensToWallet();
        setError(QString());
        Q_EMIT authStateChanged();
        Q_EMIT loginSucceeded();
    });
}

void AuthManager::ensureValidAccessToken(std::function<void(const QString &token, const QString &error)> callback,
                                         bool forceRefresh)
{
    if (!forceRefresh && !m_accessToken.isEmpty() && m_expiresAt > QDateTime::currentDateTimeUtc()) {
        callback(m_accessToken, QString());
        return;
    }

    if (m_refreshToken.isEmpty()) {
        callback(QString(), i18n("Not authenticated with Google Drive."));
        return;
    }

    m_tokenWaiters.append(std::move(callback));
    if (!m_refreshInProgress) {
        performTokenRefresh();
    }
}

void AuthManager::performTokenRefresh()
{
    m_refreshInProgress = true;

    QUrlQuery params;
    params.addQueryItem(QStringLiteral("client_id"), m_clientId);
    if (!m_clientSecret.isEmpty()) {
        params.addQueryItem(QStringLiteral("client_secret"), m_clientSecret);
    }
    params.addQueryItem(QStringLiteral("refresh_token"), m_refreshToken);
    params.addQueryItem(QStringLiteral("grant_type"), QStringLiteral("refresh_token"));

    QNetworkRequest req{QUrl(QString::fromLatin1(kTokenEndpoint))};
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));

    QNetworkReply *reply = m_nam.post(req, params.toString(QUrl::FullyEncoded).toUtf8());
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        m_refreshInProgress = false;
        const QByteArray payload = reply->readAll();

        if (reply->error() != QNetworkReply::NoError) {
            const QString msg = i18n("Token refresh failed: %1", reply->errorString());
            setError(msg);
            flushTokenWaiters(QString(), msg);
            return;
        }

        const QJsonObject obj = QJsonDocument::fromJson(payload).object();
        const QString accessToken = obj.value(QStringLiteral("access_token")).toString();
        const int expiresIn = obj.value(QStringLiteral("expires_in")).toInt(3600);
        if (accessToken.isEmpty()) {
            const QString msg = i18n("Token refresh returned an empty access token.");
            setError(msg);
            flushTokenWaiters(QString(), msg);
            return;
        }

        m_accessToken = accessToken;
        m_expiresAt = QDateTime::currentDateTimeUtc().addSecs(qMax(60, expiresIn - 60));
        saveTokensToWallet();
        setError(QString());
        Q_EMIT authStateChanged();
        flushTokenWaiters(m_accessToken, QString());
    });
}

void AuthManager::flushTokenWaiters(const QString &token, const QString &error)
{
    const auto waiters = std::move(m_tokenWaiters);
    m_tokenWaiters.clear();
    for (const auto &cb : waiters) {
        cb(token, error);
    }
}

void AuthManager::logout()
{
    cancelLogin();

    const QString tokenToRevoke = !m_refreshToken.isEmpty() ? m_refreshToken : m_accessToken;
    if (!tokenToRevoke.isEmpty()) {
        QUrlQuery params;
        params.addQueryItem(QStringLiteral("token"), tokenToRevoke);
        QNetworkRequest req{QUrl(QString::fromLatin1(kRevokeEndpoint))};
        req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
        QNetworkReply *reply = m_nam.post(req, params.toString(QUrl::FullyEncoded).toUtf8());
        connect(reply, &QNetworkReply::finished, reply, &QNetworkReply::deleteLater);
    }

    m_accessToken.clear();
    m_refreshToken.clear();
    m_expiresAt = QDateTime();
    clearTokensFromWallet();
    setUserInfo(QString(), QString());
    setError(QString());

    const KSharedConfig::Ptr cfg = KSharedConfig::openConfig(QString::fromLatin1(kConfigFile));
    KConfigGroup group(cfg, QStringLiteral("GoogleDrive"));
    group.deleteEntry(QStringLiteral("driveFolderId"));
    group.deleteEntry(QStringLiteral("lastSyncIso"));
    cfg->sync();

    Q_EMIT authStateChanged();
}

QString AuthManager::generateCodeVerifier()
{
    QByteArray randomBytes(48, Qt::Uninitialized);
    for (int i = 0; i < randomBytes.size(); ++i) {
        randomBytes[i] = static_cast<char>(QRandomGenerator::system()->generate() & 0xFF);
    }
    return toBase64UrlNoPadding(randomBytes);
}

QString AuthManager::generateCodeChallengeS256(const QString &verifier)
{
    const QByteArray hash = QCryptographicHash::hash(verifier.toLatin1(), QCryptographicHash::Sha256);
    return toBase64UrlNoPadding(hash);
}

std::optional<OAuthClientCredentials> AuthManager::parseClientSecretsJson(const QByteArray &jsonBytes)
{
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes);
    if (!doc.isObject()) {
        return std::nullopt;
    }

    const QJsonObject root = doc.object();
    QJsonObject section = root.value(QStringLiteral("installed")).toObject();
    if (section.isEmpty()) {
        section = root.value(QStringLiteral("web")).toObject();
    }
    if (section.isEmpty()) {
        section = root;
    }

    const QString clientId = section.value(QStringLiteral("client_id")).toString().trimmed();
    const QString clientSecret = section.value(QStringLiteral("client_secret")).toString().trimmed();
    if (clientId.isEmpty()) {
        return std::nullopt;
    }

    return OAuthClientCredentials{clientId, clientSecret};
}

OAuthCallbackResult AuthManager::parseCallbackRequest(const QByteArray &rawHttpRequest)
{
    OAuthCallbackResult result;
    const QString reqStr = QString::fromUtf8(rawHttpRequest);
    const int lineEnd = reqStr.indexOf(QStringLiteral("\r\n"));
    const QString firstLine = lineEnd > 0 ? reqStr.left(lineEnd) : reqStr.section(QLatin1Char('\n'), 0, 0);

    const QStringList parts = firstLine.split(QLatin1Char(' '));
    if (parts.size() < 2 || parts.at(0) != QStringLiteral("GET")) {
        return result;
    }

    const QUrl url(QStringLiteral("http://localhost") + parts.at(1));
    if (url.path() != QStringLiteral("/callback")) {
        return result;
    }

    const QUrlQuery query(url);
    result.valid = true;
    result.code = query.queryItemValue(QStringLiteral("code"));
    result.state = query.queryItemValue(QStringLiteral("state"));
    result.error = query.queryItemValue(QStringLiteral("error"));
    return result;
}

} // namespace UNotes
