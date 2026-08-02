#pragma once

#include "quickdb/components/exception.h"
#include "quickdb/components/field.h"

#include <bsoncxx/json.hpp>
#include <bsoncxx/oid.hpp>
#include <memory>
#include <string>
#include <type_traits>
#include <unordered_map>

namespace QDB
{
    template <typename T> class Collection;

    /// @brief Abstract base class providing MongoDB identity (_id) and serialization interfaces.
    class Document
    {
    public:
        virtual ~Document() = default;

        /// @brief Converts class members into a map of FieldValues for serialization.
        virtual std::unordered_map<std::string, FieldValue> to_fields() const = 0;

        /// @brief Populates class members from a map of FieldValues for deserialization.
        virtual void from_fields(const std::unordered_map<std::string, FieldValue> &fields) = 0;

        /// @brief Gets the document's ObjectId as a hex string.
        std::string get_id_str() const { return _id.to_string(); }

        /// @brief Gets the document's raw bsoncxx::oid object.
        bsoncxx::oid get_id() const { return _id; }

        /// @brief Serializes the document to a native JSON string.
        std::string to_json() const
        {
            bsoncxx::builder::basic::document builder;
            builder.append(bsoncxx::builder::basic::kvp("_id", get_id()));

            auto fields = to_fields();
            for (const auto &pair : fields)
            {
                QDB::AppendToDocument(builder, pair.first, pair.second);
            }

            return bsoncxx::to_json(builder.view());
        }

        template <typename T> friend class Collection;

    protected:
        friend class Collection<Document>;

        /// @brief The document's unique identifier, managed by the library.
        bsoncxx::oid _id;
    };

    /**
     * @brief CRTP template base class using static schema reflection for zero-boilerplate serialization.
     * @tparam Derived The model class inheriting from Model (CRTP pattern).
     */
    template <typename Derived> class Model : public Document
    {
    public:
        std::unordered_map<std::string, FieldValue> to_fields() const override
        {
            std::unordered_map<std::string, FieldValue> fields;
            auto serializer = [&](const std::string &name, const auto &value) { fields[name] = FieldValue(value); };
            Derived::schema(static_cast<const Derived &>(*this), serializer);
            return fields;
        }

        void from_fields(const std::unordered_map<std::string, FieldValue> &fields) override
        {
            auto deserializer = [&](const std::string &name, auto &member)
            {
                auto it = fields.find(name);
                if (it != fields.end())
                {
                    member = it->second.template as<std::decay_t<decltype(member)>>();
                }
            };
            Derived::schema(static_cast<Derived &>(*this), deserializer);
        }
    };

    /// @brief Helper to safely extract a field from a field map.
    template <typename T>
    bool get_field(const std::unordered_map<std::string, FieldValue> &fields, const std::string &key, T &out_val)
    {
        auto it = fields.find(key);
        if (it != fields.end())
        {
            out_val = it->second.template as<T>();
            return true;
        }
        return false;
    }

    /// @brief Resolves a C++ member variable pointer to its BSON field name using static schema reflection.
    template <typename Class, typename MemberType>
    inline std::string get_field_name(MemberType Class::*member_ptr)
    {
        static_assert(std::is_base_of_v<Document, Class>, "Class must inherit from QDB::Document or QDB::Model<Class>");

        Class dummy{};
        std::string matched_name;

        auto visitor = [&](const std::string &name, const auto &member) {
            using MemberTypeDecayed = std::decay_t<MemberType>;
            using FieldTypeDecayed = std::decay_t<decltype(member)>;
            if constexpr (std::is_same_v<MemberTypeDecayed, FieldTypeDecayed>)
            {
                if (std::addressof(member) == std::addressof(dummy.*member_ptr))
                {
                    matched_name = name;
                }
            }
        };

        Class::schema(dummy, visitor);

        if (matched_name.empty())
        {
            throw QDB::Exception("Member pointer field was not found in model schema reflection.");
        }
        return matched_name;
    }

} // namespace QDB