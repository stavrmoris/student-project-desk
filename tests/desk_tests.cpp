#include "service.h"

#include <QTemporaryDir>
#include <QtTest>

using namespace desk;

class DeskTests : public QObject {
    Q_OBJECT

private slots:
    void studentValidation();
    void teamAndAssignment();
    void taskTransitions();
    void projectClosure();
    void sqliteRoundTrip();
    void failedSqliteWriteRollsBack();
    void staleWriteIsRejected();
};

namespace {
const QDate start(2026, 11, 2);
const QDate finish(2026, 12, 12);

Id addProject(ProjectService& service)
{
    return service.addProject(QStringLiteral("Каталог"), {}, start, finish);
}

Result result(QString summary = QStringLiteral("Готово"))
{
    return {summary, QStringLiteral("https://example.org/materials"), finish};
}
}

void DeskTests::studentValidation()
{
    MemoryStore store;
    ProjectService service(store);
    QVERIFY_THROWS_EXCEPTION(RuleError, service.addStudent(QStringLiteral(" "), QStringLiteral("25946")));
    const Id student = service.addStudent(QStringLiteral(" Анна "), QStringLiteral("25946"));
    QCOMPARE(service.student(student).name(), QStringLiteral("Анна"));
    QVERIFY_THROWS_EXCEPTION(RuleError, service.editStudent(student, QStringLiteral("Новое имя"), {}));
    QCOMPARE(service.student(student).name(), QStringLiteral("Анна"));
}

void DeskTests::teamAndAssignment()
{
    MemoryStore store;
    ProjectService service(store);
    const Id student = service.addStudent(QStringLiteral("Анна"), QStringLiteral("25946"));
    const Id outsider = service.addStudent(QStringLiteral("Лев"), QStringLiteral("25946"));
    const Id project = addProject(service);
    service.addMember(project, student, QStringLiteral("Аналитик"));
    QVERIFY_THROWS_EXCEPTION(RuleError, service.addMember(project, student, QStringLiteral("Тестировщик")));
    service.editMember(project, student, QStringLiteral("Разработчик"));
    QCOMPARE(service.project(project).members().front().role, QStringLiteral("Разработчик"));
    QVERIFY_THROWS_EXCEPTION(RuleError, service.addTask(project, QStringLiteral("Задача"), {}, finish, outsider));
    QVERIFY_THROWS_EXCEPTION(RuleError, service.addTask(project, QStringLiteral("Задача"), {}, finish.addDays(1), student));
    QVERIFY(service.project(project).tasks().isEmpty());
    service.addTask(project, QStringLiteral("Задача"), {}, finish, student);
    QVERIFY_THROWS_EXCEPTION(RuleError, service.removeMember(project, student));
    QVERIFY_THROWS_EXCEPTION(RuleError, service.editProject(project, QStringLiteral("Каталог"), {}, start, finish.addDays(-1)));
}

void DeskTests::taskTransitions()
{
    MemoryStore store;
    ProjectService service(store);
    const Id project = addProject(service);
    const Id student = service.addStudent(QStringLiteral("Анна"), QStringLiteral("25946"));
    service.addMember(project, student, QStringLiteral("Разработчик"));
    const Id task = service.addTask(project, QStringLiteral("Схема"), {}, finish, {});
    QVERIFY_THROWS_EXCEPTION(RuleError, service.startTask(project, task));
    QVERIFY_THROWS_EXCEPTION(RuleError, service.completeTask(project, task, result()));
    service.editTask(project, task, QStringLiteral("Схема"), {}, finish, student);
    service.startTask(project, task);
    QVERIFY_THROWS_EXCEPTION(RuleError, service.editTask(project, task, QStringLiteral("Схема"), {}, finish, {}));
    QVERIFY_THROWS_EXCEPTION(RuleError, service.completeTask(project, task, result(QStringLiteral(" "))));
    Result invalid = result();
    invalid.url = QStringLiteral("file:///tmp/result");
    QVERIFY_THROWS_EXCEPTION(RuleError, service.completeTask(project, task, invalid));
    QCOMPARE(service.project(project).tasks().front().status(), Status::InProgress);
    service.completeTask(project, task, result());
    const Task& completed = service.project(project).tasks().front();
    QCOMPARE(completed.status(), Status::Done);
    QCOMPARE(completed.result()->summary, QStringLiteral("Готово"));
}

void DeskTests::projectClosure()
{
    MemoryStore store;
    ProjectService service(store);
    const Id project = addProject(service);
    QVERIFY_THROWS_EXCEPTION(RuleError, service.closeProject(project, result()));
    const Id student = service.addStudent(QStringLiteral("Анна"), QStringLiteral("25946"));
    service.addMember(project, student, QStringLiteral("Разработчик"));
    const Id first = service.addTask(project, QStringLiteral("Схема"), {}, finish, student);
    const Id second = service.addTask(project, QStringLiteral("Проверка"), {}, finish, student);
    service.startTask(project, first);
    service.completeTask(project, first, result());
    QCOMPARE(service.project(project).completedCount(), 1);
    QVERIFY_THROWS_EXCEPTION(RuleError, service.closeProject(project, result()));
    service.startTask(project, second);
    service.completeTask(project, second, result());
    service.closeProject(project, result(QStringLiteral("Проект завершён")));
    QCOMPARE(service.project(project).completedCount(), 2);
    QVERIFY_THROWS_EXCEPTION(RuleError, service.addTask(project, QStringLiteral("Ещё задача"), {}, finish, student));
}

void DeskTests::sqliteRoundTrip()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    const QString path = folder.filePath(QStringLiteral("projects.sqlite3"));
    Id student = 0;
    Id project = 0;
    Id task = 0;
    {
        SqliteStore store(path);
        ProjectService service(store);
        student = service.addStudent(QStringLiteral("Анна"), QStringLiteral("25946"));
        project = addProject(service);
        service.addMember(project, student, QStringLiteral("Разработчик"));
        task = service.addTask(project, QStringLiteral("Схема"), {}, finish, student);
        service.startTask(project, task);
        service.completeTask(project, task, result());
        service.closeProject(project, result(QStringLiteral("Итог команды")));
    }
    {
        SqliteStore store(path);
        ProjectService service(store);
        QCOMPARE(service.student(student).group(), QStringLiteral("25946"));
        const Project& saved = service.project(project);
        QCOMPARE(saved.members().front().role, QStringLiteral("Разработчик"));
        QCOMPARE(saved.tasks().front().id(), task);
        QCOMPARE(saved.tasks().front().assignee().value(), student);
        QCOMPARE(saved.tasks().front().result()->url, QStringLiteral("https://example.org/materials"));
        QCOMPARE(saved.result()->summary, QStringLiteral("Итог команды"));
        QVERIFY(service.addStudent(QStringLiteral("Лев"), QStringLiteral("25947")) > task);
    }
}

void DeskTests::failedSqliteWriteRollsBack()
{
    SqliteStore store(QStringLiteral(":memory:"));
    ProjectService service(store);
    const Id student = service.addStudent(QStringLiteral("Анна"), QStringLiteral("25946"));
    const Id project = addProject(service);
    service.addMember(project, student, QStringLiteral("Разработчик"));
    Workspace broken = store.load();
    broken.students.clear();
    QVERIFY_THROWS_EXCEPTION(RuleError, store.save(broken));
    const Workspace saved = store.load();
    QCOMPARE(saved.version, broken.version);
    QCOMPARE(saved.students.front().id(), student);
    QCOMPARE(saved.projects.front().members().size(), 1);
}

void DeskTests::staleWriteIsRejected()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    const QString path = folder.filePath(QStringLiteral("projects.sqlite3"));
    SqliteStore firstStore(path);
    SqliteStore secondStore(path);
    ProjectService first(firstStore);
    ProjectService second(secondStore);
    first.addStudent(QStringLiteral("Анна"), QStringLiteral("25946"));
    QVERIFY_THROWS_EXCEPTION(RuleError, second.addStudent(QStringLiteral("Лев"), QStringLiteral("25946")));
    QVERIFY(second.state().students.isEmpty());
    QCOMPARE(firstStore.load().students.front().name(), QStringLiteral("Анна"));
}

QTEST_GUILESS_MAIN(DeskTests)
#include "desk_tests.moc"
