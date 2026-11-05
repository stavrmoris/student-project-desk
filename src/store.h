#pragma once

#include "model.h"
#include <QSqlDatabase>

namespace desk {

/** @brief Loads and saves the full app state. */
class ProjectStore {
public:
    virtual ~ProjectStore() = default;
    virtual Workspace load() = 0;
    /// Saves the snapshot if its version matches the stored version.
    virtual qint64 save(const Workspace& state) = 0;
};

/** @brief Storage in memory for tests and sample data. */
class MemoryStore final : public ProjectStore {
public:
    Workspace load() override { return state_; }
    qint64 save(const Workspace& state) override;

private:
    Workspace state_;
};

/** @brief SQLite storage with foreign keys and one transaction per save. */
class SqliteStore final : public ProjectStore {
public:
    explicit SqliteStore(const QString& path);
    ~SqliteStore() override;
    SqliteStore(const SqliteStore&) = delete;
    SqliteStore& operator=(const SqliteStore&) = delete;

    Workspace load() override;
    qint64 save(const Workspace& state) override;

private:
    QString connection_;
    QSqlDatabase db_;
};

} // namespace desk
