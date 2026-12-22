"""Source checks that need neither OBS nor a compiler (run by CI):  python tools/check.py

- locale: en-US and ja-JP have the same keys and %1 placeholders, no duplicates, and every key used in src/ exists
- effects: every parameter / technique the C code asks for exists in the .effect file it loads
- scripts: .ps1 files with non-ASCII text start with a BOM (Windows PowerShell reads them as ANSI otherwise)
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
errors = []


def read(path):
    return path.read_text(encoding="utf-8-sig")


def load_locale(name):
    keys = {}
    for n, line in enumerate(read(ROOT / "data/locale" / name).splitlines(), 1):
        line = line.strip()
        if not line or line[0] in "#;":
            continue
        m = re.fullmatch(r'([^=\s]+)="(.*)"', line)
        if not m:
            errors.append(f"{name}:{n}: not a Key=\"text\" line")
            continue
        if m[1] in keys:
            errors.append(f"{name}:{n}: duplicate key {m[1]}")
        if not m[2].strip():
            errors.append(f"{name}:{n}: empty text for {m[1]}")
        keys[m[1]] = m[2]
    return keys


def check_locale(sources):
    en, ja = load_locale("en-US.ini"), load_locale("ja-JP.ini")
    for key in sorted(en.keys() ^ ja.keys()):
        errors.append(f"locale key {key} is missing in {'ja-JP' if key in en else 'en-US'}.ini")
    for key in sorted(en.keys() & ja.keys()):
        if sorted(re.findall(r"%\d", en[key])) != sorted(re.findall(r"%\d", ja[key])):
            errors.append(f"locale key {key}: different %1 placeholders in en-US and ja-JP")
    # keys passed through tables ({"Hotkey.Next", ...}) count too: any string that looks like one of our keys
    prefixes = {key.split(".")[0] for key in en if "." in key}
    used = set()
    for path, text in sources.items():
        direct = set(re.findall(r'(?:\bT_|obs_module_text)\(\s*"([^"]+)"\s*\)', text))
        table = {s for s in re.findall(r'"([A-Z]\w*(?:\.\w+)+)"', text) if s.split(".")[0] in prefixes}
        for key in sorted((direct | table) - en.keys()):
            errors.append(f"{path.relative_to(ROOT)}: locale key {key} does not exist")
        used |= direct | table
    return len(en), len(used)


def check_effects(sources):
    def effect(name):
        text = re.sub(r"//.*", "", read(ROOT / "data" / name))
        return (set(re.findall(r"\buniform\s+\w+\s+(\w+)", text)), set(re.findall(r"\btechnique\s+(\w+)", text)))

    blur = "effects/blur.effect"  # used by common.c on behalf of the filters
    count = 0
    for path, text in sources.items():
        files = set(re.findall(r'kg_load_effect\("([^"]+)"\)', text))
        if not files:
            continue
        params, techniques = {"image", "color"}, {"Draw", "Solid"}  # libobs' default / solid effects
        for f in files | {blur}:
            p, t = effect(f)
            params |= p
            techniques |= t
        for name in re.findall(r'gs_effect_get_param_by_name\([^,]+,\s*"([^"]+)"\)', text):
            count += 1
            if name not in params:
                errors.append(f"{path.relative_to(ROOT)}: effect parameter {name} is not in {', '.join(sorted(files))}")
        for name in re.findall(r'(?:gs_effect_loop|draw_with|kg_pass)\([^;{]*?"(\w+)"', text):
            if name not in techniques:
                errors.append(f"{path.relative_to(ROOT)}: technique {name} is not in {', '.join(sorted(files))}")
    return count


def check_scripts():
    for path in [*ROOT.glob("tools/*.ps1"), *ROOT.glob("test/*.ps1"), *ROOT.glob("installer/**/*.ps1")]:
        raw = path.read_bytes()
        if not raw.isascii() and not raw.startswith(b"\xef\xbb\xbf"):
            errors.append(f"{path.relative_to(ROOT)}: has non-ASCII text but no UTF-8 BOM")


sources = {p: read(p) for p in sorted((ROOT / "src").rglob("*")) if p.suffix in (".c", ".cpp", ".h", ".hpp")}
n_keys, n_used = check_locale(sources)
n_params = check_effects(sources)
check_scripts()
for e in errors:
    print("ERROR", e)
print(f"{n_keys} locale keys ({n_used} used by name), {n_params} effect parameters: {len(errors)} problem(s)")
sys.exit(1 if errors else 0)
