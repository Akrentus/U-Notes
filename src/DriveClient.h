#pragma once

#include "NoteTypes.h"

#include <QByteArray>
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>

#include <functional>

namespace UNotes {

class AuthManager;

struct DriveUserInfo {
    QString displayName;
    QString emailAddress;
};

/**
 * @brief Abstract interface for Google Drive v3 API operations (enables mock testing).
 */
class IDriveClient : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;
    ~IDriveClient() override = default;

    virtual void fetchUserInfo(std::function<void(const DriveUserInfo &user, const QString &error)> callback) = 0;
    virtual void findFolder(const QString &folderName,
                            std::function<void(const QString &folderId, const QString &error)> callback) = 0;
    virtual void createFolder(const QString &folderName,
                              std::function<void(const QString &folderId, const QString &error)> callback) = 0;
    virtual void listFiles(const QString &folderId,
                           const QString &pageToken,
                           std::function<void(const QList<DriveFileMetadata> &files,
                                              const QString &nextPageToken,
                                              const QString &error)> callback) = 0;
    virtual void downloadFile(const QString &fileId,
                              std::function<void(const QByteArray &data, const QString &error)> callback) = 0;
    virtual void uploadMultipartFile(const QString &existingFileId,
                                     const QString &fileName,
                                     const QString &folderId,
                                     const QString &mimeType,
                                     const QByteArray &data,
                                     std::function<void(const DriveFileMetadata &meta, const QString &error)> callback) = 0;
    virtual void trashFile(const QString &fileId, std::function<void(const QString &error)> callback) = 0;
};

/**
 * @brief Google Drive REST API v3 client built on QNetworkAccessManager.
 */
class DriveClient : public IDriveClient
{
    Q_OBJECT
public:
    explicit DriveClient(AuthManager *auth, QObject *parent = nullptr);

    void fetchUserInfo(std::function<void(const DriveUserInfo &user, const QString &error)> callback) override;
    void findFolder(const QString &folderName,
                    std::function<void(const QString &folderId, const QString &error)> callback) override;
    void createFolder(const QString &folderName,
                      std::function<void(const QString &folderId, const QString &error)> callback) override;
    void listFiles(const QString &folderId,
                   const QString &pageToken,
                   std::function<void(const QList<DriveFileMetadata> &files,
                                      const QString &nextPageToken,
                                      const QString &error)> callback) override;
    void downloadFile(const QString &fileId,
                      std::function<void(const QByteArray &data, const QString &error)> callback) override;
    void uploadMultipartFile(const QString &existingFileId,
                             const QString &fileName,
                             const QString &folderId,
                             const QString &mimeType,
                             const QByteArray &data,
                             std::function<void(const DriveFileMetadata &meta, const QString &error)> callback) override;
    void trashFile(const QString &fileId, std::function<void(const QString &error)> callback) override;

private:
    using RequestFactory = std::function<QNetworkReply *(const QString &accessToken)>;
    using ReplyHandler = std::function<void(int statusCode, const QByteArray &body, const QString &networkError)>;

    void sendAuthorized(RequestFactory factory, ReplyHandler handler, bool allowRetry = true);

    AuthManager *m_auth = nullptr;
    QNetworkAccessManager m_nam;
};

} // namespace UNotes
