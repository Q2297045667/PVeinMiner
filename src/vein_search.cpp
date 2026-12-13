#include "vein_search.hpp"
#include "config.hpp"
#include <algorithm>
#include <stdint.h>
#include <stdlib.h>

// I hated making this so much

namespace veinminer {
using pumpkin::plugin::common::BlockPos;
using pumpkin::plugin::world::World;

namespace {

// Remove the namespace and deepslate prefixes so matching ores share a family.
std::string_view ore_family_name(std::string_view block_name) {
    constexpr std::string_view namespace_prefix = "minecraft:";
    if (block_name.size() >= namespace_prefix.size()) {
        bool has_namespace = true;
        for (size_t index = 0; index < namespace_prefix.size(); ++index) {
            if (block_name[index] != namespace_prefix[index]) {
                has_namespace = false;
                break;
            }
        }
        if (has_namespace) {
            block_name = std::string_view(
                block_name.data() + namespace_prefix.size(),
                block_name.size() - namespace_prefix.size());
        }
    }

    constexpr std::string_view deepslate_prefix = "deepslate_";
    if (block_name.size() < deepslate_prefix.size()) {
        return block_name;
    }
    for (size_t index = 0; index < deepslate_prefix.size(); ++index) {
        if (block_name[index] != deepslate_prefix[index]) {
            return block_name;
        }
    }
    return std::string_view(block_name.data() + deepslate_prefix.size(),
                            block_name.size() - deepslate_prefix.size());
}

// Check if 2 coords are in the same position
bool same_position(BlockPos first, BlockPos second) {
    return first.x == second.x && first.y == second.y && first.z == second.z;
}

// Check if a specific block in a specific dimension is air.
bool is_air_at(const World &world, BlockPos position) {
    return world.GetBlock(position).is_air;
}
/*
    If a diagonal block is connected to our vein by air, then it counts as part of the vein.
    This is so hidden blocks aren't mined, but diagonal veins still are!
*/ 
bool has_air_bridge(const World &world,
                    BlockPos from,
                    int32_t dx, int32_t dy, int32_t dz) {
    if (dx != 0 && is_air_at(world, {from.x + dx, from.y, from.z})) {
        return true;
    }
    if (dy != 0 && is_air_at(world, {from.x, from.y + dy, from.z})) {
        return true;
    }
    if (dz != 0 && is_air_at(world, {from.x, from.y, from.z + dz})) {
        return true;
    }
    return false;
}

// Regular and deepslate variants belong to the same ore family.
bool is_matching_ore(const World &world,
                     BlockPos position,
                     std::string_view expected_family) {
    const auto block = world.GetBlock(position);
    const auto name = block.name.get_view();
    return config.is_block(name) && ore_family_name(name) == expected_family;
}

bool try_add_neighbor(const World &world,
                      Vein &vein,
                      BlockPos origin,
                      int32_t dx, int32_t dy, int32_t dz,
                      std::string_view expected_family) {
    // Count changed axes to distinguish adjacent blocks from diagonal blocks.
    const int changed_axes = (dx != 0) + (dy != 0) + (dz != 0);
    if (changed_axes == 0) {
        return false;
    }
    if (changed_axes > 1 && !has_air_bridge(world, origin, dx, dy, dz)) {
        return false;
    }

    const BlockPos neighbor{
        origin.x + dx, origin.y + dy, origin.z + dz};
    // Skip positions that have already been added to the vein.
    const auto end = vein.positions + vein.size;
    if (std::any_of(vein.positions, end,
                    [&neighbor](const auto &position) {
                        return same_position(position, neighbor);
                    })) {
        return false;
    }
    if (!is_matching_ore(world, neighbor, expected_family)) {
        return false;
    }

    if (vein.size == vein.capacity) {
        return false;
    }
    vein.positions[vein.size++] = neighbor;
    return true;
}

}

bool find_vein(const World &world,
               BlockPos start,
               std::string_view block_name,
               size_t max_blocks,
               Vein &vein) {
    vein.capacity = max_blocks;
    if (vein.capacity == 0 ||
        vein.capacity > SIZE_MAX / sizeof(*vein.positions)) {
        vein.capacity = 0;
        return false;
    }
    vein.positions = static_cast<BlockPos *>(
        malloc(vein.capacity * sizeof(*vein.positions)));
    if (!vein.positions) {
        vein.capacity = 0;
        return false;
    }

    vein.positions[vein.size++] = start;
    const auto expected_family = ore_family_name(block_name);
    const size_t limit = vein.capacity;

    for (size_t current = 0; current < vein.size && vein.size < limit; ++current) {
        const auto origin = vein.positions[current];
        for (int32_t dx = -1; dx <= 1 && vein.size < limit; ++dx) {
            for (int32_t dy = -1; dy <= 1 && vein.size < limit; ++dy) {
                for (int32_t dz = -1; dz <= 1 && vein.size < limit; ++dz) {
                    try_add_neighbor(world, vein, origin, dx, dy, dz, expected_family);
                }
            }
        }
    }
    return true;
}
}
