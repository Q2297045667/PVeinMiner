
<p align="center">
  <img src="./Assets/logo.png" width="120" alt="PVeinMiner Logo">
</p>

<h1 align="center">⛏️ PVeinMiner</h1>

<a href="https://market.pumpkinmc.org/plugin/Rb4MfId7-pveinminer" title="PumpkinMC: Marketplace">
  <img src="https://www.freewebtools.com/api/badge/PumpkinMC-Marketplace-fe7d37.svg?style=flat&labelColor=555" alt="PumpkinMC: Marketplace" decoding="async" loading="lazy">
</a>

Mine the whole vein on mining a single ore/block. Make the tedious mining experience to something satisfying and fun!

A Veinminer addon inspired by [Miraculixx's Veinminer](https://modrinth.com/datapack/veinminer) for PumpkinMC servers.

<img src="./Assets/1.gif" width="400">

> [!WARNING]
> This plugin is still in early development; expect bugs!

## Configuration

```yaml
# Set enabled to false to disable vein mining.
enabled: true
debug: false
language: en_us
max_vein_blocks: 128

blocks:
  "minecraft:ancient_debris":
    min: 0
    max: 0
  "minecraft:diamond_ore":
    min: 3
    max: 7
  "minecraft:deepslate_diamond_ore":
    min: 3
    max: 7
# ...
```
### Adding custom blocks

Let's add spruce logs as an example!

Append to the end of the file:

```yaml
"minecraft:spruce_log": # block id
    min: 0 # Minimum xp to drop
    max: 0 # Maximum xp to drop
```

## Translations

At startup PVeinMiner creates missing [English](Assets/lang/en_us.json) and [Simplified Chinese](Assets/lang/zh_cn.json) files in `plugins/data/pveinminer/lang/`. It leaves existing files untouched.

Players receive command replies in their current Minecraft language. Set `language: zh_cn` in `config.yml` to use Chinese for console replies and logs. The default is `en_us`. Command and permission descriptions use the server language at startup and require a restart to change.

To add a language, put a UTF-8 JSON file in `lang/` and run `/pveinminer reload`. A file can translate just a few messages. For example, `fr.json` can contain this entry.

```json
{
  "command.reload.success": "Configuration et traductions de PVeinMiner rechargées."
}
```

- Use a flat object with unique, case-sensitive keys and string values. Keep placeholders such as `{count}` and `{max}` in translated logs.
- Each key falls back independently. A player using `fr-CA` tries `fr_ca.json`, `fr.json`, `en_us.json`, then built-in English. Missing or empty values use the next match.
- Locale names ignore case and treat `-` and `_` alike. Use only one file per locale.
- Reload picks up additions, edits and deletions. If any file cannot be loaded, the log names the file and the previous translations stay active. The configuration still reloads. Missing bundled files are recreated only at startup.

## Contributing

Contributions are welcome! Feel free to submit pull requests or open issues to report bugs, suggest features, or share ideas.

## Technical details

See [Technical details](./Technical_details.md) for Pumpkin API 0.2.0 build and test instructions.

---------

Made with ❤️ by yousif51811 (Zerorifter)