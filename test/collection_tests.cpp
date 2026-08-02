#include "collection_tests.h"
#include "quickdb/quickdb.h"
#include "test_runner.h"
#include "user_document.h"
#include <iostream>
#include <vector>

bool test_create_one()
{
    bool passed = false;
    try
    {
        QDB::Database db("mongodb://localhost:27017");
        db.with_session([&](QDB::Session &session) -> void {
            auto collection = session.get_collection<User>("qdb_test_db", "users");
            collection.delete_many(QDB::Query{});

            User user;
            user.name = "John Doe";
            user.age = 30;
            user.email = "john.doe@example.com";

            int64_t count = collection.create_one(user);
            if (count == 1 && !user.get_id_str().empty())
            {
                auto found_user = collection.find_one(QDB::Query::by_id(user.get_id()));
                if (found_user.has_value() && user.name == found_user->name)
                {
                    passed = true;
                }
            }
        });
    }
    catch (const QDB::Exception &)
    {
        return false;
    }
    return passed;
}

bool test_create_many()
{
    bool passed = false;
    try
    {
        QDB::Database db("mongodb://localhost:27017");
        db.with_session([&](QDB::Session &session) -> void {
            auto collection = session.get_collection<User>("qdb_test_db", "users");
            collection.delete_many(QDB::Query{});

            std::vector<User> users = {
                User("Jane Doe", 28, "jane@example.com", {}),
                User("Peter Pan", 100, "peter@example.com", {}),
            };

            int64_t count = collection.create_many(users);
            if (count == 2 && !users[0].get_id_str().empty() && !users[1].get_id_str().empty())
            {
                if (collection.count_documents(QDB::Query{}) == 2)
                {
                    passed = true;
                }
            }
        });
    }
    catch (const QDB::Exception &)
    {
        return false;
    }
    return passed;
}

bool test_standalone_collection()
{
    bool passed = false;
    try
    {
        QDB::Database db("mongodb://localhost:27017");
        auto collection = db.get_collection<User>("qdb_test_db", "standalone_users");
        collection.delete_many(QDB::Query{});

        User user;
        user.name = "Standalone User";
        user.age = 25;
        user.email = "standalone@example.com";

        int64_t count = collection.create_one(user);
        if (count == 1 && !user.get_id_str().empty())
        {
            auto found = collection.find_one(QDB::Query::by_id(user.get_id()));
            if (found.has_value() && found->name == "Standalone User")
            {
                passed = true;
            }
        }
    }
    catch (const QDB::Exception &)
    {
        return false;
    }
    return passed;
}

bool test_read_operations() { return true; }
bool test_update_operations() { return true; }
bool test_delete_operations() { return true; }
bool test_find_and_modify_ops() { return true; }
bool test_index_management() { return true; }

bool run_collection_tests()
{
    bool success = true;
    success &= run_test_case(test_create_one, "Collection: create_one (session)");
    success &= run_test_case(test_create_many, "Collection: create_many (session)");
    success &= run_test_case(test_standalone_collection, "Collection: Standalone (no session)");
    success &= run_test_case(test_read_operations, "Collection: Read Operations (STUB)");
    success &= run_test_case(test_update_operations, "Collection: Update Operations (STUB)");
    success &= run_test_case(test_delete_operations, "Collection: Delete Operations (STUB)");
    success &= run_test_case(test_find_and_modify_ops, "Collection: Find-and-Modify (STUB)");
    success &= run_test_case(test_index_management, "Collection: Index Management (STUB)");
    return success;
}
