#include "demo.h"
#include "window.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFile>
#include <QMessageBox>
#include <QStandardPaths>
#include <QStyleFactory>
#include <memory>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("StudentProjectDesk"));
    app.setOrganizationName(QStringLiteral("LocalCoursework"));
    app.setApplicationDisplayName(QStringLiteral("Учебные проекты"));
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QFile style(QStringLiteral(":/desk/desk.qss"));
    if (style.open(QIODevice::ReadOnly)) {
        app.setStyleSheet(QString::fromUtf8(style.readAll()));
    }

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Учёт учебных проектов и команд"));
    parser.addHelpOption();
    const QCommandLineOption sample({QStringLiteral("sample"), QStringLiteral("demo")},
                                    QStringLiteral("Открыть пример с временными записями"));
    const QCommandLineOption database(QStringLiteral("database"), QStringLiteral("Путь к SQLite"),
                                      QStringLiteral("file"));
    parser.addOption(sample);
    parser.addOption(database);
    parser.process(app);

    try {
        if (parser.isSet(sample) && parser.isSet(database)) {
            throw desk::RuleError(QStringLiteral("Выберите пример или файл базы данных."));
        }
        std::unique_ptr<desk::ProjectStore> store;
        if (parser.isSet(sample)) {
            store = std::make_unique<desk::MemoryStore>();
        } else {
            QString path = parser.value(database);
            if (path.isEmpty()) {
                const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
                if (directory.isEmpty() || !QDir().mkpath(directory)) {
                    throw desk::RuleError(QStringLiteral("Не удалось создать папку данных."));
                }
                path = QDir(directory).filePath(QStringLiteral("projects.sqlite3"));
            }
            store = std::make_unique<desk::SqliteStore>(path);
        }
        desk::ProjectService service(*store);
        if (parser.isSet(sample)) {
            desk::seedDemo(service);
        }
        desk::MainWindow window(service);
        window.show();
        return app.exec();
    } catch (const std::exception& error) {
        QMessageBox::critical(nullptr, QStringLiteral("Не удалось запустить приложение"),
                              QString::fromUtf8(error.what()));
        return 1;
    }
}
