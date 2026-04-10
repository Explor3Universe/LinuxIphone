#pragma once
#include <QString>
#include <QDateTime>
#include <cstdint>

namespace LinuxIPhone {

enum class NotificationCategory : uint8_t {
    Other             = 0,
    IncomingCall       = 1,
    MissedCall         = 2,
    Voicemail          = 3,
    Social             = 4,
    Schedule           = 5,
    Email              = 6,
    News               = 7,
    HealthAndFitness   = 8,
    BusinessAndFinance = 9,
    Location           = 10,
    Entertainment      = 11
};

enum class NotificationEvent : uint8_t {
    Added    = 0,
    Modified = 1,
    Removed  = 2
};

struct NotificationFlags {
    bool silent        = false;
    bool important     = false;
    bool preExisting   = false;
    bool positiveAction = false;
    bool negativeAction = false;
};

struct Notification {
    uint32_t uid = 0;
    NotificationEvent event = NotificationEvent::Added;
    NotificationCategory category = NotificationCategory::Other;
    NotificationFlags flags;
    uint8_t categoryCount = 0;

    QString appIdentifier;
    QString title;
    QString subtitle;
    QString message;
    QString date;
    QString positiveActionLabel;
    QString negativeActionLabel;

    QDateTime timestamp = QDateTime::currentDateTime();

    bool hasDetails() const { return !title.isEmpty() || !message.isEmpty(); }

    static QString categoryName(NotificationCategory cat) {
        switch (cat) {
        case NotificationCategory::IncomingCall:       return "Входящий звонок";
        case NotificationCategory::MissedCall:         return "Пропущенный звонок";
        case NotificationCategory::Voicemail:          return "Голосовая почта";
        case NotificationCategory::Social:             return "Соцсети";
        case NotificationCategory::Schedule:           return "Календарь";
        case NotificationCategory::Email:              return "Почта";
        case NotificationCategory::News:               return "Новости";
        case NotificationCategory::HealthAndFitness:   return "Здоровье";
        case NotificationCategory::BusinessAndFinance: return "Финансы";
        case NotificationCategory::Location:           return "Геолокация";
        case NotificationCategory::Entertainment:      return "Развлечения";
        default:                                        return "Другое";
        }
    }
};

} // namespace LinuxIPhone
