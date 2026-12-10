#include "window.h"

#include <QAbstractItemView>
#include <QButtonGroup>
#include <QComboBox>
#include <QFrame>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QListWidget>
#include <QProgressBar>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QApplication>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <algorithm>

namespace desk {
namespace {
QLabel* label(const QString& text, const QString& style = {})
{
    QLabel* widget = new QLabel(text);
    widget->setTextFormat(Qt::PlainText);
    widget->setObjectName(style);
    return widget;
}

QPushButton* button(const QString& text, bool primary = false)
{
    QPushButton* widget = new QPushButton(text);
    if (primary) {
        widget->setProperty("primary", true);
    }
    return widget;
}

QLineEdit* search(const QString& hint)
{
    QLineEdit* widget = new QLineEdit;
    widget->setPlaceholderText(hint);
    widget->setAccessibleName(hint);
    widget->setClearButtonEnabled(true);
    return widget;
}

QTableWidget* table(const QStringList& columns)
{
    QTableWidget* widget = new QTableWidget(0, static_cast<int>(columns.size()));
    widget->setHorizontalHeaderLabels(columns);
    widget->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    widget->setSelectionBehavior(QAbstractItemView::SelectRows);
    widget->setSelectionMode(QAbstractItemView::SingleSelection);
    widget->setEditTriggers(QAbstractItemView::NoEditTriggers);
    widget->setAlternatingRowColors(true);
    widget->setShowGrid(false);
    widget->setWordWrap(false);
    widget->verticalHeader()->hide();
    widget->verticalHeader()->setDefaultSectionSize(48);
    widget->horizontalHeader()->setMinimumSectionSize(86);
    widget->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    widget->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    return widget;
}

void appendRow(QTableWidget* table, Id id, const QStringList& cells)
{
    const int row = table->rowCount();
    table->insertRow(row);
    for (int column = 0; column < cells.size(); ++column) {
        QTableWidgetItem* item = new QTableWidgetItem(cells[column]);
        item->setToolTip(cells[column].toHtmlEscaped());
        item->setData(Qt::UserRole, id);
        table->setItem(row, column, item);
    }
}

Id selectedId(const QTableWidget* table)
{
    const QTableWidgetItem* item = table->selectionModel()->hasSelection()
        ? table->item(table->currentRow(), 0) : nullptr;
    return item ? item->data(Qt::UserRole).toLongLong() : 0;
}

QString dateText(QDate date)
{
    return date.toString(QStringLiteral("dd.MM.yyyy"));
}

class StatusBadge final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QStyleOptionViewItem cell(option);
        initStyleOption(&cell, index);
        const QString text = cell.text;
        cell.text.clear();
        QStyle* style = cell.widget ? cell.widget->style() : QApplication::style();
        style->drawControl(QStyle::CE_ItemViewItem, &cell, painter, cell.widget);

        const Status status = static_cast<Status>(index.data(Qt::UserRole + 1).toInt());
        QColor background("#edf0f6");
        QColor foreground("#45536c");
        if (status == Status::InProgress) {
            background = QColor("#eee8ff");
            foreground = QColor("#523487");
        } else if (status == Status::Done) {
            background = QColor("#ddf1e8");
            foreground = QColor("#186348");
        }
        const int height = 24;
        const QRect badge(cell.rect.left() + 10, cell.rect.center().y() - height / 2,
                          cell.fontMetrics.horizontalAdvance(text) + 20, height);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(background);
        painter->drawRoundedRect(badge, 8, 8);
        painter->setFont(cell.font);
        painter->setPen(foreground);
        painter->drawText(badge, Qt::AlignCenter, text);
        painter->restore();
    }
};

QFrame* panel(const QString& name)
{
    QFrame* frame = new QFrame;
    frame->setObjectName(name);
    return frame;
}
}

MainWindow::MainWindow(ProjectService& service) : service_(service)
{
    setWindowTitle(QStringLiteral("Учебные проекты"));
    setMinimumSize(960, 650);
    resize(1152, 760);

    QWidget* root = new QWidget;
    root->setObjectName(QStringLiteral("workspace"));
    QVBoxLayout* shell = new QVBoxLayout(root);
    shell->setContentsMargins(0, 0, 0, 0);
    shell->setSpacing(0);

    QFrame* header = panel(QStringLiteral("appHeader"));
    QHBoxLayout* nav = new QHBoxLayout(header);
    nav->setContentsMargins(26, 12, 26, 12);
    nav->setSpacing(10);
    QLabel* mark = label(QStringLiteral("УП"), QStringLiteral("brandMark"));
    mark->setAlignment(Qt::AlignCenter);
    mark->setFixedSize(37, 37);
    nav->addWidget(mark);
    nav->addWidget(label(QStringLiteral("Учебные проекты"), QStringLiteral("brand")));
    nav->addSpacing(20);

    QStackedWidget* pages = new QStackedWidget;
    pages->addWidget(createProjectsPage());
    pages->addWidget(createStudentsPage());
    QButtonGroup* group = new QButtonGroup(this);
    QPushButton* projectsButton = button(QStringLiteral("Проекты"));
    QPushButton* studentsButton = button(QStringLiteral("Студенты"));
    projectsButton->setObjectName(QStringLiteral("navProjects"));
    studentsButton->setObjectName(QStringLiteral("navStudents"));
    group->addButton(projectsButton, 0);
    group->addButton(studentsButton, 1);
    for (QPushButton* action : {projectsButton, studentsButton}) {
        action->setProperty("nav", true);
        action->setCheckable(true);
        nav->addWidget(action);
    }
    projectsButton->setChecked(true);
    connect(group, &QButtonGroup::idClicked, pages, &QStackedWidget::setCurrentIndex);
    nav->addStretch();

    shell->addWidget(header);
    shell->addWidget(pages, 1);
    setCentralWidget(root);
    refreshStudents();
    refreshProjects();
}

QWidget* MainWindow::createProjectsPage()
{
    QWidget* page = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setContentsMargins(26, 20, 26, 24);
    layout->setSpacing(16);
    QHBoxLayout* top = new QHBoxLayout;
    top->addWidget(label(QStringLiteral("Проекты"), QStringLiteral("pageTitle")));
    top->addStretch();
    QPushButton* create = button(QStringLiteral("+  Новый проект"), true);
    create->setObjectName(QStringLiteral("newProject"));
    top->addWidget(create);
    layout->addLayout(top);

    QHBoxLayout* content = new QHBoxLayout;
    content->setSpacing(16);
    QFrame* listPane = panel(QStringLiteral("surface"));
    listPane->setFixedWidth(246);
    QVBoxLayout* listLayout = new QVBoxLayout(listPane);
    listLayout->setContentsMargins(14, 16, 14, 14);
    listLayout->setSpacing(10);
    listLayout->addWidget(label(QStringLiteral("Список проектов"), QStringLiteral("sectionTitle")));
    projectSearch_ = search(QStringLiteral("Поиск по названию"));
    projects_ = new QListWidget;
    projects_->setObjectName(QStringLiteral("projectList"));
    projects_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    listLayout->addWidget(projectSearch_);
    listLayout->addWidget(projects_, 1);
    content->addWidget(listPane);

    projectBody_ = new QStackedWidget;
    QFrame* empty = panel(QStringLiteral("surface"));
    QVBoxLayout* emptyLayout = new QVBoxLayout(empty);
    QLabel* hint = label(QStringLiteral("Выберите проект в списке\nили создайте новый"),
                         QStringLiteral("emptyTitle"));
    hint->setAlignment(Qt::AlignCenter);
    emptyLayout->addWidget(hint);
    projectBody_->addWidget(empty);

    QWidget* details = new QWidget;
    QVBoxLayout* detailsLayout = new QVBoxLayout(details);
    detailsLayout->setContentsMargins(0, 0, 0, 0);
    detailsLayout->setSpacing(14);
    QFrame* hero = panel(QStringLiteral("projectBanner"));
    QVBoxLayout* heroLayout = new QVBoxLayout(hero);
    heroLayout->setContentsMargins(20, 16, 20, 18);
    heroLayout->setSpacing(10);

    QHBoxLayout* actions = new QHBoxLayout;
    projectStatus_ = label({}, QStringLiteral("projectStatus"));
    actions->addWidget(projectStatus_);
    actions->addStretch();
    editProject_ = button(QStringLiteral("Изменить"));
    editProject_->setObjectName(QStringLiteral("editProject"));
    closeProject_ = button(QStringLiteral("Завершить проект"));
    closeProject_->setObjectName(QStringLiteral("closeProject"));
    for (QPushButton* action : {editProject_, closeProject_}) {
        action->setProperty("bannerAction", true);
        actions->addWidget(action);
    }
    heroLayout->addLayout(actions);

    QHBoxLayout* summary = new QHBoxLayout;
    summary->setSpacing(18);
    QVBoxLayout* identity = new QVBoxLayout;
    identity->setSpacing(7);
    title_ = label({}, QStringLiteral("projectTitle"));
    title_->setWordWrap(true);
    description_ = label({}, QStringLiteral("projectDescription"));
    description_->setWordWrap(true);
    dates_ = label({}, QStringLiteral("projectDates"));
    identity->addWidget(title_);
    identity->addWidget(description_);
    identity->addStretch();
    identity->addWidget(dates_);
    summary->addLayout(identity, 1);

    QFrame* meter = panel(QStringLiteral("progressCard"));
    meter->setFixedWidth(188);
    QVBoxLayout* meterLayout = new QVBoxLayout(meter);
    meterLayout->setContentsMargins(13, 10, 13, 11);
    meterLayout->setSpacing(4);
    progressPercent_ = label({}, QStringLiteral("progressPercent"));
    progressLabel_ = label({}, QStringLiteral("progressLabel"));
    progress_ = new QProgressBar;
    progress_->setTextVisible(false);
    progress_->setFixedHeight(5);
    meterLayout->addWidget(progressPercent_);
    meterLayout->addWidget(progressLabel_);
    meterLayout->addSpacing(3);
    meterLayout->addWidget(progress_);
    summary->addWidget(meter);
    heroLayout->addLayout(summary);
    detailsLayout->addWidget(hero);

    QTabWidget* tabs = new QTabWidget;
    tabs->setObjectName(QStringLiteral("projectTabs"));

    QWidget* tasksPage = new QWidget;
    QVBoxLayout* tasksLayout = new QVBoxLayout(tasksPage);
    tasksLayout->setContentsMargins(13, 13, 13, 13);
    tasksLayout->setSpacing(10);
    QHBoxLayout* filters = new QHBoxLayout;
    statusFilter_ = new QComboBox;
    statusFilter_->setObjectName(QStringLiteral("statusFilter"));
    statusFilter_->setAccessibleName(QStringLiteral("Статус задачи"));
    statusFilter_->addItem(QStringLiteral("Все статусы"), -1);
    for (Status status : {Status::Created, Status::InProgress, Status::Done}) {
        statusFilter_->addItem(statusLabel(status), static_cast<int>(status));
    }
    memberFilter_ = new QComboBox;
    memberFilter_->setObjectName(QStringLiteral("memberFilter"));
    memberFilter_->setAccessibleName(QStringLiteral("Исполнитель задачи"));
    memberFilter_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    memberFilter_->setMinimumContentsLength(12);
    filters->addWidget(statusFilter_);
    filters->addWidget(memberFilter_);
    filters->addStretch();
    addTask_ = button(QStringLiteral("+  Задача"), true);
    addTask_->setObjectName(QStringLiteral("newTask"));
    filters->addWidget(addTask_);
    tasksLayout->addLayout(filters);
    tasks_ = table({QStringLiteral("Задача"), QStringLiteral("Исполнитель"),
                    QStringLiteral("Срок"), QStringLiteral("Статус")});
    tasks_->setObjectName(QStringLiteral("taskTable"));
    tasks_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Interactive);
    tasks_->setColumnWidth(1, 154);
    tasks_->setItemDelegateForColumn(3, new StatusBadge(tasks_));
    tasks_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
    tasks_->setColumnWidth(3, 119);
    tasksLayout->addWidget(tasks_, 1);
    QHBoxLayout* taskTools = new QHBoxLayout;
    viewTask_ = button(QStringLiteral("Открыть"));
    viewTask_->setObjectName(QStringLiteral("viewTask"));
    editTask_ = button(QStringLiteral("Изменить"));
    editTask_->setObjectName(QStringLiteral("editTask"));
    startTask_ = button(QStringLiteral("В работу"));
    finishTask_ = button(QStringLiteral("Записать результат"));
    startTask_->setObjectName(QStringLiteral("startTask"));
    finishTask_->setObjectName(QStringLiteral("finishTask"));
    for (QPushButton* action : {viewTask_, editTask_, startTask_, finishTask_}) {
        taskTools->addWidget(action);
    }
    taskTools->addStretch();
    tasksLayout->addLayout(taskTools);

    QWidget* teamPage = new QWidget;
    QVBoxLayout* teamLayout = new QVBoxLayout(teamPage);
    QHBoxLayout* teamTools = new QHBoxLayout;
    addMember_ = button(QStringLiteral("+  Участник"), true);
    addMember_->setObjectName(QStringLiteral("newMember"));
    editMember_ = button(QStringLiteral("Изменить роль"));
    editMember_->setObjectName(QStringLiteral("editMember"));
    removeMember_ = button(QStringLiteral("Исключить"));
    removeMember_->setObjectName(QStringLiteral("removeMember"));
    teamTools->addWidget(editMember_);
    teamTools->addWidget(removeMember_);
    teamTools->addStretch();
    teamTools->addWidget(addMember_);
    members_ = table({QStringLiteral("Студент"), QStringLiteral("Группа"), QStringLiteral("Роль")});
    members_->setObjectName(QStringLiteral("membersTable"));
    teamLayout->addLayout(teamTools);
    teamLayout->addWidget(members_, 1);

    QWidget* resultsPage = new QWidget;
    QVBoxLayout* resultsLayout = new QVBoxLayout(resultsPage);
    results_ = table({QStringLiteral("Результат"), QStringLiteral("Запись"), QStringLiteral("Дата")});
    results_->setObjectName(QStringLiteral("resultsTable"));
    results_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Interactive);
    results_->setColumnWidth(0, 175);
    results_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    QLabel* instructions = label(QStringLiteral("Дважды нажмите на запись, чтобы открыть результат."),
                                 QStringLiteral("muted"));
    resultsLayout->addWidget(instructions);
    resultsLayout->addWidget(results_);

    tabs->addTab(tasksPage, QStringLiteral("Задачи"));
    tabs->addTab(teamPage, QStringLiteral("Команда"));
    tabs->addTab(resultsPage, QStringLiteral("Результаты"));
    detailsLayout->addWidget(tabs, 1);

    projectBody_->addWidget(details);
    content->addWidget(projectBody_, 1);
    layout->addLayout(content, 1);

    connect(create, &QPushButton::clicked, this, [this] { projectForm(0); });
    connect(editProject_, &QPushButton::clicked, this, [this] { projectForm(projectId()); });
    connect(closeProject_, &QPushButton::clicked, this, [this] { resultForm(0); });
    connect(projectSearch_, &QLineEdit::textChanged, this, [this] { refreshProjects(projectId()); });
    connect(projects_, &QListWidget::currentItemChanged, this, [this] {
        statusFilter_->setCurrentIndex(0);
        memberFilter_->setCurrentIndex(0);
        refreshProject();
    });
    connect(statusFilter_, &QComboBox::currentIndexChanged, this, [this] { refreshTasks(); });
    connect(memberFilter_, &QComboBox::currentIndexChanged, this, [this] { refreshTasks(); });
    connect(members_, &QTableWidget::itemSelectionChanged, this, &MainWindow::updateButtons);
    connect(tasks_, &QTableWidget::itemSelectionChanged, this, &MainWindow::updateButtons);
    connect(addMember_, &QPushButton::clicked, this, [this] { memberForm(0); });
    connect(editMember_, &QPushButton::clicked, this, [this] { memberForm(selectedId(members_)); });
    connect(removeMember_, &QPushButton::clicked, this, [this] {
        perform([this] { service_.removeMember(projectId(), selectedId(members_)); });
    });
    connect(addTask_, &QPushButton::clicked, this, [this] { taskForm(0); });
    connect(editTask_, &QPushButton::clicked, this, [this] { taskForm(selectedId(tasks_)); });
    connect(startTask_, &QPushButton::clicked, this, [this] {
        perform([this] { service_.startTask(projectId(), selectedId(tasks_)); });
    });
    connect(finishTask_, &QPushButton::clicked, this, [this] { resultForm(selectedId(tasks_)); });
    connect(viewTask_, &QPushButton::clicked, this, &MainWindow::taskDetails);
    connect(tasks_, &QTableWidget::cellDoubleClicked, this, &MainWindow::taskDetails);
    connect(results_, &QTableWidget::cellDoubleClicked, this, [this](int row) {
        resultDetails(results_->item(row, 0)->data(Qt::UserRole).toLongLong());
    });
    return page;
}

QWidget* MainWindow::createStudentsPage()
{
    QWidget* page = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setContentsMargins(26, 20, 26, 24);
    layout->setSpacing(16);
    QHBoxLayout* top = new QHBoxLayout;
    top->addWidget(label(QStringLiteral("Студенты"), QStringLiteral("pageTitle")));
    top->addStretch();
    QPushButton* create = button(QStringLiteral("+  Новый студент"), true);
    create->setObjectName(QStringLiteral("newStudent"));
    top->addWidget(create);
    layout->addLayout(top);

    QFrame* surface = panel(QStringLiteral("surface"));
    QVBoxLayout* body = new QVBoxLayout(surface);
    body->setContentsMargins(14, 14, 14, 14);
    QHBoxLayout* toolbar = new QHBoxLayout;
    studentSearch_ = search(QStringLiteral("Поиск по ФИО или группе"));
    studentSearch_->setMaximumWidth(360);
    editStudent_ = button(QStringLiteral("Изменить карточку"));
    toolbar->addWidget(studentSearch_);
    toolbar->addStretch();
    toolbar->addWidget(editStudent_);
    students_ = table({QStringLiteral("ФИО"), QStringLiteral("Группа")});
    students_->setObjectName(QStringLiteral("studentTable"));
    body->addLayout(toolbar);
    body->addWidget(students_, 1);
    layout->addWidget(surface, 1);

    connect(create, &QPushButton::clicked, this, [this] { studentForm(0); });
    connect(editStudent_, &QPushButton::clicked, this, [this] { studentForm(selectedId(students_)); });
    connect(students_, &QTableWidget::cellDoubleClicked, this, [this] { studentForm(selectedId(students_)); });
    connect(students_, &QTableWidget::itemSelectionChanged, this, [this] {
        editStudent_->setEnabled(selectedId(students_) != 0);
    });
    connect(studentSearch_, &QLineEdit::textChanged, this, [this] { refreshStudents(); });
    return page;
}

Id MainWindow::projectId() const
{
    const QListWidgetItem* item = projects_->currentItem();
    return item ? item->data(Qt::UserRole).toLongLong() : 0;
}

const Task* MainWindow::selectedTask() const
{
    const Id id = selectedId(tasks_);
    if (!projectId() || !id) {
        return nullptr;
    }
    for (const Task& task : service_.project(projectId()).tasks()) {
        if (task.id() == id) {
            return &task;
        }
    }
    return nullptr;
}

void MainWindow::refreshStudents(Id preferred)
{
    students_->setRowCount(0);
    const QString filter = studentSearch_->text().trimmed();
    for (const Student& student : service_.state().students) {
        if (student.name().contains(filter, Qt::CaseInsensitive) ||
            student.group().contains(filter, Qt::CaseInsensitive)) {
            appendRow(students_, student.id(), {student.name(), student.group()});
            if (preferred == student.id()) {
                students_->selectRow(students_->rowCount() - 1);
            }
        }
    }
    editStudent_->setEnabled(selectedId(students_) != 0);
}

void MainWindow::refreshProjects(Id preferred)
{
    const QSignalBlocker blocker(projects_);
    projects_->clear();
    const QString filter = projectSearch_->text().trimmed();
    for (const Project& project : service_.state().projects) {
        if (!project.title().contains(filter, Qt::CaseInsensitive)) {
            continue;
        }
        QListWidgetItem* item = new QListWidgetItem(project.title(), projects_);
        item->setData(Qt::UserRole, project.id());
        item->setToolTip(project.title().toHtmlEscaped());
        item->setSizeHint(QSize(0, 46));
        if (project.id() == preferred) {
            projects_->setCurrentItem(item);
        }
    }
    if (!projects_->currentItem() && projects_->count() > 0) {
        projects_->setCurrentRow(0);
    }
    refreshProject();
}

void MainWindow::refreshProject()
{
    if (!projectId()) {
        projectBody_->setCurrentIndex(0);
        return;
    }
    projectBody_->setCurrentIndex(1);
    const Project& project = service_.project(projectId());
    title_->setText(project.title());
    description_->setText(project.description().simplified());
    description_->setToolTip(project.description().toHtmlEscaped());
    description_->setVisible(!project.description().isEmpty());
    description_->setMaximumHeight(42);
    dates_->setText(QStringLiteral("%1 – %2  ·  Участников: %3")
                    .arg(dateText(project.startDate()), dateText(project.deadline()))
                    .arg(project.members().size()));
    projectStatus_->setText(project.result() ? QStringLiteral("Завершён") : QStringLiteral("Активен"));
    const qsizetype count = project.tasks().size();
    const qsizetype done = project.completedCount();
    const int percent = count ? static_cast<int>(100.0 * done / count + 0.5) : 0;
    progress_->setValue(percent);
    progressPercent_->setText(count ? QStringLiteral("%1 %").arg(percent) : QStringLiteral("0 %"));
    progressLabel_->setText(count ? QStringLiteral("Выполнено %1 из %2").arg(done).arg(count)
                                 : QStringLiteral("Нет задач"));

    const Id previousFilter = memberFilter_->currentData().toLongLong();
    const QSignalBlocker blocker(memberFilter_);
    members_->setRowCount(0);
    memberFilter_->clear();
    memberFilter_->addItem(QStringLiteral("Все исполнители"), 0);
    memberFilter_->addItem(QStringLiteral("Без исполнителя"), -1);
    for (const TeamMember& member : project.members()) {
        const Student& student = service_.student(member.studentId);
        appendRow(members_, student.id(), {student.name(), student.group(), member.role});
        memberFilter_->addItem(student.name(), student.id());
    }
    memberFilter_->setCurrentIndex(std::max(0, memberFilter_->findData(previousFilter)));
    results_->setRowCount(0);
    if (project.result()) {
        appendRow(results_, 0, {QStringLiteral("Итог проекта"), project.result()->summary,
                                dateText(project.result()->date)});
    }
    for (const Task& task : project.tasks()) {
        if (task.result()) {
            appendRow(results_, task.id(), {task.title(), task.result()->summary,
                                           dateText(task.result()->date)});
        }
    }
    refreshTasks();
}

void MainWindow::refreshTasks()
{
    const Id selection = selectedId(tasks_);
    tasks_->setRowCount(0);
    if (!projectId()) {
        return;
    }
    const int status = statusFilter_->currentData().toInt();
    const Id assignee = memberFilter_->currentData().toLongLong();
    for (const Task& task : service_.project(projectId()).tasks()) {
        if ((status >= 0 && status != static_cast<int>(task.status())) ||
            (assignee != 0 && assignee != task.assignee().value_or(-1))) {
            continue;
        }
        appendRow(tasks_, task.id(), {task.title(), task.assignee() ? service_.student(*task.assignee()).name()
                                                                  : QStringLiteral("Не назначен"),
                                      dateText(task.deadline()), statusLabel(task.status())});
        tasks_->item(tasks_->rowCount() - 1, 3)->setData(Qt::UserRole + 1, static_cast<int>(task.status()));
        if (task.id() == selection) {
            tasks_->selectRow(tasks_->rowCount() - 1);
        }
    }
    updateButtons();
}

void MainWindow::updateButtons()
{
    if (!projectId()) {
        return;
    }
    const Project& project = service_.project(projectId());
    const bool open = !project.result();
    editProject_->setEnabled(open);
    closeProject_->setEnabled(open && !project.tasks().isEmpty() &&
                             project.completedCount() == project.tasks().size());
    closeProject_->setToolTip(QStringLiteral("Завершите все задачи, чтобы записать итог проекта"));
    addMember_->setEnabled(open);
    editMember_->setEnabled(open && selectedId(members_) != 0);
    removeMember_->setEnabled(open && selectedId(members_) != 0);
    addTask_->setEnabled(open);
    const Task* task = selectedTask();
    viewTask_->setEnabled(task != nullptr);
    editTask_->setEnabled(open && task && task->status() != Status::Done);
    startTask_->setEnabled(open && task && task->assignee() && task->status() == Status::Created);
    finishTask_->setEnabled(open && task && task->status() == Status::InProgress);
}

} // namespace desk
