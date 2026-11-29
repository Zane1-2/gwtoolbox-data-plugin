#pragma once

// Small streaming JSON writer without any game, Win32 or third-party
// dependency, so it can be unit-tested on Linux (tests/json_writer_tests.cpp).

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace gwdd {

class JsonWriter {
public:
    explicit JsonWriter(bool pretty = true) : pretty_(pretty) {}

    JsonWriter& BeginObject() { return Open('{'); }
    JsonWriter& EndObject() { return Close('}'); }
    JsonWriter& BeginArray() { return Open('['); }
    JsonWriter& EndArray() { return Close(']'); }

    JsonWriter& Key(std::string_view key)
    {
        Separator();
        AppendString(key);
        out_ += pretty_ ? ": " : ":";
        after_key_ = true;
        return *this;
    }

    JsonWriter& String(std::string_view value)
    {
        Separator();
        AppendString(value);
        return *this;
    }

    JsonWriter& Bool(bool value)
    {
        Separator();
        out_ += value ? "true" : "false";
        return *this;
    }

    JsonWriter& Null()
    {
        Separator();
        out_ += "null";
        return *this;
    }

    JsonWriter& Int(int64_t value)
    {
        Separator();
        out_ += std::to_string(value);
        return *this;
    }

    JsonWriter& UInt(uint64_t value)
    {
        Separator();
        out_ += std::to_string(value);
        return *this;
    }

    JsonWriter& Double(double value)
    {
        Separator();
        if (!std::isfinite(value)) {
            out_ += "null";
            return *this;
        }
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "%.6g", value);
        out_ += buffer;
        return *this;
    }

    template <typename T>
    JsonWriter& Field(std::string_view key, T value)
    {
        Key(key);
        if constexpr (std::is_same_v<T, bool>) {
            return Bool(value);
        }
        else if constexpr (std::is_floating_point_v<T>) {
            return Double(static_cast<double>(value));
        }
        else if constexpr (std::is_enum_v<T>) {
            return Int(static_cast<int64_t>(value));
        }
        else if constexpr (std::is_signed_v<T>) {
            return Int(static_cast<int64_t>(value));
        }
        else if constexpr (std::is_unsigned_v<T>) {
            return UInt(static_cast<uint64_t>(value));
        }
        else {
            return String(std::string_view(value));
        }
    }

    // Guild Wars uses 0xFFFFFFFF as "no value"; emit null for it.
    JsonWriter& FieldU32OrNull(std::string_view key, uint32_t value)
    {
        Key(key);
        return value == 0xFFFFFFFFu ? Null() : UInt(value);
    }

    // Emits null for an empty string, otherwise the string.
    JsonWriter& FieldStringOrNull(std::string_view key, std::string_view value)
    {
        Key(key);
        return value.empty() ? Null() : String(value);
    }

    [[nodiscard]] bool Complete() const { return stack_.empty() && !out_.empty(); }
    [[nodiscard]] const std::string& str() const { return out_; }

private:
    struct Level {
        char closer;
        bool has_items;
    };

    JsonWriter& Open(char opener)
    {
        Separator();
        out_ += opener;
        stack_.push_back({opener == '{' ? '}' : ']', false});
        return *this;
    }

    JsonWriter& Close(char closer)
    {
        if (stack_.empty() || stack_.back().closer != closer) {
            return *this;
        }
        const bool had_items = stack_.back().has_items;
        stack_.pop_back();
        if (had_items) {
            Newline();
        }
        out_ += closer;
        return *this;
    }

    void Separator()
    {
        if (after_key_) {
            after_key_ = false;
            return;
        }
        if (stack_.empty()) {
            return;
        }
        if (stack_.back().has_items) {
            out_ += ',';
        }
        stack_.back().has_items = true;
        Newline();
    }

    void Newline()
    {
        if (!pretty_) {
            return;
        }
        out_ += '\n';
        out_.append(stack_.size() * 2, ' ');
    }

    void AppendString(std::string_view value)
    {
        out_ += '"';
        for (const char c : value) {
            switch (c) {
                case '"': out_ += "\\\""; break;
                case '\\': out_ += "\\\\"; break;
                case '\n': out_ += "\\n"; break;
                case '\r': out_ += "\\r"; break;
                case '\t': out_ += "\\t"; break;
                case '\b': out_ += "\\b"; break;
                case '\f': out_ += "\\f"; break;
                default:
                    if (static_cast<unsigned char>(c) < 0x20) {
                        char buffer[8];
                        std::snprintf(buffer, sizeof(buffer), "\\u%04x", static_cast<unsigned>(static_cast<unsigned char>(c)));
                        out_ += buffer;
                    }
                    else {
                        out_ += c;
                    }
            }
        }
        out_ += '"';
    }

    std::string out_;
    std::vector<Level> stack_;
    bool pretty_;
    bool after_key_ = false;
};

// Stable key for an encoded game string: the hex of its UTF-16 code units.
template <typename CharT>
std::string EncodedStringKey(const CharT* text, size_t max_len)
{
    std::string key;
    if (!text) {
        return key;
    }
    for (size_t i = 0; i < max_len && text[i]; i++) {
        char buffer[8];
        std::snprintf(buffer, sizeof(buffer), "%04X", static_cast<unsigned>(static_cast<uint16_t>(text[i])));
        key += buffer;
    }
    return key;
}

// Lists the set bit indices of a bitfield made of 32-bit words.
template <typename ArrayLike>
std::vector<uint32_t> SetBitIndices(const ArrayLike& words, uint32_t word_count)
{
    std::vector<uint32_t> ids;
    for (uint32_t word_index = 0; word_index < word_count; word_index++) {
        const uint32_t word = words[word_index];
        for (uint32_t bit = 0; bit < 32; bit++) {
            if (word & (1u << bit)) {
                ids.push_back(word_index * 32 + bit);
            }
        }
    }
    return ids;
}

} // namespace gwdd
