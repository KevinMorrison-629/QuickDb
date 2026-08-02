#pragma once

#include "quickdb/components/aggregation.h"
#include "quickdb/components/document.h"
#include "quickdb/components/exception.h"
#include "quickdb/components/field.h"
#include "quickdb/components/options.h"
#include "quickdb/components/query.h"
#include "quickdb/components/session.h"
#include "quickdb/components/update.h"

// Standard library includes
#include <functional>
#include <iostream>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

// MongoDB C++ driver includes
#include <bsoncxx/builder/basic/document.hpp>
#include <mongocxx/client.hpp>
#include <mongocxx/collection.hpp>
#include <mongocxx/cursor.hpp>
#include <mongocxx/index_view.hpp>
#include <mongocxx/options/find.hpp>
#include <mongocxx/options/find_one_and_delete.hpp>
#include <mongocxx/options/find_one_and_replace.hpp>
#include <mongocxx/options/find_one_and_update.hpp>
#include <mongocxx/options/index.hpp>
#include <mongocxx/pool.hpp>
#include <mongocxx/result/delete.hpp>
#include <mongocxx/result/insert_many.hpp>
#include <mongocxx/result/insert_one.hpp>
#include <mongocxx/result/update.hpp>

namespace QDB
{
    /// @brief A template class providing a type-safe wrapper around a MongoDB collection.
    /// Supports both standalone operations and transactional session operations.
    /// @tparam T A class that inherits from QDB::Document or QDB::Model<T>.
    template <typename T> class Collection
    {
        static_assert(std::is_base_of_v<Document, T>, "Template argument T must be a subclass of QDB::Document or QDB::Model<T>");

    public:
        /// @brief Primary constructor specifying pool/session, db_name, and collection_name.
        Collection(mongocxx::pool *pool, std::string db_name, std::string collection_name, Session *session = nullptr)
            : _pool(pool), _db_name(std::move(db_name)), _collection_name(std::move(collection_name)), _session(session)
        {
        }

        /// @brief Constructor bound to a Session (backward compatibility).
        Collection(Session &session, mongocxx::collection collection_handle)
            : _pool(nullptr), _db_name(collection_handle.name().to_string()), _collection_name(collection_handle.name().to_string()), _session(&session), _legacy_collection(std::move(collection_handle))
        {
        }

        /// @brief Creates a single document in the collection.
        int64_t create_one(T &doc)
        {
            try
            {
                auto bson_doc = to_bson_doc(doc.to_fields());
                return execute_op([&](mongocxx::collection &coll, mongocxx::client_session *sess) -> int64_t {
                    auto result = sess ? coll.insert_one(*sess, bson_doc.view()) : coll.insert_one(bson_doc.view());
                    if (result)
                    {
                        doc._id = result->inserted_id().get_oid().value;
                        return 1;
                    }
                    return 0;
                });
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("Failed to create document: " + std::string(e.what()));
            }
        }

        /// @brief Creates multiple documents in the collection.
        int64_t create_many(std::vector<T> &docs)
        {
            if (docs.empty()) return 0;

            try
            {
                std::vector<bsoncxx::document::value> bson_docs;
                bson_docs.reserve(docs.size());
                for (const auto &doc : docs)
                {
                    bson_docs.push_back(to_bson_doc(doc.to_fields()));
                }

                return execute_op([&](mongocxx::collection &coll, mongocxx::client_session *sess) -> int64_t {
                    auto result = sess ? coll.insert_many(*sess, bson_docs) : coll.insert_many(bson_docs);
                    if (result)
                    {
                        const auto &inserted_ids = result->inserted_ids();
                        for (size_t i = 0; i < docs.size(); ++i)
                        {
                            if (auto it = inserted_ids.find(static_cast<int32_t>(i)); it != inserted_ids.end())
                            {
                                docs[i]._id = it->second.get_oid().value;
                            }
                        }
                        return result->result().inserted_count();
                    }
                    return 0;
                });
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("Failed to create many documents: " + std::string(e.what()));
            }
        }

        /// @brief Finds a single document matching the query.
        std::optional<T> find_one(const Query &query, const FindOptions &options = FindOptions{})
        {
            try
            {
                auto filter = to_bson_doc(query.get_fields());
                return execute_op([&](mongocxx::collection &coll, mongocxx::client_session *sess) -> std::optional<T> {
                    auto result = sess ? coll.find_one(*sess, filter.view(), options.to_mongocxx())
                                       : coll.find_one(filter.view(), options.to_mongocxx());
                    if (result)
                    {
                        return from_bson_doc(result->view());
                    }
                    return std::nullopt;
                });
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("Failed to find one document: " + std::string(e.what()));
            }
        }

        /// @brief Finds all documents matching the query.
        std::vector<T> find_many(const Query &query, const FindOptions &options = FindOptions{})
        {
            std::vector<T> results;
            try
            {
                auto filter = to_bson_doc(query.get_fields());
                execute_op([&](mongocxx::collection &coll, mongocxx::client_session *sess) {
                    mongocxx::cursor cursor = sess ? coll.find(*sess, filter.view(), options.to_mongocxx())
                                                   : coll.find(filter.view(), options.to_mongocxx());
                    for (const auto &view : cursor)
                    {
                        results.push_back(from_bson_doc(view));
                    }
                });
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("Failed to find many documents: " + std::string(e.what()));
            }
            return results;
        }

        /// @brief Updates a single document matching the filter.
        int64_t update_one(const Query &filter_query, const Update &update_doc, const UpdateOptions &options = UpdateOptions{})
        {
            try
            {
                auto filter = to_bson_doc(filter_query.get_fields());
                auto update = to_bson_doc(update_doc.get_fields());
                auto mongocxx_opts = options.to_mongocxx();

                return execute_op([&](mongocxx::collection &coll, mongocxx::client_session *sess) -> int64_t {
                    auto result = sess ? coll.update_one(*sess, filter.view(), update.view(), mongocxx_opts)
                                       : coll.update_one(filter.view(), update.view(), mongocxx_opts);
                    if (result)
                    {
                        return result->modified_count();
                    }
                    return 0;
                });
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("Failed to update one document: " + std::string(e.what()));
            }
        }

        /// @brief Updates all documents matching the filter.
        int64_t update_many(const Query &filter_query, const Update &update_doc, const UpdateOptions &options = UpdateOptions{})
        {
            try
            {
                auto filter = to_bson_doc(filter_query.get_fields());
                auto update = to_bson_doc(update_doc.get_fields());
                auto mongocxx_opts = options.to_mongocxx();

                return execute_op([&](mongocxx::collection &coll, mongocxx::client_session *sess) -> int64_t {
                    auto result = sess ? coll.update_many(*sess, filter.view(), update.view(), mongocxx_opts)
                                       : coll.update_many(filter.view(), update.view(), mongocxx_opts);
                    if (result)
                    {
                        return result->modified_count();
                    }
                    return 0;
                });
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("Failed to update many documents: " + std::string(e.what()));
            }
        }

        /// @brief Deletes a single document matching the filter.
        int64_t delete_one(const Query &query)
        {
            try
            {
                auto filter = to_bson_doc(query.get_fields());
                return execute_op([&](mongocxx::collection &coll, mongocxx::client_session *sess) -> int64_t {
                    auto result = sess ? coll.delete_one(*sess, filter.view()) : coll.delete_one(filter.view());
                    if (result)
                    {
                        return result->deleted_count();
                    }
                    return 0;
                });
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("Failed to delete one document: " + std::string(e.what()));
            }
        }

        /// @brief Deletes all documents matching the filter.
        int64_t delete_many(const Query &query)
        {
            try
            {
                auto filter = to_bson_doc(query.get_fields());
                return execute_op([&](mongocxx::collection &coll, mongocxx::client_session *sess) -> int64_t {
                    auto result = sess ? coll.delete_many(*sess, filter.view()) : coll.delete_many(filter.view());
                    if (result)
                    {
                        return result->deleted_count();
                    }
                    return 0;
                });
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("Failed to delete many documents: " + std::string(e.what()));
            }
        }

        /// @brief Counts documents matching the query filter.
        int64_t count_documents(const Query &query = Query{})
        {
            try
            {
                auto filter = to_bson_doc(query.get_fields());
                return execute_op([&](mongocxx::collection &coll, mongocxx::client_session *sess) -> int64_t {
                    if (sess)
                        return coll.count_documents(*sess, filter.view());
                    else
                        return coll.count_documents(filter.view());
                });
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("Failed to count documents: " + std::string(e.what()));
            }
        }

        /// @brief Executes an aggregation pipeline.
        template <typename ResultType = T>
        std::vector<ResultType> aggregate(const Aggregation &aggregation)
        {
            static_assert(std::is_base_of_v<Document, ResultType>, "ResultType must be a subclass of QDB::Document or QDB::Model<ResultType>");

            std::vector<ResultType> results;
            try
            {
                execute_op([&](mongocxx::collection &coll, mongocxx::client_session *sess) {
                    mongocxx::cursor cursor = sess ? coll.aggregate(*sess, aggregation.to_mongocxx())
                                                   : coll.aggregate(aggregation.to_mongocxx());
                    for (const auto &view : cursor)
                    {
                        ResultType doc;
                        std::unordered_map<std::string, FieldValue> fields;
                        for (const auto &element : view)
                        {
                            std::string key = static_cast<std::string>(element.key());
                            if (key == "_id" && element.type() == bsoncxx::type::k_oid)
                            {
                                doc._id = element.get_oid().value;
                            }
                            else
                            {
                                fields[key] = fromBsonElement(element);
                            }
                        }
                        doc.from_fields(fields);
                        results.push_back(doc);
                    }
                });
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("Failed to execute aggregation: " + std::string(e.what()));
            }
            return results;
        }

        /// @brief Finds a single document and updates it atomically.
        std::optional<T> find_one_and_update(const Query &query, const Update &update,
                                             const FindAndModifyOptions &options = FindAndModifyOptions{})
        {
            try
            {
                auto filter = to_bson_doc(query.get_fields());
                auto update_doc = to_bson_doc(update.get_fields());

                mongocxx::options::find_one_and_update mongocxx_opts{};
                if (!options._sort_builder.view().empty()) mongocxx_opts.sort(options._sort_builder.view());
                if (!options._projection_builder.view().empty()) mongocxx_opts.projection(options._projection_builder.view());
                if (options._upsert.has_value()) mongocxx_opts.upsert(options._upsert.value());
                if (options._return_document.has_value())
                {
                    auto rd = (options._return_document.value() == ReturnDocument::kAfter)
                                  ? mongocxx::options::return_document::k_after
                                  : mongocxx::options::return_document::k_before;
                    mongocxx_opts.return_document(rd);
                }

                return execute_op([&](mongocxx::collection &coll, mongocxx::client_session *sess) -> std::optional<T> {
                    auto result = sess ? coll.find_one_and_update(*sess, filter.view(), update_doc.view(), mongocxx_opts)
                                       : coll.find_one_and_update(filter.view(), update_doc.view(), mongocxx_opts);

                    if (result) return from_bson_doc(result->view());
                    return std::nullopt;
                });
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("find_one_and_update failed: " + std::string(e.what()));
            }
        }

        /// @brief Finds a single document and replaces it atomically.
        std::optional<T> find_one_and_replace(const Query &query, const T &replacement,
                                              const FindAndModifyOptions &options = FindAndModifyOptions{})
        {
            try
            {
                auto filter = to_bson_doc(query.get_fields());
                auto replacement_doc = to_bson_doc(replacement.to_fields());

                mongocxx::options::find_one_and_replace mongocxx_opts{};
                if (!options._sort_builder.view().empty()) mongocxx_opts.sort(options._sort_builder.view());
                if (!options._projection_builder.view().empty()) mongocxx_opts.projection(options._projection_builder.view());
                if (options._upsert.has_value()) mongocxx_opts.upsert(options._upsert.value());
                if (options._return_document.has_value())
                {
                    auto rd = (options._return_document.value() == ReturnDocument::kAfter)
                                  ? mongocxx::options::return_document::k_after
                                  : mongocxx::options::return_document::k_before;
                    mongocxx_opts.return_document(rd);
                }

                return execute_op([&](mongocxx::collection &coll, mongocxx::client_session *sess) -> std::optional<T> {
                    auto result = sess ? coll.find_one_and_replace(*sess, filter.view(), replacement_doc.view(), mongocxx_opts)
                                       : coll.find_one_and_replace(filter.view(), replacement_doc.view(), mongocxx_opts);

                    if (result) return from_bson_doc(result->view());
                    return std::nullopt;
                });
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("find_one_and_replace failed: " + std::string(e.what()));
            }
        }

        /// @brief Finds a single document and deletes it atomically.
        std::optional<T> find_one_and_delete(const Query &query, const FindAndModifyOptions &options = FindAndModifyOptions{})
        {
            try
            {
                auto filter = to_bson_doc(query.get_fields());

                mongocxx::options::find_one_and_delete mongocxx_opts{};
                if (!options._sort_builder.view().empty()) mongocxx_opts.sort(options._sort_builder.view());
                if (!options._projection_builder.view().empty()) mongocxx_opts.projection(options._projection_builder.view());

                return execute_op([&](mongocxx::collection &coll, mongocxx::client_session *sess) -> std::optional<T> {
                    auto result = sess ? coll.find_one_and_delete(*sess, filter.view(), mongocxx_opts)
                                       : coll.find_one_and_delete(filter.view(), mongocxx_opts);

                    if (result) return from_bson_doc(result->view());
                    return std::nullopt;
                });
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("find_one_and_delete failed: " + std::string(e.what()));
            }
        }

        // --- Index Management ---

        std::string create_index(const std::string &field, bool ascending = true, bool unique = false)
        {
            try
            {
                bsoncxx::builder::basic::document keys;
                keys.append(bsoncxx::builder::basic::kvp(field, ascending ? 1 : -1));

                mongocxx::options::index index_opts{};
                if (unique) index_opts.unique(true);

                return execute_op([&](mongocxx::collection &coll, mongocxx::client_session *sess) -> std::string {
                    auto result = sess ? coll.indexes().create_one(*sess, keys.view(), index_opts)
                                       : coll.indexes().create_one(keys.view(), index_opts);

                    if (result) return *result;
                    return field + (ascending ? "_1" : "_-1");
                });
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("Failed to create index: " + std::string(e.what()));
            }
        }

        std::string create_compound_index(const std::vector<std::pair<std::string, bool>> &fields)
        {
            if (fields.empty()) throw QDB::Exception("Cannot create a compound index with no fields.");
            try
            {
                bsoncxx::builder::basic::document keys;
                for (const auto &field_pair : fields)
                {
                    keys.append(bsoncxx::builder::basic::kvp(field_pair.first, field_pair.second ? 1 : -1));
                }

                return execute_op([&](mongocxx::collection &coll, mongocxx::client_session *sess) -> std::string {
                    auto result = sess ? coll.indexes().create_one(*sess, keys.view())
                                       : coll.indexes().create_one(keys.view());

                    if (result) return *result;
                    std::string generated_name;
                    for (const auto &field_pair : fields)
                    {
                        generated_name += field_pair.first + (field_pair.second ? "_1_" : "_-1_");
                    }
                    if (!generated_name.empty()) generated_name.pop_back();
                    return generated_name;
                });
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("Failed to create compound index: " + std::string(e.what()));
            }
        }

        std::string create_text_index(const std::vector<std::string> &fields)
        {
            if (fields.empty()) throw QDB::Exception("Cannot create a text index with no fields.");
            try
            {
                bsoncxx::builder::basic::document keys;
                for (const auto &field : fields)
                {
                    keys.append(bsoncxx::builder::basic::kvp(field, "text"));
                }

                return execute_op([&](mongocxx::collection &coll, mongocxx::client_session *sess) -> std::string {
                    auto result = sess ? coll.indexes().create_one(*sess, keys.view())
                                       : coll.indexes().create_one(keys.view());

                    if (result) return *result;
                    return "text_index";
                });
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("Failed to create text index: " + std::string(e.what()));
            }
        }

        void drop_index(const std::string &index_name)
        {
            try
            {
                execute_op([&](mongocxx::collection &coll, mongocxx::client_session *sess) {
                    if (sess)
                        coll.indexes().drop_one(*sess, index_name);
                    else
                        coll.indexes().drop_one(index_name);
                });
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("Failed to drop index '" + index_name + "': " + std::string(e.what()));
            }
        }

        std::vector<std::string> list_indexes()
        {
            std::vector<std::string> index_names;
            try
            {
                execute_op([&](mongocxx::collection &coll, mongocxx::client_session *sess) {
                    auto cursor = sess ? coll.indexes().list(*sess) : coll.indexes().list();
                    for (const auto &doc : cursor)
                    {
                        if (auto ele = doc["name"]; ele && ele.type() == bsoncxx::type::k_string)
                        {
                            index_names.emplace_back(ele.get_string().value);
                        }
                    }
                });
                return index_names;
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("Failed to list indexes: " + std::string(e.what()));
            }
        }

    private:
        template <typename Func>
        decltype(auto) execute_op(Func &&func)
        {
            if (_session)
            {
                if (!_session->is_valid())
                {
                    throw QDB::Exception("Collection session is invalid or has been moved/destroyed.");
                }
                auto coll = _session->get_client()[_db_name][_collection_name];
                return func(coll, &_session->get_driver_session());
            }
            else if (_pool)
            {
                auto client_entry = _pool->acquire();
                auto coll = (*client_entry)[_db_name][_collection_name];
                return func(coll, static_cast<mongocxx::client_session *>(nullptr));
            }
            else if (_legacy_collection)
            {
                return func(*_legacy_collection, static_cast<mongocxx::client_session *>(nullptr));
            }
            else
            {
                throw QDB::Exception("Invalid collection configuration: missing pool or session.");
            }
        }

        bsoncxx::document::value to_bson_doc(const std::unordered_map<std::string, FieldValue> &fields) const
        {
            bsoncxx::builder::basic::document builder;
            for (const auto &[key, value] : fields)
            {
                AppendToDocument(builder, key, value);
            }
            return builder.extract();
        }

        T from_bson_doc(const bsoncxx::document::view &view) const
        {
            T doc;
            std::unordered_map<std::string, FieldValue> fields;
            for (const auto &element : view)
            {
                if (element.key() == "_id")
                {
                    doc._id = element.get_oid().value;
                }
                else
                {
                    fields[static_cast<std::string>(element.key())] = fromBsonElement(element);
                }
            }
            doc.from_fields(fields);
            return doc;
        }

    private:
        mongocxx::pool *_pool = nullptr;
        std::string _db_name;
        std::string _collection_name;
        Session *_session = nullptr;
        std::optional<mongocxx::collection> _legacy_collection;
    };

    template <typename T>
    inline Collection<T> Session::get_collection(const std::string &db_name, const std::string &collection_name)
    {
        return Collection<T>(nullptr, db_name, collection_name, this);
    }

} // namespace QDB