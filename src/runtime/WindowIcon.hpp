// SPDX-License-Identifier: MIT
#pragma once

#include <QDataStream>
#include <QIcon>
#include <QSocketNotifier>
#include <QTimer>
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#include <utility>

// KWin writes a serialized QIcon and closes its end of the pipe. Never wait
// for a compositor write on the event thread. A window owns one transfer.
class WindowIconRead final : public QObject {
  public:
    template<class Request, class Complete>
    WindowIconRead(Request request, Complete complete) {
        int pipe[2];
        if (::pipe2(pipe, O_CLOEXEC) != 0)
            return;
        fd_ = pipe[0];
        if (::fcntl(fd_, F_SETFL, O_NONBLOCK) < 0) {
            ::close(pipe[1]);
            finish();
            return;
        }
        request(pipe[1]);
        ::close(pipe[1]);
        notifier_ = new QSocketNotifier(fd_, QSocketNotifier::Read, this);
        connect(notifier_, &QSocketNotifier::activated, this, [this, complete] {
            char block[16384];
            for (;;) {
                const auto n = ::read(fd_, block, sizeof(block));
                if (n < 0 && errno == EINTR)
                    continue;
                if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
                    return;
                if (n <= 0 || bytes_.size() + n > 4 * 1024 * 1024) {
                    finish();
                    const auto data = std::exchange(bytes_, {});
                    if (!n && !data.isEmpty()) {
                        QDataStream stream(data);
                        QIcon icon;
                        stream >> icon;
                        if (stream.status() == QDataStream::Ok && !icon.isNull())
                            complete(icon);
                    }
                    return;
                }
                bytes_.append(block, n);
            }
        });
        QTimer::singleShot(2000, this, [this] {
            finish();
            bytes_.clear();
        });
    }
    ~WindowIconRead() override { finish(); }

  private:
    void finish() {
        if (notifier_)
            notifier_->setEnabled(false);
        if (fd_ >= 0)
            ::close(std::exchange(fd_, -1));
    }
    int fd_ = -1;
    QByteArray bytes_;
    QSocketNotifier* notifier_ = nullptr;
};
