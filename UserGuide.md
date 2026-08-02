# QuickDB C++ User Guide

This document provides a comprehensive user guide for using the QuickDb C++ library to interact with a MongoDB database.

## Setup

Include the primary library header:

```cpp
#include "quickdb/quickdb.h"
```

## Defining a Document Model

QuickDb supports two ways to define models, with `QDB::Model<T>` (CRTP reflection) being the recommended zero-boilerplate pattern:

### Method 1: Reflection via `QDB::Model<T>` (Recommended)
```cpp
class User : public QDB::Model<User> {
public:
    std::string name;
    std::string email;
    int32_t age = 0;
    std::vector<std::string> tags;

    User() = default;
    User(std::string n, int32_t a, std::string e, std::vector<std::string> t)
        : name(std::move(n)), age(a), email(std::move(e)), tags(std::move(t)) {}

    // Static schema method for automatic reflection serialization
    template <typename Self, typename Visitor>
    static void schema(Self &self, Visitor &v) {
        v("name", self.name);
        v("email", self.email);
        v("age", self.age);
        v("tags", self.tags);
    }
};
```

### Method 2: Manual Serialization via `QDB::Document`
```cpp
class User : public QDB::Document {
public:
    std::string name;
    std::string email;
    int32_t age = 0;
    std::vector<std::string> tags;

    User() = default;
    User(std::string n, int32_t a, std::string e, std::vector<std::string> t)
        : name(std::move(n)), age(a), email(std::move(e)), tags(std::move(t)) {}

    std::unordered_map<std::string, QDB::FieldValue> to_fields() const override {
        return {
            {"name", name},
            {"email", email},
            {"age", age},
            {"tags", tags}
        };
    }

    void from_fields(const std::unordered_map<std::string, QDB::FieldValue>& fields) override {
        QDB::get_field(fields, "name", name);
        QDB::get_field(fields, "email", email);
        QDB::get_field(fields, "age", age);
        QDB::get_field(fields, "tags", tags);
    }
};
```

---

## Connecting & Standalone vs Session Operations

QuickDb allows you to execute operations either directly on standalone collections (ideal for single-query workloads and standalone MongoDB instances) or within transactional `Session` blocks (for multi-document ACID transactions on replica sets):

### Method 1: Standalone Operations (Default & Recommended for Single Queries)
```cpp
int main() {
    try {
        QDB::Database db("mongodb://localhost:27017");

        // Obtain standalone collection directly from Database
        auto users = db.get_collection<User>("myDatabase", "users");
        users.delete_many({});

        // Insert
        User alice("Alice", 25, "a@a.com", {"dev", "c++"});
        users.create_one(alice);

        // Read
        auto found = users.find_one(QDB::Query{}.eq("name", "Alice"));
        if (found) {
            std::cout << "Found Alice: " << found->email << "\n";
        }
    } catch (const QDB::Exception &e) {
        std::cerr << "Error: " << e.what() << "\n";
    }
}
```

### Method 2: Transactional Session Block (All-Pass or All-Fail Multi-Document Operations)
```cpp
db.with_session([](QDB::Session &session) {
    auto users = session.get_collection<User>("myDatabase", "users");
    // Operations inside session execute within an atomic transaction
    User bob("Bob", 30, "b@b.com", {"dev"});
    users.create_one(bob);
});
```

---

## Core Collection Operations (CRUD)

### Create (Insert)
```cpp
db.with_session([](QDB::Session &session) {
    auto users = session.get_collection<User>("myDb", "users");

    User alice("Alice", 25, "a@a.com", {"dev"});
    users.create_one(alice);

    std::vector<User> batch = {
        User("Bob", 35, "b@b.com", {"js"}),
        User("Charlie", 40, "c@c.com", {})
    };
    users.create_many(batch);
});
```

### Read (Find)
```cpp
db.with_session([](QDB::Session &session) {
    auto users = session.get_collection<User>("myDb", "users");

    auto res_eq = users.find_one(QDB::Query{}.eq("age", 25));
    auto res_gt = users.find_many(QDB::Query{}.gt("age", 30));
    auto res_or = users.find_many(QDB::Query::Or({
        QDB::Query{}.eq("name", "Alice"), 
        QDB::Query{}.eq("name", "Bob")
    }));
});
```

### Update
```cpp
db.with_session([](QDB::Session &session) {
    auto users = session.get_collection<User>("myDb", "users");

    QDB::Update update_op;
    update_op.set("name", "Charles").inc("age", 1);
    users.update_one(QDB::Query{}.eq("name", "Charlie"), update_op);
});
```

### Delete
```cpp
db.with_session([](QDB::Session &session) {
    auto users = session.get_collection<User>("myDb", "users");

    users.delete_one(QDB::Query{}.eq("name", "Bob"));
    users.delete_many(QDB::Query{}.gt("age", 50));
});
```

---

## Index Management
```cpp
db.with_session([](QDB::Session &session) {
    auto users = session.get_collection<User>("myDb", "users");
    users.create_index("name");
    users.create_compound_index({{"age", true}, {"email", false}});
    users.create_text_index({"name"});
});
```

---

## Aggregation Pipelines
```cpp
class AgeResult : public QDB::Document {
public:
    int32_t age = 0;
    int32_t count = 0;
    std::unordered_map<std::string, QDB::FieldValue> to_fields() const override { return {}; }
    void from_fields(const std::unordered_map<std::string, QDB::FieldValue>& fields) override {
        if (fields.count("_id")) age = fields.at("_id").as<int32_t>();
        if (fields.count("count")) count = fields.at("count").as<int32_t>();
    }
};

db.with_session([](QDB::Session &session) {
    auto users = session.get_collection<User>("myDb", "users");

    QDB::Aggregation agg;
    agg.group(QDB::DocumentBuilder("_id", "$age").add_field("count", QDB::DocumentBuilder("$sum", 1)))
       .sort(QDB::DocumentBuilder("_id", 1));

    auto results = users.aggregate<AgeResult>(agg);
});
```

---

## GridFS File Storage
```cpp
QDB::Database db("mongodb://localhost:27017");
auto bucket = db.get_gridfs_bucket("myDatabase");

bsoncxx::oid file_id = bucket.upload_from_file("report.pdf", "local_report.pdf");
bucket.download_to_file(file_id, "downloaded_report.pdf");
bucket.delete_file(file_id);
```
