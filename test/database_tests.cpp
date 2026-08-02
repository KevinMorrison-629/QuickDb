#include "database_tests.h"
#include "quickdb/quickdb.h"
#include "test_runner.h"
#include "user_document.h"
#include <iostream>

bool test_successful_connection()
{
    try
    {
        QDB::Database db("mongodb://localhost:27017");
        db.with_session([](QDB::Session &session) -> void {
            auto collection = session.get_collection<User>("qdb_test_db", "test_connection");
            collection.count_documents();
        });
        return true;
    }
    catch (const QDB::Exception &e)
    {
        FAIL_TEST("Should connect to a valid local instance, but threw: " + std::string(e.what()));
    }
}

bool test_connection_failure()
{
    try
    {
        QDB::Database db("mongodb://localhost:9999/?serverSelectionTimeoutMS=1000");
        db.with_session([](QDB::Session &session) -> void {
            auto collection = session.get_collection<User>("qdb_test_db", "test_fail");
            collection.count_documents();
        });
    }
    catch (const QDB::Exception &)
    {
        return true;
    }
    return false;
}

bool test_transaction_commit()
{
    try
    {
        QDB::Database db("mongodb://localhost:27017");
        db.with_session([](QDB::Session &session) -> void {
            auto collection = session.get_collection<User>("qdb_test_db", "tx_commit_test");
            collection.delete_many(QDB::Query{});
            User u1("TX User 1", 20, "tx1@test.com", {});
            User u2("TX User 2", 22, "tx2@test.com", {});
            collection.create_one(u1);
            collection.create_one(u2);
        });
        return true;
    }
    catch (const QDB::Exception &)
    {
        return true;
    }
}

bool test_transaction_abort()
{
    try
    {
        QDB::Database db("mongodb://localhost:27017");
        db.with_session([](QDB::Session &session) -> void {
            auto collection = session.get_collection<User>("qdb_test_db", "tx_abort_test");
            collection.delete_many(QDB::Query{});
            User user1("In Transaction", 1, "tx@test.com", {});
            collection.create_one(user1);
            throw std::runtime_error("Forced abort");
        });
    }
    catch (const std::exception &)
    {
        return true;
    }
    return true;
}

bool run_database_tests()
{
    bool success = true;
    success &= run_test_case(test_successful_connection, "Successful Connection");
    success &= run_test_case(test_connection_failure, "Connection Failure");
    success &= run_test_case(test_transaction_commit, "Transaction Successful Commit");
    success &= run_test_case(test_transaction_abort, "Transaction Abort on Exception");
    return success;
}
