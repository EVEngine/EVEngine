#pragma once
#include "common/AsyncTask.h"
#include "common/Export.h"


#include "common/LifetimeWitness.h"
#include "common/Module.h"
#include "common/Result.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace Poco::Data {
class Session;
}

namespace eve {
class SerialExecutor;
}
namespace eve::database {
/** @brief Owned query output, encoded on the worker. */
struct QueryJson {
    std::string text;
};


class Model;
class Query;

using Value = std::variant<std::monostate, std::int64_t, double, std::string, bool>;
using Row   = std::unordered_map<std::string, Value>;

namespace detail {
/**
 * @brief Quote one SQLite identifier, including any embedded double quotes.
 * @param name Unquoted table, column or alias name.
 * @return Owning SQL identifier with double-quote delimiters.
 * @throws std::invalid_argument If the name is empty or contains NUL.
 */
[[nodiscard]] EVENGINE_API_FOUNDATION std::string quoteIdentifier(const std::string& name);
}  // namespace detail

/** @brief A named field used by the small, explicit ORM mapping layer. */
template <class T>
/** @brief Field public API. */
struct Field {
    std::string                           name;
    /** @brief Value. */
    std::function<Value(const T&)>        read;
    /** @brief Void. */
    std::function<void(T&, const Value&)> write;
    std::string                           sqlType    = "TEXT";
    bool                                  primaryKey = false;
};

template <class T>
/** @brief Mapping public API. */
struct Mapping {
    std::string           table;
    std::vector<Field<T>> fields;

    /** @brief To row. */
    Row toRow(const T& object) const {
        Row row;
        for (const auto& field : fields) row[field.name] = field.read(object);
        return row;
    }

    /** @brief From row. */
    T fromRow(const Row& row) const {
        T object{};
        for (const auto& field : fields) {
            auto it = row.find(field.name);
            if (it != row.end()) field.write(object, it->second);
        }
        return object;
    }
};

/**
 * @brief SQLite connection with a small ORM layer on top of Poco::Data.
 * Tables/columns are quoted identifiers; values are encoded as SQL literals.
 * Finite doubles retain round-trip precision independent of locale. Non-finite numbers
 * and embedded NUL in text literals throw std::invalid_argument before executing SQL.
 * @thread Connection and its queries belong to one caller-controlled thread.
 */
class EVENGINE_API_FOUNDATION Connection {
public:
    /** @brief Opens a Poco::Data session; connector is e.g. "SQLite". */
    Connection(std::string connector, std::string connectionString);
    /** @brief Connection. */
    ~Connection();

    Connection(const Connection&)            = delete;
    Connection& operator=(const Connection&) = delete;

    /** @brief Queue SQL on the owner thread. Accepted jobs retain the session after close.
     * @thread FIFO per connection. Synchronous SQL rejects concurrent access. No VM callbacks.
     * @cost Copies SQL on submission. Batch related writes to amortize scheduling.
     */
    [[nodiscard]] Result<AsyncTask<int>> executeAsync(std::string sql);
    /** @brief Queue a query on the owner thread with the same lifetime and ordering as executeAsync.
     * @cost Worker materializes all rows and JSON. Page large queries.
     */
    [[nodiscard]] Result<AsyncTask<QueryJson>> queryJsonAsync(std::string sql);
    /** @brief True while the underlying session is open. */
    bool             isConnected() const;
    /** @brief Closes the session (idempotent). */
    void             close();
    /** @brief Begins a nested-counted transaction (`BEGIN` on the outermost enter).
     * @return Success, or a backend/precondition diagnostic without increasing nesting.
     */
    [[nodiscard]] eve::Result<void> beginTransaction();
    /** @brief Commits one nesting level (`COMMIT` when the outermost level exits).
     * @return Success, or a backend/precondition diagnostic. A rejected COMMIT retains
     * nesting so the caller can correct a deferred constraint and retry, or roll back.
     */
    [[nodiscard]] eve::Result<void> commitTransaction();
    /** @brief Rolls back the whole open transaction and clears nesting only after SQL succeeds.
     * @return Success, or a backend/precondition diagnostic retaining nesting on failure.
     */
    [[nodiscard]] eve::Result<void> rollbackTransaction();
    /** @brief Compatibility-only boolean facade over beginTransaction(). */
    bool begin();
    /** @brief Compatibility-only boolean facade over commitTransaction(). */
    bool commit();
    /** @brief Compatibility-only boolean facade over rollbackTransaction(). */
    bool rollback();
    /** @brief True while at least one beginTransaction() nesting level is open. */
    bool isInTransaction() const;
    /** @brief Compatibility-only boolean alias of isInTransaction(). */
    bool inTransaction() const;
    /** @brief Executes a statement; returns the affected row count. */
    int              execute(const std::string& sql);
    /** @brief Runs a SELECT and returns every row as name/value maps. */
    std::vector<Row> query(const std::string& sql);
    /** @brief Runs query() and serializes the rows to a JSON array. */
    std::string      queryJson(const std::string& sql);
    /** @brief Inserts a row map; returns the affected row count. */
    int              insert(const std::string& table, const Row& values);
    /** @brief Insert-or-replace a row map (`INSERT OR REPLACE`); returns affected rows. */
    int upsert(const std::string& table, const Row& values);
    /** @brief Updates rows matching whereClause; returns the affected row count. */
    int              update(const std::string& table, const Row& values, const std::string& whereClause);
    /** @brief Deletes rows matching whereClause; returns the affected row count. */
    int              remove(const std::string& table, const std::string& whereClause);

    /** @brief Script-friendly insert: JSON must be an object of column/value pairs. */
    int insertJson(const std::string& table, const std::string& json);
    /** @brief Script-friendly insert-or-replace from a JSON object. */
    int upsertJson(const std::string& table, const std::string& json);
    /** @brief Script-friendly update; whereClause is raw SQL. */
    int updateJson(const std::string& table, const std::string& json, const std::string& whereClause);

    /** @brief Updates a single row by primary key value. */
    int              updateByKey(const std::string& table, const Row& values, const std::string& key, const Value& id);
    /** @brief Deletes a single row by primary key value. */
    int              removeByKey(const std::string& table, const std::string& key, const Value& id);
    /** @brief Selects rows where key == id. */
    std::vector<Row> queryByKey(const std::string& table, const std::string& key, const Value& id);
    /**
     * @brief Builds a script-facing Model repository for a table.
     * @ownership Caller deletes.
     * @lifetime Valid until caller deletion. Database operations throw if this connection is destroyed.
     */
    Model*           model(std::string table, std::string primaryKey = "id");
    /**
     * @brief Builds a fluent Query builder for a table.
     * @ownership Caller deletes.
     * @lifetime Valid until caller deletion. Query execution throws if this connection is destroyed.
     */
    Query*           from(std::string table);

    /** @brief ORM helper: persists one mapped object. */
    template <class T>
    /** @brief Saves save. */
    int save(const Mapping<T>& mapping, const T& object) {
        /** @brief Inserts insert. */
        return insert(mapping.table, mapping.toRow(object));
    }

    /** @brief ORM helper: persists a range of mapped entities in one transaction. */
    template <class Range, class Mapper>
    /** @brief Export ecs. */
    int exportECS(const std::string& table, const Range& entities, Mapper mapper) {
        int count = 0;
        /** @brief Execute. */
        execute("BEGIN");
        try {
            for (const auto& entity : entities) count += insert(table, mapper(entity));
            /** @brief Execute. */
            execute("COMMIT");
        } catch (...) {
            try {
                /** @brief Execute. */
                execute("ROLLBACK");
            } catch (...) {
            }
            throw;
        }
        return count;
    }

private:
    friend class Model;
    friend class Query;
    template <class T>
    friend class Repository;
    eve::LifetimeOwner                   lifetime_;
    std::shared_ptr<Poco::Data::Session> session_;
    std::shared_ptr<SerialExecutor>      queue_;
    int                                  transactionDepth_ = 0;
};

/** @brief Composable filtered/sorted/paged query shared by C++ and scripts. */
class EVENGINE_API_FOUNDATION Query {
public:
    /** @brief Queries Query. */
    Query(Connection* connection, std::string table);

    /**
     * @brief Adds a quoted projection column (default remains SELECT *).
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* select(const std::string& column);
    /**
     * @brief Adds a quoted projection column with AS alias.
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* selectAs(const std::string& column, const std::string& alias);
    /**
     * @brief Adds a validated aggregate/expression projection with optional alias.
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* selectExpr(const std::string& expression, const std::string& alias = {});
    /**
     * @brief Script helper: JSON array of names, {column,as}, or {expr,as}.
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* selectJson(const std::string& columnsJson);
    /**
     * @brief SELECT DISTINCT …
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* distinct(bool enabled);

    /**
     * @brief INNER JOIN table ON leftColumn = rightColumn (dotted names allowed).
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* innerJoin(const std::string& table, const std::string& leftColumn, const std::string& rightColumn);
    /**
     * @brief LEFT JOIN table ON leftColumn = rightColumn (dotted names allowed).
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* leftJoin(const std::string& table, const std::string& leftColumn, const std::string& rightColumn);

    /**
     * @brief AND-combined comparison predicate.
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* where(const std::string& column, const std::string& op, Value value);
    /**
     * @brief Script AND where; valueJson is one JSON scalar.
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* whereJson(const std::string& column, const std::string& op, const std::string& valueJson);
    /**
     * @brief OR-combined comparison predicate.
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* orWhere(const std::string& column, const std::string& op, Value value);
    /**
     * @brief Script OR where; valueJson is one JSON scalar.
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* orWhereJson(const std::string& column, const std::string& op, const std::string& valueJson);
    /**
     * @brief AND column IN (…); valuesJson is a JSON array of scalars.
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* whereIn(const std::string& column, const std::string& valuesJson);
    /**
     * @brief AND column NOT IN (…).
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* whereNotIn(const std::string& column, const std::string& valuesJson);
    /**
     * @brief AND column BETWEEN lo AND hi.
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* whereBetween(const std::string& column, Value low, Value high);
    /**
     * @brief Script BETWEEN; lowJson/highJson are JSON scalars.
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* whereBetweenJson(const std::string& column, const std::string& lowJson, const std::string& highJson);
    /**
     * @brief AND column IS NULL.
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* whereNull(const std::string& column);
    /**
     * @brief AND column IS NOT NULL.
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* whereNotNull(const std::string& column);
    /**
     * @brief AND (p0 OR p1 OR …); predicatesJson is [{column,op,value}, …].
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* whereAnyJson(const std::string& predicatesJson);
    /**
     * @brief OR (p0 OR p1 OR …) against the previous predicate.
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* orWhereAnyJson(const std::string& predicatesJson);

    /**
     * @brief Adds a GROUP BY column (dotted names allowed).
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* groupBy(const std::string& column);
    /**
     * @brief Script GROUP BY from a JSON array of column names.
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* groupByJson(const std::string& columnsJson);
    /**
     * @brief AND-style HAVING comparison (after GROUP BY).
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* having(const std::string& columnOrExpr, const std::string& op, Value value);
    /**
     * @brief Script HAVING; valueJson is one JSON scalar.
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* havingJson(const std::string& columnOrExpr, const std::string& op, const std::string& valueJson);

    /**
     * @brief Order by.
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* orderBy(const std::string& column, bool ascending = true);
    /**
     * @brief Limit.
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* limit(int count);
    /**
     * @brief Offset.
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* offset(int count);
    /** @brief All. */
    std::vector<Row> all();
    /** @brief All json. */
    std::string      allJson();
    /** @brief First json. */
    std::string      firstJson();
    /** @brief Returns matching row count (or number of groups when GROUP BY is set). */
    int              count();

private:
    Connection& requireConnection() const;

    struct Predicate {
        bool        combineWithOr = false;
        std::string sql;
    };
    struct Join {
        std::string type;  // INNER / LEFT
        std::string table;
        std::string left;
        std::string right;
    };

    std::string selectSql(bool countOnly, int forcedLimit = -1) const;
    /**
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* addComparison(bool combineWithOr, const std::string& column, const std::string& op, Value value);
    /**
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* addIn(bool negate, const std::string& column, const std::string& valuesJson);
    /**
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* addJoin(std::string type, std::string table, std::string leftColumn, std::string rightColumn);
    /**
     * @ownership Borrowed; returns this for chaining.
     * @lifetime Valid until this Query is destroyed.
     */
    Query* addAnyGroup(bool combineWithOr, const std::string& predicatesJson);

    Connection*              connection_;
    eve::LifetimeWitness     connectionLifetime_;
    std::string              table_;
    std::vector<std::string> columns_;
    std::vector<Join>        joins_;
    std::vector<Predicate>   predicates_;
    std::vector<std::string> groups_;
    std::vector<std::string> havings_;
    std::vector<std::string> ordering_;
    int                      limit_    = -1;
    int                      offset_   = 0;
    bool                     distinct_ = false;
};

/**
 * @brief Typed active-record repository built from a Mapping<T>.
 * @ownership Owns its mapping and observes the caller-owned Connection.
 * @lifetime Database operations throw std::runtime_error after the connection is destroyed.
 * @thread Use on the Connection's owner thread.
 */
template <class T>
class Repository {
public:
    /** @brief Constructs a Repository. */
    Repository(Connection& connection, Mapping<T> mapping)
        : connection_(&connection), connectionLifetime_(connection.lifetime_.witness()), mapping_(std::move(mapping)) {}

    /** @brief Creates table. */
    void createTable(bool ifNotExists = true) {
        if (mapping_.fields.empty()) throw std::invalid_argument("ORM mapping has no fields");
        std::string sql = "CREATE TABLE ";
        if (ifNotExists) sql += "IF NOT EXISTS ";
        sql += detail::quoteIdentifier(mapping_.table) + " (";
        for (std::size_t i = 0; i < mapping_.fields.size(); ++i) {
            const auto& field = mapping_.fields[i];
            if (i) sql += ',';
            sql += detail::quoteIdentifier(field.name) + " " + field.sqlType;
            if (field.primaryKey) sql += " PRIMARY KEY";
        }
        requireConnection().execute(sql + ")");
    }

    /** @brief Inserts insert. */
    int insert(const T& object) {
        requireConnection();
        const Row values = mapping_.toRow(object);
        // Mapping can call user code, so resolve the original connection after it returns.
        return requireConnection().insert(mapping_.table, values);
    }

    /** @brief All. */
    std::vector<T> all() {
        Query query(&requireConnection(), mapping_.table);
        return decodeRows(query.all());
    }

    /** @brief Finds find. */
    bool find(const Value& id, T& object) {
        auto rows = requireConnection().queryByKey(mapping_.table, primaryKey().name, id);
        if (rows.empty()) return false;
        object = mapping_.fromRow(rows.front());
        return true;
    }

    /** @brief Updates update. */
    int update(const T& object) {
        requireConnection();
        const auto& key    = primaryKey();
        Row         values = mapping_.toRow(object);
        Value       id     = values.at(key.name);
        values.erase(key.name);
        return requireConnection().updateByKey(mapping_.table, values, key.name, id);
    }

    /** @brief Removes remove. */
    int remove(const Value& id) { return requireConnection().removeByKey(mapping_.table, primaryKey().name, id); }

    /** @brief Select. */
    std::vector<T> select(const std::function<void(Query&)>& configure) {
        Query query(&requireConnection(), mapping_.table);
        configure(query);
        return decodeRows(query.all());
    }

private:
    std::vector<T> decodeRows(const std::vector<Row>& rows) const {
        std::vector<T> objects;
        objects.reserve(rows.size());
        for (const auto& row : rows) objects.push_back(mapping_.fromRow(row));
        return objects;
    }

    Connection& requireConnection() const {
        if (!connectionLifetime_.isAlive()) throw std::runtime_error("ORM repository connection has been destroyed");
        return *connection_;
    }

    const Field<T>& primaryKey() const {
        for (const auto& field : mapping_.fields)
            if (field.primaryKey) return field;
        throw std::logic_error("ORM mapping requires one primary key field");
    }

    Connection* const    connection_;
    eve::LifetimeWitness connectionLifetime_;
    Mapping<T>           mapping_;
};

/** @brief Runtime ORM model exposed to Squirrel. */
class EVENGINE_API_FOUNDATION Model {
public:
    /** @brief Model. */
    Model(Connection* connection, std::string table, std::string primaryKey);
    /** @brief Inserts json. */
    int         insertJson(const std::string& json);
    /** @brief All json. */
    std::string allJson();
    /** @brief Finds json. */
    std::string findJson(const std::string& idJson);
    /** @brief Updates json. */
    int         updateJson(const std::string& idJson, const std::string& json);
    /** @brief Removes remove. */
    int         remove(const std::string& idJson);
    /** @brief Queries query. */
    Query*      query();

private:
    Connection& requireConnection() const;

    Connection* connection_;
    eve::LifetimeWitness connectionLifetime_;
    std::string table_;
    std::string primaryKey_;
};

/**
 * @brief Database module (eve.Database): SQLite connection factory.
 * Script: `db <- eve.Database(); conn <- db.connectSQLite("game.db");`
 */
class Database : public Module {
public:
    Module_REG(Database);
    /** @brief Constructs a Database. */
    Database()           = default;
    /** @brief Releases Database resources. */
    ~Database() override = default;

    /** @brief Opens a connection with an explicit Poco connector name. */
    Connection* connect(std::string connector, std::string connectionString);
    /** @brief Opens a SQLite database file (":memory:" is supported). */
    Connection* connectSQLite(std::string path);
};

}  // namespace eve::database
