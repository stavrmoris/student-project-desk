#include "service.h"

#include <algorithm>

namespace desk {
namespace {
template <typename Collection>
decltype(*std::declval<Collection&>().begin()) findById(Collection& records, Id id, const QString& error)
{
    for (decltype(*records.begin()) record : records) {
        if (record.id() == id) {
            return (record);
        }
    }
    throw RuleError(error);
}

Project& projectIn(Workspace& state, Id id)
{
    return findById(state.projects, id, QStringLiteral("Проект не найден."));
}
}

ProjectService::ProjectService(ProjectStore& store) : store_(store), state_(store.load()) {}

const Student& ProjectService::student(Id id) const
{
    return findById(state_.students, id, QStringLiteral("Студент не найден."));
}

const Project& ProjectService::project(Id id) const
{
    return findById(state_.projects, id, QStringLiteral("Проект не найден."));
}

Id ProjectService::addStudent(QString name, QString group)
{
    const Id id = state_.nextId;
    change([&](Workspace& next) {
        next.students.append(Student(next.nextId++, std::move(name), std::move(group)));
    });
    return id;
}

void ProjectService::editStudent(Id id, QString name, QString group)
{
    change([&](Workspace& next) {
        findById(next.students, id, QStringLiteral("Студент не найден.")).edit(std::move(name), std::move(group));
    });
}

Id ProjectService::addProject(QString title, QString description, QDate start, QDate deadline)
{
    const Id id = state_.nextId;
    change([&](Workspace& next) {
        next.projects.append(Project(next.nextId++, std::move(title), std::move(description), start, deadline));
    });
    return id;
}

void ProjectService::editProject(Id id, QString title, QString description, QDate start, QDate deadline)
{
    change([&](Workspace& next) {
        projectIn(next, id).edit(std::move(title), std::move(description), start, deadline);
    });
}

void ProjectService::addMember(Id projectId, Id studentId, QString role)
{
    student(studentId);
    const QVector<TeamMember>& members = project(projectId).members();
    if (std::any_of(members.cbegin(), members.cend(),
                    [studentId](const TeamMember& member) { return member.studentId == studentId; })) {
        throw RuleError(QStringLiteral("Студент уже входит в команду."));
    }
    change([&](Workspace& next) { projectIn(next, projectId).setMember(studentId, std::move(role)); });
}

void ProjectService::editMember(Id projectId, Id studentId, QString role)
{
    const QVector<TeamMember>& members = project(projectId).members();
    if (std::none_of(members.cbegin(), members.cend(),
                     [studentId](const TeamMember& member) { return member.studentId == studentId; })) {
        throw RuleError(QStringLiteral("Участник не найден."));
    }
    change([&](Workspace& next) { projectIn(next, projectId).setMember(studentId, std::move(role)); });
}

void ProjectService::removeMember(Id projectId, Id studentId)
{
    change([&](Workspace& next) { projectIn(next, projectId).removeMember(studentId); });
}

Id ProjectService::addTask(Id projectId, QString title, QString description, QDate deadline,
                           std::optional<Id> assignee)
{
    const Id id = state_.nextId;
    change([&](Workspace& next) {
        projectIn(next, projectId).addTask(next.nextId++, std::move(title), std::move(description),
                                          deadline, assignee);
    });
    return id;
}

void ProjectService::editTask(Id projectId, Id task, QString title, QString description,
                              QDate deadline, std::optional<Id> assignee)
{
    change([&](Workspace& next) {
        projectIn(next, projectId).editTask(task, std::move(title), std::move(description), deadline, assignee);
    });
}

void ProjectService::startTask(Id projectId, Id task)
{
    change([&](Workspace& next) { projectIn(next, projectId).startTask(task); });
}

void ProjectService::completeTask(Id projectId, Id task, Result result)
{
    change([&](Workspace& next) { projectIn(next, projectId).completeTask(task, std::move(result)); });
}

void ProjectService::closeProject(Id projectId, Result result)
{
    change([&](Workspace& next) { projectIn(next, projectId).close(std::move(result)); });
}

} // namespace desk
