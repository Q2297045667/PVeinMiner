#include "lang_json.hpp"
#include <bit>
#include <charconv>
#include <stdint.h>
#include <utility>

namespace veinminer::i18n {
namespace {

constexpr size_t max_messages = 256;

void skip_space(std::string_view &json) {
    while (!json.empty() && std::string_view(" \t\r\n").contains(json.front())) {
        json.remove_prefix(1);
    }
}

bool consume(std::string_view &json, char token) {
    skip_space(json);
    if (!json.starts_with(token)) {
        return false;
    }
    json.remove_prefix(1);
    return true;
}

bool read_hex(std::string_view &json, uint32_t &unit) {
    if (json.size() < 4) {
        return false;
    }
    const auto end = json.data() + 4;
    auto result = std::from_chars(json.data(), end, unit, 16);
    if (result.ptr != end || result.ec != std::errc{}) {
        return false;
    }
    json.remove_prefix(4);
    return true;
}

bool read_unicode_escape(std::string_view &json, std::string &out) {
    uint32_t code;
    if (!read_hex(json, code) || code == 0 || (code >= 0xdc00 && code <= 0xdfff)) {
        return false;
    }
    if (code >= 0xd800 && code <= 0xdbff) {
        if (!json.starts_with("\\u")) {
            return false;
        }
        json.remove_prefix(2);
        uint32_t low;
        if (!read_hex(json, low) || low < 0xdc00 || low > 0xdfff) {
            return false;
        }
        code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
    }

    if (code < 0x80) {
        out += static_cast<char>(code);
        return true;
    }
    if (code < 0x800) {
        out += static_cast<char>(0xc0 | (code >> 6));
    } else {
        if (code < 0x10000) {
            out += static_cast<char>(0xe0 | (code >> 12));
        } else {
            out += static_cast<char>(0xf0 | (code >> 18));
            out += static_cast<char>(0x80 | ((code >> 12) & 0x3f));
        }
        out += static_cast<char>(0x80 | ((code >> 6) & 0x3f));
    }
    out += static_cast<char>(0x80 | (code & 0x3f));
    return true;
}

bool read_utf8(std::string_view &json, std::string &out) {
    const unsigned char first = json.front();
    const size_t size = std::countl_one(first);
    if (first < 0xc2 || first > 0xf4 || json.size() < size) {
        return false;
    }
    // Exclude overlong encodings, surrogate code points and values above U+10FFFF.
    const unsigned char second = json[1];
    if ((first == 0xe0 && second < 0xa0) || (first == 0xed && second >= 0xa0) ||
        (first == 0xf0 && second < 0x90) || (first == 0xf4 && second >= 0x90)) {
        return false;
    }
    for (size_t i = 1; i < size; ++i) {
        if ((json[i] & 0xc0) != 0x80) {
            return false;
        }
    }
    out.append(json.substr(0, size));
    json.remove_prefix(size);
    return true;
}

bool read_string(std::string_view &json, std::string &out) {
    if (!consume(json, '"')) {
        return false;
    }
    while (!json.empty()) {
        const unsigned char ch = json.front();
        if (ch < 0x20) {
            return false;
        }
        if (ch >= 0x80) {
            if (!read_utf8(json, out)) {
                return false;
            }
            continue;
        }
        json.remove_prefix(1);
        if (ch == '"') {
            return true;
        }
        if (ch != '\\') {
            out += static_cast<char>(ch);
            continue;
        }
        if (json.empty()) {
            return false;
        }
        const char escape = json.front();
        json.remove_prefix(1);
        if (escape == 'u') {
            if (!read_unicode_escape(json, out)) {
                return false;
            }
        } else {
            constexpr std::string_view escapes = "\"\\/bfnrt";
            const size_t index = escapes.find(escape);
            if (index == std::string_view::npos) {
                return false;
            }
            out += "\"\\/\b\f\n\r\t"[index];
        }
    }
    return false;
}

}

std::optional<Messages> parse_messages(std::string_view json) {
    if (json.starts_with("\xef\xbb\xbf")) {
        json.remove_prefix(3);
    }
    if (!consume(json, '{')) {
        return std::nullopt;
    }
    Messages messages;
    if (!consume(json, '}')) {
        do {
            std::string key, value;
            if (messages.size() >= max_messages || !read_string(json, key) || key.empty() ||
                !consume(json, ':') || !read_string(json, value) ||
                !messages.emplace(std::move(key), std::move(value)).second) {
                return std::nullopt;
            }
        } while (consume(json, ','));
        if (!consume(json, '}')) {
            return std::nullopt;
        }
    }
    skip_space(json);
    if (!json.empty()) {
        return std::nullopt;
    }
    return messages;
}

}
