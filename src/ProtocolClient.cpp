#include "ProtocolClient.h"

#include <QJsonDocument>
#include <QJsonParseError>

ProtocolClient::ProtocolClient(QObject* parent)
    : QObject(parent)
{
    connect(&socket_, &QTcpSocket::connected, this, &ProtocolClient::connected);
    connect(&socket_, &QTcpSocket::disconnected, this, &ProtocolClient::onDisconnected);
    connect(&socket_, &QTcpSocket::readyRead, this, &ProtocolClient::onReadyRead);
    connect(&socket_, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        emit transportError(socket_.errorString());
    });
}

ProtocolClient::~ProtocolClient()
{
    // Socket teardown must not invoke callbacks on partially destroyed objects.
    socket_.disconnect(this);
    socket_.abort();
}

void ProtocolClient::connectToService(const QString& host, quint16 port)
{
    buffer_.clear();
    nextId_ = 1;
    socket_.abort();
    socket_.connectToHost(host, port);
}

void ProtocolClient::disconnectFromService()
{
    socket_.disconnectFromHost();
    if (socket_.state() != QAbstractSocket::UnconnectedState) {
        socket_.abort();
    }
}

bool ProtocolClient::isConnected() const
{
    return socket_.state() == QAbstractSocket::ConnectedState;
}

QString ProtocolClient::send(const QString& cmd, const QJsonObject& params)
{
    const QString id = QStringLiteral("u%1").arg(nextId_++);
    QJsonObject request;
    request.insert(QStringLiteral("v"), 1);
    request.insert(QStringLiteral("id"), id);
    request.insert(QStringLiteral("cmd"), cmd);
    request.insert(QStringLiteral("params"), params);

    QByteArray line = QJsonDocument(request).toJson(QJsonDocument::Compact);
    line.append('\n');
    socket_.write(line);
    emit requestSent(id, cmd, request);
    return id;
}

void ProtocolClient::onReadyRead()
{
    buffer_.append(socket_.readAll());
    while (true) {
        const int newline = buffer_.indexOf('\n');
        if (newline < 0) {
            break;
        }
        QByteArray line = buffer_.left(newline);
        buffer_.remove(0, newline + 1);
        if (line.endsWith('\r')) {
            line.chop(1);
        }
        if (!line.isEmpty()) {
            handleLine(line);
        }
    }
}

void ProtocolClient::onDisconnected()
{
    buffer_.clear();
    emit disconnected();
}

void ProtocolClient::handleLine(const QByteArray& line)
{
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(line, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        emit transportError(QStringLiteral("无法解析服务端回复"));
        return;
    }

    const QJsonObject reply = document.object();
    const QJsonValue idValue = reply.value(QStringLiteral("id"));
    const QString id = idValue.isString() ? idValue.toString() : QString();
    emit replyReceived(id, reply);
}
