#!/usr/bin/env python3
"""Génère le site GitHub Pages à partir du README et des pages Markdown.

Réutilisable : copier tools/site/ et site.json dans un autre dépôt, adapter site.json.
  - README.md        -> index.html (page d'accueil)
  - docs/xxx.md      -> xxx.html
  - docs/<autre>     -> copié tel quel (images, pages HTML, json), sans le préfixe docs/
Les liens relatifs entre pages .md sont réécrits en .html ; un lien vers un fichier qui n'est pas
publié sur le site (code, dossiers…) pointe vers GitHub.

Thèmes : si themes/themes.json existe, le site reçoit theme.css et theme.js (couleurs, motif de
l'en-tête, choix du thème gardé dans le navigateur ; thème par défaut : "theme" de site.json).
Les pages HTML copiées depuis docs/ les reçoivent aussi (bandeau ajouté en haut).

Usage : python3 tools/site/build.py [dossier de sortie, défaut _site]
"""
import json, os, posixpath, re, shutil, sys
import markdown

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "_site"))
cfg = json.load(open(os.path.join(ROOT, "site.json"), encoding="utf-8"))
template = open(os.path.join(ROOT, "tools", "site", "template.html"), encoding="utf-8").read()
repo, branch = cfg["repo"], cfg.get("branch", "main")


def out_path(src):
    """Chemin de sortie (relatif à _site) d'un fichier source, ou None s'il n'est pas publié."""
    if src == cfg.get("home", "README.md"):
        return "index.html"
    if src.startswith("docs/"):
        rel = src[len("docs/"):]
        return rel[:-3] + ".html" if rel.endswith(".md") else rel
    return None


def published(src):
    return out_path(src) is not None and os.path.isfile(os.path.join(ROOT, src))


def github_url(src):
    kind = "tree" if os.path.isdir(os.path.join(ROOT, src)) else "blob"
    return f"https://github.com/{repo}/{kind}/{branch}/{src}"


def rewrite_links(html, src):
    here = posixpath.dirname(out_path(src))
    def fix(m):
        attr, url = m.group(1), m.group(2)
        if re.match(r"^([a-z][a-z0-9+.-]*:|#|//)", url, re.I):
            return m.group(0)
        path, _, frag = url.partition("#")
        if not path:
            return m.group(0)
        target = posixpath.normpath(posixpath.join(posixpath.dirname(src), path))
        suffix = ("#" + frag) if frag else ""
        if published(target):
            return f'{attr}="{posixpath.relpath(out_path(target), here or ".")}{suffix}"'
        return f'{attr}="{github_url(target)}{suffix}"'
    return re.sub(r'\b(href|src)="([^"]*)"', fix, html)


def nav_html(current_out, here):
    items = []
    for e in cfg["nav"]:
        o = out_path(e["src"])
        if o is None or not os.path.isfile(os.path.join(ROOT, e["src"])):
            continue
        cur = ' aria-current="page"' if o == current_out else ""
        items.append(f'<a href="{posixpath.relpath(o, here or ".")}"{cur}>{e["title"]}</a>')
    return "".join(items)


# ---------------------------------------------------------------------------
# Thèmes (themes/themes.json, partagé avec les modules)

THEMES_FILE = os.path.join(ROOT, "themes", "themes.json")
HAS_THEMES = os.path.isfile(THEMES_FILE)
VARS = ["bg", "surface", "surface2", "text", "muted", "accent", "accent2", "header1", "header2", "border", "danger"]


def _lum(h):
    c = [int(h[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    c = [x / 12.92 if x <= 0.03928 else ((x + 0.055) / 1.055) ** 2.4 for x in c]
    return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]


def _on(color):
    def ct(a, b):
        x, y = sorted([_lum(a), _lum(b)], reverse=True)
        return (x + 0.05) / (y + 0.05)
    return "#ffffff" if ct(color, "#ffffff") >= ct(color, "#14181a") else "#14181a"


def _vars(p):
    v = "".join(f"--{k}:{p[k]};" for k in VARS) + f"--accent-text:{_on(p['accent'])};"
    # Noms utilisés par les pages du guide de test et d'installation
    return v + "--card:var(--surface);--ink:var(--text);--soft:var(--muted);--line:var(--border);--code:var(--surface2);"


def theme_head(here):
    if not HAS_THEMES:
        return ""
    root = (posixpath.relpath(".", here) + "/") if here else ""
    return f'<link rel="stylesheet" href="{root}theme.css"><script src="{root}theme.js"></script>'


def write_theme_assets():
    if not HAS_THEMES:
        return
    data = json.load(open(THEMES_FILE, encoding="utf-8"))
    default = cfg.get("theme", data.get("defaut", data["themes"][0]["id"]))
    css, motifs, names = [], {}, {}
    for t in data["themes"]:
        sel = f':root[data-theme="{t["id"]}"]'
        if t["id"] == default:
            sel = ":root," + sel
        css.append(f'{sel}{{{_vars(t["clair"])}}}')
        css.append(f'@media (prefers-color-scheme:dark){{{sel}{{{_vars(t["sombre"])}}}}}')
        motifs[t["id"]] = open(os.path.join(ROOT, "themes", "motifs", t["id"] + ".svg"), encoding="utf-8").read().strip()
        names[t["id"]] = t["nom"]
    css.append("""
.bf-bandeau{background:linear-gradient(120deg,var(--header1),var(--header2));color:#fff;font:15px/1.4 system-ui,sans-serif}
.bf-bandeau .bf-in{max-width:820px;margin:auto;padding:8px 16px;display:flex;align-items:center;gap:12px}
.bf-bandeau a{color:#fff;font-weight:700;text-decoration:none;letter-spacing:.04em}
.bf-bandeau .bf-motif,[data-motif]{flex:0 0 auto;width:120px;height:48px;color:#fff;margin-left:auto}
[data-motif]{width:150px;height:60px}
.bf-bandeau svg,[data-motif] svg{width:100%;height:100%;display:block}
.bf-theme{display:inline-flex;align-items:center;gap:6px;font-size:13px;color:inherit}
.bf-theme select{font:inherit;font-size:13px;padding:3px 6px;border-radius:8px;border:1px solid #ffffff55;background:#ffffff22;color:#fff}
.bf-theme option{color:#111}
""")
    open(os.path.join(OUT, "theme.css"), "w", encoding="utf-8").write("\n".join(css))
    js = """(function(){
var THEMES=%s,NOMS=%s,DEF=%s,K='bigfarm.theme',id=null;
try{id=localStorage.getItem(K);}catch(e){}
if(!THEMES[id])id=DEF;
document.documentElement.setAttribute('data-theme',id);
function choix(){var l=document.createElement('label');l.className='bf-theme';l.textContent='Thème ';
  var s=document.createElement('select');Object.keys(NOMS).forEach(function(k){var o=document.createElement('option');o.value=k;o.textContent=NOMS[k];if(k===id)o.selected=true;s.appendChild(o);});
  s.onchange=function(){id=s.value;try{localStorage.setItem(K,id);}catch(e){}document.documentElement.setAttribute('data-theme',id);
    document.querySelectorAll('[data-motif],.bf-motif').forEach(function(m){m.innerHTML=THEMES[id];});};
  l.appendChild(s);return l;}
document.addEventListener('DOMContentLoaded',function(){
  var slot=document.querySelector('[data-choix-theme]'),motif=document.querySelector('[data-motif]');
  if(!slot){ // page sans en-tête du site : bandeau en haut
    var b=document.createElement('div');b.className='bf-bandeau';
    b.innerHTML='<div class="bf-in"><a href="'+(document.currentScript?'':'')+ROOT+'index.html">'+TITRE+'</a><span data-choix-theme></span><div class="bf-motif" aria-hidden="true"></div></div>';
    document.body.insertBefore(b,document.body.firstChild);slot=b.querySelector('[data-choix-theme]');motif=b.querySelector('.bf-motif');}
  slot.appendChild(choix());if(motif)motif.innerHTML=THEMES[id];
});
})();""" % (json.dumps(motifs, ensure_ascii=False), json.dumps(names, ensure_ascii=False), json.dumps(default),)
    js = js.replace("ROOT+", "(document.querySelector('script[src$=\"theme.js\"]').getAttribute('src').replace(/theme\\.js$/,''))+")
    js = js.replace("TITRE", json.dumps(cfg["title"]))
    open(os.path.join(OUT, "theme.js"), "w", encoding="utf-8").write(js)


def render(src):
    text = open(os.path.join(ROOT, src), encoding="utf-8").read()
    md = markdown.Markdown(extensions=["tables", "fenced_code", "toc", "attr_list", "sane_lists"])
    body = rewrite_links(md.convert(text), src)
    m = re.search(r"^#\s+(.+)$", text, re.M)
    title = m.group(1).strip() if m else cfg["title"]
    o = out_path(src)
    here = posixpath.dirname(o)
    page = (template.replace("{{PAGE_TITLE}}", f'{title} · {cfg["title"]}' if o != "index.html" else cfg["title"])
            .replace("{{TITLE}}", cfg["title"]).replace("{{TAGLINE}}", cfg.get("tagline", ""))
            .replace("{{ROOT}}", posixpath.relpath(".", here or ".") + "/" if here else "")
            .replace("{{THEME_HEAD}}", theme_head(here))
            .replace("{{NAV}}", nav_html(o, here)).replace("{{REPO}}", repo)
            .replace("{{EDIT_URL}}", f"https://github.com/{repo}/edit/{branch}/{src}")
            .replace("{{CONTENT}}", body))
    dest = os.path.join(OUT, o)
    os.makedirs(os.path.dirname(dest), exist_ok=True)
    open(dest, "w", encoding="utf-8").write(page)


shutil.rmtree(OUT, ignore_errors=True)
os.makedirs(OUT)
write_theme_assets()
pages = [cfg.get("home", "README.md")]
for base, _, files in os.walk(os.path.join(ROOT, "docs")):
    for f in sorted(files):
        src = os.path.relpath(os.path.join(base, f), ROOT).replace(os.sep, "/")
        if f.endswith(".md"):
            pages.append(src)
        else:
            dest = os.path.join(OUT, out_path(src))
            os.makedirs(os.path.dirname(dest), exist_ok=True)
            if f.endswith(".html") and HAS_THEMES:
                html = open(os.path.join(ROOT, src), encoding="utf-8").read()
                html = html.replace("</head>", theme_head(posixpath.dirname(out_path(src))) + "\n</head>", 1)
                open(dest, "w", encoding="utf-8").write(html)
            else:
                shutil.copy(os.path.join(ROOT, src), dest)
for src in pages:
    render(src)
print(f"{len(pages)} page(s) Markdown dans {OUT}")
