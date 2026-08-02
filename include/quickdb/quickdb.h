#pragma once

#include "quickdb/components/collection.h"
#include "quickdb/components/exception.h"
#include "quickdb/components/gridfs.h"
#include "quickdb/components/session.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include <mongocxx/instance-fwd.hpp>
#include <mongocxx/pool-fwd.hpp>

namespace QDB
{
    class GridFSBucket;

    /// @brief Main database class managing connection pools and session creation.
    class Database
    {
    public:
        /// @brief Constructor that takes a raw MongoDB URI string.
        explicit Database(const std::string &uri);

        /// @brief Constructor for authenticated connections with pool options.
        Database(const std::string &user, const std::string &pass, const std::string &host = "localhost",
                 std::uint16_t port = 27017, const std::string &auth_db = "admin", std::uint32_t max_pool_size = 50);

        ~Database();

        Database(const Database &) = delete;
        Database &operator=(const Database &) = delete;
        Database(Database &&) = delete;
        Database &operator=(Database &&) = delete;

        /// @brief Starts a new transactional session.
        /// @return A new Session object.
        Session start_session();

        /// @brief Executes a transactional session block.
        ///
        /// Automatically starts a transaction on the session before running the callback,
        /// commits the transaction on clean completion, and aborts (rolls back) if an exception occurs.
        /// @param callback A function receiving the Session reference.
        void with_session(const std::function<void(Session &session)> &callback);

        /// @brief Gets a type-safe standalone collection handle (no session required).
        template <typename T>
        Collection<T> get_collection(const std::string &db_name, const std::string &collection_name);

        /// @brief Gets a GridFS bucket handle.
        GridFSBucket get_gridfs_bucket(const std::string &db_name, const std::string &bucket_name = "fs");

        /// @brief Pings the database server.
        void ping();

        /// @brief Gets reference to the internal pool.
        mongocxx::pool *get_pool() const { return m_pool.get(); }

    private:
        static mongocxx::instance &get_instance();

        std::unique_ptr<mongocxx::pool> m_pool;
    };

    template <typename T>
    inline Collection<T> Database::get_collection(const std::string &db_name, const std::string &collection_name)
    {
        return Collection<T>(m_pool.get(), db_name, collection_name);
    }
} // namespace QDB

