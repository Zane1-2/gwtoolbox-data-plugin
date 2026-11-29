#include "DumpJob.h"

#include <stl.h>

#include <GWCA/Managers/UIMgr.h>

#include <ctime>
#include <cwchar>
#include <fstream>
#include <system_error>

namespace gwdd {

std::string WideToUtf8(const wchar_t* text, size_t max_len)
{
    if (!text) {
        return {};
    }
    const auto len = static_cast<int>(wcsnlen(text, max_len));
    if (len == 0) {
        return {};
    }
    const int needed = WideCharToMultiByte(CP_UTF8, 0, text, len, nullptr, 0, nullptr, nullptr);
    if (needed <= 0) {
        return {};
    }
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, len, out.data(), needed, nullptr, nullptr);
    return out;
}

std::string PathToUtf8(const std::filesystem::path& path)
{
    const auto wide = path.wstring();
    return WideToUtf8(wide.c_str(), wide.size());
}

std::string LocalTimestamp(const char* format)
{
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_s(&local, &now);
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), format, &local);
    return buffer;
}

DumpJob::DumpJob(std::string category, std::filesystem::path folder, const bool pretty, const std::chrono::milliseconds decode_timeout)
    : category_(std::move(category)),
      folder_(std::move(folder)),
      writer_(pretty),
      started_(std::chrono::steady_clock::now()),
      decode_timeout_(decode_timeout)
{
}

std::string DumpJob::Encoded(const wchar_t* enc, const size_t max_len)
{
    if (!enc || !*enc) {
        return {};
    }
    std::string key = EncodedStringKey(enc, max_len);
    if (key.empty()) {
        return key;
    }
    if (index_by_key_.contains(key)) {
        return key;
    }
    const size_t index = keys_.size();
    index_by_key_.emplace(key, index);
    keys_.push_back(key);
    decoded_.emplace_back();
    done_.push_back(false);
    if (!GW::UI::IsValidEncStr(enc)) {
        decoded_[index] = WideToUtf8(enc, max_len);
        done_[index] = true;
        return key;
    }
    requests_.push_back({this, index, std::wstring(enc, wcsnlen(enc, max_len))});
    pending_++;
    GW::UI::AsyncDecodeStr(requests_.back().enc.c_str(), &DumpJob::OnDecoded, &requests_.back());
    return key;
}

std::string DumpJob::EncodedFromId(const uint32_t string_id)
{
    if (string_id == 0 || string_id == 0xFFFFFFFFu) {
        return {};
    }
    wchar_t buffer[16] = {};
    if (!GW::UI::UInt32ToEncStr(string_id, buffer, _countof(buffer))) {
        return {};
    }
    return Encoded(buffer, _countof(buffer));
}

void DumpJob::EncodedField(const std::string_view key, const wchar_t* enc, const size_t max_len)
{
    writer_.FieldStringOrNull(key, Encoded(enc, max_len));
}

void DumpJob::EncodedIdField(const std::string_view key, const uint32_t string_id)
{
    writer_.FieldStringOrNull(key, EncodedFromId(string_id));
}

void __cdecl DumpJob::OnDecoded(void* param, const wchar_t* decoded)
{
    auto* request = static_cast<Request*>(param);
    auto* job = request->job;
    if (!job->done_[request->index]) {
        job->decoded_[request->index] = WideToUtf8(decoded, 4096);
        job->done_[request->index] = true;
    }
    job->pending_--;
}

void DumpJob::Abort(std::string reason)
{
    abort_reason_ = std::move(reason);
}

bool DumpJob::ReadyToWrite() const
{
    if (written_) {
        return false;
    }
    if (!abort_reason_.empty() || pending_ == 0) {
        return true;
    }
    return std::chrono::steady_clock::now() - started_ > decode_timeout_;
}

std::string DumpJob::Finish()
{
    written_ = true;
    if (!abort_reason_.empty()) {
        return category_ + ": " + abort_reason_;
    }

    writer_.Key("strings_pending").Int(pending_);
    writer_.Key("strings").BeginObject();
    for (size_t i = 0; i < keys_.size(); i++) {
        if (done_[i]) {
            writer_.Field(keys_[i], decoded_[i].c_str());
        }
        else {
            writer_.Key(keys_[i]).Null();
        }
    }
    writer_.EndObject();
    writer_.EndObject();

    std::error_code ec;
    std::filesystem::create_directories(folder_, ec);
    if (ec) {
        return "Ordner konnte nicht angelegt werden: " + PathToUtf8(folder_);
    }
    const auto stamped = folder_ / (LocalTimestamp("%Y%m%d-%H%M%S") + "_" + category_ + ".json");
    const auto latest = folder_ / ("latest_" + category_ + ".json");
    for (const auto& path : {stamped, latest}) {
        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        if (!file) {
            return "Datei konnte nicht geschrieben werden: " + PathToUtf8(path);
        }
        file.write(writer_.str().data(), static_cast<std::streamsize>(writer_.str().size()));
    }
    std::string status = category_ + " gespeichert (" + std::to_string(writer_.str().size() / 1024) + " KB, " + std::to_string(keys_.size()) + " Texte";
    if (pending_ > 0) {
        status += ", " + std::to_string(pending_) + " nicht dekodiert";
    }
    return status + ")";
}

} // namespace gwdd
