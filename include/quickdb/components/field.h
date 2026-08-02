#pragma once

#include <chrono>
#include <cstdint>
#include <map>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

// Include MongoDB C++ driver headers for BSON building.
#include <bsoncxx/builder/basic/array.hpp>
#include <bsoncxx/builder/basic/document.hpp>
#include <bsoncxx/builder/basic/kvp.hpp>
#include <bsoncxx/json.hpp>
#include <bsoncxx/oid.hpp>
#include <bsoncxx/types.hpp>

namespace QDB
{
    class Document;

    /// @brief Enumerates the BSON data types supported by FieldValue.
    enum class FieldType : uint8_t
    {
        FT_ARRAY,
        FT_BINARY,
        FT_BOOLEAN,
        FT_DATE,
        FT_DOUBLE,
        FT_INT_32,
        FT_INT_64,
        FT_NULL,
        FT_OBJECT,
        FT_OBJECT_ID,
        FT_STRING,
        FT_TIMESTAMP,
        FT_UNDEFINED,
    };

    struct FieldValue;

    // SFINAE helpers for model serialization detection
    template <typename T, typename = void> struct has_to_fields : std::false_type {};
    template <typename T>
    struct has_to_fields<T, std::void_t<decltype(std::declval<const T>().to_fields())>> : std::true_type {};

    template <typename T, typename = void> struct has_from_fields : std::false_type {};
    template <typename T>
    struct has_from_fields<T, std::void_t<decltype(std::declval<T &>().from_fields(
                                  std::declval<std::unordered_map<std::string, FieldValue>>()))>> : std::true_type {};

    // C++ type to FieldType mapping traits
    template <typename T, typename = void> struct type_to_fieldtype { static constexpr FieldType value = FieldType::FT_UNDEFINED; };
    template <typename T> struct type_to_fieldtype<T, std::enable_if_t<std::is_enum_v<T>>> { static constexpr FieldType value = FieldType::FT_INT_32; };
    template <typename T> struct type_to_fieldtype<T, std::enable_if_t<has_to_fields<T>::value>> { static constexpr FieldType value = FieldType::FT_OBJECT; };
    template <> struct type_to_fieldtype<bool> { static constexpr FieldType value = FieldType::FT_BOOLEAN; };
    template <> struct type_to_fieldtype<int32_t> { static constexpr FieldType value = FieldType::FT_INT_32; };
    template <> struct type_to_fieldtype<int64_t> { static constexpr FieldType value = FieldType::FT_INT_64; };
    template <> struct type_to_fieldtype<double> { static constexpr FieldType value = FieldType::FT_DOUBLE; };
    template <> struct type_to_fieldtype<bsoncxx::oid> { static constexpr FieldType value = FieldType::FT_OBJECT_ID; };
    template <> struct type_to_fieldtype<std::string> { static constexpr FieldType value = FieldType::FT_STRING; };
    template <> struct type_to_fieldtype<const char *> { static constexpr FieldType value = FieldType::FT_STRING; };
    template <> struct type_to_fieldtype<char *> { static constexpr FieldType value = FieldType::FT_STRING; };
    template <> struct type_to_fieldtype<bsoncxx::types::b_timestamp> { static constexpr FieldType value = FieldType::FT_TIMESTAMP; };
    template <> struct type_to_fieldtype<bsoncxx::types::b_date> { static constexpr FieldType value = FieldType::FT_DATE; };
    template <> struct type_to_fieldtype<std::chrono::system_clock::time_point> { static constexpr FieldType value = FieldType::FT_DATE; };
    template <> struct type_to_fieldtype<std::vector<FieldValue>> { static constexpr FieldType value = FieldType::FT_ARRAY; };
    template <> struct type_to_fieldtype<std::unordered_map<std::string, FieldValue>> { static constexpr FieldType value = FieldType::FT_OBJECT; };
    template <typename T> struct type_to_fieldtype<std::map<std::string, T>> { static constexpr FieldType value = FieldType::FT_OBJECT; };
    template <typename T1, typename T2> struct type_to_fieldtype<std::pair<T1, T2>> { static constexpr FieldType value = FieldType::FT_ARRAY; };
    template <> struct type_to_fieldtype<std::vector<uint8_t>> { static constexpr FieldType value = FieldType::FT_BINARY; };

    using FieldVariant = std::variant<
        std::vector<FieldValue>,                    // FT_ARRAY
        std::vector<uint8_t>,                       // FT_BINARY
        bool,                                       // FT_BOOLEAN
        int32_t,                                    // FT_INT_32
        int64_t,                                    // FT_INT_64
        double,                                     // FT_DOUBLE
        std::nullptr_t,                             // FT_NULL
        bsoncxx::oid,                               // FT_OBJECT_ID
        std::string,                                // FT_STRING
        bsoncxx::types::b_date,                     // FT_DATE
        bsoncxx::types::b_timestamp,                // FT_TIMESTAMP
        std::unordered_map<std::string, FieldValue> // FT_OBJECT
    >;

    template <typename> struct is_std_vector : std::false_type {};
    template <typename T, typename A> struct is_std_vector<std::vector<T, A>> : std::true_type {};

    template <typename> struct is_std_map : std::false_type {};
    template <typename K, typename V, typename C, typename A> struct is_std_map<std::map<K, V, C, A>> : std::true_type {};

    template <typename> struct is_std_pair : std::false_type {};
    template <typename T1, typename T2> struct is_std_pair<std::pair<T1, T2>> : std::true_type {};

    /// @brief Represents a BSON field value using std::variant.
    struct FieldValue
    {
        FieldValue() = default;
        ~FieldValue() = default;
        FieldValue(const FieldType &_type, const FieldVariant &_val) : type(_type), value(_val) {}

        template <typename T, typename = std::enable_if_t<!std::is_same_v<std::decay_t<T>, FieldValue>>>
        FieldValue(const T &val)
        {
            using DecayedT = std::decay_t<T>;
            type = type_to_fieldtype<DecayedT>::value;

            if constexpr (std::is_enum_v<DecayedT>)
            {
                value = static_cast<int32_t>(val);
            }
            else if constexpr (has_to_fields<DecayedT>::value)
            {
                value = val.to_fields();
            }
            else
            {
                value = val;
            }
        }

        FieldValue(const std::chrono::system_clock::time_point &tp)
            : type(FieldType::FT_DATE), value(bsoncxx::types::b_date{tp}) {}

        FieldValue(const std::vector<uint8_t> &vec) : type(FieldType::FT_BINARY), value(vec) {}

        template <typename T>
        FieldValue(const std::vector<T> &vec) : type(FieldType::FT_ARRAY)
        {
            std::vector<FieldValue> fv_vector;
            fv_vector.reserve(vec.size());
            for (const auto &item : vec)
            {
                if constexpr (has_to_fields<T>::value)
                {
                    fv_vector.emplace_back(FieldType::FT_OBJECT, item.to_fields());
                }
                else
                {
                    fv_vector.emplace_back(item);
                }
            }
            value = std::move(fv_vector);
        }

        template <typename T>
        FieldValue(const std::map<std::string, T> &map_in) : type(FieldType::FT_OBJECT)
        {
            std::unordered_map<std::string, FieldValue> fv_map;
            for (const auto &[key, item] : map_in)
            {
                if constexpr (has_to_fields<T>::value)
                {
                    fv_map.emplace(key, FieldValue(FieldType::FT_OBJECT, item.to_fields()));
                }
                else
                {
                    fv_map.emplace(key, FieldValue(item));
                }
            }
            value = std::move(fv_map);
        }

        template <typename T1, typename T2>
        FieldValue(const std::pair<T1, T2> &pair_in) : type(FieldType::FT_ARRAY)
        {
            std::vector<FieldValue> fv_vector;
            fv_vector.reserve(2);
            fv_vector.emplace_back(pair_in.first);
            fv_vector.emplace_back(pair_in.second);
            value = std::move(fv_vector);
        }

        template <typename T> T as() const
        {
            if constexpr (std::is_same_v<T, FieldValue>)
            {
                return *this;
            }
            else if constexpr (std::is_same_v<T, std::vector<uint8_t>>)
            {
                if (const auto *p = std::get_if<std::vector<uint8_t>>(&value)) return *p;
                return T{};
            }
            else if constexpr (is_std_vector<T>::value)
            {
                using U = typename T::value_type;
                if (const auto *vec = std::get_if<std::vector<FieldValue>>(&value))
                {
                    T result_vector;
                    result_vector.reserve(vec->size());
                    for (const auto &fv_item : *vec)
                    {
                        result_vector.push_back(fv_item.as<U>());
                    }
                    return result_vector;
                }
                return T{};
            }
            else if constexpr (is_std_map<T>::value)
            {
                using V = typename T::mapped_type;
                if (const auto *map = std::get_if<std::unordered_map<std::string, FieldValue>>(&value))
                {
                    T result_map;
                    for (const auto &[k, v] : *map)
                    {
                        result_map[k] = v.as<V>();
                    }
                    return result_map;
                }
                return T{};
            }
            else if constexpr (is_std_pair<T>::value)
            {
                using T1 = typename T::first_type;
                using T2 = typename T::second_type;
                if (const auto *vec = std::get_if<std::vector<FieldValue>>(&value))
                {
                    T result_pair;
                    if (vec->size() >= 1) result_pair.first = (*vec)[0].as<T1>();
                    if (vec->size() >= 2) result_pair.second = (*vec)[1].as<T2>();
                    return result_pair;
                }
                return T{};
            }
            else if constexpr (has_from_fields<T>::value)
            {
                if (const auto *map = std::get_if<std::unordered_map<std::string, FieldValue>>(&value))
                {
                    T doc;
                    doc.from_fields(*map);
                    return doc;
                }
                return T{};
            }
            else if constexpr (std::is_enum_v<T>)
            {
                if (const auto *v = std::get_if<int32_t>(&value))
                {
                    return static_cast<T>(*v);
                }
                return T{};
            }
            else if constexpr (std::is_same_v<T, std::chrono::system_clock::time_point>)
            {
                if (const auto *v = std::get_if<bsoncxx::types::b_date>(&value))
                {
                    return *v;
                }
                return T{};
            }
            else
            {
                if (const auto *p = std::get_if<T>(&value))
                    return *p;
                return T{};
            }
        }

        FieldType type = FieldType::FT_UNDEFINED;
        FieldVariant value;
    };

    inline bool operator==(const FieldValue &lhs, const FieldValue &rhs)
    {
        if (lhs.type != rhs.type)
            return false;
        return lhs.value == rhs.value;
    }

    // Forward declarations for recursive BSON visitor functions
    static void AppendToDocument(bsoncxx::builder::basic::document &doc, const std::string &key, const FieldValue &fv);
    static void AppendToArray(bsoncxx::builder::basic::array &arr, const FieldValue &fv);

    // C++17 std::visit Visitor for BSON document appending (Zero memory copies)
    struct BsonDocumentVisitor
    {
        bsoncxx::builder::basic::document &doc;
        const std::string &key;

        void operator()(bool v) const { doc.append(bsoncxx::builder::basic::kvp(key, v)); }
        void operator()(int32_t v) const { doc.append(bsoncxx::builder::basic::kvp(key, v)); }
        void operator()(int64_t v) const { doc.append(bsoncxx::builder::basic::kvp(key, v)); }
        void operator()(double v) const { doc.append(bsoncxx::builder::basic::kvp(key, v)); }
        void operator()(std::nullptr_t) const { doc.append(bsoncxx::builder::basic::kvp(key, bsoncxx::types::b_null{})); }
        void operator()(const std::string &v) const { doc.append(bsoncxx::builder::basic::kvp(key, v)); }
        void operator()(const bsoncxx::oid &v) const { doc.append(bsoncxx::builder::basic::kvp(key, v)); }
        void operator()(const bsoncxx::types::b_date &v) const { doc.append(bsoncxx::builder::basic::kvp(key, v)); }
        void operator()(const bsoncxx::types::b_timestamp &v) const { doc.append(bsoncxx::builder::basic::kvp(key, v)); }
        void operator()(const std::vector<uint8_t> &v) const
        {
            doc.append(bsoncxx::builder::basic::kvp(key, bsoncxx::types::b_binary{bsoncxx::binary_sub_type::k_binary, static_cast<uint32_t>(v.size()), v.data()}));
        }
        void operator()(const std::unordered_map<std::string, FieldValue> &map) const
        {
            bsoncxx::builder::basic::document sub_doc{};
            for (const auto &[sub_key, sub_val] : map)
            {
                AppendToDocument(sub_doc, sub_key, sub_val);
            }
            doc.append(bsoncxx::builder::basic::kvp(key, sub_doc.view()));
        }
        void operator()(const std::vector<FieldValue> &vec) const
        {
            bsoncxx::builder::basic::array sub_arr{};
            for (const auto &item : vec)
            {
                AppendToArray(sub_arr, item);
            }
            doc.append(bsoncxx::builder::basic::kvp(key, sub_arr.view()));
        }
    };

    // C++17 std::visit Visitor for BSON array appending (Zero memory copies)
    struct BsonArrayVisitor
    {
        bsoncxx::builder::basic::array &arr;

        void operator()(bool v) const { arr.append(v); }
        void operator()(int32_t v) const { arr.append(v); }
        void operator()(int64_t v) const { arr.append(v); }
        void operator()(double v) const { arr.append(v); }
        void operator()(std::nullptr_t) const { arr.append(bsoncxx::types::b_null{}); }
        void operator()(const std::string &v) const { arr.append(v); }
        void operator()(const bsoncxx::oid &v) const { arr.append(v); }
        void operator()(const bsoncxx::types::b_date &v) const { arr.append(v); }
        void operator()(const bsoncxx::types::b_timestamp &v) const { arr.append(v); }
        void operator()(const std::vector<uint8_t> &v) const
        {
            arr.append(bsoncxx::types::b_binary{bsoncxx::binary_sub_type::k_binary, static_cast<uint32_t>(v.size()), v.data()});
        }
        void operator()(const std::unordered_map<std::string, FieldValue> &map) const
        {
            bsoncxx::builder::basic::document sub_doc{};
            for (const auto &[sub_key, sub_val] : map)
            {
                AppendToDocument(sub_doc, sub_key, sub_val);
            }
            arr.append(sub_doc.view());
        }
        void operator()(const std::vector<FieldValue> &vec) const
        {
            bsoncxx::builder::basic::array sub_arr{};
            for (const auto &item : vec)
            {
                AppendToArray(sub_arr, item);
            }
            arr.append(sub_arr.view());
        }
    };

    static void AppendToDocument(bsoncxx::builder::basic::document &doc, const std::string &key, const FieldValue &fv)
    {
        std::visit(BsonDocumentVisitor{doc, key}, fv.value);
    }

    static void AppendToArray(bsoncxx::builder::basic::array &arr, const FieldValue &fv)
    {
        std::visit(BsonArrayVisitor{arr}, fv.value);
    }

    template <typename BsonElement> static FieldValue fromBsonElement(const BsonElement &element)
    {
        FieldValue fv;
        switch (element.type())
        {
        case bsoncxx::type::k_bool:
            fv.type = FieldType::FT_BOOLEAN;
            fv.value = element.get_bool().value;
            break;
        case bsoncxx::type::k_int32:
            fv.type = FieldType::FT_INT_32;
            fv.value = element.get_int32().value;
            break;
        case bsoncxx::type::k_int64:
            fv.type = FieldType::FT_INT_64;
            fv.value = element.get_int64().value;
            break;
        case bsoncxx::type::k_double:
            fv.type = FieldType::FT_DOUBLE;
            fv.value = element.get_double().value;
            break;
        case bsoncxx::type::k_string:
            fv.type = FieldType::FT_STRING;
            fv.value = static_cast<std::string>(element.get_string().value);
            break;
        case bsoncxx::type::k_oid:
            fv.type = FieldType::FT_OBJECT_ID;
            fv.value = element.get_oid().value;
            break;
        case bsoncxx::type::k_date:
            fv.type = FieldType::FT_DATE;
            fv.value = element.get_date();
            break;
        case bsoncxx::type::k_timestamp:
            fv.type = FieldType::FT_TIMESTAMP;
            fv.value = element.get_timestamp();
            break;
        case bsoncxx::type::k_binary:
        {
            fv.type = FieldType::FT_BINARY;
            auto bin = element.get_binary();
            const uint8_t *ptr = bin.bytes;
            fv.value = std::vector<uint8_t>(ptr, ptr + bin.size);
            break;
        }
        case bsoncxx::type::k_document:
        {
            fv.type = FieldType::FT_OBJECT;
            std::unordered_map<std::string, FieldValue> map;
            for (auto inner_element : element.get_document().value)
            {
                map[static_cast<std::string>(inner_element.key())] = fromBsonElement(inner_element);
            }
            fv.value = std::move(map);
            break;
        }
        case bsoncxx::type::k_array:
        {
            fv.type = FieldType::FT_ARRAY;
            std::vector<FieldValue> vec;
            for (auto inner_element : element.get_array().value)
            {
                vec.push_back(fromBsonElement(inner_element));
            }
            fv.value = std::move(vec);
            break;
        }
        default:
            fv.type = FieldType::FT_NULL;
            fv.value = nullptr;
            break;
        }
        return fv;
    }

} // namespace QDB