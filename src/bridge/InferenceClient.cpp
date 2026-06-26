#include "InferenceClient.h"
#include <QNetworkRequest>
#include <QHttpMultiPart>
#include <QFile>
#include <QUrl>
#include <QJsonDocument>

InferenceClient* InferenceClient::s_instance = nullptr;

InferenceClient* InferenceClient::instance()
{
    if (!s_instance) s_instance = new InferenceClient();
    return s_instance;
}

InferenceClient::InferenceClient(QObject* parent) : QObject(parent)
{
    m_nam = new QNetworkAccessManager(this);
    connect(m_nam, &QNetworkAccessManager::finished,
            this, &InferenceClient::onReplyFinished);
}

void InferenceClient::sendImage(const QString& imagePath, const QString& serverUrl)
{
    QUrl url(serverUrl.endsWith("/") ? serverUrl + "infer" : serverUrl + "/infer");
    QNetworkRequest req(url);

    auto* multipart = new QHttpMultiPart(QHttpMultiPart::FormDataType);
    QHttpPart imgPart;
    imgPart.setHeader(QNetworkRequest::ContentDispositionHeader,
                      QVariant(R"(form-data; name="file"; filename="image.jpg")"));
    imgPart.setHeader(QNetworkRequest::ContentTypeHeader, QVariant("image/jpeg"));

    auto* file = new QFile(imagePath, multipart);
    if (!file->open(QIODevice::ReadOnly)) {
        delete file;
        return;
    }
    imgPart.setBodyDevice(file);
    multipart->append(imgPart);

    m_nam->post(req, multipart);
}

void InferenceClient::onReplyFinished(QNetworkReply* reply)
{
    if (reply->error() != QNetworkReply::NoError) {
        emit errorOccurred("在线推理失败: " + reply->errorString());
        reply->deleteLater();
        return;
    }
    QByteArray data = reply->readAll();
    InferenceResult r = InferenceResult::fromJson(QString::fromUtf8(data));
    emit resultReceived(r);
    reply->deleteLater();
}
