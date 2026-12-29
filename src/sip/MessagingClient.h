#pragma once

#include <QObject>
#include <QString>
#include <memory>

namespace pj { class Endpoint; }
class QTimer;

class MessagingClient final : public QObject {
    Q_OBJECT

public:
    explicit MessagingClient(QObject *parent = nullptr);
    ~MessagingClient() override;

public slots:
    void start(QString user, QString bindAddress, int port);
    void stop();
    void send(QString recipient, QString message);

signals:
    void started(QString localUri);
    void stopped();
    void startFailed(QString reason);
    void receive(QString sender, QString message);
    void submitted(QString recipient, QString message);
    void sendFinished(int sipCode, QString reason);

private:
    class Account;
    std::unique_ptr<pj::Endpoint> endpoint_;
    std::unique_ptr<Account> account_;
    QTimer *timer_;
    bool created_ = false;
    bool pending_ = false;
    bool stopping_ = false;
    void release();
};
