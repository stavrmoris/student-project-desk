#include "window.h"

#include <QComboBox>
#include <QDateEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <algorithm>

namespace desk {
namespace {
class Form final : public QDialog {
public:
    Form(QWidget* parent, const QString& title) : QDialog(parent)
    {
        setWindowTitle(title);
        setMinimumWidth(450);
        QVBoxLayout* layout = new QVBoxLayout(this);
        layout->setContentsMargins(22, 20, 22, 19);
        layout->setSpacing(13);
        QLabel* heading = new QLabel(title);
        heading->setTextFormat(Qt::PlainText);
        heading->setObjectName(QStringLiteral("sectionTitle"));
        layout->addWidget(heading);
        fields_ = new QFormLayout;
        fields_->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        fields_->setVerticalSpacing(10);
        layout->addLayout(fields_);
        error_ = new QLabel;
        error_->setTextFormat(Qt::PlainText);
        error_->setObjectName(QStringLiteral("formError"));
        error_->setWordWrap(true);
        error_->hide();
        layout->addWidget(error_);
        buttons_ = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
        buttons_->button(QDialogButtonBox::Save)->setText(QStringLiteral("Сохранить"));
        buttons_->button(QDialogButtonBox::Save)->setProperty("primary", true);
        buttons_->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Отмена"));
        layout->addWidget(buttons_);
        connect(buttons_, &QDialogButtonBox::rejected, this, &QDialog::reject);
    }

    QLineEdit* line(const QString& label, const QString& value = {})
    {
        QLineEdit* widget = new QLineEdit(value);
        widget->setMaxLength(240);
        fields_->addRow(label, widget);
        return widget;
    }

    QPlainTextEdit* notes(const QString& label, const QString& value = {})
    {
        QPlainTextEdit* widget = new QPlainTextEdit(value);
        widget->setMinimumHeight(82);
        widget->setMaximumHeight(120);
        fields_->addRow(label, widget);
        return widget;
    }

    QDateEdit* date(const QString& label, QDate value)
    {
        QDateEdit* widget = new QDateEdit(value);
        widget->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
        widget->setCalendarPopup(true);
        fields_->addRow(label, widget);
        return widget;
    }

    QComboBox* choice(const QString& label)
    {
        QComboBox* widget = new QComboBox;
        fields_->addRow(label, widget);
        return widget;
    }

    bool run(const std::function<void()>& save)
    {
        connect(buttons_, &QDialogButtonBox::accepted, this, [this, &save] {
            try {
                save();
                accept();
            } catch (const RuleError& error) {
                error_->setText(QString::fromUtf8(error.what()));
                error_->show();
                adjustSize();
            }
        });
        return exec() == QDialog::Accepted;
    }

private:
    QFormLayout* fields_;
    QDialogButtonBox* buttons_;
    QLabel* error_;
};

void showRecord(QWidget* parent, const QString& title, const QString& text)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.resize(535, 325);
    QVBoxLayout* body = new QVBoxLayout(&dialog);
    body->setContentsMargins(20, 20, 20, 18);
    QLabel* heading = new QLabel(title);
    heading->setTextFormat(Qt::PlainText);
    heading->setWordWrap(true);
    heading->setObjectName(QStringLiteral("sectionTitle"));
    body->addWidget(heading);
    QPlainTextEdit* content = new QPlainTextEdit(text);
    content->setReadOnly(true);
    body->addWidget(content, 1);
    QPushButton* close = new QPushButton(QStringLiteral("Закрыть"));
    body->addWidget(close, 0, Qt::AlignRight);
    QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.exec();
}

QString resultText(const Result& result)
{
    QString text = QStringLiteral("%1\n\n%2").arg(result.date.toString(QStringLiteral("dd.MM.yyyy")),
                                                   result.summary);
    if (!result.url.isEmpty()) {
        text += QStringLiteral("\n\n") + result.url;
    }
    return text;
}
}

void MainWindow::perform(const std::function<void()>& action)
{
    try {
        action();
        refreshProject();
    } catch (const RuleError& error) {
        QMessageBox::warning(this, QStringLiteral("Действие не выполнено"), QString::fromUtf8(error.what()));
    }
}

void MainWindow::studentForm(Id id)
{
    const Student* student = id ? &service_.student(id) : nullptr;
    Form form(this, student ? QStringLiteral("Карточка студента") : QStringLiteral("Новый студент"));
    QLineEdit* name = form.line(QStringLiteral("ФИО"), student ? student->name() : QString());
    QLineEdit* group = form.line(QStringLiteral("Группа"), student ? student->group() : QString());
    if (form.run([&] {
        if (id) {
            service_.editStudent(id, name->text(), group->text());
        } else {
            id = service_.addStudent(name->text(), group->text());
        }
    })) {
        studentSearch_->clear();
        refreshStudents(id);
        refreshProject();
    }
}

void MainWindow::projectForm(Id id)
{
    const Project* project = id ? &service_.project(id) : nullptr;
    Form form(this, project ? QStringLiteral("Изменить проект") : QStringLiteral("Новый проект"));
    QLineEdit* name = form.line(QStringLiteral("Название"), project ? project->title() : QString());
    QPlainTextEdit* description = form.notes(QStringLiteral("Описание"), project ? project->description() : QString());
    QDateEdit* start = form.date(QStringLiteral("Начало"), project ? project->startDate() : QDate::currentDate());
    QDateEdit* end = form.date(QStringLiteral("Окончание"), project ? project->deadline() : QDate::currentDate().addDays(30));
    if (form.run([&] {
        if (id) {
            service_.editProject(id, name->text(), description->toPlainText(), start->date(), end->date());
        } else {
            id = service_.addProject(name->text(), description->toPlainText(), start->date(), end->date());
        }
    })) {
        projectSearch_->clear();
        refreshProjects(id);
    }
}

void MainWindow::memberForm(Id id)
{
    const Project& project = service_.project(projectId());
    QString role;
    if (id) {
        for (const TeamMember& member : project.members()) {
            if (member.studentId == id) {
                role = member.role;
                break;
            }
        }
    }
    Form form(this, id ? QStringLiteral("Роль участника") : QStringLiteral("Добавить участника"));
    QComboBox* students = form.choice(QStringLiteral("Студент"));
    for (const Student& student : service_.state().students) {
        const bool inTeam = std::any_of(project.members().cbegin(), project.members().cend(),
            [&student](const TeamMember& member) { return member.studentId == student.id(); });
        if (student.id() == id || (!id && !inTeam)) {
            students->addItem(QStringLiteral("%1 · %2").arg(student.name(), student.group()), student.id());
        }
    }
    if (!students->count()) {
        QMessageBox::information(this, QStringLiteral("Добавить участника"),
                                 QStringLiteral("Добавьте студентов в разделе «Студенты»."));
        return;
    }
    QLineEdit* position = form.line(QStringLiteral("Роль"), role);
    if (form.run([&] {
        const Id studentId = students->currentData().toLongLong();
        if (id) {
            service_.editMember(projectId(), id, position->text());
        } else {
            service_.addMember(projectId(), studentId, position->text());
        }
    })) {
        refreshProject();
    }
}

void MainWindow::taskForm(Id id)
{
    const Project& project = service_.project(projectId());
    const Task* task = id ? selectedTask() : nullptr;
    Form form(this, task ? QStringLiteral("Изменить задачу") : QStringLiteral("Новая задача"));
    QLineEdit* name = form.line(QStringLiteral("Название"), task ? task->title() : QString());
    QPlainTextEdit* description = form.notes(QStringLiteral("Описание"), task ? task->description() : QString());
    QDateEdit* deadline = form.date(QStringLiteral("Срок"), task ? task->deadline() : project.deadline());
    deadline->setDateRange(project.startDate(), project.deadline());
    QComboBox* assignees = form.choice(QStringLiteral("Исполнитель"));
    assignees->addItem(QStringLiteral("Не назначен"), 0);
    for (const TeamMember& member : project.members()) {
        assignees->addItem(service_.student(member.studentId).name(), member.studentId);
    }
    if (task && task->assignee()) {
        assignees->setCurrentIndex(assignees->findData(*task->assignee()));
    }
    if (form.run([&] {
        const Id assigneeId = assignees->currentData().toLongLong();
        const std::optional<Id> assignee = assigneeId ? std::optional<Id>(assigneeId) : std::nullopt;
        if (id) {
            service_.editTask(projectId(), id, name->text(), description->toPlainText(), deadline->date(), assignee);
        } else {
            service_.addTask(projectId(), name->text(), description->toPlainText(), deadline->date(), assignee);
        }
    })) {
        refreshProject();
    }
}

void MainWindow::resultForm(Id taskId)
{
    Form form(this, taskId ? QStringLiteral("Результат задачи") : QStringLiteral("Итог проекта"));
    QPlainTextEdit* summary = form.notes(QStringLiteral("Результат"));
    QLineEdit* url = form.line(QStringLiteral("Ссылка"));
    url->setPlaceholderText(QStringLiteral("Необязательно"));
    url->setMaxLength(2048);
    QDateEdit* date = form.date(QStringLiteral("Дата"), QDate::currentDate());
    if (form.run([&] {
        const Result result{summary->toPlainText(), url->text(), date->date()};
        if (taskId) {
            service_.completeTask(projectId(), taskId, result);
        } else {
            service_.closeProject(projectId(), result);
        }
    })) {
        refreshProject();
    }
}

void MainWindow::taskDetails()
{
    const Task* task = selectedTask();
    if (!task) {
        return;
    }
    const QString assignee = task->assignee() ? service_.student(*task->assignee()).name()
                                            : QStringLiteral("Не назначен");
    QString text = QStringLiteral("Исполнитель: %1\nСрок: %2\nСтатус: %3")
        .arg(assignee, task->deadline().toString(QStringLiteral("dd.MM.yyyy")), statusLabel(task->status()));
    if (!task->description().isEmpty()) {
        text += QStringLiteral("\n\n") + task->description();
    }
    if (task->result()) {
        text += QStringLiteral("\n\nРезультат\n") + resultText(*task->result());
    }
    showRecord(this, task->title(), text);
}

void MainWindow::resultDetails(Id id)
{
    const Project& project = service_.project(projectId());
    if (!id && project.result()) {
        showRecord(this, QStringLiteral("Итог проекта"), resultText(*project.result()));
        return;
    }
    for (const Task& task : project.tasks()) {
        if (task.id() == id && task.result()) {
            showRecord(this, task.title(), resultText(*task.result()));
            return;
        }
    }
}

} // namespace desk
