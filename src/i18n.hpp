#ifndef VEINMINER_I18N_HPP
#define VEINMINER_I18N_HPP

#include <initializer_list>
#include <stdio.h>
#include <string>
#include <string_view>
#include <utility>

namespace veinminer::i18n {
inline constexpr char default_locale[] = "en_us";

void load(std::string_view data_folder);
bool reload();
bool set_server_locale(std::string_view locale);
const std::string &server_locale();

// Translations are valid until the next successful reload. Unknown keys are returned as-is.
std::string_view text(std::string_view key, std::string_view locale = {});
using Arguments = std::initializer_list<std::pair<std::string_view, std::string_view>>;
void log(FILE *stream, std::string_view key, Arguments args = {});
}

#endif
