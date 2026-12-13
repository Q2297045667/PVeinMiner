#include "pumpkin_api.hpp"
#include "config.hpp"
#include "i18n.hpp"
#include "veinminer.hpp"
#include <stdio.h>
#include <utility>

namespace api = pumpkin::plugin;
namespace i18n = veinminer::i18n;

static wit::Task<std::expected<int32_t, api::command::CommandError>>
reload_config_command(api::command::CommandSender sender, api::server::Server,
                      api::command::ConsumedArgs) {
    const auto player = sender.AsPlayer();
    const auto locale = player ? player->GetLocale().to_string() : std::string{};
    const bool languages_loaded = i18n::reload();
    const bool config_loaded = veinminer::config.reload();
    if (!languages_loaded) {
        sender.SendError(api::text::TextComponent::Text(
            i18n::text("command.reload.language_failed", locale)));
    }
    if (!config_loaded) {
        sender.SendError(api::text::TextComponent::Text(
            i18n::text("command.reload.config_failed", locale)));
    }
    if (!languages_loaded || !config_loaded) {
        co_return 0;
    }
    sender.SendSystemMessage(api::text::TextComponent::Text(
        i18n::text("command.reload.success", locale)));
    co_return 1;
}

static wit::Task<void> register_reload_command(const api::context::Context &context) {
    constexpr std::string_view permission_name = "pveinminer:reload";
    auto permission = context.RegisterPermission({
        .node = wit::string::from_view(permission_name),
        .description = wit::string::from_view(i18n::text("permission.reload.description")),
        .default_ = {api::permission::PermissionDefault::Op{
            api::permission::PermissionLevel::kTwo}},
        .children = {},
    });
    if (!permission) {
        i18n::log(stderr, "log.permission_failed");
        co_return;
    }

    constexpr std::string_view names[] = {"pveinminer"};
    api::command::Command command(names, i18n::text("command.description"));
    auto reload_node = api::command::CommandNode::Literal("reload");
    pumpkin::execute_with_handler(reload_node, reload_config_command);
    command.Then(std::move(reload_node));
    co_await context.RegisterCommand(std::move(command), wit::string::from_view(permission_name));
}

pumpkin::Metadata get_meta() {
    static constexpr std::string_view authors[] = {"Zerorifter"};
    static constexpr std::string_view permissions[] = {"fs.read.data", "fs.write.data"};
    return {
        .name = "pveinminer",
        .version = "0.1.1",
        .authors = authors,
        .description = "Mine the whole vein on mining a single ore to make mining more fun.",
        .permissions = permissions,
    };
}

wit::Task<std::expected<void, wit::string>> on_load(api::context::Context context) {
    const auto folder = context.GetDataFolder();
    i18n::load(folder.get_view());
    veinminer::config.load(folder.get_view());
    if (veinminer::config.debug()) {
        i18n::log(stdout, "log.loaded");
    }
    co_await register_reload_command(context);
    pumpkin::register_event(context, veinminer::on_block_break,
                            api::event::EventType::kBlockBreak,
                            api::event::EventPriority::kNormal, false);
    co_return {};
}

REGISTER_PUMPKIN_PLUGIN({
    .get_metadata = get_meta,
    .on_load = on_load,
})
