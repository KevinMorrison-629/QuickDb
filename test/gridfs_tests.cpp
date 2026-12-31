#include "gridfs_tests.h"
#include "quickdb/quickdb.h"
#include "test_runner.h"
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

// Helper to remove files after test
void remove_file(const std::string &path) { std::remove(path.c_str()); }

bool test_gridfs_cycle()
{
    QDB::Database db("mongodb://localhost:27017");
    auto bucket = db.get_gridfs_bucket("qdb_test_db");

    // 1. Create a test file
    std::string source_path = "source.tmp";
    std::string dest_path = "dest.tmp";
    std::string original_content = "Hello, GridFS!\nThis is a test file with multiple lines.\r\nAnd special chars.";

    // FIX: Open the source file in binary mode to prevent newline translation
    std::ofstream source_file(source_path, std::ios::binary);
    source_file << original_content;
    source_file.close();

    // 2. Upload the file
    bsoncxx::oid file_id;
    try
    {
        file_id = bucket.upload_from_file("test_file.txt", source_path);
    }
    catch (const QDB::Exception &e)
    {
        remove_file(source_path);
        FAIL_TEST("GridFS upload failed with exception: " + std::string(e.what()));
    }

    // 3. Download the file
    try
    {
        bucket.download_to_file(file_id, dest_path);
    }
    catch (const QDB::Exception &e)
    {
        remove_file(source_path);
        remove_file(dest_path);
        FAIL_TEST("GridFS download failed with exception: " + std::string(e.what()));
    }

    // 4. Compare contents
    // FIX: Open the downloaded file in binary mode for a correct comparison
    std::ifstream downloaded_file(dest_path, std::ios::binary);
    std::string downloaded_content((std::istreambuf_iterator<char>(downloaded_file)), std::istreambuf_iterator<char>());

    ASSERT_TRUE(original_content == downloaded_content, "Downloaded content must match original.");

    // 5. Delete the file from GridFS
    try
    {
        bucket.delete_file(file_id);
    }
    catch (const QDB::Exception &e)
    {
        remove_file(source_path);
        remove_file(dest_path);
        FAIL_TEST("GridFS delete failed with exception: " + std::string(e.what()));
    }

    // Cleanup local files
    remove_file(source_path);
    remove_file(dest_path);

    return true;
}

bool test_gridfs_buffer_and_metadata()
{
    QDB::Database db("mongodb://localhost:27017");
    auto bucket = db.get_gridfs_bucket("qdb_test_db");

    // 1. Upload binary buffer with embedded NUL, 0xFF, and newlines
    std::vector<std::uint8_t> payload = {0x00, 0x01, 0x42, '\r', '\n', 0x7F, 0x80, 0xFE, 0xFF};
    const std::string filename = "binary_test.bin";
    const std::string content_type = "application/octet-stream";

    bsoncxx::oid file_id;
    try
    {
        file_id = bucket.upload_from_buffer(filename, payload, content_type);
    }
    catch (const QDB::Exception &e)
    {
        FAIL_TEST("GridFS buffer upload failed with exception: " + std::string(e.what()));
    }

    // 2. Verify metadata lookup
    std::optional<QDB::GridFSFileMetadata> meta;
    try
    {
        meta = bucket.get_file_metadata(file_id);
    }
    catch (const QDB::Exception &e)
    {
        FAIL_TEST("GridFS get_file_metadata failed with exception: " + std::string(e.what()));
    }

    ASSERT_TRUE(meta.has_value(), "Metadata must exist for uploaded buffer file.");
    ASSERT_TRUE(meta->id == file_id, "Metadata ID must match uploaded file ID.");
    ASSERT_TRUE(meta->filename == filename, "Metadata filename must match uploaded filename.");
    ASSERT_TRUE(meta->length == static_cast<std::int64_t>(payload.size()), "Metadata length must match payload size.");
    ASSERT_TRUE(meta->upload_date > 0, "Metadata upload_date must be populated.");
    ASSERT_TRUE(meta->content_type == content_type, "Metadata content_type must match uploaded content type.");

    // 3. Download buffer and compare byte-for-byte
    std::vector<std::uint8_t> downloaded;
    try
    {
        downloaded = bucket.download_to_buffer(file_id);
    }
    catch (const QDB::Exception &e)
    {
        FAIL_TEST("GridFS buffer download failed with exception: " + std::string(e.what()));
    }

    ASSERT_TRUE(downloaded == payload, "Downloaded buffer must match uploaded binary payload.");

    // 4. Test 0-byte upload, metadata, and download
    std::vector<std::uint8_t> empty_payload;
    bsoncxx::oid empty_id;
    try
    {
        empty_id = bucket.upload_from_buffer("empty.txt", empty_payload, "text/plain");
        auto empty_meta = bucket.get_file_metadata(empty_id);
        ASSERT_TRUE(empty_meta.has_value(), "Metadata must exist for empty file.");
        ASSERT_TRUE(empty_meta->length == 0, "Empty file length must be 0.");
        ASSERT_TRUE(empty_meta->content_type == "text/plain", "Empty file content_type must match.");

        auto empty_downloaded = bucket.download_to_buffer(empty_id);
        ASSERT_TRUE(empty_downloaded.empty(), "Downloaded empty file buffer must be empty.");

        bucket.delete_file(empty_id);
    }
    catch (const QDB::Exception &e)
    {
        FAIL_TEST("GridFS empty buffer cycle failed with exception: " + std::string(e.what()));
    }

    // 5. Delete primary file and verify missing-file behavior
    try
    {
        bucket.delete_file(file_id);
    }
    catch (const QDB::Exception &e)
    {
        FAIL_TEST("GridFS delete failed with exception: " + std::string(e.what()));
    }

    auto deleted_meta = bucket.get_file_metadata(file_id);
    ASSERT_TRUE(!deleted_meta.has_value(), "Deleted file metadata must return std::nullopt.");

    bool threw_on_missing = false;
    try
    {
        (void)bucket.download_to_buffer(file_id);
    }
    catch (const QDB::Exception &)
    {
        threw_on_missing = true;
    }
    ASSERT_TRUE(threw_on_missing, "download_to_buffer must throw QDB::Exception for missing/deleted file ID.");

    return true;
}

bool run_gridfs_tests()
{
    bool success = true;
    success &= run_test_case(test_gridfs_cycle, "GridFS: Upload/Download/Delete Cycle");
    success &= run_test_case(test_gridfs_buffer_and_metadata, "GridFS: Buffer Upload/Download & Metadata");
    return success;
}
