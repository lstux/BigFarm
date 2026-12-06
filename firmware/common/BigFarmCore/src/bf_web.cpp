#include "bf_web.h"

#include "bf_auth.h"
#include "bf_theme.h"

#include <vector>

#include "bf_system.h"

namespace bf {

struct NavLink {
  const char *href;
  const char *label;
};
static std::vector<NavLink> gNav;

void addNavLink(const char *href, const char *label) {
  NavLink l;
  l.href = href;
  l.label = label;
  if (strcmp(href, "/") == 0) {
    gNav.insert(gNav.begin(), l);  // la page d'accueil en premier
  } else {
    gNav.push_back(l);
  }
}

String htmlEscape(const String &s) {
  String out;
  out.reserve(s.length() + 8);
  for (size_t i = 0; i < s.length(); i++) {
    const char c = s[i];
    switch (c) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '"': out += "&quot;"; break;
      case '\'': out += "&#39;"; break;
      default: out += c;
    }
  }
  return out;
}

// Style commun ; les couleurs viennent du thème (variables CSS, voir bf_theme).
static const char kStyle[] PROGMEM = R"CSS(
*{box-sizing:border-box}
body{font-family:system-ui,-apple-system,"Segoe UI",sans-serif;margin:0;background:var(--bg);color:var(--text);line-height:1.45}
a{color:var(--accent)}
header{background:linear-gradient(120deg,var(--header1),var(--header2));color:#fff;padding:14px 16px 10px}
header .haut{display:flex;justify-content:space-between;align-items:center;gap:12px;max-width:900px;margin:auto}
header .marque{margin:0;font-size:.8em;letter-spacing:.08em;text-transform:uppercase;opacity:.85}
header h1{margin:2px 0 0;font-size:1.35em;font-weight:650}
header .motif{flex:0 0 auto;width:150px;height:60px;color:#fff;opacity:.92}
header .motif svg{width:100%;height:100%;display:block}
nav{display:flex;flex-wrap:wrap;gap:6px;max-width:900px;margin:10px auto 0}
nav a{color:#fff;text-decoration:none;font-size:.88em;padding:5px 12px;border-radius:99px;background:#ffffff22;border:1px solid #ffffff33}
nav a[aria-current=page]{background:#fff;color:var(--header2);font-weight:600}
main{padding:14px 16px 28px;max-width:900px;margin:auto}
section{background:var(--surface);border:1px solid var(--border);border-radius:14px;padding:12px 16px;margin:0 0 14px;box-shadow:0 1px 3px #0000000d}
h2{font-size:1.05em;margin:4px 0 10px;color:var(--text)}
h2:first-letter{text-transform:uppercase}
h3{font-size:1em}
table{border-collapse:collapse;width:100%;font-size:.92em}
th{text-align:left;font-weight:500;color:var(--muted);padding:4px 10px 4px 0;width:40%;vertical-align:top}
td{padding:4px 0;word-break:break-word}
td table th{width:auto}
button,input,select,textarea{font:inherit;padding:9px 13px;border-radius:10px;border:1px solid var(--border);background:var(--surface);color:var(--text)}
input:focus,select:focus,textarea:focus{outline:2px solid var(--accent);outline-offset:1px}
button,a.bouton{background:var(--accent);color:var(--accent-text);border:0;cursor:pointer;font-weight:600;text-decoration:none;display:inline-block}
button:hover,a.bouton:hover{filter:brightness(1.08)}
button.second,a.bouton.second{background:var(--surface2);color:var(--text)}
button.danger{background:var(--danger);color:#fff}
button:disabled{opacity:.5;cursor:default}
label{display:block;margin:10px 0 4px;color:var(--muted);font-size:.92em}
img{max-width:100%;border-radius:10px}
.err{color:var(--danger)}
.ok{color:var(--accent)}
.alerte{border-left:4px solid var(--danger)}
footer{max-width:900px;margin:auto;padding:0 16px 24px;color:var(--muted);font-size:.8em}
[hidden]{display:none!important}
)CSS";

String pageHeader(const String &title) {
  String h;
  h.reserve(4096);
  h += F("<!doctype html><html lang=\"fr\"><head><meta charset=\"utf-8\">"
         "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
         "<meta name=\"color-scheme\" content=\"light dark\"><title>");
  h += htmlEscape(title);
  h += F("</title><style>");
  h += theme::css();
  h += FPSTR(kStyle);
  h += F("</style></head><body><header><div class=\"haut\"><div><p class=\"marque\">BigFarm</p><h1>");
  h += htmlEscape(title);
  h += F("</h1></div><div class=\"motif\">");
  h += theme::current().motif;
  h += F("</div></div><nav aria-label=\"Pages du module\">");
  if (gNav.empty()) h += F("<a href=\"/\">Diagnostic</a>");
  for (size_t i = 0; i < gNav.size(); i++) {
    h += "<a href=\"";
    h += gNav[i].href;
    h += "\">";
    h += gNav[i].label;
    h += "</a>";
  }
  h += F("<a href=\"/wifi\">Réglages</a></nav></header>"
         "<script>document.querySelectorAll('nav a').forEach(function(a){if(a.getAttribute('href')==location.pathname)"
         "a.setAttribute('aria-current','page');});</script><main>");
  if (!auth::hasPassword()) {
    h += F("<section class=\"alerte\"><p class=\"err\">Aucun mot de passe BigFarm : ce module est ouvert à tout le réseau. "
           "<a href=\"/wifi#motdepasse\">En définir un</a> (le même sur tous les modules).</p></section>");
  }
  return h;
}

String pageFooter() {
  String f(F("</main><footer>"));
  f += htmlEscape(moduleId());
  f += F(" · firmware ");
  f += htmlEscape(firmwareVersion());
  f += F(" · thème ");
  f += theme::current().name;
  f += F(" · <a href=\"/api/diag\">JSON</a></footer></body></html>");
  return f;
}

static const char kDiagScript[] PROGMEM = R"JS(
<div id="d">Chargement…</div>
<script>
function esc(s){return String(s).replace(/[&<>"]/g,function(c){return{'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c];});}
function lab(k){return esc(k.replace(/_/g,' '));}
function cell(v){
  if(v===null||v===undefined)return '—';
  if(typeof v==='boolean')return v?'oui':'non';
  if(Array.isArray(v))return v.length?v.map(function(x){return typeof x==='object'?tbl(x):esc(x);}).join(', '):'—';
  if(typeof v==='object')return tbl(v);
  return esc(v);
}
function tbl(o){var h='<table>';for(var k in o)h+='<tr><th>'+lab(k)+'</th><td>'+cell(o[k])+'</td></tr>';return h+'</table>';}
function charger(){
  fetch('/api/diag').then(function(r){return r.json();}).then(function(d){
    var h='';
    for(var k in d)h+='<section><h2>'+lab(k)+'</h2>'+cell(d[k])+'</section>';
    document.getElementById('d').innerHTML=h;
  }).catch(function(e){document.getElementById('d').textContent='Erreur : '+e;});
}
charger();
</script>
)JS";

void sendDiagPage(WebServer &server, const char *extraHtml) {
  String page = pageHeader(String(moduleLabel()) + " — diagnostic");
  if (extraHtml != nullptr) page += extraHtml;
  page += F("<p><button onclick=\"charger()\">Actualiser</button></p>");
  page += FPSTR(kDiagScript);
  page += pageFooter();
  server.send(200, "text/html; charset=utf-8", page);
}

}  // namespace bf
