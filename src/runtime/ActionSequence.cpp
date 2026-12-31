// SPDX-License-Identifier: MIT
#include "runtime/ActionSequence.hpp"
#include <QPointer>
#include <QJsonDocument>
#include <QJsonArray>
#include <QRegularExpression>

namespace {
bool bounded(const QVariant& value, int limit) {
    return (value.typeId() == QMetaType::Int || value.typeId() == QMetaType::LongLong ||
            value.typeId() == QMetaType::Double) && value.toDouble() >= 1 &&
           value.toDouble() <= limit && value.toDouble() == value.toInt();
}
bool identifier(const QVariant& value) {
    static const QRegularExpression pattern(R"(\A[\p{L}\p{N}_.@+ -]{1,255}\z)",
                                            QRegularExpression::UseUnicodePropertiesOption);
    return value.typeId() == QMetaType::QString && !value.toString().trimmed().isEmpty() &&
           pattern.match(value.toString()).hasMatch();
}
QString quoted(const QVariant& value) {
    return QString::fromUtf8(QJsonDocument(QJsonArray{value.toString()}).toJson(QJsonDocument::Compact))
        .sliced(1).chopped(1);
}
}

QString ActionSequence::validate(const QVariantMap& sequence) {
    const auto steps = sequence.value("steps").toList();
    if (sequence.size() != 2 || !bounded(sequence.value("version"), 1) ||
        steps.isEmpty() || steps.size() > 32)
        return "Expected sequence version 1 with 1–32 steps";
    int budget = 0;
    for (int i = 0; i < steps.size(); ++i) {
        const auto s = steps[i].toMap();
        const auto kind = s.value("kind").toString();
        const auto ms = s.value("ms");
        QStringList keys{"kind"};
        if (kind == "delay" || kind == "wait") {
            if (!bounded(ms, 30000) || (budget += ms.toInt()) > 120000)
                return "Use 1–30000 ms per timer and at most two minutes in total";
            keys << "ms";
        }
        if (kind == "launch" || kind == "provider") {
            keys << "target";
            if (!identifier(s.value("target")))
                return "Select an application or provider action";
        }
        if (kind == "wait" || kind == "if" || kind == "provider") {
            keys << "provider";
            if (!identifier(s.value("provider")))
                return "Select a provider";
            if (kind != "provider") {
                if (!identifier(s.value("field")) || (kind == "if" && i + 1 == steps.size()))
                    return "Choose a field and put an action after a condition";
                keys << "field";
            }
            keys << "argument";
            const auto arg = s.value("argument");
            if (arg.typeId() != QMetaType::QString || arg.toString().size() > 1024 ||
                arg.toString().contains(QRegularExpression(R"([\p{Cf}\x00])")))
                return "Invalid step value";
        } else if (kind != "delay" && kind != "launch")
            return "Unsupported step";
        for (auto it = s.cbegin(); it != s.cend(); ++it)
            if (!keys.contains(it.key()))
                return "Unexpected step property";
    }
    return {};
}

ActionSequence::ActionSequence(Dispatch dispatch, Read read)
    : dispatch_(std::move(dispatch)), read_(std::move(read)) {
    timer_.setSingleShot(true);
    connect(&timer_, &QTimer::timeout, this, [this] {
        complete(steps_[index_].toMap().value("kind") == "delay");
    });
}

bool ActionSequence::prepare(const QVariantMap& sequence) {
    if (running_ || ready_ || !validate(sequence).isEmpty())
        return false;
    steps_ = sequence.value("steps").toList();
    review_.clear();
    for (const auto& entry : steps_) {
        const auto s = entry.toMap();
        const auto kind = s.value("kind").toString();
        const auto provider = s.value("provider").toString();
        const auto ms = s.value("ms").toString() + " ms";
        const auto target = quoted(s.value("target"));
        const auto arg = quoted(s.value("argument"));
        if (kind == "delay")
            review_ << "Pause for " + ms;
        else if (kind == "launch")
            review_ << "Open " + target;
        else if (kind == "provider")
            review_ << provider + " → " + target + " with " + arg;
        else
            review_ << (kind == "if" ? QString("Only run next step if ") : "Wait up to " + ms + " for ") +
                        provider + " / " + s.value("field").toString() + " = " + arg;
    }
    index_ = 0;
    ready_ = true;
    status_ = "Review all actions before running";
    emit changed();
    return true;
}

void ActionSequence::runOnce() {
    if (!ready_)
        return;
    ready_ = false;
    running_ = true;
    index_ = 0;
    advance();
}
void ActionSequence::finish(const QString& result) {
    ++generation_;
    timer_.stop();
    running_ = waiting_ = ready_ = false;
    status_ = result;
    emit changed();
}
void ActionSequence::cancel() {
    if (running_ || ready_)
        finish("Cancelled");
}
bool ActionSequence::matches() const {
    const auto s = steps_[index_].toMap();
    const auto value = read_(s.value("provider").toString(), s.value("field").toString());
    return value.isValid() && !value.isNull() && value.toString() == s.value("argument").toString();
}
void ActionSequence::invalidateProvider(const QString& id) {
    if (!ready_ && !running_)
        return;
    for (int i = index_; i < steps_.size(); ++i)
        if (steps_[i].toMap().value("provider").toString() == id)
            return finish("Provider changed or disconnected · " + id);
}
void ActionSequence::refresh() {
    if (waiting_ && matches())
        complete(true);
}
void ActionSequence::complete(bool ok) {
    timer_.stop();
    waiting_ = false;
    if (!ok)
        return finish(QString("Step %1 failed or timed out").arg(index_ + 1));
    ++index_;
    // Invalidate a late completion before yielding to Qt. A cancel or another
    // sequence can run before the next event-loop turn.
    const auto token = ++generation_;
    QTimer::singleShot(0, this, [this, token] {
        if (generation_ == token)
            advance();
    });
}
void ActionSequence::advance() {
    if (index_ >= steps_.size())
        return finish("Completed");
    const auto token = ++generation_;
    const auto s = steps_[index_].toMap();
    const auto kind = s.value("kind").toString();
    status_ = QString("Running step %1 of %2").arg(index_ + 1).arg(steps_.size());
    emit changed();
    if (generation_ != token)
        return;
    if (kind == "if") {
        if (!matches())
            ++index_;
        return complete(true);
    }
    if (kind == "wait" || kind == "delay") {
        timer_.start(s.value("ms").toInt());
        waiting_ = kind == "wait";
        return refresh();
    }
    timer_.start(5000);
    if (!dispatch_(s, [self = QPointer(this), token](bool ok) {
            if (self && self->generation_ == token)
                self->complete(ok);
        }) && token == generation_)
        complete(false);
}
