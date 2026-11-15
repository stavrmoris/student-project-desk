#pragma once

#include "service.h"
#include <QMainWindow>
#include <functional>

class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QComboBox;
class QProgressBar;
class QStackedWidget;
class QTabWidget;
class QTableWidget;
class QWidget;

namespace desk {

/** @brief Main window for students, projects and tasks. */
class MainWindow final : public QMainWindow {
public:
    explicit MainWindow(ProjectService& service);

private:
    QWidget* createProjectsPage();
    QWidget* createStudentsPage();
    void refreshProjects(Id preferred = 0);
    void refreshStudents(Id preferred = 0);
    void refreshProject();
    void refreshTasks();
    void updateButtons();
    void taskDetails();
    void resultDetails(Id id);
    void studentForm(Id id);
    void projectForm(Id id);
    void memberForm(Id id);
    void taskForm(Id id);
    void resultForm(Id taskId);
    void perform(const std::function<void()>& action);
    Id projectId() const;
    const Task* selectedTask() const;

    ProjectService& service_;
    QListWidget* projects_;
    QLineEdit* projectSearch_;
    QLineEdit* studentSearch_;
    QStackedWidget* projectBody_;
    QTableWidget* students_;
    QTableWidget* members_;
    QTableWidget* tasks_;
    QTableWidget* results_;
    QLabel* title_;
    QLabel* description_;
    QLabel* dates_;
    QLabel* progressLabel_;
    QLabel* progressPercent_;
    QLabel* projectStatus_;
    QProgressBar* progress_;
    QComboBox* statusFilter_;
    QComboBox* memberFilter_;
    QPushButton* editStudent_;
    QPushButton* editProject_;
    QPushButton* closeProject_;
    QPushButton* addMember_;
    QPushButton* editMember_;
    QPushButton* removeMember_;
    QPushButton* addTask_;
    QPushButton* editTask_;
    QPushButton* startTask_;
    QPushButton* finishTask_;
    QPushButton* viewTask_;
};

} // namespace desk
