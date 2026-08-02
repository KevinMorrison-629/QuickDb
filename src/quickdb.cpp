#include "quickdb/quickdb.h"
#include "quickdb/components/exception.h"

#include <mongocxx/client.hpp>
#include <mongocxx/instance.hpp>
#include <mongocxx/pool.hpp>
#include <mongocxx/uri.hpp>

namespace QDB
{
    mongocxx::instance &Database::get_instance()
    {
        static mongocxx::instance instance{};
        return instance;
    }

    Database::Database(const std::string &uri_string)
    {
        try
        {
            get_instance();
            mongocxx::uri uri(uri_string);
            m_pool = std::make_unique<mongocxx::pool>(uri);
        }
        catch (const std::exception &e)
        {
            throw QDB::Exception(e.what());
        }
    }

    Database::Database(const std::string &user, const std::string &pass, const std::string &host, std::uint16_t port,
                       const std::string &auth_db, std::uint32_t max_pool_size)
    {
        try
        {
            get_instance();
            std::string uri_string = "mongodb://" + user + ":" + pass + "@" + host + ":" + std::to_string(port) +
                                     "/?authSource=" + auth_db + "&maxPoolSize=" + std::to_string(max_pool_size);
            mongocxx::uri uri(uri_string);
            m_pool = std::make_unique<mongocxx::pool>(uri);
        }
        catch (const std::exception &e)
        {
            throw QDB::Exception(e.what());
        }
    }

    Database::~Database() = default;

    Session Database::start_session()
    {
        try
        {
            auto client_entry = std::make_unique<mongocxx::pool::entry>(m_pool->acquire());
            return Session(std::move(client_entry));
        }
        catch (const std::exception &e)
        {
            throw QDB::Exception("Failed to acquire connection for Session: " + std::string(e.what()));
        }
    }

    void Database::with_session(const std::function<void(Session &session)> &callback)
    {
        Session session = start_session();
        session.start_transaction();
        try
        {
            callback(session);
            session.commit();
        }
        catch (...)
        {
            session.abort();
            throw;
        }
    }

    GridFSBucket Database::get_gridfs_bucket(const std::string &db_name, const std::string &bucket_name)
    {
        return GridFSBucket(m_pool.get(), db_name, bucket_name);
    }

    void Database::ping()
    {
        try
        {
            auto client = m_pool->acquire();
            (*client)["admin"].run_command(
                bsoncxx::builder::basic::make_document(bsoncxx::builder::basic::kvp("ismaster", 1)));
        }
        catch (const std::exception &e)
        {
            throw QDB::Exception("Database ping failed: " + std::string(e.what()));
        }
    }

} // namespace QDB
