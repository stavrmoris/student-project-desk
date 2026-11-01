#pragma once

#include <QDate>
#include <QString>
#include <QVector>
#include <optional>
#include <stdexcept>

namespace desk {

using Id = qint64;

/** @brief An app rule error with a message for the user. */
class RuleError final : public std::runtime_error {
public:
    explicit RuleError(const QString& message) : std::runtime_error(message.toUtf8().constData()) {}
};

/** @brief Task states in their normal order. */
enum class Status { Created, InProgress, Done };

QString statusLabel(Status status);

/** @brief The result of a finished task or project. */
struct Result {
    QString summary;
    QString url;
    QDate date;
};

/** @brief A student with a fixed ID and a separate record. */
class Student {
public:
    Student(Id id, QString name, QString group);
    Id id() const { return id_; }
    const QString& name() const { return name_; }
    const QString& group() const { return group_; }
    void edit(QString name, QString group);

private:
    Id id_;
    QString name_;
    QString group_;
};

/** @brief A student membership in one project. */
struct TeamMember {
    Id studentId;
    QString role;
};

/** @brief A task checks status changes and keeps its result. */
class Task {
public:
    Task(Id id, QString title, QString description, QDate deadline,
         std::optional<Id> assignee = {}, Status status = Status::Created,
         std::optional<Result> result = {});
    Id id() const { return id_; }
    const QString& title() const { return title_; }
    const QString& description() const { return description_; }
    QDate deadline() const { return deadline_; }
    std::optional<Id> assignee() const { return assignee_; }
    Status status() const { return status_; }
    const std::optional<Result>& result() const { return result_; }

    void edit(QString title, QString description, QDate deadline, std::optional<Id> assignee);
    void start();
    void complete(Result result);

private:
    Id id_;
    QString title_;
    QString description_;
    QDate deadline_;
    std::optional<Id> assignee_;
    Status status_;
    std::optional<Result> result_;
};

/** @brief A project owns tasks and team members. Members refer to students by ID. */
class Project {
public:
    Project(Id id, QString title, QString description, QDate start, QDate deadline,
            QVector<TeamMember> members = {}, QVector<Task> tasks = {},
            std::optional<Result> result = {});
    Id id() const { return id_; }
    const QString& title() const { return title_; }
    const QString& description() const { return description_; }
    QDate startDate() const { return start_; }
    QDate deadline() const { return deadline_; }
    const QVector<TeamMember>& members() const { return members_; }
    const QVector<Task>& tasks() const { return tasks_; }
    const std::optional<Result>& result() const { return result_; }
    qsizetype completedCount() const;

    void edit(QString title, QString description, QDate start, QDate deadline);
    void setMember(Id student, QString role);
    void removeMember(Id student);
    void addTask(Id id, QString title, QString description, QDate deadline, std::optional<Id> assignee);
    void editTask(Id task, QString title, QString description, QDate deadline, std::optional<Id> assignee);
    void startTask(Id task);
    void completeTask(Id task, Result result);
    void close(Result result);

private:
    void requireActive() const;
    void checkAssignee(std::optional<Id> id) const;
    void checkDeadline(QDate date) const;
    Task& task(Id id);

    Id id_;
    QString title_;
    QString description_;
    QDate start_;
    QDate deadline_;
    QVector<TeamMember> members_;
    QVector<Task> tasks_;
    std::optional<Result> result_;
};

/** @brief A consistent snapshot of the app data. */
struct Workspace {
    QVector<Student> students;
    QVector<Project> projects;
    Id nextId = 1;
    qint64 version = 0;
};

} // namespace desk
