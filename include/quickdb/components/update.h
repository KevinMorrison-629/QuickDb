#pragma once

#include "quickdb/components/document.h"
#include "quickdb/components/exception.h"
#include "quickdb/components/field.h"

#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace QDB
{
    /// @brief A fluent interface for building MongoDB update documents.
    class Update
    {
    public:
        Update() = default;

        template <typename T> Update &set(const std::string &field, const T &value)
        {
            add_operator_field("$set", field, FieldValue(value));
            return *this;
        }

        template <typename Class, typename MemberType, typename T>
        Update &set(MemberType Class::*member_ptr, const T &value)
        {
            return set(get_field_name(member_ptr), value);
        }

        Update &unset(const std::string &field)
        {
            add_operator_field("$unset", field, FieldValue(""));
            return *this;
        }

        template <typename Class, typename MemberType>
        Update &unset(MemberType Class::*member_ptr)
        {
            return unset(get_field_name(member_ptr));
        }

        template <typename T> Update &inc(const std::string &field, const T &amount)
        {
            add_operator_field("$inc", field, FieldValue(amount));
            return *this;
        }

        template <typename Class, typename MemberType, typename T>
        Update &inc(MemberType Class::*member_ptr, const T &amount)
        {
            return inc(get_field_name(member_ptr), amount);
        }

        template <typename T> Update &mul(const std::string &field, const T &amount)
        {
            add_operator_field("$mul", field, FieldValue(amount));
            return *this;
        }

        template <typename Class, typename MemberType, typename T>
        Update &mul(MemberType Class::*member_ptr, const T &amount)
        {
            return mul(get_field_name(member_ptr), amount);
        }

        template <typename T> Update &push(const std::string &field, const T &value)
        {
            add_operator_field("$push", field, FieldValue(value));
            return *this;
        }

        template <typename Class, typename MemberType, typename T>
        Update &push(MemberType Class::*member_ptr, const T &value)
        {
            return push(get_field_name(member_ptr), value);
        }

        template <typename T> Update &pull(const std::string &field, const T &value)
        {
            add_operator_field("$pull", field, FieldValue(value));
            return *this;
        }

        template <typename Class, typename MemberType, typename T>
        Update &pull(MemberType Class::*member_ptr, const T &value)
        {
            return pull(get_field_name(member_ptr), value);
        }

        template <typename T> Update &add_to_set(const std::string &field, const T &value)
        {
            add_operator_field("$addToSet", field, FieldValue(value));
            return *this;
        }

        template <typename Class, typename MemberType, typename T>
        Update &add_to_set(MemberType Class::*member_ptr, const T &value)
        {
            return add_to_set(get_field_name(member_ptr), value);
        }

        template <typename T> Update &min(const std::string &field, const T &value)
        {
            add_operator_field("$min", field, FieldValue(value));
            return *this;
        }

        template <typename Class, typename MemberType, typename T>
        Update &min(MemberType Class::*member_ptr, const T &value)
        {
            return min(get_field_name(member_ptr), value);
        }

        template <typename T> Update &max(const std::string &field, const T &value)
        {
            add_operator_field("$max", field, FieldValue(value));
            return *this;
        }

        template <typename Class, typename MemberType, typename T>
        Update &max(MemberType Class::*member_ptr, const T &value)
        {
            return max(get_field_name(member_ptr), value);
        }

        const std::unordered_map<std::string, FieldValue> &get_fields() const { return _update_map; }

    private:
        void add_operator_field(const std::string &op, const std::string &field, const FieldValue &fv)
        {
            auto it = _update_map.find(op);
            if (it == _update_map.end())
            {
                _update_map.emplace(op, FieldValue(std::unordered_map<std::string, FieldValue>{{field, fv}}));
            }
            else
            {
                if (auto *existing_map = std::get_if<std::unordered_map<std::string, FieldValue>>(&it->second.value))
                {
                    (*existing_map)[field] = fv;
                }
            }
        }

        std::unordered_map<std::string, FieldValue> _update_map;
    };

} // namespace QDB
