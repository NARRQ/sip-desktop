#include "gui/MessageWindow.h"
#include "sip/MessagingClient.h"

#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

MessageWindow::MessageWindow()
    : user_(new QLineEdit(QStringLiteral("alice"))),
      address_(new QLineEdit(QStringLiteral("127.0.0.1"))),
      port_(new QSpinBox), listen_(new QPushButton), status_(new QLabel(tr("Nasłuch wyłączony"))),
      recipient_(new QLineEdit), transcript_(new QPlainTextEdit), message_(new QPlainTextEdit),
      send_(new QPushButton(tr("Wyślij")))
{
    setWindowTitle(tr("Desktop SIP — Wiadomości"));
    resize(680, 540);
    port_->setRange(1, 65535);
    port_->setValue(5070);
    user_->setMaxLength(32);
    address_->setMaxLength(15);
    recipient_->setMaxLength(64);
    status_->setTextFormat(Qt::PlainText);
    status_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    status_->setWordWrap(true);
    recipient_->setPlaceholderText(QStringLiteral("sip:bob@127.0.0.1:5071"));
    transcript_->setReadOnly(true);
    transcript_->setMaximumBlockCount(500);
    transcript_->setPlaceholderText(tr("Tutaj pojawią się wiadomości i wyniki wysyłania."));
    message_->setPlaceholderText(tr("Wpisz wiadomość (do 512 bajtów UTF-8)…"));
    message_->setMaximumHeight(100);

    auto *connection = new QGroupBox(tr("Bezpośredni nasłuch SIP / UDP"));
    auto *settings = new QFormLayout(connection);
    settings->addRow(tr("&Nazwa użytkownika"), user_);
    settings->addRow(tr("&Lokalny adres IPv4"), address_);
    settings->addRow(tr("&Port"), port_);
    settings->addRow(listen_);
    settings->addRow(status_);
    auto *chat = new QFormLayout;
    chat->addRow(tr("&Adres odbiorcy"), recipient_);
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(connection);
    layout->addLayout(chat);
    layout->addWidget(transcript_, 1);
    layout->addWidget(message_);
    layout->addWidget(send_, 0, Qt::AlignRight);

    auto *client = new MessagingClient;
    client->moveToThread(&sipThread_);
    connect(&sipThread_, &QThread::finished, client, &QObject::deleteLater);
    connect(this, &MessageWindow::startRequested, client, &MessagingClient::start, Qt::QueuedConnection);
    connect(this, &MessageWindow::stopRequested, client, &MessagingClient::stop, Qt::QueuedConnection);
    connect(this, &MessageWindow::sendRequested, client, &MessagingClient::send, Qt::QueuedConnection);

    connect(listen_, &QPushButton::clicked, this, [this] {
        changing_ = true;
        refresh();
        if (listening_) {
            status_->setText(tr("Zatrzymywanie…"));
            emit stopRequested();
        } else {
            status_->setText(tr("Uruchamianie…"));
            emit startRequested(user_->text(), address_->text(), port_->value());
        }
    });
    connect(client, &MessagingClient::started, this, [this](const QString &uri) {
        listening_ = true;
        changing_ = false;
        status_->setText(tr("Nasłuch: %1").arg(uri));
        refresh();
    });
    connect(client, &MessagingClient::startFailed, this, [this](const QString &reason) {
        changing_ = false;
        status_->setText(tr("Nie można uruchomić nasłuchu: %1").arg(reason));
        refresh();
    });
    connect(client, &MessagingClient::stopped, this, [this] {
        if (sending_)
            transcript_->appendPlainText(tr("Zatrzymano nasłuch przed uzyskaniem wyniku wysyłki."));
        listening_ = changing_ = sending_ = false;
        status_->setText(tr("Nasłuch wyłączony"));
        refresh();
    });
    connect(client, &MessagingClient::receive, this, [this](const QString &from, const QString &body) {
        transcript_->appendPlainText(tr("Od %1:\n%2").arg(from, body));
    });
    connect(client, &MessagingClient::submitted, this, [this](const QString &to, const QString &body) {
        transcript_->appendPlainText(tr("Do %1:\n%2").arg(to, body));
        message_->clear();
    });
    connect(client, &MessagingClient::sendFinished, this, [this](int code, const QString &reason) {
        if (code >= 200 && code < 300)
            transcript_->appendPlainText(tr("Wiadomość zaakceptowana przez SIP (%1). To nie jest potwierdzenie odczytu.").arg(code));
        else if (code > 0)
            transcript_->appendPlainText(tr("Wysłanie nie powiodło się: SIP %1 %2").arg(code).arg(reason));
        else
            transcript_->appendPlainText(tr("Wysłanie nie powiodło się: %1").arg(reason));
        sending_ = false;
        refresh();
    });
    connect(send_, &QPushButton::clicked, this, [this] {
        sending_ = true;
        refresh();
        emit sendRequested(recipient_->text(), message_->toPlainText());
    });
    connect(recipient_, &QLineEdit::textChanged, this, &MessageWindow::refresh);
    connect(message_, &QPlainTextEdit::textChanged, this, &MessageWindow::refresh);
    sipThread_.start();
    refresh();
}

MessageWindow::~MessageWindow()
{
    sipThread_.quit();
    sipThread_.wait();
}

void MessageWindow::refresh()
{
    const bool configure = !listening_ && !changing_;
    user_->setEnabled(configure);
    address_->setEnabled(configure);
    port_->setEnabled(configure);
    listen_->setEnabled(!changing_);
    listen_->setText(listening_ ? tr("Zatrzymaj nasłuch") : tr("Uruchom nasłuch"));
    recipient_->setEnabled(!sending_);
    message_->setReadOnly(sending_);
    send_->setEnabled(listening_ && !changing_ && !sending_ &&
                      !recipient_->text().trimmed().isEmpty() && !message_->toPlainText().trimmed().isEmpty());
}
