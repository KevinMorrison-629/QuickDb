#pragma once

#include "quickdb/components/exception.h"

#include <memory>
#include <string>
#include <type_traits>

#include <mongocxx/client.hpp>
#include <mongocxx/client_session.hpp>
#include <mongocxx/pool.hpp>

namespace QDB
{
    class Document;
    template <typename T> class Collection;

    /// @brief Manages a MongoDB transactional session. All CRUD operations require an active Session.
    class Session
    {
    public:
        explicit Session(std::unique_ptr<mongocxx::pool::entry> client_entry)
            : m_client_entry(std::move(client_entry)),
              m_session(m_client_entry && *m_client_entry ? (*m_client_entry)->start_session() : throw QDB::Exception("Invalid client connection pool entry for Session."))
        {
        }

        ~Session()
        {
            if (m_in_transaction)
            {
                try
                {
                    abort();
                }
                catch (...)
                {
                    // Suppress exceptions in destructor
                }
            }
        }

        Session(const Session &) = delete;
        Session &operator=(const Session &) = delete;

        Session(Session &&other) noexcept
            : m_client_entry(std::move(other.m_client_entry)),
              m_session(std::move(other.m_session)),
              m_in_transaction(other.m_in_transaction)
        {
            other.m_in_transaction = false;
        }

        Session &operator=(Session &&other) noexcept
        {
            if (this != &other)
            {
                if (m_in_transaction)
                {
                    try { abort(); } catch (...) {}
                }
                m_client_entry = std::move(other.m_client_entry);
                m_session = std::move(other.m_session);
                m_in_transaction = other.m_in_transaction;
                other.m_in_transaction = false;
            }
            return *this;
        }

        /// @brief Starts a new transaction on this session.
        void start_transaction()
        {
            if (m_in_transaction)
            {
                throw QDB::Exception("A transaction is already active in this Session.");
            }
            try
            {
                m_session.start_transaction();
                m_in_transaction = true;
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("Failed to start transaction: " + std::string(e.what()));
            }
        }

        /// @brief Commits the active transaction.
        void commit()
        {
            if (!m_in_transaction)
            {
                throw QDB::Exception("No active transaction to commit.");
            }
            try
            {
                m_session.commit_transaction();
                m_in_transaction = false;
            }
            catch (const std::exception &e)
            {
                m_in_transaction = false;
                throw QDB::Exception("Transaction commit failed: " + std::string(e.what()));
            }
        }

        /// @brief Aborts the active transaction (rollback).
        void abort()
        {
            if (m_in_transaction)
            {
                try
                {
                    m_session.abort_transaction();
                }
                catch (...)
                {
                }
                m_in_transaction = false;
            }
        }

        /// @brief Checks whether a transaction is currently active.
        bool is_in_transaction() const { return m_in_transaction; }

        /// @brief Checks whether the session connection entry is valid (non-null and active).
        bool is_valid() const { return m_client_entry != nullptr && static_cast<bool>(*m_client_entry); }

        /// @brief Gets the underlying driver session reference.
        mongocxx::client_session &get_driver_session() { return m_session; }

        /// @brief Gets the underlying client connection reference.
        mongocxx::client &get_client()
        {
            if (!is_valid())
            {
                throw QDB::Exception("Attempted to access an invalid or moved Session.");
            }
            return **m_client_entry;
        }

        /// @brief Gets a type-safe collection handle bound to this session.
        template <typename T>
        Collection<T> get_collection(const std::string &db_name, const std::string &collection_name);

    private:
        std::unique_ptr<mongocxx::pool::entry> m_client_entry;
        mongocxx::client_session m_session;
        bool m_in_transaction = false;
    };
} // namespace QDB

