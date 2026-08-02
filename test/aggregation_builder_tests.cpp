#include "aggregation_builder_tests.h"
#include "quickdb/quickdb.h"
#include "test_runner.h"
#include "user_document.h"
#include <iostream>

class AgeResult : public QDB::Document
{
public:
    int32_t age = 0;
    int32_t count = 0;

    std::unordered_map<std::string, QDB::FieldValue> to_fields() const override
    {
        return {};
    }
    void from_fields(const std::unordered_map<std::string, QDB::FieldValue> &fields) override
    {
        if (fields.count("_id"))
        {
            age = fields.at("_id").as<int32_t>();
        }
        if (fields.count("count"))
        {
            count = fields.at("count").as<int32_t>();
        }
    }
};

bool test_aggregation_pipeline()
{
    bool passed = false;
    try
    {
        QDB::Database db("mongodb://localhost:27017");
        db.with_session([&](QDB::Session &session) -> void {
            auto collection = session.get_collection<User>("qdb_test_db", "users");
            collection.delete_many(QDB::Query{});

            std::vector<User> users = {
                User("David", 50, "d@d.com", {}),
                User("Dana", 50, "dana@d.com", {}),
                User("Eve", 60, "e@e.com", {}),
            };
            collection.create_many(users);

            QDB::Aggregation agg;
            agg.group(QDB::DocumentBuilder("_id", "$age").add_field("count", QDB::DocumentBuilder("$sum", 1)))
                .sort(QDB::DocumentBuilder("_id", 1));

            auto results = collection.aggregate<AgeResult>(agg);

            if (results.size() == 2 &&
                results[0].age == 50 && results[0].count == 2 &&
                results[1].age == 60 && results[1].count == 1)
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

bool run_aggregation_builder_tests()
{
    bool success = true;
    success &= run_test_case(test_aggregation_pipeline, "Aggregation Builder: Pipeline");
    return success;
}
