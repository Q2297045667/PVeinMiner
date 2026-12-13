# Technical details

PVeinMiner is a PumpkinMC plugin written in C++. It listens for block-break events and mines the rest of a connected ore vein for the player.

## How the code is split up

- `src/main.cpp` sets up the plugin, registers the reload command, and listens for block-break events.
- `src/config.cpp` reads the config file, keeps the block list, and calculates experience drops.
- `src/i18n.cpp` loads language files and looks up messages. `src/lang_json.cpp` reads flat JSON objects with UTF-8 string values.
- `src/vein_search.cpp` searches around the block the player broke and returns the connected blocks.
- `src/veinminer.cpp` reads the held tool, spawns drops and experience, removes the extra blocks, and plays the break effects.

## How vein search works

The search starts at the block from the event and checks all 26 positions around each ore it finds. A neighbor is added if it is in the configured block list and belongs to the same ore family.

Minecraft's `minecraft:` namespace is ignored for family matching. The `deepslate_` prefix is ignored too, so regular and deepslate versions of the same ore can join one vein.

Face-adjacent blocks are added directly. Diagonal blocks are added when at least one of the blocks between them is air. This lets exposed diagonal ores count without connecting ores hidden behind solid blocks.

The positions are stored on the heap for the duration of the search. `max_vein_blocks` defaults to 128 and has no fixed plugin limit. Set it to a positive whole number. Very large values can use a lot of memory, and the search stops if the requested allocation is too large or fails.

## What happens when a block is broken

The event handler returns early if vein mining is disabled, the event was cancelled or has no player, or the block is not in the configured list. It then searches for the connected blocks.

The block that triggered the event is left to normal Minecraft mining. For each other block, the plugin:

1. Reads the block ID and creates a loot command using the player's held tool.
2. Includes Fortune and Silk Touch levels in that command when the tool has them.
3. Calculates configured experience for the block and spawns an experience orb when the result is above zero.
4. Replaces the block with air while skipping its normal drops, since the loot command already handled them.
5. Plays the block-break particles and sound.

The loot and experience commands run as the console in the block's dimension. Experience is based on the configured min and max values, the world age, and the block position. This makes the result repeatable for a given world age and position. Silk Touch blocks do not give extra experience.

## Configuration

The plugin creates `config.yml` in its data folder the first time it runs. The default vein size is 128. Set it to any positive whole number that fits the platform's `size_t` type:

```yaml
enabled: true
debug: false
language: en_us
max_vein_blocks: 128

blocks:
  "minecraft:diamond_ore":
    min: 3
    max: 7
  "minecraft:deepslate_diamond_ore":
    min: 3
    max: 7
```

Only blocks in the `blocks` list can start or join a vein. A block entry has a minimum and maximum experience value. Both must be present, and the minimum must not be greater than the maximum.

The block table can hold up to 64 entries. Adding a custom `blocks` list replaces the default list, so keep the default entries in the file if you still want those ores enabled. Block IDs can be written with or without the `minecraft:` namespace.

Experience values are limited to 32767. The config reader supports the settings shown above and the older `ore=block_id,min,max` format. It reads a small YAML-like format; it is not a general YAML parser.

## Reload command

Use `/pveinminer reload` to read the config file and [translations](Readme.md#translations) again. The command requires the `pveinminer:reload` permission, which defaults to operator permission level two.

The plugin reads language files only at startup and on reload. It replaces the active catalog after all files have parsed successfully. The loader accepts up to 256 files, 64 KiB and 256 messages per file, and 4 MiB in total. A locale name may contain up to 32 ASCII letters, digits, hyphens and underscores, with separators between groups.

## Build

PVeinMiner targets Pumpkin 0.3.0+26.4-26.70 and its `pumpkin:plugin@0.2.0` interface.
Use the C++ bindings from [pumpkin-api-c at ccdecd4](https://github.com/Pumpkin-MC/pumpkin-api-c/tree/ccdecd4690730e107417bc408f9b16543d3574ce) and put [WASI SDK 34](https://github.com/WebAssembly/wasi-sdk/releases/tag/wasi-sdk-34) on `PATH`. SDK 35 enables cooperative threading that Pumpkin 0.3.0 cannot load.

Unpack the [C++ API archive](https://github.com/Pumpkin-MC/pumpkin-api-c/releases/tag/CI) as `../pumpkin-api` or set `PUMPKIN_API_DIR` to the directory containing `include/pumpkin_api.hpp` and `lib/libpumpkin-api-cpp.a`. If the CI release has moved on, build the pinned bindings from source with `wit-bindgen` 0.64.1 and GNU Make.

```sh
git clone https://github.com/Pumpkin-MC/pumpkin-api-c ../pumpkin-api-c
git -C ../pumpkin-api-c checkout ccdecd4690730e107417bc408f9b16543d3574ce
git -C ../pumpkin-api-c submodule update --init
make -C ../pumpkin-api-c install
export PUMPKIN_API_DIR="$PWD/../pumpkin-api-c/install"
```

The build also requires Python 3.6 or newer. `src/embed_lang.py` checks that the bundled files in `Assets/lang/` have the same keys and placeholders as `en_us.json` and embeds them in the plugin. Server operators only need the Wasm file.

From the plugin directory, run `sh src/build.sh` to produce the WASIp3 component `src/pveinminer.wasm`. To verify the build, run `wasm-tools validate src/pveinminer.wasm` and inspect the imports with `wasm-tools component wit src/pveinminer.wasm`.

## Testing

Run `sh tests/i18n.sh` with a native C++23 compiler to check JSON parsing, language selection, file updates, error recovery and log formatting. The script uses a temporary directory. The test intentionally rejects malformed JSON, duplicate locales and oversized files.

Install the component in Pumpkin's `plugins` directory with `fs.read.data` and `fs.write.data` allowed. Start the server, run `pveinminer reload` and check for `PVeinMiner config and translations reloaded.`.

As an operator, switch the client language to Simplified Chinese and run `/pveinminer reload`. Check for `PVeinMiner 配置和翻译已重载。`. Edit `command.reload.success` in `zh_cn.json` and run the command again. The new message should appear without reconnecting.

In Survival, use a diamond pickaxe on a diamond ore next to deepslate diamond ore and iron ore. Both diamond blocks should break and the iron ore should remain.
