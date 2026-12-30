#include "Database.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/game/Content.h"

#include <libpq-fe.h>

#include <chrono>
#include <cstdlib>

namespace mv {

// ---- Database ----

Database::Database(std::string connection) : m_connection(std::move(connection)) {}

Database::~Database()
{
    if (m_conn) PQfinish(m_conn);
}

// Called before every query, so a database that restarts (or a dropped connection) heals itself: try resetting the
// connection we have, and failing that make a fresh one. A query made while the database is down fails cleanly
// instead of crashing the server.
bool Database::EnsureConnected()
{
    if (m_conn && PQstatus(m_conn) == CONNECTION_OK) return true;
    // Do not let a later statement or COMMIT continue on a different session.
    if (m_inTransaction || m_restoring) return false;
    if (m_conn) PQreset(m_conn);
    else m_conn = PQconnectdb(m_connection.c_str());
    if (PQstatus(m_conn) != CONNECTION_OK) {
        MV_ERROR("Couldn't connect to the database: {}", PQerrorMessage(m_conn));
        PQfinish(m_conn);
        m_conn = nullptr;
        return false;
    }
    PQsetNoticeProcessor(m_conn, [](void*, const char*) {}, nullptr);
    if (m_onReconnect) {
        m_restoring = true;
        const bool ok = m_onReconnect(*this);
        m_restoring = false;
        if (!ok) {
            MV_ERROR("Could not restore database session ownership");
            PQfinish(m_conn);
            m_conn = nullptr;
            return false;
        }
    }
    return true;
}

Database::Result Database::Exec(const std::string& sql, const std::vector<std::optional<std::string>>& params)
{
    if (!EnsureConnected()) return Result(nullptr, "no database connection");
    // Values always go as separate parameters ($1, $2...), never pasted into the SQL text, so nothing a player types
    // (a name, an email) can change what the query does: no SQL injection. A missing value is sent as NULL.
    std::vector<const char*> values;
    for (const auto& p : params) values.push_back(p ? p->c_str() : nullptr);
    // Without parameters, several statements may be run at once (as table upgrades do).
    ++m_queryCount;
    PGresult* r = values.empty() ? PQexec(m_conn, sql.c_str())
                                 : PQexecParams(m_conn, sql.c_str(), static_cast<int>(values.size()), nullptr, values.data(), nullptr, nullptr, 0);
    const ExecStatusType status = PQresultStatus(r);
    if (status != PGRES_COMMAND_OK && status != PGRES_TUPLES_OK) {
        std::string error = PQresultErrorMessage(r);
        if (error.empty()) error = PQerrorMessage(m_conn);
        return Result(r, error);
    }
    return Result(r, {});
}

// Runs `work` so that all of it happens or none of it does (a character saved with half its bag is worse than not
// saved at all). It commits only if `work` returns true; on a false or any failure, everything is rolled back.
bool Database::Transaction(const std::function<bool(Database&)>& work)
{
    if (!Exec("BEGIN").Ok()) return false;
    m_inTransaction = true;
    const bool committed = work(*this) && Exec("COMMIT").Ok();
    if (!committed) Exec("ROLLBACK");
    m_inTransaction = false;
    return committed;
}

Database::Result::Result(PGresult* result, std::string error) : m_result(result), m_ok(error.empty() && result), m_error(std::move(error)) {}

Database::Result::Result(Result&& other) noexcept : m_result(other.m_result), m_ok(other.m_ok), m_error(std::move(other.m_error))
{
    other.m_result = nullptr;
}

Database::Result& Database::Result::operator=(Result&& other) noexcept
{
    if (this != &other) {
        if (m_result) PQclear(m_result);
        m_result = other.m_result;
        m_ok = other.m_ok;
        m_error = std::move(other.m_error);
        other.m_result = nullptr;
    }
    return *this;
}

Database::Result::~Result()
{
    if (m_result) PQclear(m_result);
}

// The SQLSTATE of a failure (e.g. "23505" for a duplicate key), for telling "that name is taken" apart from a real error.
std::string Database::Result::Code() const
{
    const char* code = m_result ? PQresultErrorField(m_result, PG_DIAG_SQLSTATE) : nullptr;
    return code ? code : "";
}

// Reading values: Postgres sends everything as text, so numbers are parsed here, and a NULL or a failed query reads
// as empty, zero or false rather than crashing.
int Database::Result::Rows() const { return m_ok ? PQntuples(m_result) : 0; }
bool Database::Result::IsNull(int row, int column) const { return !m_ok || PQgetisnull(m_result, row, column) != 0; }
std::string Database::Result::Text(int row, int column) const { return IsNull(row, column) ? std::string() : PQgetvalue(m_result, row, column); }
std::int64_t Database::Result::Int(int row, int column) const { return IsNull(row, column) ? 0 : std::strtoll(PQgetvalue(m_result, row, column), nullptr, 10); }
double Database::Result::Real(int row, int column) const { return IsNull(row, column) ? 0.0 : std::strtod(PQgetvalue(m_result, row, column), nullptr); }
bool Database::Result::Bool(int row, int column) const { return !IsNull(row, column) && PQgetvalue(m_result, row, column)[0] == 't'; }

// ---- Worker ----
//
// Queries can take milliseconds, and a game server must not stall its tick waiting on one. So database work runs on
// a thread of its own: the server Posts a job, the worker runs it in turn (one at a time, in order, so a save can't
// overtake an earlier one), and the job returns a Reply which is handed back and run on the server's own thread in
// Poll. Only the worker ever touches the connection; only the server's thread touches game state.

DatabaseWorker::DatabaseWorker(std::string connection) : m_db(std::move(connection)), m_thread([this] { Run(); }) {}

DatabaseWorker::~DatabaseWorker()
{
    {
        std::lock_guard lock(m_mutex);
        m_stop = true;
    }
    m_wake.notify_all();
    m_thread.join();
}

void DatabaseWorker::Post(Job job, std::shared_ptr<Timing> timing)
{
    {
        std::lock_guard lock(m_mutex);
        if (timing) {
            using Clock = std::chrono::steady_clock;
            timing->ahead = m_jobs.size() + (m_busy ? 1 : 0);
            timing->posted = Clock::now();
            job = [work = std::move(job), timing](Database& db) {
                timing->started = Clock::now();
                auto reply = work(db);
                timing->finished = Clock::now();
                return reply;
            };
        }
        m_jobs.push_back(std::move(job));
    }
    m_wake.notify_one();
}

void DatabaseWorker::Poll()
{
    std::vector<Reply> replies;
    {
        std::lock_guard lock(m_mutex);
        replies.swap(m_replies);
    }
    for (Reply& reply : replies) {
        if (reply) reply();
    }
}

// On shutdown: wait (up to `seconds`) for queued work to finish, so last saves aren't lost, then run the replies.
void DatabaseWorker::Drain(double seconds)
{
    {
        std::unique_lock lock(m_mutex);
        m_idle.wait_for(lock, std::chrono::duration<double>(seconds), [this] { return m_jobs.empty() && !m_busy; });
    }
    Poll();
}

std::size_t DatabaseWorker::Pending() const
{
    std::lock_guard lock(m_mutex);
    return m_jobs.size() + (m_busy ? 1 : 0);
}

void DatabaseWorker::Run()
{
    for (;;) {
        Job job;
        {
            std::unique_lock lock(m_mutex);
            m_wake.wait(lock, [this] { return m_stop || !m_jobs.empty(); });
            if (m_jobs.empty()) return; // stopping, and nothing left to do
            job = std::move(m_jobs.front());
            m_jobs.pop_front();
            m_busy = true;
        }
        // Character construction, item validation and quest restoration must see
        // the same revision even if the world reloads between database queries.
        Reply reply;
        {
            game::ContentReadScope content;
            reply = job(m_db);
        } // Release the job's revision before advertising an idle worker.
        {
            std::lock_guard lock(m_mutex);
            m_replies.push_back(std::move(reply));
            m_busy = false;
        }
        m_idle.notify_all();
    }
}

} // namespace mv
