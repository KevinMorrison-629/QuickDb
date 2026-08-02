#include "update_builder_tests.h"
#include "quickdb/quickdb.h"
#include "test_runner.h"
#include "user_document.h"
#include <iostream>

bool test_update_operators()
{
    bool passed = false;
    try
    {
        QDB::Database db("mongodb://localhost:27017");
        db.with_session([&](QDB::Session &session) -> void {
            auto collection = session.get_collection<User>("qdb_test_db", "users");
            collection.delete_many(QDB::Query{});

            User user("Charlie", 40, "c@c.com", {});
            collection.create_one(user);

            QDB::Update update;
            update.set("name", "Charles").inc("age", 1);
            collection.update_one(QDB::Query::by_id(user.get_id()), update);

            auto updated_user = collection.find_one(QDB::Query::by_id(user.get_id()));

            QDB::Update update2;
            update2.push("tags", "senior");
            collection.update_one(QDB::Query::by_id(user.get_id()), update2);
            auto pushed_user = collection.find_one(QDB::Query::by_id(user.get_id()));

            if (updated_user.has_value() && updated_user->name == "Charles" && updated_user->age == 41 &&
                pushed_user.has_value() && pushed_user->tags.size() == 1 && pushed_user->tags[0] == "senior")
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

bool run_update_builder_tests()
{
    bool success = true;
    success &= run_test_case(test_update_operators, "Update Builder: Operators");
    return success;
}
