#pragma once

#include <QThread>
#include <QWidget>

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class MessagingClient;

class MessageWindow final : public QWidget {
    Q_OBJECT

public:
    MessageWindow();
    ~MessageWindow() override;

signals:
    void startRequested(QString user, QString address, int port);
    void stopRequested();
    void sendRequested(QString recipient, QString message);

private:
    void refresh();
    QThread sipThread_;
    QLineEdit *user_;
    QLineEdit *address_;
    QSpinBox *port_;
    QPushButton *listen_;
    QLabel *status_;
    QLineEdit *recipient_;
    QPlainTextEdit *transcript_;
    QPlainTextEdit *message_;
    QPushButton *send_;
    bool listening_ = false;
    bool changing_ = false;
    bool sending_ = false;
};
