#pragma once

#include "quickdb/components/document.h"
#include "quickdb/components/field.h"
#include <initializer_list>
#include <string>
#include <unordered_map>
#include <vector>

namespace QDB
{
    /// @brief A fluent interface for building MongoDB query filters.
    class Query
    {
    public:
        Query() = default;

        /// @brief Creates a query to find a document by its ObjectId string.
        static Query by_id(const std::string &id_str)
        {
            Query q;
            q.add_condition("_id", FieldValue(bsoncxx::oid(id_str)));
            return q;
        }

        /// @brief Creates a query to find a document by its ObjectId.
        static Query by_id(const bsoncxx::oid &id)
        {
            Query q;
            q.add_condition("_id", FieldValue(id));
            return q;
        }

        /// @brief Creates a logical OR query from a vector of queries.
        static Query Or(const std::vector<Query> &queries)
        {
            Query q;
            std::vector<FieldValue> query_docs;
            query_docs.reserve(queries.size());
            for (const auto &query : queries)
            {
                query_docs.emplace_back(query.get_fields());
            }
            q._query_map["$or"] = FieldValue(std::move(query_docs));
            return q;
        }

        /// @brief Creates a logical OR query from an initializer list of queries.
        static Query Or(const std::initializer_list<Query> &queries)
        {
            return Or(std::vector<Query>(queries));
        }

        /// @brief Creates a logical AND query from a vector of queries.
        static Query And(const std::vector<Query> &queries)
        {
            Query q;
            std::vector<FieldValue> query_docs;
            query_docs.reserve(queries.size());
            for (const auto &query : queries)
            {
                query_docs.emplace_back(query.get_fields());
            }
            q._query_map["$and"] = FieldValue(std::move(query_docs));
            return q;
        }

        /// @brief Creates a logical AND query from an initializer list of queries.
        static Query And(const std::initializer_list<Query> &queries)
        {
            return And(std::vector<Query>(queries));
        }

        template <typename T> Query &eq(const std::string &field, const T &value)
        {
            add_condition(field, FieldValue(value));
            return *this;
        }

        template <typename Class, typename MemberType, typename T>
        Query &eq(MemberType Class::*member_ptr, const T &value)
        {
            return eq(get_field_name(member_ptr), value);
        }

        template <typename T> Query &ne(const std::string &field, const T &value)
        {
            add_operator_condition(field, "$ne", FieldValue(value));
            return *this;
        }

        template <typename Class, typename MemberType, typename T>
        Query &ne(MemberType Class::*member_ptr, const T &value)
        {
            return ne(get_field_name(member_ptr), value);
        }

        template <typename T> Query &gt(const std::string &field, const T &value)
        {
            add_operator_condition(field, "$gt", FieldValue(value));
            return *this;
        }

        template <typename Class, typename MemberType, typename T>
        Query &gt(MemberType Class::*member_ptr, const T &value)
        {
            return gt(get_field_name(member_ptr), value);
        }

        template <typename T> Query &gte(const std::string &field, const T &value)
        {
            add_operator_condition(field, "$gte", FieldValue(value));
            return *this;
        }

        template <typename Class, typename MemberType, typename T>
        Query &gte(MemberType Class::*member_ptr, const T &value)
        {
            return gte(get_field_name(member_ptr), value);
        }

        template <typename T> Query &lt(const std::string &field, const T &value)
        {
            add_operator_condition(field, "$lt", FieldValue(value));
            return *this;
        }

        template <typename Class, typename MemberType, typename T>
        Query &lt(MemberType Class::*member_ptr, const T &value)
        {
            return lt(get_field_name(member_ptr), value);
        }

        template <typename T> Query &lte(const std::string &field, const T &value)
        {
            add_operator_condition(field, "$lte", FieldValue(value));
            return *this;
        }

        template <typename Class, typename MemberType, typename T>
        Query &lte(MemberType Class::*member_ptr, const T &value)
        {
            return lte(get_field_name(member_ptr), value);
        }

        template <typename T> Query &in(const std::string &field, const std::vector<T> &values)
        {
            add_operator_condition(field, "$in", FieldValue(values));
            return *this;
        }

        template <typename Class, typename MemberType, typename T>
        Query &in(MemberType Class::*member_ptr, const std::vector<T> &values)
        {
            return in(get_field_name(member_ptr), values);
        }

        Query &exists(const std::string &field, bool value = true)
        {
            add_operator_condition(field, "$exists", FieldValue(value));
            return *this;
        }

        template <typename Class, typename MemberType>
        Query &exists(MemberType Class::*member_ptr, bool value = true)
        {
            return exists(get_field_name(member_ptr), value);
        }

        Query &regex(const std::string &field, const std::string &pattern, const std::string &options = "")
        {
            std::unordered_map<std::string, FieldValue> regex_map;
            regex_map["$regex"] = FieldValue(pattern);
            if (!options.empty())
            {
                regex_map["$options"] = FieldValue(options);
            }
            _query_map[field] = FieldValue(std::move(regex_map));
            return *this;
        }

        template <typename Class, typename MemberType>
        Query &regex(MemberType Class::*member_ptr, const std::string &pattern, const std::string &options = "")
        {
            return regex(get_field_name(member_ptr), pattern, options);
        }

        Query &text(const std::string &search_term)
        {
            std::unordered_map<std::string, FieldValue> text_search_map;
            text_search_map["$search"] = FieldValue(search_term);
            _query_map["$text"] = FieldValue(std::move(text_search_map));
            return *this;
        }

        const std::unordered_map<std::string, FieldValue> &get_fields() const { return _query_map; }

    private:
        void add_condition(const std::string &field, const FieldValue &fv) { _query_map[field] = fv; }

        void add_operator_condition(const std::string &field, const std::string &op, const FieldValue &fv)
        {
            auto it = _query_map.find(field);
            if (it != _query_map.end())
            {
                if (auto *map = std::get_if<std::unordered_map<std::string, FieldValue>>(&it->second.value))
                {
                    (*map)[op] = fv;
                    return;
                }
            }
            std::unordered_map<std::string, FieldValue> condition_map = {{op, fv}};
            _query_map[field] = FieldValue(std::move(condition_map));
        }

        std::unordered_map<std::string, FieldValue> _query_map;
    };

} // namespace QDB