#include "query_builder_tests.h"
#include "quickdb/quickdb.h"
#include "test_runner.h"
#include "user_document.h"
#include <iostream>

bool test_query_operators()
{
    bool passed = false;
    try
    {
        QDB::Database db("mongodb://localhost:27017");
        db.with_session([&](QDB::Session &session) -> void {
            auto collection = session.get_collection<User>("qdb_test_db", "users");
            collection.delete_many(QDB::Query{});

            User user1({"Alice", 25, "a@a.com", {"dev", "c++"}});
            User user2({"Bob", 35, "b@b.com", {"dev", "js"}});
            collection.create_one(user1);
            collection.create_one(user2);

            auto res1 = collection.find_one(QDB::Query{}.eq("age", 25));
            auto res2 = collection.find_many(QDB::Query{}.gt("age", 30));
            auto res3 = collection.find_many(QDB::Query::Or({QDB::Query{}.eq("name", "Alice"), QDB::Query{}.eq("name", "Bob")}));
            auto res4 = collection.find_one(QDB::Query{}.regex("email", "b@b.com"));

            if (res1.has_value() && res1->name == "Alice" &&
                res2.size() == 1 && res2[0].name == "Bob" &&
                res3.size() == 2 &&
                res4.has_value() && res4->name == "Bob")
            {
                passed = true;
            }
        });
    }
    catch (const QDB::Exception &)
    {
        return false;
    }
    return passed;
}

bool test_member_pointer_query_operators()
{
    // Test that member-pointer query syntax works and resolves field names
    auto q1 = QDB::Query{}.eq(&UserModel::name, "Alice");
    auto q2 = QDB::Query{}.gt(&UserModel::age, 30);
    auto q3 = QDB::Query{}.regex(&UserModel::email, "b@b.com");

    if (!q1.get_fields().count("name") || !q2.get_fields().count("age") || !q3.get_fields().count("email"))
    {
        return false;
    }

    // Verify update builder member pointers
    auto u1 = QDB::Update{}.set(&UserModel::age, 26).inc(&UserModel::age, 1);
    if (!u1.get_fields().count("$set") || !u1.get_fields().count("$inc"))
    {
        return false;
    }

    return true;
}

bool run_query_builder_tests()
{
    bool success = true;
    success &= run_test_case(test_query_operators, "Query Builder: Operators");
    success &= run_test_case(test_member_pointer_query_operators, "Query Builder: Member Pointer Operators");
    return success;
}
