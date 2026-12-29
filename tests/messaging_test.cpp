#include "sip/MessagingClient.h"

#include <QCoreApplication>
#include <QHostAddress>
#include <QProcess>
#include <QTimer>
#include <QUdpSocket>
#include <cstdio>

namespace {
const QString loopback = QStringLiteral("127.0.0.1");
const QString first = QStringLiteral("Cześć, Bob! Zażółć gęślą jaźń.");
const QString second = QStringLiteral("Cześć, Alice! Odebrałem.");

int fail(const QString &reason)
{
    qCritical().noquote() << reason;
    QCoreApplication::exit(1);
    return 1;
}

QString uri(const QString &user, quint16 port)
{
    return QStringLiteral("sip:%1@127.0.0.1:%2").arg(user).arg(port);
}

int child(QCoreApplication &app, quint16 bob, quint16 alice)
{
    MessagingClient client;
    QObject::connect(&client, &MessagingClient::started, &app, [] {
        std::puts("DESKTOP_SIP_READY");
        std::fflush(stdout);
    });
    QObject::connect(&client, &MessagingClient::startFailed, &app, fail);
    QObject::connect(&client, &MessagingClient::receive, &app,
                     [&](const QString &from, const QString &text) {
        if (!from.contains(QStringLiteral("sip:alice@127.0.0.1")) || text != first) {
            fail(QStringLiteral("Bob received an unexpected message or sender: %1").arg(from));
            return;
        }
        // Send after PJSIP returns from the incoming MESSAGE callback.
        QTimer::singleShot(0, &client, [&] { client.send(uri(QStringLiteral("alice"), alice), second); });
    });
    QObject::connect(&client, &MessagingClient::sendFinished, &app, [](int code, const QString &reason) {
        if (code >= 200 && code < 300)
            QCoreApplication::quit();
        else
            fail(QStringLiteral("Bob: %1 %2").arg(code).arg(reason));
    });
    QTimer::singleShot(0, &client, [&] { client.start(QStringLiteral("bob"), loopback, bob); });
    QTimer::singleShot(10000, &app, [] { fail(QStringLiteral("Bob timed out")); });
    return app.exec();
}
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() == 4 && args.at(1) == QStringLiteral("--peer"))
        return child(app, args.at(2).toUShort(), args.at(3).toUShort());

    QUdpSocket localSocket;
    QUdpSocket peerSocket;
    const QHostAddress address(QHostAddress::LocalHost);
    if (!localSocket.bind(address, 0) || !peerSocket.bind(address, 0))
        return fail(QStringLiteral("Could not find two free UDP ports on loopback"));
    const auto localPort = localSocket.localPort();
    const auto peerPort = peerSocket.localPort();
    localSocket.close();
    peerSocket.close();

    MessagingClient client;
    QProcess peer;
    peer.setProcessChannelMode(QProcess::ForwardedErrorChannel);
    bool accepted = false;
    bool received = false;
    bool peerSucceeded = false;
    bool checkedInvalid = false;
    bool checkedOversize = false;
    const auto complete = [&] {
        if (accepted && received && peerSucceeded)
            app.quit();
    };
    QObject::connect(&client, &MessagingClient::startFailed, &app, fail);
    QObject::connect(&client, &MessagingClient::started, &app, [&] {
        peer.start(app.applicationFilePath(), {QStringLiteral("--peer"), QString::number(peerPort), QString::number(localPort)});
    });
    QObject::connect(&peer, &QProcess::errorOccurred, &app, [&] { fail(peer.errorString()); });
    QObject::connect(&peer, &QProcess::finished, &app, [&](int code, QProcess::ExitStatus status) {
        if (code != 0 || status != QProcess::NormalExit) {
            fail(QStringLiteral("Bob exited with %1: %2").arg(code).arg(QString::fromUtf8(peer.readAllStandardOutput())));
            return;
        }
        peerSucceeded = true;
        complete();
    });
    QObject::connect(&peer, &QProcess::readyReadStandardOutput, &app, [&] {
        while (peer.canReadLine()) {
            if (peer.readLine().trimmed() == "DESKTOP_SIP_READY")
                client.send(QStringLiteral("invalid address"), first);
        }
    });
    QObject::connect(&client, &MessagingClient::receive, &app, [&](const QString &from, const QString &text) {
        if (!from.contains(QStringLiteral("sip:bob@127.0.0.1")) || text != second) {
            fail(QStringLiteral("Alice received an unexpected message or sender: %1").arg(from));
            return;
        }
        received = true;
        complete();
    });
    QObject::connect(&client, &MessagingClient::sendFinished, &app, [&](int code, const QString &reason) {
        const auto recipient = uri(QStringLiteral("bob"), peerPort);
        if (code == 0 && !checkedInvalid) {
            checkedInvalid = true;
            client.send(recipient, QString(513, QLatin1Char('a')));
        } else if (code == 0 && !checkedOversize) {
            checkedOversize = true;
            client.send(recipient, first);
        } else if (checkedOversize && code >= 200 && code < 300) {
            accepted = true;
            complete();
        } else {
            fail(QStringLiteral("Alice: %1 %2").arg(code).arg(reason));
        }
    });
    QTimer::singleShot(0, &client, [&] { client.start(QStringLiteral("alice"), loopback, localPort); });
    QTimer::singleShot(14000, &app, [] { fail(QStringLiteral("Alice timed out")); });
    const int result = app.exec();
    if (peer.state() != QProcess::NotRunning) {
        peer.kill();
        peer.waitForFinished(1000);
    }
    return result;
}
