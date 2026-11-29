#!/usr/bin/env python3
"""Génère le site GitHub Pages à partir du README et des pages Markdown.

Réutilisable : copier tools/site/ et site.json dans un autre dépôt, adapter site.json.
  - README.md        -> index.html (page d'accueil)
  - docs/xxx.md      -> xxx.html
  - docs/<autre>     -> copié tel quel (images, pages HTML, json), sans le préfixe docs/
Les liens relatifs entre pages .md sont réécrits en .html ; un lien vers un fichier qui n'est pas
publié sur le site (code, dossiers…) pointe vers GitHub.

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
            .replace("{{NAV}}", nav_html(o, here)).replace("{{REPO}}", repo)
            .replace("{{EDIT_URL}}", f"https://github.com/{repo}/edit/{branch}/{src}")
            .replace("{{CONTENT}}", body))
    dest = os.path.join(OUT, o)
    os.makedirs(os.path.dirname(dest), exist_ok=True)
    open(dest, "w", encoding="utf-8").write(page)


shutil.rmtree(OUT, ignore_errors=True)
os.makedirs(OUT)
pages = [cfg.get("home", "README.md")]
for base, _, files in os.walk(os.path.join(ROOT, "docs")):
    for f in sorted(files):
        src = os.path.relpath(os.path.join(base, f), ROOT).replace(os.sep, "/")
        if f.endswith(".md"):
            pages.append(src)
        else:
            dest = os.path.join(OUT, out_path(src))
            os.makedirs(os.path.dirname(dest), exist_ok=True)
            shutil.copy(os.path.join(ROOT, src), dest)
for src in pages:
    render(src)
print(f"{len(pages)} page(s) Markdown dans {OUT}")
