#!/usr/bin/env python3
"""Thèmes BigFarm : vérifie les contrastes et génère le code des modules.

Source : themes/themes.json et themes/motifs/<id>.svg.
Sortie : firmware/common/BigFarmCore/src/bf_theme_data.h (à committer).
Le site (tools/site/build.py) lit directement themes/themes.json.

Usage : python3 tools/themes/gen.py   (échoue si un contraste est insuffisant)
"""
import json, os, re, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
KEYS = ["bg", "surface", "surface2", "text", "muted", "accent", "accent2", "header1", "header2", "border", "danger"]


def rgb(h):
    h = h.lstrip("#")
    return [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]


def lum(h):
    c = [x / 12.92 if x <= 0.03928 else ((x + 0.055) / 1.055) ** 2.4 for x in rgb(h)]
    return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]


def contrast(a, b):
    la, lb = sorted([lum(a), lum(b)], reverse=True)
    return (la + 0.05) / (lb + 0.05)


def on(color):
    """Texte lisible sur `color` : blanc ou presque noir."""
    return "#ffffff" if contrast(color, "#ffffff") >= contrast(color, "#14181a") else "#14181a"


def load():
    d = json.load(open(os.path.join(ROOT, "themes", "themes.json"), encoding="utf-8"))
    for t in d["themes"]:
        for mode in ("clair", "sombre"):
            p = t[mode]
            for k in KEYS:
                if not re.fullmatch(r"#[0-9a-fA-F]{6}", p.get(k, "")):
                    raise SystemExit(f"{t['id']}/{mode} : couleur « {k} » manquante ou invalide")
            p["accentText"] = on(p["accent"])
            p["headerText"] = "#ffffff"
        t["motif"] = open(os.path.join(ROOT, "themes", "motifs", t["id"] + ".svg"), encoding="utf-8").read().strip()
    return d


def check(d):
    errors = []
    rules = [("text", "bg", 7.0), ("text", "surface", 7.0), ("muted", "surface", 4.5), ("muted", "bg", 4.5),
             ("accentText", "accent", 4.5), ("headerText", "header1", 3.0), ("headerText", "header2", 3.0),
             ("accent", "surface", 3.0), ("danger", "surface", 4.5), ("text", "surface2", 7.0)]
    for t in d["themes"]:
        for mode in ("clair", "sombre"):
            p = t[mode]
            for a, b, need in rules:
                c = contrast(p[a], p[b])
                if c < need:
                    errors.append(f"{t['id']}/{mode} : {a} sur {b} = {c:.2f} (minimum {need})")
    return errors


def cstr(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "") + '"'


def generate(d):
    keys = KEYS + ["accentText"]
    out = ["// Fichier généré par tools/themes/gen.py depuis themes/ : ne pas modifier à la main.",
           "#pragma once", "", "#include <Arduino.h>", "", "namespace bf {", "namespace theme {", "",
           "enum Color : uint8_t { " + ", ".join(f"C_{k.upper()}" for k in keys) + ", C_COUNT };",
           "", "struct Data {", "  const char *id;", "  const char *name;", "  uint32_t light[C_COUNT];",
           "  uint32_t dark[C_COUNT];", "  const char *motif;  // SVG en ligne", "};", ""]
    out += ["extern const char kDefaultId[];", "extern const Data kThemes[];", "extern const size_t kThemeCount;", "",
            "}  // namespace theme", "}  // namespace bf", ""]
    inc = ["// Fichier généré par tools/themes/gen.py depuis themes/ : ne pas modifier à la main.",
           "// Inclus seulement par bf_theme.cpp.", ""]
    inc.append(f'const char kDefaultId[] = "{d["defaut"]}";')
    inc.append("const Data kThemes[] = {")
    for t in d["themes"]:
        def arr(p):
            return "{" + ", ".join("0x" + p[k].lstrip("#").upper() for k in keys) + "}"
        inc.append(f'    {{"{t["id"]}", {cstr(t["nom"])}, {arr(t["clair"])}, {arr(t["sombre"])},')
        inc.append(f'     {cstr(t["motif"])}}},')
    inc += ["};", "const size_t kThemeCount = sizeof(kThemes) / sizeof(kThemes[0]);", ""]
    open(os.path.join(ROOT, "firmware", "common", "BigFarmCore", "src", "bf_theme_data.inc"), "w", encoding="utf-8").write("\n".join(inc))
    path = os.path.join(ROOT, "firmware", "common", "BigFarmCore", "src", "bf_theme_data.h")
    open(path, "w", encoding="utf-8").write("\n".join(out))
    return path


if __name__ == "__main__":
    data = load()
    errs = check(data)
    for e in errs:
        print("contraste insuffisant :", e)
    if errs:
        sys.exit(1)
    print("contrastes OK ;", generate(data))
