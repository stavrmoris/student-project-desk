#include "demo.h"
#include "window.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStyleFactory>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTableWidget>
#include <QTimer>
#include <QtTest>

using namespace desk;

class WindowTests : public QObject {
    Q_OBJECT

private slots:
    void studentProjectAndTaskWorkflow();
    void demoShowsProgressAndResults();
    void cancellingProjectEditKeepsData();
    void taskFiltersShowMatchingRows();
    void closedProjectAllowsViewingResultsOnly();
};

namespace {
void saveForm(QDialog* dialog)
{
    dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Save)->click();
}

void submit(MainWindow& window, const char* buttonName, const std::function<void(QDialog*)>& fill)
{
    QTimer::singleShot(0, &window, [&] {
        QDialog* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (dialog) {
            fill(dialog);
            if (dialog->isVisible()) {
                saveForm(dialog);
            }
            if (dialog->isVisible()) {
                dialog->reject();
            }
        }
    });
    window.findChild<QPushButton*>(QString::fromLatin1(buttonName))->click();
}
}

void WindowTests::studentProjectAndTaskWorkflow()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    const QString database = folder.filePath(QStringLiteral("interface.sqlite3"));
    SqliteStore store(database);
    ProjectService service(store);
    MainWindow window(service);
    window.show();
    window.findChild<QPushButton*>(QStringLiteral("navStudents"))->click();
    submit(window, "newStudent", [](QDialog* dialog) {
        const QList<QLineEdit*> fields = dialog->findChildren<QLineEdit*>();
        fields[0]->setText(QStringLiteral("Анна Соколова"));
        saveForm(dialog);
        QVERIFY(dialog->isVisible());
        QVERIFY(dialog->findChild<QLabel*>(QStringLiteral("formError"))->isVisible());
        QCOMPARE(fields[0]->text(), QStringLiteral("Анна Соколова"));
        fields[1]->setText(QStringLiteral("25946"));
    });
    QCOMPARE(service.state().students.size(), 1);
    window.findChild<QPushButton*>(QStringLiteral("navProjects"))->click();
    submit(window, "newProject", [](QDialog* dialog) {
        dialog->findChild<QLineEdit*>()->setText(QStringLiteral("Каталог"));
    });
    QCOMPARE(service.state().projects.size(), 1);
    QTabWidget* tabs = window.findChild<QTabWidget*>(QStringLiteral("projectTabs"));
    tabs->setCurrentIndex(1);
    submit(window, "newMember", [](QDialog* dialog) {
        dialog->findChild<QLineEdit*>()->setText(QStringLiteral("Разработчик"));
    });
    QCOMPARE(service.state().projects.front().members().size(), 1);
    tabs->setCurrentIndex(0);
    submit(window, "newTask", [](QDialog* dialog) {
        dialog->findChild<QLineEdit*>()->setText(QStringLiteral("Разработать схему"));
        dialog->findChild<QComboBox*>()->setCurrentIndex(1);
    });
    QTableWidget* tasks = window.findChild<QTableWidget*>(QStringLiteral("taskTable"));
    QCOMPARE(tasks->rowCount(), 1);
    tasks->selectRow(0);
    QPushButton* start = window.findChild<QPushButton*>(QStringLiteral("startTask"));
    QVERIFY(start->isEnabled());
    start->click();
    QCOMPARE(tasks->item(0, 3)->text(), QStringLiteral("В работе"));
    submit(window, "finishTask", [](QDialog* dialog) {
        dialog->findChild<QPlainTextEdit*>()->setPlainText(QStringLiteral("Схема готова"));
    });
    QCOMPARE(tasks->item(0, 3)->text(), QStringLiteral("Выполнена"));
    QCOMPARE(window.findChild<QLabel*>(QStringLiteral("progressLabel"))->text(),
             QStringLiteral("Выполнено 1 из 1"));
    submit(window, "closeProject", [](QDialog* dialog) {
        dialog->findChild<QPlainTextEdit*>()->setPlainText(QStringLiteral("Каталог готов"));
    });
    QCOMPARE(window.findChild<QLabel*>(QStringLiteral("projectStatus"))->text(), QStringLiteral("Завершён"));
    QCOMPARE(window.findChild<QTableWidget*>(QStringLiteral("resultsTable"))->rowCount(), 2);

    window.close();
    SqliteStore reopened(database);
    ProjectService saved(reopened);
    MainWindow restored(saved);
    QCOMPARE(restored.findChild<QLabel*>(QStringLiteral("projectStatus"))->text(), QStringLiteral("Завершён"));
    QCOMPARE(restored.findChild<QTableWidget*>(QStringLiteral("resultsTable"))->rowCount(), 2);
}

void WindowTests::demoShowsProgressAndResults()
{
    MemoryStore store;
    ProjectService service(store);
    seedDemo(service);
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QFile style(QStringLiteral(":/desk/desk.qss"));
    QVERIFY(style.open(QIODevice::ReadOnly));
    qApp->setStyleSheet(QString::fromUtf8(style.readAll()));
    MainWindow window(service);
    window.show();
    QCoreApplication::processEvents();
    QCOMPARE(window.findChild<QTableWidget*>(QStringLiteral("taskTable"))->rowCount(), 3);
    QCOMPARE(window.findChild<QLabel*>(QStringLiteral("progressLabel"))->text(),
             QStringLiteral("Выполнено 1 из 3"));
    QCOMPARE(window.findChild<QLabel*>(QStringLiteral("progressPercent"))->text(), QStringLiteral("33 %"));
    const QString preview = qEnvironmentVariable("DESK_TEST_PREVIEW");
    if (!preview.isEmpty()) {
        QVERIFY(window.grab().save(preview));
        window.findChild<QPushButton*>(QStringLiteral("navStudents"))->click();
        QCoreApplication::processEvents();
        QCOMPARE(window.findChild<QTableWidget*>(QStringLiteral("studentTable"))->rowCount(), 4);
        QVERIFY(window.grab().save(QFileInfo(preview).absolutePath() + QStringLiteral("/students.png")));
    }
}

void WindowTests::cancellingProjectEditKeepsData()
{
    MemoryStore store;
    ProjectService service(store);
    const QDate day(2026, 12, 1);
    const QString title = QStringLiteral("Учебный каталог");
    const QString description = QStringLiteral("Первоначальное описание");
    const Id project = service.addProject(title, description, day, day.addDays(7));
    const qint64 version = store.load().version;
    MainWindow window(service);
    window.show();

    bool cancelled = false;
    submit(window, "editProject", [&](QDialog* dialog) {
        QLineEdit* name = dialog->findChild<QLineEdit*>();
        QPlainTextEdit* notes = dialog->findChild<QPlainTextEdit*>();
        QCOMPARE(name->text(), title);
        QCOMPARE(notes->toPlainText(), description);
        name->setText(QStringLiteral("Другое название"));
        notes->setPlainText(QStringLiteral("Изменённое описание"));
        dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Cancel)->click();
        cancelled = true;
    });

    QVERIFY(cancelled);
    QCOMPARE(service.project(project).title(), title);
    QCOMPARE(service.project(project).description(), description);
    QCOMPARE(store.load().version, version);
    QCOMPARE(window.findChild<QLabel*>(QStringLiteral("projectTitle"))->text(), title);
}

void WindowTests::taskFiltersShowMatchingRows()
{
    MemoryStore store;
    ProjectService service(store);
    const QDate day(2026, 12, 1);
    const Id project = service.addProject(QStringLiteral("Каталог"), {}, day, day.addDays(7));
    const Id anna = service.addStudent(QStringLiteral("Анна"), QStringLiteral("25946"));
    const Id lev = service.addStudent(QStringLiteral("Лев"), QStringLiteral("25946"));
    service.addMember(project, anna, QStringLiteral("Разработчик"));
    service.addMember(project, lev, QStringLiteral("Тестировщик"));
    const Id design = service.addTask(project, QStringLiteral("Схема"), {}, day, anna);
    const Id check = service.addTask(project, QStringLiteral("Проверка"), {}, day, lev);
    service.addTask(project, QStringLiteral("Инструкция"), {}, day, anna);
    service.addTask(project, QStringLiteral("Материалы"), {}, day, {});
    service.startTask(project, design);
    service.startTask(project, check);

    MainWindow window(service);
    window.show();
    QComboBox* status = window.findChild<QComboBox*>(QStringLiteral("statusFilter"));
    QComboBox* assignee = window.findChild<QComboBox*>(QStringLiteral("memberFilter"));
    const QTableWidget* tasks = window.findChild<QTableWidget*>(QStringLiteral("taskTable"));
    QVERIFY(status);
    QVERIFY(assignee);
    QVERIFY(tasks);

    QCOMPARE(tasks->rowCount(), 4);
    status->setCurrentIndex(status->findData(static_cast<int>(Status::InProgress)));
    QCOMPARE(tasks->rowCount(), 2);
    QCOMPARE(tasks->item(0, 0)->text(), QStringLiteral("Схема"));
    QCOMPARE(tasks->item(1, 0)->text(), QStringLiteral("Проверка"));

    assignee->setCurrentIndex(assignee->findData(anna));
    QCOMPARE(tasks->rowCount(), 1);
    QCOMPARE(tasks->item(0, 0)->text(), QStringLiteral("Схема"));

    status->setCurrentIndex(0);
    QCOMPARE(tasks->rowCount(), 2);
    QCOMPARE(tasks->item(1, 0)->text(), QStringLiteral("Инструкция"));

    assignee->setCurrentIndex(assignee->findData(-1));
    QCOMPARE(tasks->rowCount(), 1);
    QCOMPARE(tasks->item(0, 0)->text(), QStringLiteral("Материалы"));

    assignee->setCurrentIndex(0);
    QCOMPARE(tasks->rowCount(), 4);
}

void WindowTests::closedProjectAllowsViewingResultsOnly()
{
    MemoryStore store;
    ProjectService service(store);
    const QDate day(2026, 12, 1);
    const Id project = service.addProject(QStringLiteral("Каталог"), {}, day, day.addDays(7));
    const Id student = service.addStudent(QStringLiteral("Анна"), QStringLiteral("25946"));
    service.addMember(project, student, QStringLiteral("Разработчик"));
    const Id task = service.addTask(project, QStringLiteral("Схема"), {}, day, student);
    service.startTask(project, task);
    service.completeTask(project, task, {QStringLiteral("Схема готова"), {}, day});
    const QString summary = QStringLiteral("Каталог готов");
    service.closeProject(project, {summary, {}, day});

    MainWindow window(service);
    window.show();
    QCOMPARE(window.findChild<QLabel*>(QStringLiteral("projectStatus"))->text(), QStringLiteral("Завершён"));
    QTabWidget* tabs = window.findChild<QTabWidget*>(QStringLiteral("projectTabs"));
    window.findChild<QTableWidget*>(QStringLiteral("taskTable"))->selectRow(0);
    QVERIFY(window.findChild<QPushButton*>(QStringLiteral("viewTask"))->isEnabled());
    tabs->setCurrentIndex(1);
    window.findChild<QTableWidget*>(QStringLiteral("membersTable"))->selectRow(0);
    for (const char* name : {"editProject", "closeProject", "newTask", "editTask", "startTask",
                             "finishTask", "newMember", "editMember", "removeMember"}) {
        const QPushButton* button = window.findChild<QPushButton*>(QString::fromLatin1(name));
        QVERIFY2(button, name);
        QVERIFY2(!button->isEnabled(), name);
    }

    tabs->setCurrentIndex(2);
    QTableWidget* results = window.findChild<QTableWidget*>(QStringLiteral("resultsTable"));
    QCOMPARE(results->rowCount(), 2);
    QCOMPARE(results->item(0, 0)->text(), QStringLiteral("Итог проекта"));
    QCOMPARE(results->item(1, 1)->text(), QStringLiteral("Схема готова"));

    bool opened = false;
    QTimer inspectResult;
    inspectResult.setSingleShot(true);
    connect(&inspectResult, &QTimer::timeout, &window, [&] {
        QDialog* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog) {
            return;
        }
        const QPlainTextEdit* content = dialog->findChild<QPlainTextEdit*>();
        opened = content && content->isReadOnly() && content->toPlainText().contains(summary);
        dialog->accept();
    });
    inspectResult.start(0);
    results->cellDoubleClicked(0, 0);
    QVERIFY(opened);
}

QTEST_MAIN(WindowTests)
#include "window_tests.moc"
