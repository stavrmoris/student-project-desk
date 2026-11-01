#include "model.h"

#include <QUrl>
#include <algorithm>
#include <utility>

namespace desk {
namespace {
QString required(QString value, const QString& message)
{
    value = value.trimmed();
    if (value.isEmpty()) {
        throw RuleError(message);
    }
    return value;
}

Result checkedResult(Result result)
{
    result.summary = required(result.summary, QStringLiteral("Опишите результат."));
    result.url = result.url.trimmed();
    if (!result.url.isEmpty()) {
        const QUrl url(result.url, QUrl::StrictMode);
        if (!url.isValid() || url.host().isEmpty() ||
            (url.scheme() != QStringLiteral("https") && url.scheme() != QStringLiteral("http"))) {
            throw RuleError(QStringLiteral("Укажите ссылку, начинающуюся с https:// или http://."));
        }
    }
    if (!result.date.isValid()) {
        throw RuleError(QStringLiteral("Укажите корректную дату результата."));
    }
    return result;
}
}

QString statusLabel(Status status)
{
    switch (status) {
    case Status::Created: return QStringLiteral("Создана");
    case Status::InProgress: return QStringLiteral("В работе");
    case Status::Done: return QStringLiteral("Выполнена");
    }
    throw RuleError(QStringLiteral("Неизвестный статус задачи."));
}

Student::Student(Id id, QString name, QString group) : id_(id)
{
    edit(std::move(name), std::move(group));
}

void Student::edit(QString name, QString group)
{
    name = required(name, QStringLiteral("Укажите ФИО студента."));
    group = required(group, QStringLiteral("Укажите учебную группу."));
    name_ = std::move(name);
    group_ = std::move(group);
}

Task::Task(Id id, QString title, QString description, QDate deadline,
           std::optional<Id> assignee, Status status, std::optional<Result> result)
    : id_(id), status_(Status::Created)
{
    edit(std::move(title), std::move(description), deadline, assignee);
    if ((status != Status::Created && !assignee) || ((status == Status::Done) != result.has_value())) {
        throw RuleError(QStringLiteral("Статус задачи не согласован с исполнителем или результатом."));
    }
    statusLabel(status);
    status_ = status;
    if (result) {
        result_ = checkedResult(std::move(*result));
    }
}

void Task::edit(QString title, QString description, QDate deadline, std::optional<Id> assignee)
{
    if (status_ == Status::Done) {
        throw RuleError(QStringLiteral("Выполненная задача доступна для просмотра."));
    }
    title = required(title, QStringLiteral("Укажите название задачи."));
    if (!deadline.isValid()) {
        throw RuleError(QStringLiteral("Укажите корректный срок задачи."));
    }
    if (status_ == Status::InProgress && !assignee) {
        throw RuleError(QStringLiteral("У задачи в работе должен быть исполнитель."));
    }
    title_ = std::move(title);
    description_ = description.trimmed();
    deadline_ = deadline;
    assignee_ = assignee;
}

void Task::start()
{
    if (status_ != Status::Created || !assignee_) {
        throw RuleError(QStringLiteral("В работу можно взять новую задачу с исполнителем."));
    }
    status_ = Status::InProgress;
}

void Task::complete(Result result)
{
    if (status_ != Status::InProgress) {
        throw RuleError(QStringLiteral("Завершить можно только задачу в работе."));
    }
    result_ = checkedResult(std::move(result));
    status_ = Status::Done;
}

Project::Project(Id id, QString title, QString description, QDate start, QDate deadline,
                 QVector<TeamMember> members, QVector<Task> tasks, std::optional<Result> result)
    : id_(id), members_(std::move(members)), tasks_(std::move(tasks))
{
    edit(std::move(title), std::move(description), start, deadline);
    for (const Task& entry : tasks_) {
        checkAssignee(entry.assignee());
    }
    if (result) {
        close(std::move(*result));
    }
}

qsizetype Project::completedCount() const
{
    return std::count_if(tasks_.cbegin(), tasks_.cend(),
                         [](const Task& entry) { return entry.status() == Status::Done; });
}

void Project::requireActive() const
{
    if (result_) {
        throw RuleError(QStringLiteral("Завершённый проект доступен для просмотра."));
    }
}

void Project::checkAssignee(std::optional<Id> id) const
{
    if (id && std::none_of(members_.cbegin(), members_.cend(),
                           [id](const TeamMember& member) { return member.studentId == *id; })) {
        throw RuleError(QStringLiteral("Исполнитель должен входить в команду проекта."));
    }
}

void Project::checkDeadline(QDate date) const
{
    if (!date.isValid() || date < start_ || date > deadline_) {
        throw RuleError(QStringLiteral("Срок задачи должен попадать в период проекта."));
    }
}

void Project::edit(QString title, QString description, QDate start, QDate deadline)
{
    requireActive();
    title = required(title, QStringLiteral("Укажите название проекта."));
    if (!start.isValid() || !deadline.isValid() || start > deadline) {
        throw RuleError(QStringLiteral("Дата окончания должна быть не раньше даты начала."));
    }
    for (const Task& entry : tasks_) {
        if (entry.deadline() < start || entry.deadline() > deadline) {
            throw RuleError(QStringLiteral("Период проекта должен включать сроки его задач."));
        }
    }
    title_ = std::move(title);
    description_ = description.trimmed();
    start_ = start;
    deadline_ = deadline;
}

void Project::setMember(Id student, QString role)
{
    requireActive();
    role = required(role, QStringLiteral("Укажите роль участника."));
    for (TeamMember& member : members_) {
        if (member.studentId == student) {
            member.role = std::move(role);
            return;
        }
    }
    members_.append(TeamMember{student, std::move(role)});
}

void Project::removeMember(Id student)
{
    requireActive();
    for (const Task& entry : tasks_) {
        if (entry.assignee() == student) {
            throw RuleError(QStringLiteral("У участника есть назначенные задачи."));
        }
    }
    for (qsizetype i = 0; i < members_.size(); ++i) {
        if (members_[i].studentId == student) {
            members_.removeAt(i);
            return;
        }
    }
    throw RuleError(QStringLiteral("Участник не найден."));
}

void Project::addTask(Id id, QString title, QString description, QDate deadline, std::optional<Id> assignee)
{
    requireActive();
    checkAssignee(assignee);
    checkDeadline(deadline);
    tasks_.append(Task(id, std::move(title), std::move(description), deadline, assignee));
}

void Project::editTask(Id id, QString title, QString description, QDate deadline, std::optional<Id> assignee)
{
    requireActive();
    checkAssignee(assignee);
    checkDeadline(deadline);
    task(id).edit(std::move(title), std::move(description), deadline, assignee);
}

Task& Project::task(Id id)
{
    for (Task& entry : tasks_) {
        if (entry.id() == id) {
            return entry;
        }
    }
    throw RuleError(QStringLiteral("Задача не найдена."));
}

void Project::startTask(Id id)
{
    requireActive();
    task(id).start();
}

void Project::completeTask(Id id, Result result)
{
    requireActive();
    task(id).complete(std::move(result));
}

void Project::close(Result result)
{
    requireActive();
    if (tasks_.isEmpty() || completedCount() != tasks_.size()) {
        throw RuleError(QStringLiteral("Добавьте задачи и завершите их перед закрытием проекта."));
    }
    result_ = checkedResult(std::move(result));
}
} // namespace desk
