#pragma once

#include "store.h"
#include <utility>

namespace desk {

/** @brief Runs project actions and saves changes after validation. */
class ProjectService {
public:
    explicit ProjectService(ProjectStore& store);
    const Workspace& state() const { return state_; }
    const Student& student(Id id) const;
    const Project& project(Id id) const;

    Id addStudent(QString name, QString group);
    void editStudent(Id id, QString name, QString group);
    Id addProject(QString title, QString description, QDate start, QDate deadline);
    void editProject(Id id, QString title, QString description, QDate start, QDate deadline);
    void addMember(Id project, Id student, QString role);
    void editMember(Id project, Id student, QString role);
    void removeMember(Id project, Id student);
    Id addTask(Id project, QString title, QString description, QDate deadline, std::optional<Id> assignee);
    void editTask(Id project, Id task, QString title, QString description, QDate deadline,
                  std::optional<Id> assignee);
    void startTask(Id project, Id task);
    void completeTask(Id project, Id task, Result result);
    void closeProject(Id project, Result result);

private:
    template <typename Operation>
    void change(Operation operation)
    {
        Workspace next = state_;
        operation(next);
        next.version = store_.save(next);
        state_ = std::move(next);
    }

    ProjectStore& store_;
    Workspace state_;
};

} // namespace desk
