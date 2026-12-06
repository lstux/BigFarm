#pragma once

#include <Arduino.h>

// Page d'accueil web de la centrale (entre pageHeader() et pageFooter()).
// Tout passe par la centrale : /cam/… est relayé vers la caméra, /telecharger construit les ZIP.
// Seul le flux en direct est lu directement sur la caméra (adresse et clé données par /cam/api/flux).
static const char kAppPageHtml[] PROGMEM = R"HTML(
<style>
select{font:inherit;padding:8px;border-radius:6px;border:1px solid #bbb;max-width:100%}
.ligne{display:flex;flex-wrap:wrap;gap:8px;align-items:center;margin:8px 0}
.msg{color:#1a7f5f;min-height:1.2em}.msg.err{color:#b3261e}
#vue img,#lecteur img,#photoVue img{display:block;width:100%;background:#000;min-height:120px}
.liste td{padding:6px 8px 6px 0;border-top:1px solid #eee;vertical-align:middle}
.liste button,.liste a.bouton{font-size:.85em;padding:5px 9px;margin:2px 4px 2px 0}
a.bouton{display:inline-block;background:#1fbf8f;color:#fff;border-radius:6px;padding:8px 12px;text-decoration:none}
.petit{color:#667;font-size:.85em}
form.reglages{display:grid;grid-template-columns:repeat(auto-fit,minmax(180px,1fr));gap:4px 12px}
form.reglages label{margin:6px 0 2px}form.reglages input,form.reglages select{width:100%;box-sizing:border-box}
</style>
<section><h2>Caméra</h2>
<p id="etat" class="petit">Recherche de la caméra…</p>
<div id="vue" hidden><img id="flux" alt="Flux de la caméra"></div>
<div class="ligne"><button id="bflux">Voir en direct</button><button id="bphoto">Prendre une photo</button>
<select id="res" aria-label="Résolution du flux et des photos"></select></div>
<p id="msgCam" class="msg"></p>
</section>

<section><h2>Timelapse</h2>
<p id="tlEtat">…</p>
<div class="ligne"><button id="tlNew">Nouvelle série</button><button id="tlResume" class="second">Reprendre la série</button><button id="tlStop" class="second">Arrêter</button></div>
<form id="tlForm" class="reglages">
<div><label for="tlInt">Intervalle</label><select id="tlInt" name="intervalle_s"></select></div>
<div><label for="tlRes">Résolution du timelapse</label><select id="tlRes" name="resolution"></select></div>
<div><label for="tlDeb">Début (vide : toute la journée)</label><input id="tlDeb" name="debut" type="time"></div>
<div><label for="tlFin">Fin</label><input id="tlFin" name="fin" type="time"></div>
<div><label for="tlQ">Qualité JPEG (4 = meilleure, 63 = plus légère)</label><input id="tlQ" name="qualite" type="number" min="4" max="63"></div>
<div><label>&nbsp;</label><button type="submit">Enregistrer les réglages</button></div>
</form>
<p id="tlMsg" class="msg"></p>
</section>

<section><h2>Séries</h2>
<p id="serEtat" class="petit"></p>
<table id="series" class="liste"></table>
<div id="lecteur" hidden><h3 id="lecTitre"></h3><img id="lecImg" alt="Image de la série">
<input id="lecPos" type="range" min="0" value="0" style="width:100%;box-sizing:border-box" aria-label="Position dans la série">
<div class="ligne"><button id="lecPlay">Lecture</button><span id="lecInfo" class="petit"></span><button id="lecFermer" class="second">Fermer</button></div></div>
</section>

<section><h2>Photos</h2>
<p class="ligne"><a class="bouton" href="/telecharger?photos=1">Tout télécharger (ZIP)</a><span id="phEtat" class="petit"></span></p>
<table id="photos" class="liste"></table>
<div id="photoVue" hidden><img id="photoImg" alt="Photo"><p class="ligne"><button id="photoFermer" class="second">Fermer</button></p></div>
</section>

<script>
(function(){
var $=function(i){return document.getElementById(i);};
var INTERVALLES=[10,20,30,60,120,300,600,900,1800,3600,7200,10800,21600,43200,86400];
function duree(s){if(s<60)return s+' s';if(s<3600)return Math.floor(s/60)+' min'+(s%60?' '+s%60+' s':'');return Math.floor(s/3600)+' h'+(s%3600?' '+Math.floor(s%3600/60)+' min':'');}
function esc(t){return String(t).replace(/[&<>"]/g,function(c){return {'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c];});}
function msg(el,t,err){el.textContent=t||'';el.className='msg'+(err?' err':'');}
function api(chemin,donnees){
  var o={cache:'no-store'};
  if(donnees){o.method='POST';o.body=new URLSearchParams(donnees);}
  return fetch(chemin,o).then(function(r){return r.text().then(function(t){var j={};try{j=JSON.parse(t);}catch(e){j={erreur:t||('code '+r.status)};}
    if(!r.ok)throw new Error(j.erreur||('code '+r.status));return j;});});
}

// --- Caméra
var enDirect=false;
function etatCentrale(){api('/api/centrale').then(function(c){
  $('etat').textContent=c.trouvee?('Caméra '+(c.identifiant||'')+' à '+c.adresse+(c.firmware?' · firmware '+c.firmware:'')+(c.message?' · '+c.message:''))
    :('Caméra introuvable'+(c.message?' : '+c.message:'')+'. Vérifier qu\'elle est allumée et sur le même réseau.');
}).catch(function(e){$('etat').textContent='Centrale : '+e.message;});}
$('bflux').onclick=function(){
  if(enDirect){$('flux').removeAttribute('src');$('vue').hidden=true;enDirect=false;$('bflux').textContent='Voir en direct';return;}
  api('/cam/api/flux').then(function(f){$('flux').src=f.url+(f.url.indexOf('?')<0?'?':'&')+'t='+Date.now();$('vue').hidden=false;enDirect=true;$('bflux').textContent='Arrêter le direct';})
    .catch(function(e){msg($('msgCam'),'Flux : '+e.message,true);});
};
$('bphoto').onclick=function(){msg($('msgCam'),'Photo en cours…');
  api('/cam/api/photo',{}).then(function(p){msg($('msgCam'),'Photo enregistrée : '+(p.nom||''));chargerPhotos();})
    .catch(function(e){msg($('msgCam'),'Photo : '+e.message,true);});};
function remplirResolutions(sel,liste,courante){sel.innerHTML='';
  liste.slice().reverse().forEach(function(r){var o=document.createElement('option');o.value=r.id;o.textContent=r.nom;if(r.id==courante)o.selected=true;sel.appendChild(o);});}
var resolutions=[];
function chargerCamera(){return api('/cam/api/camera').then(function(c){resolutions=c.resolutions||[];
  remplirResolutions($('res'),resolutions,c.reglages?c.reglages.resolution:-1);}).catch(function(e){msg($('msgCam'),'Réglages : '+e.message,true);});}
$('res').onchange=function(){api('/cam/api/camera',{resolution:$('res').value}).then(function(){msg($('msgCam'),'Résolution changée.');})
  .catch(function(e){msg($('msgCam'),'Résolution : '+e.message,true);});};

// --- Timelapse
var modifie=false;
['tlInt','tlRes','tlDeb','tlFin','tlQ'].forEach(function(i){$(i).addEventListener('input',function(){modifie=true;});});
function afficherTimelapse(t){var e=t.etat||{},r=t.reglages||{};
  var s=(e.actif?'En marche':'Arrêté')+(e.etat&&e.etat!=='arrêté'?' · '+e.etat:'');
  if(e.serie)s+=' — série '+e.serie+', '+e.images+' image'+(e.images>1?'s':'');
  if(e.derniere_heure)s+=' — dernière : '+e.derniere_heure+(e.derniere_taille?' ('+e.derniere_taille+')':'');
  if(e.actif&&e.prochaine_dans_s!=null)s+=' — prochaine dans '+duree(e.prochaine_dans_s);
  if(e.espace_libre)s+=' — carte : '+e.espace_libre+' libres';
  if(e.derniere_erreur)s+=' — erreur : '+e.derniere_erreur;
  $('tlEtat').textContent=s;
  $('tlNew').hidden=!!e.actif;$('tlResume').hidden=!!e.actif||!e.serie;$('tlStop').hidden=!e.actif;
  if(!modifie){var sel=$('tlInt');sel.innerHTML='';var v=r.intervalle_s,liste=INTERVALLES.slice();if(liste.indexOf(v)<0&&v)liste.push(v);
    liste.sort(function(a,b){return a-b;}).forEach(function(x){var o=document.createElement('option');o.value=x;o.textContent=duree(x);if(x===v)o.selected=true;sel.appendChild(o);});
    remplirResolutions($('tlRes'),resolutions,r.resolution);$('tlDeb').value=r.debut||'';$('tlFin').value=r.fin||'';$('tlQ').value=r.qualite||'';}
}
function chargerTimelapse(){return api('/cam/api/timelapse').then(afficherTimelapse).catch(function(e){$('tlEtat').textContent='Timelapse : '+e.message;});}
function commande(chemin,texte){msg($('tlMsg'),texte);api(chemin,{}).then(function(t){afficherTimelapse(t);msg($('tlMsg'),'Fait.');chargerSeries();})
  .catch(function(e){msg($('tlMsg'),e.message,true);});}
$('tlNew').onclick=function(){commande('/cam/api/timelapse/demarrer','Démarrage d\'une nouvelle série…');};
$('tlResume').onclick=function(){commande('/cam/api/timelapse/reprendre','Reprise…');};
$('tlStop').onclick=function(){commande('/cam/api/timelapse/arreter','Arrêt…');};
$('tlForm').onsubmit=function(ev){ev.preventDefault();
  if(!!$('tlDeb').value!==!!$('tlFin').value){msg($('tlMsg'),'Plage horaire : remplir le début et la fin, ou aucun des deux.',true);return;}
  var d={intervalle_s:$('tlInt').value,debut:$('tlDeb').value,fin:$('tlFin').value,qualite:$('tlQ').value};
  if($('tlRes').value!=='')d.resolution=$('tlRes').value;
  msg($('tlMsg'),'Envoi…');api('/cam/api/timelapse',d).then(function(t){modifie=false;afficherTimelapse(t);msg($('tlMsg'),'Réglages enregistrés.');})
    .catch(function(e){msg($('tlMsg'),e.message,true);});};

// --- Séries
function chargerSeries(){return api('/cam/api/timelapse/series').then(function(r){
  var l=r.series||[];$('serEtat').textContent=r.disponible===false?'Pas de carte microSD dans la caméra.':(l.length?l.length+' série(s)':'Aucune série')+(r.espace_libre?' · '+r.espace_libre+' libres':'');
  $('series').innerHTML=l.map(function(s){var n=encodeURIComponent(s.nom);
    return '<tr><td><b>'+esc(s.nom)+'</b>'+(s.en_cours?' (en cours)':'')+'<br><span class="petit">'+s.images+' images · '+esc(s.taille)+'</span></td><td>'
     +'<button data-voir="'+esc(s.nom)+'">Voir</button><a class="bouton" href="/telecharger?serie='+n+'">ZIP</a>'
     +(s.en_cours?'':'<button class="second" data-suppr="'+esc(s.nom)+'">Supprimer</button>')+'</td></tr>';}).join('');
}).catch(function(e){$('serEtat').textContent='Séries : '+e.message;});}
$('series').onclick=function(ev){var b=ev.target;
  if(b.dataset.voir)ouvrirSerie(b.dataset.voir);
  if(b.dataset.suppr&&confirm('Supprimer la série '+b.dataset.suppr+' et toutes ses images ?'))
    api('/cam/api/timelapse/supprimer',{serie:b.dataset.suppr}).then(chargerSeries).catch(function(e){alert(e.message);});};
var lecSerie='',lecImages=[],lecture=false,lecTimer=null;
function lecAfficher(i){if(!lecImages.length)return;$('lecPos').value=i;
  $('lecImg').src='/cam/tl?serie='+encodeURIComponent(lecSerie)+'&nom='+encodeURIComponent(lecImages[i]);
  $('lecInfo').textContent=(+i+1)+' / '+lecImages.length+' · '+lecImages[i];}
function ouvrirSerie(nom){lecArret();lecSerie=nom;$('lecTitre').textContent='Série '+nom;$('lecteur').hidden=false;$('lecInfo').textContent='Chargement…';
  api('/cam/api/timelapse/images?serie='+encodeURIComponent(nom)).then(function(r){lecImages=r.images||[];$('lecPos').max=Math.max(0,lecImages.length-1);
    if(lecImages.length)lecAfficher(lecImages.length-1);else $('lecInfo').textContent='Série vide';$('lecteur').scrollIntoView({behavior:'smooth'});})
    .catch(function(e){$('lecInfo').textContent=e.message;});}
function lecArret(){lecture=false;if(lecTimer){clearTimeout(lecTimer);lecTimer=null;}$('lecPlay').textContent='Lecture';}
$('lecPos').oninput=function(){lecArret();lecAfficher(this.value);};
$('lecPlay').onclick=function(){if(lecture){lecArret();return;}var i=+$('lecPos').value+1;if(i>=lecImages.length)i=0;
  lecture=true;$('lecPlay').textContent='Pause';lecAfficher(i);};
// Image suivante une fois la précédente affichée (une seule requête à la fois vers la caméra).
$('lecImg').onload=function(){if(!lecture)return;var i=+$('lecPos').value+1;if(i>=lecImages.length){lecArret();return;}
  lecTimer=setTimeout(function(){lecTimer=null;if(lecture)lecAfficher(i);},250);};
$('lecFermer').onclick=function(){lecArret();$('lecteur').hidden=true;$('lecImg').removeAttribute('src');};

// --- Photos
function chargerPhotos(){return api('/cam/api/photos').then(function(r){var l=r.photos||[];
  $('phEtat').textContent=r.disponible===false?'Pas de carte microSD dans la caméra.':(r.nombre||l.length)+' photo(s)'+(r.espace_libre?' · '+r.espace_libre+' libres':'');
  $('photos').innerHTML=l.map(function(p){var n=encodeURIComponent(p.nom);
    return '<tr><td>'+esc(p.nom)+'<br><span class="petit">'+esc(p.taille)+'</span></td><td><button data-voir="'+esc(p.nom)+'">Voir</button>'
     +'<a class="bouton" href="/cam/photo?nom='+n+'&telecharger=1">Télécharger</a><button class="second" data-suppr="'+esc(p.nom)+'">Supprimer</button></td></tr>';}).join('');
}).catch(function(e){$('phEtat').textContent='Photos : '+e.message;});}
$('photos').onclick=function(ev){var b=ev.target;
  if(b.dataset.voir){$('photoImg').src='/cam/photo?nom='+encodeURIComponent(b.dataset.voir);$('photoVue').hidden=false;$('photoVue').scrollIntoView({behavior:'smooth'});}
  if(b.dataset.suppr&&confirm('Supprimer la photo '+b.dataset.suppr+' ?'))
    api('/cam/api/photos/supprimer',{nom:b.dataset.suppr}).then(chargerPhotos).catch(function(e){alert(e.message);});};
$('photoFermer').onclick=function(){$('photoVue').hidden=true;$('photoImg').removeAttribute('src');};

// Démarrage : une requête à la fois vers la caméra, puis l'état du timelapse toutes les 5 s.
etatCentrale();
chargerCamera().then(chargerTimelapse).then(chargerSeries).then(chargerPhotos);
setInterval(function(){if(!document.hidden){chargerTimelapse();etatCentrale();}},5000);
})();
</script>
)HTML";
