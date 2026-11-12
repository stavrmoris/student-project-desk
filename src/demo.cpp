#include "demo.h"

namespace desk {

void seedDemo(ProjectService& service)
{
    const QDate first(2026, 11, 2);
    const QDate last(2026, 12, 18);

    const Id anna = service.addStudent(QStringLiteral("Анна Соколова"), QStringLiteral("25946"));
    const Id lev = service.addStudent(QStringLiteral("Лев Морозов"), QStringLiteral("25946"));
    const Id maria = service.addStudent(QStringLiteral("Мария Ким"), QStringLiteral("25947"));
    const Id nikita = service.addStudent(QStringLiteral("Никита Волков"), QStringLiteral("25947"));

    const Id library = service.addProject(QStringLiteral("Электронная библиотека"),
        QStringLiteral("Каталог учебных материалов с поиском по теме и автору."), first, last);
    service.addMember(library, anna, QStringLiteral("Аналитик"));
    service.addMember(library, lev, QStringLiteral("Разработчик"));
    service.addMember(library, maria, QStringLiteral("Тестировщик"));
    const Id requirements = service.addTask(library, QStringLiteral("Собрать требования"),
        QStringLiteral("Описать сценарии поиска и карточку материала."), first.addDays(7), anna);
    service.startTask(library, requirements);
    service.completeTask(library, requirements, {
        QStringLiteral("Описаны четыре сценария поиска и обязательные поля карточки."), {}, first.addDays(6)});
    const Id schema = service.addTask(library, QStringLiteral("Подготовить схему каталога"),
        QStringLiteral("Связать материалы, авторов и темы."), first.addDays(28), lev);
    service.startTask(library, schema);
    service.addTask(library, QStringLiteral("Проверить поиск"),
        QStringLiteral("Проверить поиск по пустому запросу и нескольким авторам."), last, maria);

    const Id map = service.addProject(QStringLiteral("Карта кампуса"),
        QStringLiteral("Навигация по корпусам и аудиториям."), first, last);
    service.addMember(map, nikita, QStringLiteral("Разработчик"));
    service.addTask(map, QStringLiteral("Собрать список корпусов"), {}, last, nikita);

    const Id lab = service.addProject(QStringLiteral("Бронирование лабораторий"),
        QStringLiteral("Расписание и доступность учебных пространств."), first, last);
    service.addMember(lab, maria, QStringLiteral("Координатор"));
    const Id list = service.addTask(lab, QStringLiteral("Подготовить расписание"), {}, last, maria);
    service.startTask(lab, list);
    service.completeTask(lab, list, {QStringLiteral("Подготовлено расписание четырёх лабораторий."), {}, last});
    service.closeProject(lab, {QStringLiteral("Согласовано расписание на следующий семестр."), {}, last});
}

}
