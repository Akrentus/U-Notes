#pragma once

#include <QDateTime>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QTcpServer>
#include <QUrl>

#include <functional>
#include <optional>

namespace KWallet {
class Wallet;
}

namespace UNotes {

struct OAuthClientCredentials {
    QString clientId;
    QString clientSecret;
};

struct OAuthCallbackResult {
    bool valid = false;
    QString code;
    QString state;
    QString error;
};

/**
 * @brief Handles Google OAuth 2.0 Authorization Code + PKCE via system browser and KWallet token storage.
 */
class AuthManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool isAuthenticated READ isAuthenticated NOTIFY authStateChanged)
    Q_PROPERTY(bool isAuthenticating READ isAuthenticating NOTIFY authStateChanged)
    Q_PROPERTY(bool hasClientCredentials READ hasClientCredentials NOTIFY credentialsChanged)
    Q_PROPERTY(QString clientId READ clientId NOTIFY credentialsChanged)
    Q_PROPERTY(QString clientSecret READ clientSecret NOTIFY credentialsChanged)
    Q_PROPERTY(QString userEmail READ userEmail NOTIFY userInfoChanged)
    Q_PROPERTY(QString userName READ userName NOTIFY userInfoChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)

public:
    explicit AuthManager(QObject *parent = nullptr, bool enableWallet = true);
    ~AuthManager() override;

    bool isAuthenticated() const;
    bool isAuthenticating() const;
    bool hasClientCredentials() const;
    QString clientId() const;
    QString clientSecret() const;
    QString userEmail() const;
    QString userName() const;
    QString errorMessage() const;

    Q_INVOKABLE void startLogin();
    Q_INVOKABLE void cancelLogin();
    Q_INVOKABLE void logout();
    Q_INVOKABLE void setClientCredentials(const QString &clientId, const QString &clientSecret);
    Q_INVOKABLE bool importCredentialsFile(const QUrl &fileUrl);

    void setUserInfo(const QString &name, const QString &email);
    void ensureValidAccessToken(std::function<void(const QString &token, const QString &error)> callback,
                                bool forceRefresh = false);

    // Pure helpers (unit-tested)
    static QString generateCodeVerifier();
    static QString generateCodeChallengeS256(const QString &verifier);
    static std::optional<OAuthClientCredentials> parseClientSecretsJson(const QByteArray &jsonBytes);
    static OAuthCallbackResult parseCallbackRequest(const QByteArray &rawHttpRequest);

Q_SIGNALS:
    void authStateChanged();
    void credentialsChanged();
    void userInfoChanged();
    void errorMessageChanged();
    void loginSucceeded();

private:
    void loadConfig();
    void saveCredentialsToConfig();
    void initWallet();
    void saveTokensToWallet();
    void readTokensFromWallet();
    void clearTokensFromWallet();
    void setError(const QString &message);
    void exchangeCodeForTokens(const QString &code, const QString &redirectUri);
    void performTokenRefresh();
    void flushTokenWaiters(const QString &token, const QString &error);
    void handleIncomingCallbackConnection();

    QNetworkAccessManager m_nam;
    QTcpServer *m_callbackServer = nullptr;
    KWallet::Wallet *m_wallet = nullptr;
    bool m_enableWallet = true;
    bool m_walletReady = false;
    bool m_pendingWalletSave = false;

    QString m_clientId;
    QString m_clientSecret;
    QString m_userEmail;
    QString m_userName;
    QString m_errorMessage;

    QString m_accessToken;
    QString m_refreshToken;
    QDateTime m_expiresAt;

    bool m_isAuthenticating = false;
    bool m_refreshInProgress = false;
    QString m_pendingVerifier;
    QString m_pendingState;
    QString m_pendingRedirectUri;

    QList<std::function<void(const QString &, const QString &)>> m_tokenWaiters;
};

} // namespace UNotes
