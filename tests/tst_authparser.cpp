#include "AuthManager.h"

#include <QtTest>

using namespace UNotes;

class TestAuthParser : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void testPkceHelpers()
    {
        const QString verifier = AuthManager::generateCodeVerifier();
        QVERIFY(verifier.size() >= 43);
        QVERIFY(!verifier.contains(QLatin1Char('=')));
        QVERIFY(!verifier.contains(QLatin1Char('+')));
        QVERIFY(!verifier.contains(QLatin1Char('/')));

        // RFC 7636 Appendix B test vector
        const QString challenge = AuthManager::generateCodeChallengeS256(
            QStringLiteral("dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk"));
        QCOMPARE(challenge, QStringLiteral("E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM"));
    }

    void testParseClientSecretsJson()
    {
        const QByteArray installedJson = R"({
            "installed": {
                "client_id": "12345.apps.googleusercontent.com",
                "client_secret": "sec-abc"
            }
        })";
        const auto parsed = AuthManager::parseClientSecretsJson(installedJson);
        QVERIFY(parsed.has_value());
        QCOMPARE(parsed->clientId, QStringLiteral("12345.apps.googleusercontent.com"));
        QCOMPARE(parsed->clientSecret, QStringLiteral("sec-abc"));

        QVERIFY(!AuthManager::parseClientSecretsJson("{}").has_value());
        QVERIFY(!AuthManager::parseClientSecretsJson("not-json").has_value());
    }

    void testParseCallbackRequest()
    {
        const QByteArray okReq =
            "GET /callback?code=auth_code_123&state=state_xyz&scope=drive HTTP/1.1\r\n"
            "Host: 127.0.0.1:45678\r\n\r\n";
        const auto ok = AuthManager::parseCallbackRequest(okReq);
        QVERIFY(ok.valid);
        QCOMPARE(ok.code, QStringLiteral("auth_code_123"));
        QCOMPARE(ok.state, QStringLiteral("state_xyz"));
        QVERIFY(ok.error.isEmpty());

        const QByteArray faviconReq = "GET /favicon.ico HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n";
        QVERIFY(!AuthManager::parseCallbackRequest(faviconReq).valid);

        const QByteArray errReq = "GET /callback?error=access_denied&state=s1 HTTP/1.1\r\n\r\n";
        const auto denied = AuthManager::parseCallbackRequest(errReq);
        QVERIFY(denied.valid);
        QCOMPARE(denied.error, QStringLiteral("access_denied"));
    }
};

QTEST_MAIN(TestAuthParser)
#include "tst_authparser.moc"
