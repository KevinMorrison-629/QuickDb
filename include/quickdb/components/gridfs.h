#pragma once

#include "quickdb/components/exception.h"

#include <bsoncxx/builder/basic/document.hpp>
#include <bsoncxx/builder/basic/kvp.hpp>
#include <bsoncxx/document/view.hpp>
#include <bsoncxx/oid.hpp>
#include <bsoncxx/types.hpp>
#include <bsoncxx/types/bson_value/value.hpp>
#include <mongocxx/gridfs/bucket.hpp>
#include <mongocxx/options/find.hpp>
#include <mongocxx/options/gridfs/upload.hpp>
#include <mongocxx/pool.hpp>

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace QDB
{
    /// @brief Metadata describing a file stored in GridFS.
    struct GridFSFileMetadata
    {
        bsoncxx::oid id;
        std::string filename;
        std::int64_t length = 0;
        std::int64_t upload_date = 0; ///< Milliseconds since Unix epoch.
        std::string content_type;
    };

    /// @brief A class for interacting with a MongoDB GridFS bucket for large file storage.
    class GridFSBucket
    {
    public:
        /// @brief Constructs a GridFSBucket handler. This is typically created via Database::get_gridfs_bucket().
        /// @param client_entry A unique_ptr to the connection pool entry.
        /// @param bucket The underlying mongocxx bucket handle.
        GridFSBucket(std::unique_ptr<mongocxx::pool::entry> client_entry, mongocxx::gridfs::bucket bucket)
            : _client_entry(std::move(client_entry)), _bucket(std::move(bucket))
        {
        }

        /// @brief Parses a GridFS `.files` BSON document into a GridFSFileMetadata struct.
        /// @param doc The BSON document view from the GridFS files collection.
        /// @return The parsed metadata struct.
        static GridFSFileMetadata parse_file_metadata(bsoncxx::document::view doc)
        {
            GridFSFileMetadata meta;

            if (auto el = doc["_id"]; el && el.type() == bsoncxx::type::k_oid)
            {
                meta.id = el.get_oid().value;
            }

            if (auto el = doc["filename"]; el && el.type() == bsoncxx::type::k_string)
            {
                meta.filename = std::string(el.get_string().value);
            }

            if (auto el = doc["length"]; el)
            {
                if (el.type() == bsoncxx::type::k_int64)
                {
                    meta.length = el.get_int64().value;
                }
                else if (el.type() == bsoncxx::type::k_int32)
                {
                    meta.length = static_cast<std::int64_t>(el.get_int32().value);
                }
            }

            if (auto el = doc["uploadDate"]; el && el.type() == bsoncxx::type::k_date)
            {
                meta.upload_date = el.get_date().to_int64();
            }

            if (auto md_el = doc["metadata"]; md_el && md_el.type() == bsoncxx::type::k_document)
            {
                auto md = md_el.get_document().view();
                if (auto ct = md["contentType"]; ct && ct.type() == bsoncxx::type::k_string)
                {
                    meta.content_type = std::string(ct.get_string().value);
                }
                else if (auto ct_snake = md["content_type"]; ct_snake && ct_snake.type() == bsoncxx::type::k_string)
                {
                    meta.content_type = std::string(ct_snake.get_string().value);
                }
            }

            if (meta.content_type.empty())
            {
                if (auto legacy_ct = doc["contentType"]; legacy_ct && legacy_ct.type() == bsoncxx::type::k_string)
                {
                    meta.content_type = std::string(legacy_ct.get_string().value);
                }
            }

            return meta;
        }

        /// @brief Uploads a file from the local filesystem to GridFS using streams.
        /// @param filename The name of the file to store in GridFS.
        /// @param source_path The local path to the file to be uploaded.
        /// @param content_type Optional MIME content type stored in file metadata.
        /// @return The ObjectId of the newly created file in GridFS.
        bsoncxx::oid upload_from_file(const std::string &filename, const std::string &source_path,
                                      const std::string &content_type = "")
        {
            mongocxx::gridfs::uploader uploader;
            bool uploader_open = false;
            try
            {
                std::ifstream source_stream(source_path, std::ios::binary);
                if (!source_stream)
                {
                    throw QDB::Exception("GridFS upload failed: could not open source file '" + source_path + "'.");
                }

                uploader = _bucket.open_upload_stream(filename, make_upload_options(content_type));
                uploader_open = true;

                char buffer[65536];
                while (source_stream.read(buffer, sizeof(buffer)))
                {
                    uploader.write(reinterpret_cast<const std::uint8_t *>(buffer),
                                   static_cast<std::size_t>(source_stream.gcount()));
                }
                // Write any remaining bytes from the last read
                if (source_stream.gcount() > 0)
                {
                    uploader.write(reinterpret_cast<const std::uint8_t *>(buffer),
                                   static_cast<std::size_t>(source_stream.gcount()));
                }

                auto result = uploader.close();
                uploader_open = false;
                return result.id().get_oid().value;
            }
            catch (const std::exception &e)
            {
                if (uploader_open)
                {
                    try
                    {
                        uploader.abort();
                    }
                    catch (...)
                    {
                    }
                }
                throw QDB::Exception("GridFS upload failed for file '" + source_path + "': " + std::string(e.what()));
            }
        }

        /// @brief Uploads an in-memory byte buffer to GridFS.
        /// @param filename The name of the file to store in GridFS.
        /// @param buffer The raw bytes to upload.
        /// @param content_type Optional MIME content type stored in file metadata.
        /// @return The ObjectId of the newly created file in GridFS.
        bsoncxx::oid upload_from_buffer(const std::string &filename, const std::vector<std::uint8_t> &buffer,
                                        const std::string &content_type = "")
        {
            mongocxx::gridfs::uploader uploader;
            bool uploader_open = false;
            try
            {
                uploader = _bucket.open_upload_stream(filename, make_upload_options(content_type));
                uploader_open = true;

                if (!buffer.empty())
                {
                    uploader.write(buffer.data(), buffer.size());
                }

                auto result = uploader.close();
                uploader_open = false;
                return result.id().get_oid().value;
            }
            catch (const std::exception &e)
            {
                if (uploader_open)
                {
                    try
                    {
                        uploader.abort();
                    }
                    catch (...)
                    {
                    }
                }
                throw QDB::Exception("GridFS buffer upload failed for file '" + filename +
                                     "': " + std::string(e.what()));
            }
        }

        /// @brief Downloads a file from GridFS to the local filesystem using streams.
        /// @param file_id The ObjectId of the file to download.
        /// @param destination_path The local path where the file will be saved.
        void download_to_file(bsoncxx::oid file_id, const std::string &destination_path)
        {
            try
            {
                std::ofstream destination_stream(destination_path, std::ios::binary);
                if (!destination_stream)
                {
                    throw QDB::Exception("GridFS download failed: could not open destination file '" + destination_path +
                                         "'.");
                }

                bsoncxx::types::bson_value::value oid_value(bsoncxx::types::b_oid{file_id});
                auto downloader = _bucket.open_download_stream(oid_value.view());
                auto file_length = downloader.file_length();
                if (file_length < 0)
                {
                    throw QDB::Exception("GridFS download failed: negative file length reported.");
                }

                std::int64_t bytes_read = 0;
                std::uint8_t buffer[65536];

                while (bytes_read < file_length)
                {
                    auto bytes_to_read = (std::min)(static_cast<std::int64_t>(sizeof(buffer)), file_length - bytes_read);
                    auto chunk_read = downloader.read(buffer, static_cast<std::size_t>(bytes_to_read));
                    if (chunk_read == 0)
                    {
                        throw QDB::Exception("GridFS download failed: unexpected end of stream.");
                    }
                    destination_stream.write(reinterpret_cast<const char *>(buffer),
                                             static_cast<std::streamsize>(chunk_read));
                    bytes_read += static_cast<std::int64_t>(chunk_read);
                }

                downloader.close();
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("GridFS download failed for file ID '" + file_id.to_string() +
                                     "': " + std::string(e.what()));
            }
        }

        /// @brief Downloads a file from GridFS into an in-memory byte buffer.
        /// @param file_id The ObjectId of the file to download.
        /// @return A vector containing the raw bytes of the file.
        std::vector<std::uint8_t> download_to_buffer(bsoncxx::oid file_id)
        {
            try
            {
                bsoncxx::types::bson_value::value oid_value(bsoncxx::types::b_oid{file_id});
                auto downloader = _bucket.open_download_stream(oid_value.view());
                auto file_length = downloader.file_length();
                if (file_length < 0)
                {
                    throw QDB::Exception("GridFS download failed: negative file length reported.");
                }

                std::vector<std::uint8_t> result(static_cast<std::size_t>(file_length));
                std::int64_t bytes_read = 0;

                while (bytes_read < file_length)
                {
                    auto bytes_to_read = (std::min)(static_cast<std::int64_t>(65536), file_length - bytes_read);
                    auto chunk_read =
                        downloader.read(result.data() + bytes_read, static_cast<std::size_t>(bytes_to_read));
                    if (chunk_read == 0)
                    {
                        throw QDB::Exception("GridFS download failed: unexpected end of stream.");
                    }
                    bytes_read += static_cast<std::int64_t>(chunk_read);
                }

                downloader.close();
                return result;
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("GridFS buffer download failed for file ID '" + file_id.to_string() +
                                     "': " + std::string(e.what()));
            }
        }

        /// @brief Retrieves metadata for a GridFS file from the bucket's `.files` collection.
        /// @param file_id The ObjectId of the file to inspect.
        /// @return The file metadata if found, or std::nullopt if no file exists with that ID.
        std::optional<GridFSFileMetadata> get_file_metadata(bsoncxx::oid file_id)
        {
            try
            {
                auto filter =
                    bsoncxx::builder::basic::make_document(bsoncxx::builder::basic::kvp("_id", file_id));
                mongocxx::options::find opts;
                opts.limit(1);

                auto cursor = _bucket.find(filter.view(), opts);
                for (const auto &doc : cursor)
                {
                    auto meta = parse_file_metadata(doc);
                    if (auto id_el = doc["_id"]; !id_el || id_el.type() != bsoncxx::type::k_oid)
                    {
                        meta.id = file_id;
                    }
                    return meta;
                }

                return std::nullopt;
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("GridFS metadata lookup failed for file ID '" + file_id.to_string() +
                                     "': " + std::string(e.what()));
            }
        }

        /// @brief Deletes a file and its associated chunks from GridFS.
        /// @param file_id The ObjectId of the file to delete.
        void delete_file(bsoncxx::oid file_id)
        {
            try
            {
                bsoncxx::types::bson_value::value oid_value(bsoncxx::types::b_oid{file_id});
                _bucket.delete_file(oid_value.view());
            }
            catch (const std::exception &e)
            {
                throw QDB::Exception("GridFS delete failed for file ID '" + file_id.to_string() +
                                     "': " + std::string(e.what()));
            }
        }

    private:
        /// @brief Builds GridFS upload options attaching content type metadata when provided.
        static mongocxx::options::gridfs::upload make_upload_options(const std::string &content_type)
        {
            mongocxx::options::gridfs::upload options;
            if (!content_type.empty())
            {
                options.metadata(bsoncxx::builder::basic::make_document(
                    bsoncxx::builder::basic::kvp("contentType", content_type)));
            }
            return options;
        }

        /// @brief This unique_ptr owns the client connection, keeping it alive.
        std::unique_ptr<mongocxx::pool::entry> _client_entry;

        /// @brief The bucket handle itself. It is dependent on the client from _client_entry.
        mongocxx::gridfs::bucket _bucket;
    };
} // namespace QDB
