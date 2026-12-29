#include "sip/MessagingClient.h"

#include <QHostAddress>
#include <QRegularExpression>
#include <QTimer>
#include <pjsua2.hpp>

namespace {
constexpr int maxMessageBytes = 512;
const QString userPattern = QStringLiteral("[a-zA-Z0-9_.-]{1,32}");
const QRegularExpression userRegex(QRegularExpression::anchoredPattern(userPattern));
const QRegularExpression peerRegex(QRegularExpression::anchoredPattern(
    QStringLiteral("sip:(%1)@([0-9.]{7,15}):([0-9]{1,5})").arg(userPattern)));

QString fromUtf8(const std::string &text)
{
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

bool validAddress(const QHostAddress &address)
{
    return address.protocol() == QAbstractSocket::IPv4Protocol &&
           address != QHostAddress::AnyIPv4 && address != QHostAddress::Broadcast &&
           !address.isMulticast();
}

QString uriFor(const QString &user, const QHostAddress &address, int port)
{
    return QStringLiteral("sip:%1@%2:%3").arg(user, address.toString()).arg(port);
}
}

class MessagingClient::Account final : public pj::Account {
public:
    explicit Account(MessagingClient &owner) : owner_(owner) {}
    ~Account() override { shutdown(); }

    void onInstantMessage(pj::OnInstantMessageParam &param) override
    {
        const auto type = fromUtf8(param.contentType).section(';', 0, 0).trimmed();
        if (!owner_.stopping_ && type.compare(QStringLiteral("text/plain"), Qt::CaseInsensitive) == 0)
            emit owner_.receive(fromUtf8(param.fromUri), fromUtf8(param.msgBody));
    }

    void onInstantMessageStatus(pj::OnInstantMessageStatusParam &param) override
    {
        if (!owner_.stopping_ && owner_.pending_) {
            owner_.pending_ = false;
            emit owner_.sendFinished(param.code, fromUtf8(param.reason));
        }
    }

    void onIncomingCall(pj::OnIncomingCallParam &param) override
    {
        // This release accepts SIP MESSAGE, not voice calls.
        pjsua_call_answer(param.callId, PJSIP_SC_NOT_IMPLEMENTED, nullptr, nullptr);
    }

private:
    MessagingClient &owner_;
};

MessagingClient::MessagingClient(QObject *parent)
    : QObject(parent), timer_(new QTimer(this))
{
    timer_->setInterval(10);
    connect(timer_, &QTimer::timeout, this, [this] {
        // SIP worker threads are disabled; dispatch callbacks on this object's thread.
        endpoint_->libHandleEvents(0);
    });
}

MessagingClient::~MessagingClient()
{
    release();
}

void MessagingClient::start(QString user, QString bindAddress, int port)
{
    if (endpoint_)
        return;

    user = user.trimmed();
    const QHostAddress address(bindAddress.trimmed());
    if (!userRegex.match(user).hasMatch() || !validAddress(address) || port < 1 || port > 65535) {
        emit startFailed(tr("Podaj nazwę (litery A–Z, cyfry, kropka, myślnik lub podkreślenie), lokalny adres IPv4 i port 1–65535."));
        return;
    }

    const auto localUri = uriFor(user, address, port);
    try {
        endpoint_ = std::make_unique<pj::Endpoint>();
        endpoint_->libCreate();
        created_ = true;
        pj::EpConfig config;
        config.uaConfig.threadCnt = 0;
        config.uaConfig.mainThreadOnly = true;
        config.logConfig.msgLogging = 0;
        config.logConfig.level = 2;
        endpoint_->libInit(config);

        pj::TransportConfig transport;
        transport.port = static_cast<unsigned>(port);
        transport.boundAddress = address.toString().toStdString();
        transport.publicAddress = transport.boundAddress;
        const auto transportId = endpoint_->transportCreate(PJSIP_TRANSPORT_UDP, transport);
        endpoint_->libStart();

        pj::AccountConfig account;
        account.idUri = localUri.toStdString();
        account.sipConfig.transportId = transportId;
        account_ = std::make_unique<Account>(*this);
        account_->create(account, true);
        timer_->start();
        emit started(localUri);
    } catch (const pj::Error &error) {
        release();
        emit startFailed(fromUtf8(error.info()));
    }
}

void MessagingClient::send(QString recipient, QString message)
{
    if (pending_)
        return;
    if (!account_) {
        emit sendFinished(0, tr("Najpierw uruchom nasłuch SIP."));
        return;
    }

    const auto match = peerRegex.match(recipient.trimmed());
    const QHostAddress address(match.captured(2));
    const int port = match.captured(3).toInt();
    if (!match.hasMatch() || !validAddress(address) || port < 1 || port > 65535) {
        emit sendFinished(0, tr("Podaj adres odbiorcy w formacie sip:nazwa@IPv4:port."));
        return;
    }
    const auto bytes = message.toUtf8();
    if (message.trimmed().isEmpty() || bytes.size() > maxMessageBytes || message.contains(QChar(u'\0'))) {
        emit sendFinished(0, tr("Wpisz tekst o długości do %1 bajtów UTF-8.").arg(maxMessageBytes));
        return;
    }

    recipient = uriFor(match.captured(1), address, port);
    try {
        pj::BuddyConfig config;
        config.uri = recipient.toStdString();
        config.subscribe = false;
        pj::Buddy buddy;
        buddy.create(*account_, config);
        pj::SendInstantMessageParam params;
        params.contentType = "text/plain";
        params.content = bytes.toStdString();
        pending_ = true;
        buddy.sendInstantMessage(params);
        emit submitted(recipient, message);
    } catch (const pj::Error &error) {
        pending_ = false;
        emit sendFinished(0, fromUtf8(error.info()));
    }
}

void MessagingClient::stop()
{
    release();
    emit stopped();
}

void MessagingClient::release()
{
    timer_->stop();
    stopping_ = true;
    pending_ = false;
    account_.reset();
    if (created_) {
        try {
            endpoint_->libDestroy();
        } catch (const pj::Error &error) {
            qWarning("Błąd zamykania PJSIP: %s", error.info().c_str());
        }
        created_ = false;
    }
    endpoint_.reset();
    stopping_ = false;
}
