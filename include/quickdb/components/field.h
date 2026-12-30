#pragma once

#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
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
    // Forward-declare Document for use in FieldValue templates
    class Document;

    /// @brief Enumerates the possible BSON data types that a field can represent.
    enum class FieldType : uint8_t
    {
        FT_ARRAY,         ///< Array type.
        FT_BINARY,        ///< Binary data type.
        FT_BOOLEAN,       ///< Boolean type.
        FT_CODE,          ///< JavaScript code type.
        FT_DATE,          ///< Date type.
        FT_DECIMAL_128,   ///< Decimal128 type (high-precision number).
        FT_DOUBLE,        ///< Double-precision floating-point type.
        FT_INT_32,        ///< 32-bit integer type.
        FT_INT_64,        ///< 64-bit integer type.
        FT_MAXKEY,        ///< MaxKey type (internal MongoDB type).
        FT_MINKEY,        ///< MinKey type (internal MongoDB type).
        FT_NULL,          ///< Null type.
        FT_OBJECT,        ///< Embedded document/object type.
        FT_OBJECT_ID,     ///< ObjectId type (unique identifier).
        FT_BSON_REG_EXPR, ///< Regular expression type.
        FT_STRING,        ///< UTF-8 string type.
        FT_BSON_SYMBOL,   ///< Symbol type (deprecated in BSON).
        FT_TIMESTAMP,     ///< Timestamp type (internal MongoDB type).
        FT_UNDEFINED,     ///< Undefined type.
    };

    // Forward declaration for self-referential variant.
    struct FieldValue;

    // --- SFINAE DETECTORS ---
    // These helpers detect if a type has to_fields() or from_fields() methods.
    // This allows us to support nested models without needing the full definition of QDB::Document here.

    template <typename T, typename = void> struct has_to_fields : std::false_type
    {
    };

    template <typename T>
    struct has_to_fields<T, std::void_t<decltype(std::declval<const T>().to_fields())>> : std::true_type
    {
    };

    template <typename T, typename = void> struct has_from_fields : std::false_type
    {
    };

    template <typename T>
    struct has_from_fields<T, std::void_t<decltype(std::declval<T &>().from_fields(
                                  std::declval<std::unordered_map<std::string, FieldValue>>()))>> : std::true_type
    {
    };
    // ------------------------

    /// @brief Metafunction to map C++ types to FieldType enum values.
    /// @tparam T The C++ type to map.
    template <typename T, typename = void> struct type_to_fieldtype; // General template

    /// @brief SFINAE specialization for enum types. All enums map to FT_INT_32.
    template <typename T> struct type_to_fieldtype<T, std::enable_if_t<std::is_enum_v<T>>>
    {
        static constexpr FieldType value = FieldType::FT_INT_32;
    };

    /// @brief SFINAE specialization for objects with to_fields (Nested Models).
    template <typename T> struct type_to_fieldtype<T, std::enable_if_t<has_to_fields<T>::value>>
    {
        static constexpr FieldType value = FieldType::FT_OBJECT;
    };

    /// @brief Specialization of type_to_fieldtype for bool.
    template <> struct type_to_fieldtype<bool>
    {
        static constexpr FieldType value = FieldType::FT_BOOLEAN;
    };
    /// @brief Specialization of type_to_fieldtype for int32_t.
    template <> struct type_to_fieldtype<int32_t>
    {
        static constexpr FieldType value = FieldType::FT_INT_32;
    };
    /// @brief Specialization of type_to_fieldtype for int64_t.
    template <> struct type_to_fieldtype<int64_t>
    {
        static constexpr FieldType value = FieldType::FT_INT_64;
    };
    /// @brief Specialization of type_to_fieldtype for double.
    template <> struct type_to_fieldtype<double>
    {
        static constexpr FieldType value = FieldType::FT_DOUBLE;
    };
    /// @brief Specialization of type_to_fieldtype for float.
    template <> struct type_to_fieldtype<float>
    {
        static constexpr FieldType value = FieldType::FT_DOUBLE;
    };
    /// @brief Specialization of type_to_fieldtype for bsoncxx::oid.
    template <> struct type_to_fieldtype<bsoncxx::oid>
    {
        static constexpr FieldType value = FieldType::FT_OBJECT_ID;
    };
    /// @brief Specialization of type_to_fieldtype for std::string.
    template <> struct type_to_fieldtype<std::string>
    {
        static constexpr FieldType value = FieldType::FT_STRING;
    };
    /// @brief Specialization of type_to_fieldtype for const char*.
    template <> struct type_to_fieldtype<const char *>
    {
        static constexpr FieldType value = FieldType::FT_STRING;
    };
    /// @brief Specialization of type_to_fieldtype for char*.
    template <> struct type_to_fieldtype<char *>
    {
        static constexpr FieldType value = FieldType::FT_STRING;
    };
    /// @brief Specialization of type_to_fieldtype for bsoncxx::types::b_timestamp.
    template <> struct type_to_fieldtype<bsoncxx::types::b_timestamp>
    {
        static constexpr FieldType value = FieldType::FT_TIMESTAMP;
    };
    /// @brief Specialization of type_to_fieldtype for bsoncxx::types::b_date.
    template <> struct type_to_fieldtype<bsoncxx::types::b_date>
    {
        static constexpr FieldType value = FieldType::FT_DATE;
    };
    /// @brief Specialization of type_to_fieldtype for std::chrono::system_clock::time_point.
    template <> struct type_to_fieldtype<std::chrono::system_clock::time_point>
    {
        static constexpr FieldType value = FieldType::FT_DATE;
    };
    /// @brief Specialization of type_to_fieldtype for std::vector<FieldValue>.
    template <> struct type_to_fieldtype<std::vector<FieldValue>>
    {
        static constexpr FieldType value = FieldType::FT_ARRAY;
    };
    /// @brief Specialization of type_to_fieldtype for std::unordered_map<std::string, FieldValue>.
    template <> struct type_to_fieldtype<std::unordered_map<std::string, FieldValue>>
    {
        static constexpr FieldType value = FieldType::FT_OBJECT;
    };
    /// @brief Specialization of type_to_fieldtype for std::map<K, V>.
    template <typename K, typename V, typename C, typename A> struct type_to_fieldtype<std::map<K, V, C, A>>
    {
        static constexpr FieldType value = FieldType::FT_OBJECT;
    };
    /// @brief Specialization of type_to_fieldtype for std::set<T>.
    template <typename T, typename C, typename A> struct type_to_fieldtype<std::set<T, C, A>>
    {
        static constexpr FieldType value = FieldType::FT_ARRAY;
    };
    /// @brief Specialization of type_to_fieldtype for std::optional<T>.
    template <typename T> struct type_to_fieldtype<std::optional<T>>
    {
        static constexpr FieldType value = FieldType::FT_NULL;
    };
    /// @brief Specialization of type_to_fieldtype for std::pair<T1, T2>.
    template <typename T1, typename T2> struct type_to_fieldtype<std::pair<T1, T2>>
    {
        static constexpr FieldType value = FieldType::FT_ARRAY;
    };
    template <> struct type_to_fieldtype<std::vector<uint8_t>>
    {
        static constexpr FieldType value = FieldType::FT_BINARY;
    };

    /// @brief A std::variant type alias representing the possible C++ types a field can hold.
    /// This variant is used by FieldValue to store the actual data.
    /// It includes recursive types like std::vector<FieldValue> for arrays and
    /// std::unordered_map<std::string, FieldValue> for nested objects.
    using FieldVariant = std::variant<std::vector<FieldValue>,                    // For FT_ARRAY
                                      std::vector<uint8_t>,                       // For FT_BINARY
                                      bool,                                       // For FT_BOOLEAN
                                      int32_t,                                    // For FT_INT_32
                                      int64_t,                                    // For FT_INT_64
                                      double,                                     // For FT_DOUBLE
                                      std::nullptr_t,                             // For FT_NULL
                                      bsoncxx::oid,                               // For FT_OBJECT_ID
                                      std::string,                                // For FT_STRING, FT_CODE, etc.
                                      bsoncxx::types::b_date,                     // For FT_DATE
                                      bsoncxx::types::b_timestamp,                // For FT_TIMESTAMP
                                      std::unordered_map<std::string, FieldValue> // For FT_OBJECT
                                      >;

    /// @brief Type trait to check if a type is a std::vector.
    template <typename> struct is_std_vector : std::false_type
    {
    };
    /// @brief Specialization of is_std_vector for std::vector.
    template <typename T, typename A> struct is_std_vector<std::vector<T, A>> : std::true_type
    {
    };

    /// @brief Type trait to check if a type is a std::map.
    template <typename> struct is_std_map : std::false_type
    {
    };
    template <typename K, typename V, typename C, typename A> struct is_std_map<std::map<K, V, C, A>> : std::true_type
    {
    };

    /// @brief Type trait to check if a type is a std::pair.
    template <typename> struct is_std_pair : std::false_type
    {
    };
    template <typename T1, typename T2> struct is_std_pair<std::pair<T1, T2>> : std::true_type
    {
    };

    /// @brief Type trait to check if a type is a std::set.
    template <typename> struct is_std_set : std::false_type
    {
    };
    template <typename T, typename C, typename A> struct is_std_set<std::set<T, C, A>> : std::true_type
    {
    };

    /// @brief Type trait to check if a type is a std::optional.
    template <typename> struct is_std_optional : std::false_type
    {
    };
    template <typename T> struct is_std_optional<std::optional<T>> : std::true_type
    {
    };

    /// @brief Represents a BSON-like field, containing both its type and its value.
    /// This struct is used to build and parse BSON documents in a more type-safe manner
    /// before converting to/from the bsoncxx library's representations.
    struct FieldValue
    {
        /// @brief Default constructor. Initializes type to an undefined state and value to default.
        FieldValue() = default;
        /// @brief Default destructor.
        ~FieldValue() = default;
        /// @brief Constructs a FieldValue with a specific type and value.
        /// @param _type The FieldType of this field.
        /// @param _val The FieldVariant holding the actual data for this field.
        FieldValue(const FieldType &_type, const FieldVariant &_val) : type(_type), value(_val) {}

        /// @brief Template constructor for creating a FieldValue from a raw C++ type.
        /// @tparam T The type of the value.
        /// @param val The value to store.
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
                // This detects nested models (QDB::Model<T> or similar) via SFINAE
                // and serializes them into a map for storage.
                value = val.to_fields();
            }
            else
            {
                value = val;
            }
        }

        /// @brief Constructs a FieldValue from a std::chrono::system_clock::time_point, converting it to a b_date.
        /// @param tp The time point to store.
        FieldValue(const std::chrono::system_clock::time_point &tp)
            : type(FieldType::FT_DATE), value(bsoncxx::types::b_date{tp})
        {
        }

        FieldValue(float val) : type(FieldType::FT_DOUBLE), value(static_cast<double>(val)) {}

        FieldValue(const std::vector<uint8_t> &vec) : type(FieldType::FT_BINARY), value(vec) {}

        /// @brief Template constructor to automatically handle std::vector<T>.
        /// @tparam T The inner type of the vector.
        /// @param vec The vector of values.
        template <typename T> FieldValue(const std::vector<T> &vec) : type(FieldType::FT_ARRAY)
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
            value = fv_vector;
        }

        /// @brief Template constructor to automatically handle std::set<T>.
        template <typename T, typename C, typename A> FieldValue(const std::set<T, C, A> &s) : type(FieldType::FT_ARRAY)
        {
            std::vector<FieldValue> fv_vector;
            fv_vector.reserve(s.size());
            for (const auto &item : s)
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
            value = fv_vector;
        }

        /// @brief Template constructor to automatically handle std::optional<T>.
        template <typename T> FieldValue(const std::optional<T> &opt)
        {
            if (opt.has_value())
            {
                *this = FieldValue(*opt);
            }
            else
            {
                type = FieldType::FT_NULL;
                value = nullptr;
            }
        }

        template <typename K, typename V, typename C, typename A> FieldValue(const std::map<K, V, C, A> &map_in) : type(FieldType::FT_OBJECT)
        {
            std::unordered_map<std::string, FieldValue> fv_map;
            for (const auto &[key, item] : map_in)
            {
                std::string key_str;
                if constexpr (std::is_same_v<K, std::string>)
                {
                    key_str = key;
                }
                else
                {
                    key_str = std::to_string(key);
                }

                if constexpr (has_to_fields<V>::value)
                {
                    fv_map.emplace(key_str, FieldValue(FieldType::FT_OBJECT, item.to_fields()));
                }
                else
                {
                    fv_map.emplace(key_str, FieldValue(item));
                }
            }
            value = fv_map;
        }

        template <typename T1, typename T2> FieldValue(const std::pair<T1, T2> &pair_in) : type(FieldType::FT_ARRAY)
        {
            std::vector<FieldValue> fv_vector;
            fv_vector.reserve(2);
            fv_vector.push_back(FieldValue(pair_in.first));
            fv_vector.push_back(FieldValue(pair_in.second));
            value = fv_vector;
        }

        /// @brief Template method to get the value as a specific type T.
        /// @tparam T The desired type.
        /// @return The value cast to type T. Returns a default-constructed T on failure.
        template <typename T> T as() const
        {
            if constexpr (std::is_same_v<T, FieldValue>)
            {
                return *this;
            }
            else if constexpr (std::is_same_v<T, std::vector<uint8_t>>)
            {
                if (type != FieldType::FT_BINARY)
                    return T{};
                try
                {
                    return std::get<std::vector<uint8_t>>(value);
                }
                catch (...)
                {
                    return T{};
                }
            }
            else if constexpr (is_std_vector<T>::value)
            {
                using U = typename T::value_type;
                if (type != FieldType::FT_ARRAY)
                    return T{};
                const auto &fv_vector = std::get<std::vector<FieldValue>>(value);
                T result_vector;
                result_vector.reserve(fv_vector.size());
                for (const auto &fv_item : fv_vector)
                {
                    result_vector.push_back(fv_item.as<U>());
                }
                return result_vector;
            }
            else if constexpr (std::is_same_v<T, float>)
            {
                if (type == FieldType::FT_DOUBLE && std::holds_alternative<double>(value))
                    return static_cast<float>(std::get<double>(value));
                if (type == FieldType::FT_INT_32 && std::holds_alternative<int32_t>(value))
                    return static_cast<float>(std::get<int32_t>(value));
                return 0.0f;
            }
            else if constexpr (is_std_set<T>::value)
            {
                using U = typename T::value_type;
                if (type != FieldType::FT_ARRAY)
                    return T{};
                const auto &fv_vector = std::get<std::vector<FieldValue>>(value);
                T result_set;
                for (const auto &fv_item : fv_vector)
                {
                    result_set.insert(fv_item.as<U>());
                }
                return result_set;
            }
            else if constexpr (is_std_optional<T>::value)
            {
                if (type == FieldType::FT_NULL || type == FieldType::FT_UNDEFINED)
                    return std::nullopt;
                return as<typename T::value_type>();
            }
            else if constexpr (is_std_map<T>::value)
            {
                using K = typename T::key_type;
                using V = typename T::mapped_type;
                if (type != FieldType::FT_OBJECT)
                    return T{};
                const auto &fv_map = std::get<std::unordered_map<std::string, FieldValue>>(value);
                T result_map;
                for (const auto &[k, v] : fv_map)
                {
                    if constexpr (std::is_same_v<K, std::string>)
                    {
                        result_map[k] = v.as<V>();
                    }
                    else if constexpr (std::is_integral_v<K>)
                    {
                        try
                        {
                            result_map[static_cast<K>(std::stoll(k))] = v.as<V>();
                        }
                        catch (...)
                        {
                        }
                    }
                }
                return result_map;
            }
            else if constexpr (is_std_pair<T>::value)
            {
                using T1 = typename T::first_type;
                using T2 = typename T::second_type;
                if (type != FieldType::FT_ARRAY)
                    return T{};
                const auto &fv_vector = std::get<std::vector<FieldValue>>(value);
                T result_pair;
                if (fv_vector.size() >= 1) result_pair.first = fv_vector[0].as<T1>();
                if (fv_vector.size() >= 2) result_pair.second = fv_vector[1].as<T2>();
                return result_pair;
            }
            else if constexpr (has_from_fields<T>::value)
            {
                // Deserialize nested object
                if (type != FieldType::FT_OBJECT)
                    return T{};
                const auto &map = std::get<std::unordered_map<std::string, FieldValue>>(value);
                T doc;
                doc.from_fields(map);
                return doc;
            }
            else if constexpr (std::is_enum_v<T>)
            {
                if (type != FieldType::FT_INT_32)
                    return T{};
                try
                {
                    if (std::holds_alternative<int32_t>(value))
                    {
                        return static_cast<T>(std::get<int32_t>(value));
                    }
                }
                catch (...)
                {
                }
                return T{};
            }
            else if constexpr (std::is_same_v<T, std::chrono::system_clock::time_point>)
            {
                if (type != FieldType::FT_DATE)
                    return T{};
                try
                {
                    if (std::holds_alternative<bsoncxx::types::b_date>(value))
                    {
                        return std::get<bsoncxx::types::b_date>(value);
                    }
                }
                catch (...)
                {
                }
                return T{};
            }
            else
            {
                try
                {
                    if (std::holds_alternative<T>(value))
                        return std::get<T>(value);
                }
                catch (...)
                {
                }
                return T{};
            }
        }

        FieldType type = FieldType::FT_UNDEFINED; ///< The BSON type of the field.
        FieldVariant value;                       ///< The actual value of the field, stored in a variant.
    };

    /// @brief Equality operator for FieldValue.
    inline bool operator==(const FieldValue &lhs, const FieldValue &rhs)
    {
        if (lhs.type != rhs.type)
            return false;
        return lhs.value == rhs.value;
    }

    //---------------------------------------------------------------
    // Helper functions for converting FieldValue to BSON.
    //---------------------------------------------------------------
    // Forward declarations for recursive calls
    static void AppendToDocument(bsoncxx::builder::basic::document &doc, const std::string &key, const FieldValue &fv);
    static void AppendToArray(bsoncxx::builder::basic::array &arr, const FieldValue &fv);
    template <typename BsonElement> static FieldValue fromBsonElement(const BsonElement &element);

    /// @brief Appends a FieldValue to a BSON array builder.
    static void AppendToArray(bsoncxx::builder::basic::array &arr, const FieldValue &fv)
    {
        using namespace bsoncxx::builder::basic;
        switch (fv.type)
        {
        case FieldType::FT_BOOLEAN:
            arr.append(std::get<bool>(fv.value));
            break;
        case FieldType::FT_INT_32:
            arr.append(std::get<int32_t>(fv.value));
            break;
        case FieldType::FT_INT_64:
            arr.append(std::get<int64_t>(fv.value));
            break;
        case FieldType::FT_DOUBLE:
            arr.append(std::get<double>(fv.value));
            break;
        case FieldType::FT_NULL:
            arr.append(bsoncxx::types::b_null{});
            break;
        case FieldType::FT_STRING:
            arr.append(std::get<std::string>(fv.value));
            break;
        case FieldType::FT_OBJECT_ID:
            arr.append(std::get<bsoncxx::oid>(fv.value));
            break;
        case FieldType::FT_DATE:
            arr.append(std::get<bsoncxx::types::b_date>(fv.value));
            break;
        case FieldType::FT_TIMESTAMP:
            arr.append(std::get<bsoncxx::types::b_timestamp>(fv.value));
            break;
        case FieldType::FT_BINARY:
        {
            const auto &vec = std::get<std::vector<uint8_t>>(fv.value);
            arr.append(
                bsoncxx::types::b_binary{bsoncxx::binary_sub_type::k_binary, static_cast<uint32_t>(vec.size()), vec.data()});
            break;
        }

        case FieldType::FT_OBJECT:
        {
            document sub_doc{};
            auto map = std::get<std::unordered_map<std::string, FieldValue>>(fv.value);
            for (const auto &[sub_key, sub_value] : map)
            {
                AppendToDocument(sub_doc, sub_key, sub_value);
            }
            arr.append(sub_doc.view());
            break;
        }
        case FieldType::FT_ARRAY:
        {
            array sub_arr{};
            auto vec = std::get<std::vector<FieldValue>>(fv.value);
            for (const auto &item : vec)
            {
                AppendToArray(sub_arr, item);
            }
            arr.append(sub_arr.view());
            break;
        }
        default:
            arr.append(bsoncxx::types::b_null{});
            break;
        }
    }

    /// @brief Appends a key-FieldValue pair to a BSON document builder.
    static void AppendToDocument(bsoncxx::builder::basic::document &doc, const std::string &key, const FieldValue &fv)
    {
        using namespace bsoncxx::builder::basic;

        switch (fv.type)
        {
        case FieldType::FT_BOOLEAN:
        {
            doc.append(kvp(key, std::get<bool>(fv.value)));
            break;
        }
        case FieldType::FT_INT_32:
        {
            doc.append(kvp(key, std::get<int32_t>(fv.value)));
            break;
        }
        case FieldType::FT_INT_64:
        {
            doc.append(kvp(key, std::get<int64_t>(fv.value)));
            break;
        }
        case FieldType::FT_DOUBLE:
        {
            doc.append(kvp(key, std::get<double>(fv.value)));
            break;
        }
        case FieldType::FT_NULL:
        {
            doc.append(kvp(key, bsoncxx::types::b_null{}));
            break;
        }
        case FieldType::FT_STRING:
        {
            doc.append(kvp(key, std::get<std::string>(fv.value)));
            break;
        }
        case FieldType::FT_OBJECT_ID:
        {
            doc.append(kvp(key, std::get<bsoncxx::oid>(fv.value)));
            break;
        }
        case FieldType::FT_DATE:
        {
            doc.append(kvp(key, std::get<bsoncxx::types::b_date>(fv.value)));
            break;
        }
        case FieldType::FT_TIMESTAMP:
        {
            doc.append(kvp(key, std::get<bsoncxx::types::b_timestamp>(fv.value)));
            break;
        }
        case FieldType::FT_BINARY:
        {
            const auto &vec = std::get<std::vector<uint8_t>>(fv.value);
            doc.append(kvp(key, bsoncxx::types::b_binary{bsoncxx::binary_sub_type::k_binary,
                                                         static_cast<uint32_t>(vec.size()), vec.data()}));
            break;
        }

        case FieldType::FT_OBJECT:
        {
            document sub_doc{};
            auto map = std::get<std::unordered_map<std::string, FieldValue>>(fv.value);
            for (const auto &[sub_key, sub_value] : map)
            {
                AppendToDocument(sub_doc, sub_key, sub_value);
            }
            doc.append(kvp(key, sub_doc.view()));
            break;
        }
        case FieldType::FT_ARRAY:
        {
            array sub_arr{};
            auto vec = std::get<std::vector<FieldValue>>(fv.value);
            for (const auto &item : vec)
            {
                AppendToArray(sub_arr, item);
            }
            doc.append(kvp(key, sub_arr.view()));
            break;
        }
        default:
        {
            doc.append(kvp(key, bsoncxx::types::b_null{}));
            break;
        }
        }
    }

    /// @brief Converts any BSON element to a FieldValue.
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
            fv.value = map;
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
            fv.value = vec;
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