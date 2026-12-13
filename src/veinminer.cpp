#include "veinminer.hpp"
#include "config.hpp"
#include "vein_search.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <tuple>

namespace veinminer {
namespace {
namespace api = pumpkin::plugin;
using api::common::BlockPos;
using api::player::Player;
using api::server::Server;
using api::world::World;

// Item data needed to generate drops for the held tool.
struct MiningTool {
    char item_argument[256]{};
    bool silk_touch = false;
};

void log(const char *message) {
    // Print plugin messages only when debug mode is enabled.
    if (config.debug()) {
        printf("[VeinMiner] %s\n", message);
    }
}

void log_vein_size(size_t block_count) {
    if (config.debug()) {
        printf("[VeinMiner] Found %zu block(s) in the connected ore vein\n",
               block_count);
    }
}

wit::Task<bool> read_mining_tool(const Player &player, MiningTool &tool) {
    const auto item = player.GetItemInHand(api::common::Hand::kRight);
    if (!item) {
        co_return false;
    }

    const auto registry_key = co_await item->GetRegistryKey();
    const auto enchantments = co_await item->GetEnchantments();
    uint32_t fortune = 0;
    uint32_t silk_touch = 0;
    for (const auto &enchantment : enchantments.get_const_view()) {
        if (enchantment.enchantment == api::enchantments::Enchantment::kFortune) {
            fortune = enchantment.level;
        } else if (enchantment.enchantment == api::enchantments::Enchantment::kSilkTouch) {
            silk_touch = enchantment.level;
        }
    }

    // Include supported enchantment levels in the item argument for the loot command.
    const char *item_id = registry_key.data();
    int length = -1;
    if (item_id && registry_key.size() > 0 && registry_key.size() < 96) {
        const char *format = "%.*s";
        if (fortune && silk_touch) {
            format = "%.*s[minecraft:enchantments={levels:{\"minecraft:fortune\":%u,\"minecraft:silk_touch\":%u}}]";
            length = snprintf(
                tool.item_argument, sizeof(tool.item_argument), format,
                static_cast<int>(registry_key.size()), item_id, fortune, silk_touch);
        } else if (fortune) {
            format = "%.*s[minecraft:enchantments={levels:{\"minecraft:fortune\":%u}}]";
            length = snprintf(
                tool.item_argument, sizeof(tool.item_argument), format,
                static_cast<int>(registry_key.size()), item_id, fortune);
        } else if (silk_touch) {
            format = "%.*s[minecraft:enchantments={levels:{\"minecraft:silk_touch\":%u}}]";
            length = snprintf(
                tool.item_argument, sizeof(tool.item_argument), format,
                static_cast<int>(registry_key.size()), item_id, silk_touch);
        } else {
            length = snprintf(
                tool.item_argument, sizeof(tool.item_argument), format,
                static_cast<int>(registry_key.size()), item_id);
        }
    }

    tool.silk_touch = silk_touch > 0;
    co_return length > 0 && static_cast<size_t>(length) < sizeof(tool.item_argument);
}

wit::Task<void> execute_command(const Server &server, const char *command,
                                int length, size_t capacity) {
    if (length <= 0 || static_cast<size_t>(length) >= capacity) {
        co_return;
    }
    co_await server.ExecuteCommand(
        wit::string::from_view({command, static_cast<size_t>(length)}),
        {api::server::CommandSender::Console{}});
}

void spawn_break_effects(const Player &player, BlockPos position) {
    const std::tuple effect_position{
        static_cast<double>(position.x) + 0.5,
        static_cast<double>(position.y) + 0.5,
        static_cast<double>(position.z) + 0.5,
    };
    player.SpawnParticles(api::particles::Particle::kPoof, effect_position,
                          6, {0.25, 0.25, 0.25}, 0.025f);
    player.PlayCustomSoundAt(effect_position, "minecraft:block.stone.break",
                             api::sounds::SoundCategory::kBlocks, 0.4f, 1.1f);
}

wit::Task<void> mine_block(const World &world, const Server &server,
                           const Player &player, BlockPos position,
                           const char *dimension, const MiningTool &tool,
                           uint64_t world_age) {
    const auto block = world.GetBlock(position);
    const auto mined_name = block.name.get_view();

    char loot_command[512];
    const int loot_length = snprintf(
        loot_command, sizeof(loot_command),
        "execute in %s run loot spawn %.1f %.1f %.1f mine %d %d %d %s",
        dimension, static_cast<double>(position.x) + 0.5,
        static_cast<double>(position.y) + 0.5,
        static_cast<double>(position.z) + 0.5,
        position.x, position.y, position.z, tool.item_argument);
    co_await execute_command(server, loot_command, loot_length, sizeof(loot_command));

    // Calculate and spawn configured experience separately from item drops.
    const uint32_t experience = config.experience_for_block(
        mined_name, position, world_age, tool.silk_touch);
    if (experience > 0) {
        char command[256];
        const int length = snprintf(
            command, sizeof(command),
            "execute in %s run summon experience_orb %.1f %.1f %.1f {Value:%us}",
            dimension, static_cast<double>(position.x) + 0.5,
            static_cast<double>(position.y) + 0.5,
            static_cast<double>(position.z) + 0.5,
            static_cast<unsigned int>(experience));
        co_await execute_command(server, command, length, sizeof(command));
    }

    // Skip normal drops because the loot command already handled them.
    using api::world::BlockFlags;
    const auto flags = BlockFlags::kNotifyNeighbors | BlockFlags::kNotifyListeners |
                       BlockFlags::kSkipDrops;
    co_await world.SetBlockByName(position, wit::string::from_view("minecraft:air"), flags);
    spawn_break_effects(player, position);
}

wit::Task<void> mine_remaining_vein(const Server &server, const World &world,
                                    const Player &player, const Vein &vein) {
    MiningTool tool{};
    const auto dimension = world.GetDimension().to_string();
    if (dimension.empty() || dimension.size() >= 128 ||
        !(co_await read_mining_tool(player, tool))) {
        log("Could not read held tool or world dimension; leaving vein blocks intact");
        co_return;
    }

    const auto world_age = world.GetWorldAge();
    // The event's original block is handled by the server.
    for (size_t index = 1; index < vein.size; ++index) {
        co_await mine_block(world, server, player, vein.positions[index],
                            dimension.c_str(), tool, world_age);
    }
}

}

wit::Task<void> on_block_break(Server server, const api::event::Event &event) {
    // wit-bindgen 0.64.1 passes the imported borrow handle as the Event address.
    api::event::Event borrowed{wit::ResourceImportBase{
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(&event))}};
    if (!config.enabled()) {
        co_return;
    }
    const auto data = borrowed.GetBlockBreak();

    if (!data || data->cancelled || !data->player ||
        !config.is_block(data->block.get_view())) {
        co_return;
    }

    Vein vein{};
    if (!find_vein(data->target_world, data->block_pos, data->block.get_view(),
                   config.max_vein_blocks(), vein)) {
        log("Could not allocate vein search storage");
        co_return;
    }
    log_vein_size(vein.size);
    if (vein.size > 1) {
        co_await mine_remaining_vein(server, data->target_world, *data->player, vein);
    }
    free(vein.positions);
}
}
