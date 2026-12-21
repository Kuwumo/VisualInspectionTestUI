#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QTcpSocket>

class ProtocolClient : public QObject {
    Q_OBJECT

public:
    explicit ProtocolClient(QObject* parent = nullptr);
    ~ProtocolClient() override;

    void connectToService(const QString& host, quint16 port);
    void disconnectFromService();
    bool isConnected() const;
    QString send(const QString& cmd, const QJsonObject& params = {});

signals:
    void connected();
    void disconnected();
    void requestSent(const QString& id, const QString& cmd, const QJsonObject& request);
    void replyReceived(const QString& id, const QJsonObject& reply);
    void transportError(const QString& message);

private slots:
    void onReadyRead();
    void onDisconnected();

private:
    void handleLine(const QByteArray& line);

    QTcpSocket socket_;
    QByteArray buffer_;
    quint64 nextId_ = 1;
};
