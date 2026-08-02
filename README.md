# QuickDb

A modern, high-performance C++17 library for interacting with MongoDB, built on top of the official MongoDB C++ driver. It provides a simple, type-safe, document-oriented interface for C++ applications with mandatory transactional session safety.

---

# Features

-   **Type-Safe & Modern**: Utilizes C++17 features (`std::variant`, `std::visit`) for a clean, zero-overhead API.
-   **Session-First Transactional Architecture**: All CRUD operations require an active `Session`, guaranteeing atomic **all-pass or all-fail** execution across operations.
-   **Enforced Model Serialization**: Strictly enforces strong typing via `QDB::Model<T>` (CRTP schema reflection) or `QDB::Document`.
-   **Fluent Builders**: Intuitive, chainable builders for creating complex queries, updates, and aggregation pipelines.
-   **Connection Pooling**: Efficiently manages connection pools without thread starvation.
-   **GridFS Integration**: Easily store and retrieve large binary files directly in the database.
-   **Index Management**: Programmatically create, delete, and list collection indexes.

---

# Getting Started

### Prerequisites

-   A C++17 compliant compiler (e.g., GCC, Clang, MSVC).
-   CMake (version 3.20 or later).

### Build Instructions

This project includes `vcpkg` as a submodule to automatically manage dependencies.

1. **Clone the Repository:**
    ```bash
    git clone --recurse-submodules https://github.com/KevinMorrison-629/QuickDb
    cd quickdb
    ```

2. **Configure and build with CMake:**
    ```bash
    cmake -B build -S .
    cmake --build build
    ```

---

## Example Usage

1. **Define Your Data Model**
Inherit from `QDB::Model<T>` (CRTP pattern) or `QDB::Document` to define a type-safe schema:

```cpp
#include "quickdb/quickdb.h"
#include <iostream>
#include <vector>

class User : public QDB::Model<User> {
public:
    std::string name;
    std::string email;
    int32_t age;
    std::vector<std::string> tags;

    User() = default;
    User(std::string n, int32_t a, std::string e, std::vector<std::string> t)
        : name(std::move(n)), age(a), email(std::move(e)), tags(std::move(t)) {}

    // Static schema method for automatic reflection-based serialization
    template <typename Self, typename Visitor>
    static void schema(Self &self, Visitor &v) {
        v("name", self.name);
        v("email", self.email);
        v("age", self.age);
        v("tags", self.tags);
    }
};
```

2. **Connect and Perform Operations within a Transactional Session**
All CRUD operations are performed through a `QDB::Session` object to ensure all-pass or all-fail transactional safety.

```cpp
int main() {
    try {
        QDB::Database db("mongodb://localhost:27017");

        // Execute operations within an atomic Session (All-Pass or All-Fail)
        db.with_session([](QDB::Session &session) {
            auto user_collection = session.get_collection<User>("my_app", "users");

            // --- Create ---
            User new_user("Alice", 30, "alice@example.com", {"developer", "c++"});
            user_collection.create_one(new_user);
            std::cout << "Created user with ID: " << new_user.get_id_str() << std::endl;

            // --- Read ---
            QDB::Query query;
            query.eq("name", "Alice");
            auto found_user_opt = user_collection.find_one(query);

            if (found_user_opt) {
                std::cout << "Found user: " << found_user_opt->name 
                          << ", Age: " << found_user_opt->age << std::endl;
            }

            // --- Update ---
            QDB::Update update;
            update.inc("age", 1).push("tags", "mongodb");
            int64_t modified_count = user_collection.update_one(query, update);
            std::cout << "Modified " << modified_count << " user(s)." << std::endl;

            // --- Delete ---
            int64_t deleted_count = user_collection.delete_one(query);
            std::cout << "Deleted " << deleted_count << " user(s)." << std::endl;
        });

    } catch (const QDB::Exception& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
        return 1;
    }
    return 0;
}
```
