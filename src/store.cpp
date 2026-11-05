#include "store.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

namespace desk {
namespace {
[[noreturn]] void sqlError(const QSqlError& error)
{
    throw RuleError(QStringLiteral("Ошибка SQLite. %1").arg(error.text()));
}

void versionError()
{
    throw RuleError(QStringLiteral("Данные изменились в другом окне приложения. Перезапустите программу."));
}

QSqlQuery query(const QSqlDatabase& db, const QString& sql,
                const QVariantList& arguments = {})
{
    QSqlQuery result(db);
    if (!result.prepare(sql)) {
        sqlError(result.lastError());
    }
    for (const QVariant& argument : arguments) {
        result.addBindValue(argument);
    }
    if (!result.exec()) {
        sqlError(result.lastError());
    }
    return result;
}

class Transaction {
public:
    explicit Transaction(QSqlDatabase& db) : db_(db)
    {
        if (!db_.transaction()) {
            sqlError(db_.lastError());
        }
    }

    ~Transaction()
    {
        if (!committed_) {
            db_.rollback();
        }
    }

    void commit()
    {
        if (!db_.commit()) {
            sqlError(db_.lastError());
        }
        committed_ = true;
    }

private:
    QSqlDatabase& db_;
    bool committed_ = false;
};

std::optional<Result> readResult(const QSqlQuery& row, int first)
{
    if (row.isNull(first)) {
        return {};
    }
    return Result{row.value(first).toString(), row.value(first + 1).toString(),
                  QDate::fromString(row.value(first + 2).toString(), Qt::ISODate)};
}

QVariantList withResult(QVariantList values, const std::optional<Result>& result)
{
    if (result) {
        values << result->summary << result->url << result->date.toString(Qt::ISODate);
    } else {
        values << QVariant() << QVariant() << QVariant();
    }
    return values;
}

QVariant text(const QString& value)
{
    return value.isNull() ? QStringLiteral("") : value;
}

Workspace readWorkspace(QSqlDatabase& db)
{
    Workspace state;
    QSqlQuery metadata = query(db, QStringLiteral("SELECT next_id, version FROM metadata WHERE id = 1"));
    if (!metadata.next()) {
        throw RuleError(QStringLiteral("В базе отсутствуют метаданные проекта."));
    }
    state.nextId = metadata.value(0).toLongLong();
    state.version = metadata.value(1).toLongLong();

    QSqlQuery students = query(db, QStringLiteral("SELECT id, name, student_group FROM students ORDER BY id"));
    while (students.next()) {
        state.students.append(Student(students.value(0).toLongLong(),
                                      students.value(1).toString(), students.value(2).toString()));
    }

    QSqlQuery projects = query(db, QStringLiteral(
        "SELECT id, title, description, start, deadline, summary, url, result_date FROM projects ORDER BY id"));
    while (projects.next()) {
        const Id projectId = projects.value(0).toLongLong();
        QVector<TeamMember> members;
        QVector<Task> tasks;
        QSqlQuery membersQuery = query(db, QStringLiteral(
            "SELECT student_id, role FROM members WHERE project_id = ? ORDER BY student_id"), {projectId});
        while (membersQuery.next()) {
            members.append(TeamMember{membersQuery.value(0).toLongLong(), membersQuery.value(1).toString()});
        }
        QSqlQuery tasksQuery = query(db, QStringLiteral(
            "SELECT id, title, description, deadline, assignee, status, summary, url, result_date "
            "FROM tasks WHERE project_id = ? ORDER BY id"), {projectId});
        while (tasksQuery.next()) {
            const std::optional<Id> assignee = tasksQuery.isNull(4)
                ? std::nullopt : std::optional<Id>(tasksQuery.value(4).toLongLong());
            tasks.append(Task(tasksQuery.value(0).toLongLong(), tasksQuery.value(1).toString(),
                              tasksQuery.value(2).toString(),
                              QDate::fromString(tasksQuery.value(3).toString(), Qt::ISODate),
                              assignee, static_cast<Status>(tasksQuery.value(5).toInt()),
                              readResult(tasksQuery, 6)));
        }
        state.projects.append(Project(projectId, projects.value(1).toString(), projects.value(2).toString(),
                                      QDate::fromString(projects.value(3).toString(), Qt::ISODate),
                                      QDate::fromString(projects.value(4).toString(), Qt::ISODate),
                                      std::move(members), std::move(tasks), readResult(projects, 5)));
    }
    return state;
}
}

qint64 MemoryStore::save(const Workspace& state)
{
    if (state.version != state_.version) {
        versionError();
    }
    state_ = state;
    return ++state_.version;
}

SqliteStore::SqliteStore(const QString& path)
    : connection_(QUuid::createUuid().toString()),
      db_(QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection_))
{
    try {
        db_.setDatabaseName(path);
        db_.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=3000"));
        if (!db_.open()) {
            sqlError(db_.lastError());
        }
        query(db_, QStringLiteral("PRAGMA foreign_keys = ON"));
        Transaction transaction(db_);
        query(db_, QStringLiteral(
            "CREATE TABLE IF NOT EXISTS metadata (id INTEGER PRIMARY KEY CHECK(id = 1), "
            "next_id INTEGER NOT NULL, version INTEGER NOT NULL)"));
        query(db_, QStringLiteral("INSERT OR IGNORE INTO metadata VALUES (1, 1, 0)"));
        query(db_, QStringLiteral(
            "CREATE TABLE IF NOT EXISTS students (id INTEGER PRIMARY KEY, name TEXT NOT NULL, "
            "student_group TEXT NOT NULL)"));
        query(db_, QStringLiteral(
            "CREATE TABLE IF NOT EXISTS projects (id INTEGER PRIMARY KEY, title TEXT NOT NULL, "
            "description TEXT NOT NULL, start TEXT NOT NULL, deadline TEXT NOT NULL, "
            "summary TEXT, url TEXT, result_date TEXT)"));
        query(db_, QStringLiteral(
            "CREATE TABLE IF NOT EXISTS members (project_id INTEGER NOT NULL REFERENCES projects(id), "
            "student_id INTEGER NOT NULL REFERENCES students(id), role TEXT NOT NULL, "
            "PRIMARY KEY(project_id, student_id))"));
        query(db_, QStringLiteral(
            "CREATE TABLE IF NOT EXISTS tasks (id INTEGER PRIMARY KEY, "
            "project_id INTEGER NOT NULL REFERENCES projects(id), title TEXT NOT NULL, "
            "description TEXT NOT NULL, deadline TEXT NOT NULL, assignee INTEGER, "
            "status INTEGER NOT NULL CHECK(status BETWEEN 0 AND 2), summary TEXT, url TEXT, result_date TEXT, "
            "FOREIGN KEY(project_id, assignee) REFERENCES members(project_id, student_id), "
            "CHECK(status = 0 OR assignee IS NOT NULL), CHECK((status = 2) = (summary IS NOT NULL)))"));
        transaction.commit();
    } catch (...) {
        db_ = QSqlDatabase();
        QSqlDatabase::removeDatabase(connection_);
        throw;
    }
}

SqliteStore::~SqliteStore()
{
    db_.close();
    db_ = QSqlDatabase();
    QSqlDatabase::removeDatabase(connection_);
}

Workspace SqliteStore::load()
{
    Transaction transaction(db_);
    Workspace state = readWorkspace(db_);
    transaction.commit();
    return state;
}

qint64 SqliteStore::save(const Workspace& state)
{
    Transaction transaction(db_);
    const QSqlQuery update = query(db_, QStringLiteral(
        "UPDATE metadata SET next_id = ?, version = version + 1 WHERE id = 1 AND version = ?"),
        {state.nextId, state.version});
    if (update.numRowsAffected() != 1) {
        versionError();
    }

    // Save the full snapshot and keep the record IDs.
    query(db_, QStringLiteral("DELETE FROM tasks"));
    query(db_, QStringLiteral("DELETE FROM members"));
    query(db_, QStringLiteral("DELETE FROM projects"));
    query(db_, QStringLiteral("DELETE FROM students"));

    for (const Student& student : state.students) {
        query(db_, QStringLiteral("INSERT INTO students VALUES (?, ?, ?)"),
              {student.id(), student.name(), student.group()});
    }
    for (const Project& project : state.projects) {
        query(db_, QStringLiteral("INSERT INTO projects VALUES (?, ?, ?, ?, ?, ?, ?, ?)"),
              withResult({project.id(), project.title(), text(project.description()),
                          project.startDate().toString(Qt::ISODate), project.deadline().toString(Qt::ISODate)},
                         project.result()));
        for (const TeamMember& member : project.members()) {
            query(db_, QStringLiteral("INSERT INTO members VALUES (?, ?, ?)"),
                  {project.id(), member.studentId, member.role});
        }
        for (const Task& task : project.tasks()) {
            const QVariant assignee = task.assignee() ? QVariant(*task.assignee()) : QVariant();
            query(db_, QStringLiteral("INSERT INTO tasks VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"),
                  withResult({task.id(), project.id(), task.title(), text(task.description()),
                              task.deadline().toString(Qt::ISODate), assignee, static_cast<int>(task.status())},
                             task.result()));
        }
    }

    transaction.commit();
    return state.version + 1;
}

} // namespace desk
