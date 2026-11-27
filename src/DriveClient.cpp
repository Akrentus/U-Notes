#include "DriveClient.h"
#include "AuthManager.h"

#include <QHttpMultiPart>
#include <QHttpPart>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrlQuery>

namespace UNotes {

namespace {
constexpr auto kDriveFilesUrl = "https://www.googleapis.com/drive/v3/files";
constexpr auto kDriveUploadUrl = "https://www.googleapis.com/upload/drive/v3/files";
constexpr auto kDriveAboutUrl = "https://www.googleapis.com/drive/v3/about";

QString escapeDriveQueryString(QString input)
{
    input.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    input.replace(QLatin1Char('\''), QStringLiteral("\\'"));
    return input;
}

DriveFileMetadata parseFileMeta(const QJsonObject &obj)
{
    DriveFileMetadata meta;
    meta.id = obj.value(QStringLiteral("id")).toString();
    meta.name = obj.value(QStringLiteral("name")).toString();
    meta.mimeType = obj.value(QStringLiteral("mimeType")).toString();
    meta.modifiedTime = obj.value(QStringLiteral("modifiedTime")).toString();
    meta.trashed = obj.value(QStringLiteral("trashed")).toBool(false);
    meta.size = obj.value(QStringLiteral("size")).toString().toLongLong();
    return meta;
}

QString extractApiError(const QByteArray &body, const QString &fallback)
{
    const QJsonDocument doc = QJsonDocument::fromJson(body);
    if (doc.isObject()) {
        const QJsonObject err = doc.object().value(QStringLiteral("error")).toObject();
        const QString msg = err.value(QStringLiteral("message")).toString();
        if (!msg.isEmpty()) {
            return msg;
        }
    }
    return fallback;
}
} // namespace

DriveClient::DriveClient(AuthManager *auth, QObject *parent)
    : IDriveClient(parent)
    , m_auth(auth)
{
}

void DriveClient::sendAuthorized(RequestFactory factory, ReplyHandler handler, bool allowRetry)
{
    m_auth->ensureValidAccessToken([this, factory, handler, allowRetry](const QString &token, const QString &authError) {
        if (!authError.isEmpty() || token.isEmpty()) {
            handler(401, QByteArray(), authError);
            return;
        }

        QNetworkReply *reply = factory(token);
        connect(reply, &QNetworkReply::finished, this, [this, reply, factory, handler, allowRetry]() {
            const int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const QByteArray body = reply->readAll();
            const QString netErr = reply->error() != QNetworkReply::NoError ? reply->errorString() : QString();
            reply->deleteLater();

            if (statusCode == 401 && allowRetry) {
                m_auth->ensureValidAccessToken(
                    [this, factory, handler](const QString &newToken, const QString &refreshErr) {
                        if (!refreshErr.isEmpty() || newToken.isEmpty()) {
                            handler(401, QByteArray(), refreshErr);
                            return;
                        }
                        sendAuthorized(factory, handler, false);
                    },
                    true);
                return;
            }

            handler(statusCode, body, netErr);
        });
    });
}

void DriveClient::fetchUserInfo(std::function<void(const DriveUserInfo &user, const QString &error)> callback)
{
    sendAuthorized(
        [this](const QString &token) {
            QUrl url(QString::fromLatin1(kDriveAboutUrl));
            QUrlQuery q;
            q.addQueryItem(QStringLiteral("fields"), QStringLiteral("user(displayName,emailAddress)"));
            url.setQuery(q);
            QNetworkRequest req(url);
            req.setRawHeader("Authorization", "Bearer " + token.toUtf8());
            return m_nam.get(req);
        },
        [callback](int status, const QByteArray &body, const QString &netErr) {
            if (status < 200 || status >= 300 || !netErr.isEmpty()) {
                callback(DriveUserInfo{}, extractApiError(body, netErr));
                return;
            }
            const QJsonObject userObj = QJsonDocument::fromJson(body).object().value(QStringLiteral("user")).toObject();
            DriveUserInfo info;
            info.displayName = userObj.value(QStringLiteral("displayName")).toString();
            info.emailAddress = userObj.value(QStringLiteral("emailAddress")).toString();
            callback(info, QString());
        });
}

void DriveClient::findFolder(const QString &folderName,
                             std::function<void(const QString &folderId, const QString &error)> callback)
{
    sendAuthorized(
        [this, folderName](const QString &token) {
            QUrl url(QString::fromLatin1(kDriveFilesUrl));
            QUrlQuery q;
            const QString queryStr =
                QStringLiteral("name='%1' and mimeType='application/vnd.google-apps.folder' and 'root' in parents and trashed=false")
                    .arg(escapeDriveQueryString(folderName));
            q.addQueryItem(QStringLiteral("q"), queryStr);
            q.addQueryItem(QStringLiteral("fields"), QStringLiteral("files(id,name)"));
            q.addQueryItem(QStringLiteral("spaces"), QStringLiteral("drive"));
            url.setQuery(q);

            QNetworkRequest req(url);
            req.setRawHeader("Authorization", "Bearer " + token.toUtf8());
            return m_nam.get(req);
        },
        [callback](int status, const QByteArray &body, const QString &netErr) {
            if (status < 200 || status >= 300 || !netErr.isEmpty()) {
                callback(QString(), extractApiError(body, netErr));
                return;
            }
            const QJsonArray files = QJsonDocument::fromJson(body).object().value(QStringLiteral("files")).toArray();
            if (files.isEmpty()) {
                callback(QString(), QString());
                return;
            }
            callback(files.first().toObject().value(QStringLiteral("id")).toString(), QString());
        });
}

void DriveClient::createFolder(const QString &folderName,
                               std::function<void(const QString &folderId, const QString &error)> callback)
{
    sendAuthorized(
        [this, folderName](const QString &token) {
            QJsonObject meta;
            meta.insert(QStringLiteral("name"), folderName);
            meta.insert(QStringLiteral("mimeType"), QStringLiteral("application/vnd.google-apps.folder"));
            meta.insert(QStringLiteral("parents"), QJsonArray{QStringLiteral("root")});

            QNetworkRequest req{QUrl(QString::fromLatin1(kDriveFilesUrl))};
            req.setRawHeader("Authorization", "Bearer " + token.toUtf8());
            req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=UTF-8"));
            return m_nam.post(req, QJsonDocument(meta).toJson(QJsonDocument::Compact));
        },
        [callback](int status, const QByteArray &body, const QString &netErr) {
            if (status < 200 || status >= 300 || !netErr.isEmpty()) {
                callback(QString(), extractApiError(body, netErr));
                return;
            }
            const QString id = QJsonDocument::fromJson(body).object().value(QStringLiteral("id")).toString();
            callback(id, QString());
        });
}

void DriveClient::listFiles(const QString &folderId,
                            const QString &pageToken,
                            std::function<void(const QList<DriveFileMetadata> &files,
                                               const QString &nextPageToken,
                                               const QString &error)> callback)
{
    sendAuthorized(
        [this, folderId, pageToken](const QString &token) {
            QUrl url(QString::fromLatin1(kDriveFilesUrl));
            QUrlQuery q;
            q.addQueryItem(QStringLiteral("q"), QStringLiteral("'%1' in parents").arg(escapeDriveQueryString(folderId)));
            q.addQueryItem(QStringLiteral("fields"),
                           QStringLiteral("nextPageToken,files(id,name,mimeType,modifiedTime,trashed,size)"));
            q.addQueryItem(QStringLiteral("pageSize"), QStringLiteral("100"));
            if (!pageToken.isEmpty()) {
                q.addQueryItem(QStringLiteral("pageToken"), pageToken);
            }
            url.setQuery(q);

            QNetworkRequest req(url);
            req.setRawHeader("Authorization", "Bearer " + token.toUtf8());
            return m_nam.get(req);
        },
        [callback](int status, const QByteArray &body, const QString &netErr) {
            if (status < 200 || status >= 300 || !netErr.isEmpty()) {
                callback({}, QString(), extractApiError(body, netErr));
                return;
            }
            const QJsonObject root = QJsonDocument::fromJson(body).object();
            const QString nextToken = root.value(QStringLiteral("nextPageToken")).toString();
            const QJsonArray arr = root.value(QStringLiteral("files")).toArray();

            QList<DriveFileMetadata> out;
            out.reserve(arr.size());
            for (const auto &v : arr) {
                if (v.isObject()) {
                    out.append(parseFileMeta(v.toObject()));
                }
            }
            callback(out, nextToken, QString());
        });
}

void DriveClient::downloadFile(const QString &fileId,
                               std::function<void(const QByteArray &data, const QString &error)> callback)
{
    sendAuthorized(
        [this, fileId](const QString &token) {
            QUrl url(QStringLiteral("%1/%2").arg(QString::fromLatin1(kDriveFilesUrl), fileId));
            QUrlQuery q;
            q.addQueryItem(QStringLiteral("alt"), QStringLiteral("media"));
            url.setQuery(q);

            QNetworkRequest req(url);
            req.setRawHeader("Authorization", "Bearer " + token.toUtf8());
            return m_nam.get(req);
        },
        [callback](int status, const QByteArray &body, const QString &netErr) {
            if (status < 200 || status >= 300 || !netErr.isEmpty()) {
                callback(QByteArray(), extractApiError(body, netErr));
                return;
            }
            callback(body, QString());
        });
}

void DriveClient::uploadMultipartFile(const QString &existingFileId,
                                      const QString &fileName,
                                      const QString &folderId,
                                      const QString &mimeType,
                                      const QByteArray &data,
                                      std::function<void(const DriveFileMetadata &meta, const QString &error)> callback)
{
    sendAuthorized(
        [this, existingFileId, fileName, folderId, mimeType, data](const QString &token) {
            auto *multiPart = new QHttpMultiPart(QHttpMultiPart::RelatedType);

            QJsonObject metaJson;
            metaJson.insert(QStringLiteral("name"), fileName);
            if (existingFileId.isEmpty() && !folderId.isEmpty()) {
                metaJson.insert(QStringLiteral("parents"), QJsonArray{folderId});
            }

            QHttpPart metaPart;
            metaPart.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=UTF-8"));
            metaPart.setBody(QJsonDocument(metaJson).toJson(QJsonDocument::Compact));

            QHttpPart dataPart;
            dataPart.setHeader(QNetworkRequest::ContentTypeHeader, mimeType);
            dataPart.setBody(data);

            multiPart->append(metaPart);
            multiPart->append(dataPart);

            const bool isUpdate = !existingFileId.isEmpty();
            QUrl url(isUpdate ? QStringLiteral("%1/%2").arg(QString::fromLatin1(kDriveUploadUrl), existingFileId)
                              : QString::fromLatin1(kDriveUploadUrl));
            QUrlQuery q;
            q.addQueryItem(QStringLiteral("uploadType"), QStringLiteral("multipart"));
            q.addQueryItem(QStringLiteral("fields"), QStringLiteral("id,name,mimeType,modifiedTime,trashed"));
            url.setQuery(q);

            QNetworkRequest req(url);
            req.setRawHeader("Authorization", "Bearer " + token.toUtf8());

            QNetworkReply *reply = isUpdate ? m_nam.sendCustomRequest(req, "PATCH", multiPart)
                                            : m_nam.post(req, multiPart);
            multiPart->setParent(reply);
            return reply;
        },
        [callback](int status, const QByteArray &body, const QString &netErr) {
            if (status < 200 || status >= 300 || !netErr.isEmpty()) {
                callback(DriveFileMetadata{}, extractApiError(body, netErr));
                return;
            }
            callback(parseFileMeta(QJsonDocument::fromJson(body).object()), QString());
        });
}

void DriveClient::trashFile(const QString &fileId, std::function<void(const QString &error)> callback)
{
    sendAuthorized(
        [this, fileId](const QString &token) {
            QJsonObject meta;
            meta.insert(QStringLiteral("trashed"), true);

            QNetworkRequest req{QUrl(QStringLiteral("%1/%2").arg(QString::fromLatin1(kDriveFilesUrl), fileId))};
            req.setRawHeader("Authorization", "Bearer " + token.toUtf8());
            req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=UTF-8"));
            return m_nam.sendCustomRequest(req, "PATCH", QJsonDocument(meta).toJson(QJsonDocument::Compact));
        },
        [callback](int status, const QByteArray &body, const QString &netErr) {
            if (status == 404) {
                callback(QString()); // Already deleted on Drive
                return;
            }
            if (status < 200 || status >= 300 || !netErr.isEmpty()) {
                callback(extractApiError(body, netErr));
                return;
            }
            callback(QString());
        });
}

} // namespace UNotes
