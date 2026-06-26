#pragma once
#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include "AnnotationModel.h"

/**
 * @brief InferenceClient - HTTP 客户端，向在线推理服务发送图片并解析结果
 */
class InferenceClient : public QObject
{
    Q_OBJECT
public:
    static InferenceClient* instance();

    void sendImage(const QString& imagePath, const QString& serverUrl);

signals:
    void resultReceived(const InferenceResult& result);
    void errorOccurred(const QString& msg);

private slots:
    void onReplyFinished(QNetworkReply* reply);

private:
    explicit InferenceClient(QObject* parent = nullptr);
    QNetworkAccessManager* m_nam = nullptr;
    static InferenceClient* s_instance;
};
