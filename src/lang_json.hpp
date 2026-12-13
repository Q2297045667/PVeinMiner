#ifndef VEINMINER_LANG_JSON_HPP
#define VEINMINER_LANG_JSON_HPP

#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace veinminer::i18n {
using Messages = std::map<std::string, std::string, std::less<>>;

std::optional<Messages> parse_messages(std::string_view json);
}

#endif
