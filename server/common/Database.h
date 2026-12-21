#pragma once

// A connection to the PostgreSQL database, and a background thread to use it from, so the game never waits on it.

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <initializer_list>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

typedef struct pg_conn PGconn;
typedef struct pg_result PGresult;

namespace mv {

class Database {
public:
    // `connection`: e.g. "host=localhost dbname=miravelle user=miravelle password=..."
    explicit Database(std::string connection);
    ~Database();
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    // Connects, or reconnects after the connection dropped. Returns false if the database can't be reached.
    bool EnsureConnected();
    // Restore session state before a replacement connection can run a query.
    void OnReconnect(std::function<bool(Database&)> check) { m_onReconnect = std::move(check); }

    class Result {
    public:
        Result() = default;
        explicit Result(PGresult* result, std::string error);
        Result(Result&&) noexcept;
        Result& operator=(Result&&) noexcept;
        ~Result();

        bool Ok() const { return m_ok; }
        const std::string& Error() const { return m_error; }
        // The SQLSTATE code of a failure, e.g. "23505" for a duplicate.
        std::string Code() const;
        int Rows() const;
        bool IsNull(int row, int column) const;
        std::string Text(int row, int column) const;
        std::int64_t Int(int row, int column) const;
        double Real(int row, int column) const;
        bool Bool(int row, int column) const;

    private:
        PGresult* m_result = nullptr;
        bool m_ok = false;
        std::string m_error;
    };

    // Number of SQL requests submitted on this worker, including transaction control.
    std::uint64_t QueryCount() const { return m_queryCount; }

    // Runs one statement. Parameters are $1, $2... and are always sent separately from the SQL (no injection).
    Result Exec(const std::string& sql, const std::vector<std::optional<std::string>>& params = {});
    // Runs `work` in a transaction: committed if it returns true, rolled back otherwise.
    bool Transaction(const std::function<bool(Database&)>& work);

private:
    std::string m_connection;
    PGconn* m_conn = nullptr;
    std::uint64_t m_queryCount = 0;
    std::function<bool(Database&)> m_onReconnect;
    bool m_inTransaction = false;
    bool m_restoring = false;
};

// Runs database work on its own thread. Each job returns what to do with its result back on the game's thread,
// which happens in Poll().
class DatabaseWorker {
public:
    using Reply = std::function<void()>;
    using Job = std::function<Reply(Database&)>;

    explicit DatabaseWorker(std::string connection);
    ~DatabaseWorker(); // finishes queued jobs first

    struct Timing {
        std::size_t ahead; // queued jobs plus the running job, excluding this one
        std::chrono::steady_clock::time_point posted, started, finished;
    };
    // Supply a fresh object per job. Read it only from the reply after Poll synchronizes with the worker.
    void Post(Job job, std::shared_ptr<Timing> timing = {});
    // Runs the replies of finished jobs. Call from the game's thread.
    void Poll();
    // Waits (up to `seconds`) for every queued job to finish, then runs their replies.
    void Drain(double seconds);
    std::size_t Pending() const;

private:
    void Run();

    Database m_db;
    mutable std::mutex m_mutex;
    std::condition_variable m_wake;
    std::condition_variable m_idle;
    std::deque<Job> m_jobs;
    std::vector<Reply> m_replies;
    bool m_busy = false;
    bool m_stop = false;
    std::thread m_thread;
};

} // namespace mv
