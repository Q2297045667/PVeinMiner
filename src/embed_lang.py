"""Check the bundled translations and emit the C++ table for the Wasm build."""

import json
import re
from pathlib import Path


def messages(pairs):
    entries = dict(pairs)
    if len(entries) != len(pairs):
        raise ValueError("Duplicate translation key")
    return entries


def placeholders(value):
    return set(re.findall(r"\{[a-z_]+\}", value))


directory = Path(__file__).resolve().parents[1] / "Assets" / "lang"
packs = {}
for path in sorted(directory.glob("*.json")):
    if not re.fullmatch(r"[a-z0-9]+(_[a-z0-9]+)*", path.stem) or len(path.stem) > 32:
        raise SystemExit(f"Invalid bundled locale: {path.name}")
    source = path.read_text(encoding="utf-8")
    try:
        entries = json.loads(source, object_pairs_hook=messages)
    except ValueError as error:
        raise SystemExit(f"{path.name}: {error}")
    if not isinstance(entries, dict) or not 0 < len(entries) <= 256 or len(source.encode()) > 65536:
        raise SystemExit(f"Invalid language pack or size: {path.name}")
    for key, value in entries.items():
        if not key or not isinstance(value, str) or not value or "\0" in key + value:
            raise SystemExit(f"Invalid entry for {key} in {path.name}")
        (key + value).encode("utf-8")  # Reject unpaired Unicode surrogates.
    packs[path.stem] = entries
    print(f'{{"{path.stem}", {json.dumps(source, ensure_ascii=False)}}},')

english = packs["en_us"]
for locale, entries in packs.items():
    if entries.keys() != english.keys():
        raise SystemExit(f"Translation keys differ from en_us.json in {locale}.json")
    for key, value in entries.items():
        if placeholders(value) != placeholders(english[key]):
            raise SystemExit(f"Invalid placeholders for {key} in {locale}.json")
