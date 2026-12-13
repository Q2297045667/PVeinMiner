#include "i18n.hpp"
#include "lang_json.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
namespace i18n = veinminer::i18n;

static void test_json() {
    auto decoded = i18n::parse_messages(
        "\xef\xbb\xbf" R"({"a": "矿\u8109 \ud83d\udc8e", "b":"\"\\\/\n"})");
    assert(i18n::parse_messages("{}"));
    assert(decoded && decoded->at("a") == "矿脉 💎" && decoded->at("b") == "\"\\/\n");
    for (auto json : {
             "[]", "{} trailing",
             R"({"a":"x",})", R"({"a":"x","\u0061":"y"})", R"({"a":"\q"})",
             R"({"a":null})", R"({"a":{}})", R"({"a":"\ud800"})", R"({"a":"\udc00"})",
             R"({"a":"\u0000"})", "{\"a\":\"\xc0\x80\"}", "{\"a\":\"\xed\xa0\x80\"}",
             "{\"a\":\"\xf4\x90\x80\x80\"}", "{\"a\":\"\xe2\x82"}) {
        assert(!i18n::parse_messages(json));
    }
}

int main(int argc, char **argv) {
    test_json();
    assert(argc == 2);
    const fs::path data(argv[1]);
    const auto lang = data / "lang";
    assert(fs::create_directory(data));
    fs::create_directory(lang);
    std::ofstream(lang / "ZH-CN.json") << R"({"command.reload.success":"已更新"})";
    i18n::load(data.string());
    constexpr auto key = "command.reload.success";
    assert(!fs::exists(lang / "zh_cn.json"));
    assert(i18n::text(key, "zh_cn") == "已更新");
    assert(fs::exists(lang / "en_us.json"));
    const std::string original(i18n::text(key));

    std::ofstream(lang / "fr.json") << R"({"command.reload.success":"fr", "log.loaded":"chargé"})";
    std::ofstream(lang / "fr_ca.json") << R"({"command.reload.success":"ca"})";
    assert(i18n::reload());
    assert(i18n::text(key, "FR-CA") == "ca");
    assert(i18n::text("log.loaded", "fr-CA") == "chargé");
    assert(i18n::text(key, "fr_FR") == "fr");

    std::ofstream(lang / "fr_ca.json") << "{}";
    std::ofstream(lang / "fr.json") << R"({"command.reload.success":"nouveau"})";
    std::ofstream(lang / "zz.json") << R"({"broken":)";
    assert(!i18n::reload());
    assert(i18n::text(key, "fr") == "fr");
    assert(i18n::text(key, "fr_ca") == "ca");
    fs::remove(lang / "zz.json");
    std::ofstream(lang / "FR-CA.json") << "{}";
    assert(!i18n::reload());
    fs::remove(lang / "FR-CA.json");
    assert(i18n::reload());
    assert(i18n::text(key, "fr-CA") == "nouveau");

    fs::remove(lang / "fr.json");
    std::ofstream(lang / "en_us.json") << R"({"command.reload.success":"override"})";
    assert(i18n::reload());
    assert(i18n::text(key, "fr-CA") == "override");
    fs::remove(lang / "en_us.json");
    assert(i18n::reload());
    assert(!fs::exists(lang / "en_us.json"));
    assert(i18n::text(key, "fr_CA") == original);

    const auto large = lang / "large.json";
    std::ofstream(large) << "{}" << std::string(65534, ' ');
    assert(i18n::reload());
    std::ofstream(large, std::ios::app) << ' ';
    assert(!i18n::reload());
    fs::remove(large);

    std::ofstream(lang / "de.json") << R"({"log.test":"{max} 100% %s {count} {count}"})";
    assert(i18n::reload());
    assert(i18n::set_server_locale("de-DE"));
    FILE *output = tmpfile();
    assert(output);
    i18n::log(output, "log.test", {{"count", "4"}, {"max", "{count}"}});
    rewind(output);
    char line[128];
    assert(fgets(line, sizeof(line), output));
    fclose(output);
    assert(std::string_view(line) == "[PVeinMiner] {count} 100% %s 4 4\n");
}
