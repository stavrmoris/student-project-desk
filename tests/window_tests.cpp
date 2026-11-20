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

QTEST_MAIN(WindowTests)
#include "window_tests.moc"
