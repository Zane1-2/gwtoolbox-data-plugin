#pragma once

#include "JsonWriter.h"

#include <chrono>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <string>
#include <unordered_map>

namespace gwdd {

std::string WideToUtf8(const wchar_t* text, size_t max_len);
std::string PathToUtf8(const std::filesystem::path& path);
std::string LocalTimestamp(const char* format);

// One dump in progress. Game data is written immediately; encoded game strings
// are decoded asynchronously and appended as a "strings" table once ready.
class DumpJob {
public:
    DumpJob(std::string category, std::filesystem::path folder, bool pretty, std::chrono::milliseconds decode_timeout);
    DumpJob(const DumpJob&) = delete;
    DumpJob& operator=(const DumpJob&) = delete;

    JsonWriter& w() { return writer_; }
    const std::string& category() const { return category_; }

    // Queues an encoded game string for decoding and returns its key ("" if invalid).
    std::string Encoded(const wchar_t* enc, size_t max_len = 1024);
    // Same for a numeric string id (skill names, map names).
    std::string EncodedFromId(uint32_t string_id);
    // Writes "<key>": "<string key>" or null.
    void EncodedField(std::string_view key, const wchar_t* enc, size_t max_len = 1024);
    void EncodedIdField(std::string_view key, uint32_t string_id);

    void Abort(std::string reason);
    [[nodiscard]] bool ReadyToWrite() const;
    [[nodiscard]] bool Written() const { return written_; }
    [[nodiscard]] bool CanBeDestroyed() const { return written_ && pending_ == 0; }
    [[nodiscard]] int Pending() const { return pending_; }

    // Closes the document, writes the files and returns a status line.
    std::string Finish();

private:
    struct Request {
        DumpJob* job;
        size_t index;
        std::wstring enc;
    };
    static void __cdecl OnDecoded(void* param, const wchar_t* decoded);

    std::string category_;
    std::filesystem::path folder_;
    JsonWriter writer_;
    std::chrono::steady_clock::time_point started_;
    std::chrono::milliseconds decode_timeout_;
    std::deque<Request> requests_;
    std::deque<std::string> decoded_;
    std::deque<bool> done_;
    std::unordered_map<std::string, size_t> index_by_key_;
    std::deque<std::string> keys_;
    std::string abort_reason_;
    int pending_ = 0;
    bool written_ = false;
};

} // namespace gwdd
