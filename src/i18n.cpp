#include "i18n.hpp"
#include "lang_json.hpp"
#include <dirent.h>
#include <errno.h>
#include <memory>
#include <sys/stat.h>

namespace veinminer::i18n {
namespace {
constexpr struct {
    std::string_view locale;
    std::string_view json;
} bundled[] = {
#include "bundled_lang.inc"
};

constexpr size_t max_files = 256;
constexpr size_t max_file_size = 64 * 1024;
constexpr size_t max_total_size = 4 * 1024 * 1024;

using Catalog = std::map<std::string, Messages, std::less<>>;
Catalog translations;
Messages english;
std::string directory;
std::string server_language = default_locale;

std::string normalize(std::string_view locale) {
    if (locale.empty() || locale.size() > 32) {
        return {};
    }
    std::string result;
    for (char c : locale) {
        if (c >= 'A' && c <= 'Z') {
            c += 'a' - 'A';
        } else if (c == '-' || c == '_') {
            if (result.empty() || result.back() == '_') {
                return {};
            }
            c = '_';
        } else if (!(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9')) {
            return {};
        }
        result += c;
    }
    if (result.back() == '_') {
        return {};
    }
    return result;
}

bool failed(std::string_view path) {
    log(stderr, "log.language_failed", {{"path", path}});
    return false;
}

bool create_file(const std::string &path, std::string_view contents) {
    FILE *file = fopen(path.c_str(), "wx");
    if (!file) {
        return errno == EEXIST;
    }
    const auto written = fwrite(contents.data(), 1, contents.size(), file);
    return fclose(file) == 0 && written == contents.size();
}

using Paths = std::map<std::string, std::string>;

bool collect_paths(Paths &paths) {
    if (directory.empty() || (mkdir(directory.c_str(), 0755) != 0 && errno != EEXIST)) {
        return failed(directory);
    }

    auto close_dir = [](DIR *dir) { closedir(dir); };
    std::unique_ptr<DIR, decltype(close_dir)> dir(opendir(directory.c_str()));
    if (!dir) {
        return failed(directory);
    }
    for (;;) {
        errno = 0;
        auto *entry = readdir(dir.get());
        if (!entry) {
            if (errno != 0) {
                return failed(directory);
            }
            break;
        }
        std::string_view name(entry->d_name);
        if (!name.ends_with(".json")) {
            continue;
        }
        auto locale = normalize(name.substr(0, name.size() - 5));
        const auto path = directory + "/" + entry->d_name;
        if (locale.empty() || paths.size() >= max_files || !paths.emplace(locale, path).second) {
            return failed(path);
        }
    }

    return true;
}

bool read_catalog(bool startup) {
    Paths paths;
    if (!collect_paths(paths)) {
        return false;
    }

    // Respect files removed by the administrator until the next server start.
    if (startup) {
        for (auto [locale, json] : bundled) {
            const std::string name(locale);
            if (!paths.contains(name)) {
                auto path = directory + "/" + name + ".json";
                if (paths.size() >= max_files || !create_file(path, json)) {
                    return failed(path);
                }
                paths.emplace(name, path);
            }
        }
    }

    Catalog next;
    std::string buffer(max_file_size + 1, '\0');
    size_t total = 0;
    for (const auto &[locale, path] : paths) {
        FILE *file = fopen(path.c_str(), "rb");
        if (!file) {
            return failed(path);
        }
        const auto size = fread(buffer.data(), 1, buffer.size(), file);
        const bool error = ferror(file);
        fclose(file);
        total += size;
        if (error || size > max_file_size || total > max_total_size) {
            return failed(path);
        }
        auto messages = parse_messages(std::string_view(buffer.data(), size));
        if (!messages) {
            return failed(path);
        }
        next.emplace(locale, std::move(*messages));
    }
    translations.swap(next);
    return true;
}

std::string_view lookup(std::string_view locale, std::string_view key) {
    auto pack = translations.find(locale);
    if (pack != translations.end()) {
        auto message = pack->second.find(key);
        if (message != pack->second.end()) {
            return message->second;
        }
    }
    return {};
}
}

void load(std::string_view data_folder) {
    for (auto [locale, json] : bundled) {
        if (locale == default_locale) {
            english = parse_messages(json).value_or(Messages{});
        }
    }
    directory.clear();
    if (!data_folder.empty() && data_folder.size() <= 400) {
        directory = std::string(data_folder) + "/lang";
    }
    read_catalog(true);
}

bool reload() {
    return read_catalog(false);
}

bool set_server_locale(std::string_view locale) {
    auto name = normalize(locale);
    if (name.empty()) {
        server_language = default_locale;
        return false;
    }
    server_language = std::move(name);
    return true;
}

const std::string &server_locale() {
    return server_language;
}

std::string_view text(std::string_view key, std::string_view locale) {
    const auto name = locale.empty() ? server_language : normalize(locale);
    if (auto message = lookup(name, key); !message.empty()) {
        return message;
    }
    if (auto sep = name.find('_'); sep != std::string::npos) {
        auto message = lookup(std::string_view(name).substr(0, sep), key);
        if (!message.empty()) {
            return message;
        }
    }
    if (auto message = lookup(default_locale, key); !message.empty()) {
        return message;
    }
    auto fallback = english.find(key);
    return fallback == english.end() ? key : std::string_view(fallback->second);
}

void log(FILE *stream, std::string_view key, Arguments args) {
    auto message = text(key);
    std::string line = "[PVeinMiner] ";
    // Only expand tokens from the template, never from the substituted values.
    while (!message.empty()) {
        const auto start = message.find('{');
        const auto end = message.find('}', start);
        if (end == std::string_view::npos) {
            break;
        }
        line += message.substr(0, start);
        auto replacement = message.substr(start, end - start + 1);
        for (auto [name, value] : args) {
            if (message.substr(start + 1, end - start - 1) == name) {
                replacement = value;
                break;
            }
        }
        line += replacement;
        message.remove_prefix(end + 1);
    }
    line += message;
    fprintf(stream, "%s\n", line.c_str());
    fflush(stream);
}
}
