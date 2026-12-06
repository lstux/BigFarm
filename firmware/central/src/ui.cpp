#include "ui.h"

#include <BigFarmCore.h>
#include <WiFi.h>

#include "camera_view.h"
#include "display.h"

namespace ui {

static lv_color_t themed(bf::theme::Color c) { return lv_color_hex(bf::theme::screen(c)); }
lv_color_t colorBg() { return themed(bf::theme::C_BG); }
lv_color_t colorBar() { return themed(bf::theme::C_HEADER1); }
lv_color_t colorCard() { return themed(bf::theme::C_SURFACE); }
lv_color_t colorCard2() { return themed(bf::theme::C_SURFACE2); }
lv_color_t colorAccent() { return themed(bf::theme::C_ACCENT); }
lv_color_t colorAccentText() { return themed(bf::theme::C_ACCENTTEXT); }
lv_color_t colorAccent2() { return themed(bf::theme::C_ACCENT2); }
lv_color_t colorWarning() { return lv_color_hex(0xF0A500); }
lv_color_t colorError() { return themed(bf::theme::C_DANGER); }
lv_color_t colorText() { return themed(bf::theme::C_TEXT); }
lv_color_t colorMuted() { return themed(bf::theme::C_MUTED); }

void styleSecondary(lv_obj_t *button) {
  lv_obj_set_style_bg_color(button, colorCard2(), 0);
  lv_obj_set_style_text_color(button, colorText(), 0);
}

static const lv_coord_t kTopH = 44;
static const lv_coord_t kNavH = 64;
static const lv_coord_t kW = 480;
static const lv_coord_t kContentH = 480 - kTopH - kNavH;

static lv_obj_t *gSplash = nullptr;
static lv_obj_t *gPages[PAGE_COUNT] = {nullptr};
static lv_obj_t *gNavBtns[PAGE_COUNT] = {nullptr};
static Page gCurrent = PAGE_HOME;

// Barre d'état
static lv_obj_t *gClock = nullptr;
static lv_obj_t *gWifiIcon = nullptr;
static lv_obj_t *gWifiText = nullptr;

// Accueil
static lv_obj_t *gHomeCamera = nullptr;
static lv_obj_t *gHomeModules = nullptr;
static lv_obj_t *gHomeAlerts = nullptr;

// Modules
static lv_obj_t *gModulesList = nullptr;

// Réglages
static lv_obj_t *gSetWifi = nullptr;
static lv_obj_t *gSetSystem = nullptr;
static lv_obj_t *gRotBtns[4] = {nullptr};
static lv_obj_t *gRebootBox = nullptr;
static lv_obj_t *gBrightLabel = nullptr;

// Saisie de texte, panneau d'information
static lv_obj_t *gInput = nullptr;
static lv_obj_t *gInputTa = nullptr;
static TextDoneFn gInputDone = nullptr;
static lv_obj_t *gOverlay = nullptr;
static Actions gActions;

void setActions(const Actions &actions) { gActions = actions; }

// ---------------------------------------------------------------------------
// Outils

lv_obj_t *makeCard(lv_obj_t *parent, lv_coord_t w, lv_coord_t h) {
  lv_obj_t *c = lv_obj_create(parent);
  lv_obj_set_size(c, w, h);
  lv_obj_set_style_bg_color(c, colorCard(), 0);
  lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(c, 0, 0);
  lv_obj_set_style_radius(c, 10, 0);
  lv_obj_set_style_pad_all(c, 10, 0);
  lv_obj_set_style_pad_row(c, 4, 0);
  lv_obj_set_style_pad_column(c, 8, 0);
  lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
  return c;
}

lv_obj_t *makeLabel(lv_obj_t *parent, const char *text, const lv_font_t *font, lv_color_t color) {
  lv_obj_t *l = lv_label_create(parent);
  lv_label_set_text(l, text);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, color, 0);
  return l;
}

static lv_obj_t *makeWrapLabel(lv_obj_t *parent, const char *text, const lv_font_t *font, lv_color_t color,
                               lv_coord_t width) {
  lv_obj_t *l = makeLabel(parent, text, font, color);
  lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(l, width);
  return l;
}

static lv_obj_t *makeColumn(lv_obj_t *card) {
  lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
  return card;
}

static lv_obj_t *makeButton(lv_obj_t *parent, const char *text, lv_event_cb_t cb, void *userData) {
  lv_obj_t *b = lv_btn_create(parent);
  lv_obj_set_style_bg_color(b, colorAccent(), 0);
  lv_obj_set_style_text_color(b, colorAccentText(), 0);
  lv_obj_set_style_radius(b, 10, 0);
  lv_obj_t *l = lv_label_create(b);
  lv_label_set_text(l, text);
  lv_obj_set_style_text_font(l, &bf_font_18, 0);
  lv_obj_center(l);
  if (cb != nullptr) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, userData);
  return b;
}

// ---------------------------------------------------------------------------
// Démarrage

void showSplash(const char *message) {
  if (gSplash == nullptr) {
    lv_obj_t *scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, colorBg(), 0);
    gSplash = lv_obj_create(scr);
    lv_obj_set_size(gSplash, kW, 480);
    lv_obj_set_style_bg_color(gSplash, colorBg(), 0);
    lv_obj_set_style_border_width(gSplash, 0, 0);
    lv_obj_t *t = makeLabel(gSplash, "BIGFARM", &bf_font_32, colorAccent());
    lv_obj_align(t, LV_ALIGN_CENTER, 0, -30);
    lv_obj_t *m = makeLabel(gSplash, "", &bf_font_18, colorMuted());
    lv_obj_align(m, LV_ALIGN_CENTER, 0, 20);
    lv_obj_set_user_data(gSplash, m);
  }
  lv_obj_t *m = static_cast<lv_obj_t *>(lv_obj_get_user_data(gSplash));
  lv_label_set_text(m, message);
  lv_obj_align(m, LV_ALIGN_CENTER, 0, 20);
  lv_refr_now(nullptr);  // affichage immédiat : la suite du démarrage peut bloquer
}

// ---------------------------------------------------------------------------
// Navigation

static void navCb(lv_event_t *e) {
  const intptr_t page = reinterpret_cast<intptr_t>(lv_event_get_user_data(e));
  showPage(static_cast<Page>(page));
}

void showPage(Page page) {
  if (page >= PAGE_COUNT) return;
  gCurrent = page;
  for (int i = 0; i < PAGE_COUNT; i++) {
    if (gPages[i] == nullptr) continue;
    if (i == page) {
      lv_obj_clear_flag(gPages[i], LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_state(gNavBtns[i], LV_STATE_CHECKED);
    } else {
      lv_obj_add_flag(gPages[i], LV_OBJ_FLAG_HIDDEN);
      lv_obj_clear_state(gNavBtns[i], LV_STATE_CHECKED);
    }
  }
}

Page currentPage() { return gCurrent; }
lv_obj_t *pageContainer(Page page) { return page < PAGE_COUNT ? gPages[page] : nullptr; }
lv_obj_t *homeCameraCard() { return gHomeCamera; }
lv_obj_t *modulesList() { return gModulesList; }

static void buildTopBar(lv_obj_t *scr) {
  lv_obj_t *bar = lv_obj_create(scr);
  lv_obj_set_size(bar, kW, kTopH);
  lv_obj_align(bar, LV_ALIGN_TOP_MID, 0, 0);
  lv_obj_set_style_bg_color(bar, colorBar(), 0);
  // Liseré de la couleur du thème sous la barre.
  lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
  lv_obj_set_style_border_color(bar, colorAccent2(), 0);
  lv_obj_set_style_border_width(bar, 3, 0);
  lv_obj_set_style_radius(bar, 0, 0);
  lv_obj_set_style_pad_hor(bar, 14, 0);
  lv_obj_set_style_pad_ver(bar, 0, 0);
  lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *title = makeLabel(bar, "BIGFARM", &bf_font_18, colorAccent());
  lv_obj_align(title, LV_ALIGN_LEFT_MID, 0, 0);

  gWifiText = makeLabel(bar, "", &bf_font_14, colorMuted());
  lv_obj_align(gWifiText, LV_ALIGN_RIGHT_MID, 0, 0);
  gWifiIcon = makeLabel(bar, LV_SYMBOL_WIFI, &bf_font_18, colorMuted());
  lv_obj_align_to(gWifiIcon, gWifiText, LV_ALIGN_OUT_LEFT_MID, -6, 0);

  gClock = makeLabel(bar, "--:--", &bf_font_18, colorText());
  lv_obj_align(gClock, LV_ALIGN_CENTER, 0, 0);
}

static void buildNavBar(lv_obj_t *scr) {
  static const char *const kIcons[PAGE_COUNT] = {LV_SYMBOL_HOME,  LV_SYMBOL_VIDEO, LV_SYMBOL_TINT,
                                                 LV_SYMBOL_POWER, LV_SYMBOL_LIST,  LV_SYMBOL_SETTINGS};
  static const char *const kNames[PAGE_COUNT] = {"Accueil", "Caméra", "Mesures", "Commandes", "Modules", "Réglages"};

  lv_obj_t *bar = lv_obj_create(scr);
  lv_obj_set_size(bar, kW, kNavH);
  lv_obj_align(bar, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_obj_set_style_bg_color(bar, colorBar(), 0);
  lv_obj_set_style_border_width(bar, 0, 0);
  lv_obj_set_style_radius(bar, 0, 0);
  lv_obj_set_style_pad_all(bar, 0, 0);
  lv_obj_set_style_pad_column(bar, 0, 0);
  lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);

  for (int i = 0; i < PAGE_COUNT; i++) {
    lv_obj_t *b = lv_btn_create(bar);
    lv_obj_set_size(b, kW / PAGE_COUNT, kNavH);
    lv_obj_set_style_radius(b, 0, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_set_style_pad_row(b, 2, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(b, colorCard(), LV_STATE_CHECKED);
    lv_obj_set_style_text_color(b, colorMuted(), 0);
    lv_obj_set_style_text_color(b, colorAccent(), LV_STATE_CHECKED);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_t *icon = lv_label_create(b);
    lv_label_set_text(icon, kIcons[i]);
    lv_obj_set_style_text_font(icon, &bf_font_24, 0);
    lv_obj_t *name = lv_label_create(b);
    lv_label_set_text(name, kNames[i]);
    lv_obj_set_style_text_font(name, &bf_font_14, 0);
    lv_obj_set_style_text_letter_space(name, -1, 0);  // « Commandes » tient dans 80 px
    lv_obj_add_event_cb(b, navCb, LV_EVENT_CLICKED, reinterpret_cast<void *>(static_cast<intptr_t>(i)));
    gNavBtns[i] = b;
  }
}

static lv_obj_t *buildPage(lv_obj_t *scr) {
  lv_obj_t *p = lv_obj_create(scr);
  lv_obj_set_size(p, kW, kContentH);
  lv_obj_align(p, LV_ALIGN_TOP_MID, 0, kTopH);
  lv_obj_set_style_bg_color(p, colorBg(), 0);
  lv_obj_set_style_border_width(p, 0, 0);
  lv_obj_set_style_radius(p, 0, 0);
  lv_obj_set_style_pad_all(p, 12, 0);
  lv_obj_set_style_pad_row(p, 10, 0);
  lv_obj_set_style_pad_column(p, 10, 0);
  lv_obj_set_flex_flow(p, LV_FLEX_FLOW_ROW_WRAP);
  lv_obj_set_scroll_dir(p, LV_DIR_VER);
  lv_obj_add_flag(p, LV_OBJ_FLAG_HIDDEN);
  return p;
}

static lv_obj_t *pageTitle(lv_obj_t *page, const char *text) {
  lv_obj_t *t = makeLabel(page, text, &bf_font_24, colorText());
  lv_obj_set_width(t, kW - 24);
  return t;
}

// ---------------------------------------------------------------------------
// Pages

static void openCameraCb(lv_event_t *) { showPage(PAGE_CAMERA); }

static lv_obj_t *valueCard(lv_obj_t *parent, const char *name, const char *value, const char *sub,
                           lv_coord_t w, lv_coord_t h) {
  lv_obj_t *c = makeColumn(makeCard(parent, w, h));
  makeLabel(c, name, &bf_font_14, colorMuted());
  lv_obj_t *v = makeLabel(c, value, &bf_font_32, colorText());
  if (sub != nullptr) makeLabel(c, sub, &bf_font_14, colorMuted());
  return v;
}

static void buildHome(lv_obj_t *p) {
  pageTitle(p, "MES PLANTES");
  const lv_coord_t half = (kW - 24 - 10) / 2;
  valueCard(p, "Température", "— °C", "aucun capteur", half, 100);
  valueCard(p, "Humidité", "— %", "aucun capteur", half, 100);

  gHomeCamera = makeCard(p, kW - 24, 120);
  lv_obj_t *camTitle = makeLabel(gHomeCamera, LV_SYMBOL_VIDEO "  Caméra", &bf_font_18, colorText());
  lv_obj_align(camTitle, LV_ALIGN_TOP_LEFT, 0, 0);
  lv_obj_t *camState = makeLabel(gHomeCamera, "Non configurée", &bf_font_14, colorMuted());
  lv_obj_align(camState, LV_ALIGN_TOP_LEFT, 0, 30);
  lv_obj_set_user_data(gHomeCamera, camState);
  lv_obj_t *open = makeButton(gHomeCamera, "Ouvrir", openCameraCb, nullptr);
  lv_obj_align(open, LV_ALIGN_BOTTOM_LEFT, 0, 0);
  camview::buildHome(gHomeCamera);

  lv_obj_t *mods = makeCard(p, half, 64);
  makeLabel(mods, "Modules", &bf_font_14, colorMuted());
  gHomeModules = makeLabel(mods, "1/1", &bf_font_24, colorText());
  lv_obj_align(gHomeModules, LV_ALIGN_RIGHT_MID, 0, 0);
  lv_obj_t *alerts = makeCard(p, half, 64);
  makeLabel(alerts, "Alertes", &bf_font_14, colorMuted());
  gHomeAlerts = makeLabel(alerts, "0", &bf_font_24, colorText());
  lv_obj_align(gHomeAlerts, LV_ALIGN_RIGHT_MID, 0, 0);
}

static void buildMeasures(lv_obj_t *p) {
  pageTitle(p, "MESURES");
  lv_obj_t *c = makeColumn(makeCard(p, kW - 24, 150));
  makeLabel(c, LV_SYMBOL_TINT "  Aucun module de mesure", &bf_font_18, colorText());
  makeWrapLabel(c,
                "Les mesures (température, humidité, substrat…) apparaîtront ici dès qu'un module de mesure "
                "sera connecté.",
                &bf_font_14, colorMuted(), kW - 48);
}

static void buildCommands(lv_obj_t *p) {
  pageTitle(p, "COMMANDES");
  static const char *const kOutputs[3] = {"Sortie 1 (L1)", "Sortie 2 (L2)", "Sortie 3 (L3)"};
  for (int i = 0; i < 3; i++) {
    lv_obj_t *c = makeCard(p, kW - 24, 64);
    lv_obj_t *n = makeLabel(c, kOutputs[i], &bf_font_18, colorText());
    lv_obj_align(n, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_t *s = makeLabel(c, "Désactivée : carte à valider", &bf_font_14, colorWarning());
    lv_obj_align(s, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    lv_obj_t *sw = lv_switch_create(c);
    lv_obj_add_state(sw, LV_STATE_DISABLED);
    lv_obj_align(sw, LV_ALIGN_RIGHT_MID, 0, 0);
  }
  makeWrapLabel(p,
                LV_SYMBOL_WARNING " Les sorties secteur restent coupées tant que la carte fille n'est pas "
                                  "identifiée électriquement.",
                &bf_font_14, colorMuted(), kW - 24);
}

static void buildModules(lv_obj_t *p) {
  pageTitle(p, "MODULES");
  gModulesList = lv_obj_create(p);
  lv_obj_set_size(gModulesList, kW - 24, LV_SIZE_CONTENT);
  lv_obj_set_style_bg_opa(gModulesList, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(gModulesList, 0, 0);
  lv_obj_set_style_pad_all(gModulesList, 0, 0);
  lv_obj_set_style_pad_row(gModulesList, 10, 0);
  lv_obj_set_flex_flow(gModulesList, LV_FLEX_FLOW_COLUMN);
  lv_obj_clear_flag(gModulesList, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *c = makeColumn(makeCard(gModulesList, kW - 24, LV_SIZE_CONTENT));
  makeLabel(c, LV_SYMBOL_HOME "  BigFarm Central", &bf_font_18, colorText());
  String line = String("Cette centrale · en ligne · ") + bf::firmwareVersion();
  makeLabel(c, line.c_str(), &bf_font_14, colorAccent());
  makeLabel(c, bf::moduleId().c_str(), &bf_font_14, colorMuted());

  camview::buildModuleCard(gModulesList);
}

static void setBrightLabel(int v) {
  if (gBrightLabel == nullptr) return;
  char buf[24];
  snprintf(buf, sizeof buf, "Luminosité : %d %%", v);
  lv_label_set_text(gBrightLabel, buf);
}

static void brightnessCb(lv_event_t *e) {
  lv_obj_t *slider = lv_event_get_target(e);
  const int v = lv_slider_get_value(slider);
  setBrightLabel(v);
  if (lv_event_get_code(e) == LV_EVENT_RELEASED) {
    display::setBrightness(static_cast<uint8_t>(v));  // enregistré au relâchement
  } else {
    display::previewBrightness(static_cast<uint8_t>(v));
  }
}

static void wifiPanelCb(lv_event_t *) {
  if (gActions.openWifiPanel) gActions.openWifiPanel();
}

static void renameDone(const char *text) {
  if (gActions.rename == nullptr) return;
  if (gActions.rename(text)) {
    showOverlay("Nom sur le réseau", "Nouveau nom enregistré.\nRedémarrage…", -1);
  } else {
    showMessage("Nom invalide", "Lettres minuscules, chiffres et tirets seulement, 32 caractères au plus, "
                                "sans tiret au début ni à la fin.");
  }
}

// Mot de passe BigFarm : saisie puis confirmation.
static String gPassFirst;

static void passConfirmDone(const char *text) {
  const String first = gPassFirst;
  gPassFirst = "";
  if (first != text) {
    showMessage("Mot de passe BigFarm", "Les deux saisies sont différentes : rien n'a changé.");
    return;
  }
  if (gActions.setPassword == nullptr || !gActions.setPassword(text)) {
    showMessage("Mot de passe BigFarm", "Mot de passe invalide : 8 à 63 caractères, sans accents.");
    return;
  }
  showOverlay("Mot de passe BigFarm", "Enregistré. Mettre le même sur chaque module.\nRedémarrage…", -1);
}

static void passFirstDone(const char *text) {
  gPassFirst = text;
  openTextInput("Confirmer le mot de passe", "Saisir à nouveau le mot de passe BigFarm", "", true, 63,
                passConfirmDone);
}

static void passwordCb(lv_event_t *) {
  openTextInput("Mot de passe BigFarm",
                "Le même sur tous les modules : il protège leurs pages, et la centrale s'en sert pour les piloter. "
                "8 caractères au moins.",
                "", true, 63, passFirstDone);
}

static void renameCb(lv_event_t *) {
  openTextInput("Nom sur le réseau", "Joignable ensuite sur http://<nom>.local/ (vide = nom par défaut)",
                bf::hostName().c_str(), false, 32, renameDone);
}

static void updateRotationButtons() {
  static const uint16_t kDeg[4] = {0, 90, 180, 270};
  for (int i = 0; i < 4; i++) {
    if (gRotBtns[i] == nullptr) continue;
    if (display::rotation() == kDeg[i]) {
      lv_obj_add_state(gRotBtns[i], LV_STATE_CHECKED);
    } else {
      lv_obj_clear_state(gRotBtns[i], LV_STATE_CHECKED);
    }
  }
}

static void rotationCb(lv_event_t *e) {
  const intptr_t deg = reinterpret_cast<intptr_t>(lv_event_get_user_data(e));
  display::setRotation(static_cast<uint16_t>(deg));
  updateRotationButtons();
}

static void rebootAnswerCb(lv_event_t *e) {
  lv_obj_t *box = lv_event_get_current_target(e);
  const uint16_t btn = lv_msgbox_get_active_btn(box);
  if (btn == 0) {
    ESP.restart();
  }
  lv_msgbox_close(box);
  gRebootBox = nullptr;
}

static void rebootCb(lv_event_t *) {
  if (gRebootBox != nullptr) return;
  static const char *btns[] = {"Redémarrer", "Annuler", ""};
  gRebootBox = lv_msgbox_create(nullptr, "Redémarrer", "Redémarrer la centrale maintenant ?", btns, false);
  lv_obj_set_width(gRebootBox, 360);
  lv_obj_center(gRebootBox);
  lv_obj_add_event_cb(gRebootBox, rebootAnswerCb, LV_EVENT_VALUE_CHANGED, nullptr);
}

// Thème : liste plein écran ; le choix enregistre le thème puis la centrale redémarre.
static lv_obj_t *gThemeLabel = nullptr;
static lv_obj_t *gThemeMenu = nullptr;

static void updateThemeLabel() {
  if (gThemeLabel == nullptr || gActions.themeName == nullptr || gActions.themeCurrent == nullptr) return;
  String t = String("Thème : ") + gActions.themeName(gActions.themeCurrent()) +
             "\nAussi sur les pages web, et imposé aux modules pilotés par la centrale.";
  lv_label_set_text(gThemeLabel, t.c_str());
}

static void themeCloseCb(lv_event_t *) {
  if (gThemeMenu != nullptr) lv_obj_del(gThemeMenu);
  gThemeMenu = nullptr;
}

static void themePickCb(lv_event_t *e) {
  const int i = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
  themeCloseCb(nullptr);
  if (gActions.themeCurrent && i == gActions.themeCurrent()) return;
  if (gActions.setTheme == nullptr) return;
  showOverlay("Apparence", "Nouveau thème enregistré.\nRedémarrage…", -1);
  gActions.setTheme(i);
}

static void themeMenuCb(lv_event_t *) {
  if (gThemeMenu != nullptr || gActions.themeCount == nullptr) return;
  gThemeMenu = lv_obj_create(lv_layer_top());
  lv_obj_set_size(gThemeMenu, kW, 480);
  lv_obj_set_style_bg_color(gThemeMenu, colorBg(), 0);
  lv_obj_set_style_border_width(gThemeMenu, 0, 0);
  lv_obj_set_style_radius(gThemeMenu, 0, 0);
  lv_obj_set_style_pad_all(gThemeMenu, 12, 0);
  lv_obj_set_style_pad_row(gThemeMenu, 8, 0);
  lv_obj_set_flex_flow(gThemeMenu, LV_FLEX_FLOW_COLUMN);
  makeLabel(gThemeMenu, LV_SYMBOL_IMAGE "  Thème", &bf_font_24, colorText());
  const int n = gActions.themeCount();
  const int cur = gActions.themeCurrent ? gActions.themeCurrent() : -1;
  for (int i = 0; i < n; i++) {
    String label = (i == cur ? String(LV_SYMBOL_OK "  ") : String("     ")) + gActions.themeName(i);
    lv_obj_t *b = makeButton(gThemeMenu, label.c_str(), themePickCb, reinterpret_cast<void *>(static_cast<intptr_t>(i)));
    lv_obj_set_size(b, kW - 24, 44);
    if (i != cur) styleSecondary(b);
    lv_obj_t *l = lv_obj_get_child(b, 0);
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 8, 0);
  }
  lv_obj_t *c = makeButton(gThemeMenu, "Annuler", themeCloseCb, nullptr);
  lv_obj_set_size(c, kW - 24, 44);
  styleSecondary(c);
}

static void buildSettings(lv_obj_t *p) {
  pageTitle(p, "RÉGLAGES");

  lv_obj_t *wifi = makeColumn(makeCard(p, kW - 24, LV_SIZE_CONTENT));
  makeLabel(wifi, LV_SYMBOL_WIFI "  Wi-Fi", &bf_font_18, colorText());
  gSetWifi = makeWrapLabel(wifi, "", &bf_font_14, colorMuted(), kW - 48);
  makeButton(wifi, LV_SYMBOL_WIFI " Changer de réseau", wifiPanelCb, nullptr);
  makeButton(wifi, LV_SYMBOL_EDIT " Mot de passe BigFarm", passwordCb, nullptr);

  lv_obj_t *scr = makeColumn(makeCard(p, kW - 24, LV_SIZE_CONTENT));
  makeLabel(scr, LV_SYMBOL_IMAGE "  Écran", &bf_font_18, colorText());
  gBrightLabel = makeLabel(scr, "", &bf_font_14, colorMuted());
  lv_obj_t *slider = lv_slider_create(scr);
  lv_obj_set_width(slider, kW - 80);
  lv_slider_set_range(slider, 5, 100);
  lv_slider_set_value(slider, display::brightness(), LV_ANIM_OFF);
  setBrightLabel(display::brightness());
  lv_obj_add_event_cb(slider, brightnessCb, LV_EVENT_VALUE_CHANGED, nullptr);
  lv_obj_add_event_cb(slider, brightnessCb, LV_EVENT_RELEASED, nullptr);
  makeLabel(scr, "Rotation", &bf_font_14, colorMuted());
  lv_obj_t *row = lv_obj_create(scr);
  lv_obj_set_size(row, kW - 48, LV_SIZE_CONTENT);
  lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(row, 0, 0);
  lv_obj_set_style_pad_all(row, 0, 0);
  lv_obj_set_style_pad_column(row, 8, 0);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
  static const char *const kRot[4] = {"0°", "90°", "180°", "270°"};
  static const uint16_t kDeg[4] = {0, 90, 180, 270};
  for (int i = 0; i < 4; i++) {
    lv_obj_t *b = makeButton(row, kRot[i], rotationCb, reinterpret_cast<void *>(static_cast<intptr_t>(kDeg[i])));
    lv_obj_set_width(b, 92);
    styleSecondary(b);
    lv_obj_set_style_bg_color(b, colorAccent(), LV_STATE_CHECKED);
    lv_obj_set_style_text_color(b, colorAccentText(), LV_STATE_CHECKED);
    gRotBtns[i] = b;
  }
  updateRotationButtons();

  lv_obj_t *look = makeColumn(makeCard(p, kW - 24, LV_SIZE_CONTENT));
  makeLabel(look, LV_SYMBOL_IMAGE "  Apparence", &bf_font_18, colorText());
  gThemeLabel = makeWrapLabel(look, "", &bf_font_14, colorMuted(), kW - 48);
  makeButton(look, LV_SYMBOL_EDIT " Changer de thème", themeMenuCb, nullptr);
  updateThemeLabel();

  lv_obj_t *sys = makeColumn(makeCard(p, kW - 24, LV_SIZE_CONTENT));
  makeLabel(sys, LV_SYMBOL_SETTINGS "  Système", &bf_font_18, colorText());
  gSetSystem = makeWrapLabel(sys, "", &bf_font_14, colorMuted(), kW - 48);
  makeButton(sys, LV_SYMBOL_EDIT " Renommer", renameCb, nullptr);
  lv_obj_t *reboot = makeButton(sys, LV_SYMBOL_REFRESH " Redémarrer", rebootCb, nullptr);
  styleSecondary(reboot);
  lv_obj_set_style_text_color(reboot, colorError(), 0);
}

// ---------------------------------------------------------------------------

void begin() {
  lv_disp_t *disp = lv_disp_get_default();
  lv_theme_t *th = lv_theme_default_init(disp, colorAccent(), colorWarning(), true, &bf_font_18);
  lv_disp_set_theme(disp, th);

  if (gSplash != nullptr) {
    lv_obj_del(gSplash);
    gSplash = nullptr;
  }
  lv_obj_t *scr = lv_scr_act();
  lv_obj_set_style_bg_color(scr, colorBg(), 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  buildTopBar(scr);
  for (int i = 0; i < PAGE_COUNT; i++) gPages[i] = buildPage(scr);
  buildNavBar(scr);

  buildHome(gPages[PAGE_HOME]);
  camview::buildPage(gPages[PAGE_CAMERA]);
  buildMeasures(gPages[PAGE_MEASURES]);
  buildCommands(gPages[PAGE_COMMANDS]);
  buildModules(gPages[PAGE_MODULES]);
  buildSettings(gPages[PAGE_SETTINGS]);

  showPage(PAGE_HOME);
  tick();
}

void setModuleCounts(uint8_t online, uint8_t total) {
  if (gHomeModules == nullptr) return;
  char buf[12];
  snprintf(buf, sizeof buf, "%u/%u", online, total);
  lv_label_set_text(gHomeModules, buf);
}

static String uptimeText() {
  const uint32_t s = millis() / 1000;
  char buf[24];
  snprintf(buf, sizeof buf, "%luj %02luh%02lu", static_cast<unsigned long>(s / 86400),
           static_cast<unsigned long>((s / 3600) % 24), static_cast<unsigned long>((s / 60) % 60));
  return String(buf);
}

void tick() {
  // Heure
  if (gClock != nullptr) {
    if (bf::timeValid()) {
      const time_t t = time(nullptr);
      struct tm tm;
      localtime_r(&t, &tm);
      char buf[8];
      strftime(buf, sizeof buf, "%H:%M", &tm);
      lv_label_set_text(gClock, buf);
    } else {
      lv_label_set_text(gClock, "--:--");
    }
  }

  // Wi-Fi
  const bool connected = WiFi.status() == WL_CONNECTED;
  const wifi_mode_t mode = WiFi.getMode();
  const bool ap = (mode == WIFI_AP || mode == WIFI_AP_STA);
  if (gWifiIcon != nullptr) {
    lv_color_t c = connected ? colorAccent() : (ap ? colorWarning() : colorMuted());
    lv_obj_set_style_text_color(gWifiIcon, c, 0);
    lv_label_set_text(gWifiText, connected ? "En ligne" : (ap ? "Configuration" : "Hors ligne"));
    lv_obj_align_to(gWifiIcon, gWifiText, LV_ALIGN_OUT_LEFT_MID, -6, 0);
  }

  if (gPages[PAGE_SETTINGS] != nullptr && gSetWifi != nullptr) {
    String w;
    if (connected) {
      w = "Réseau : " + WiFi.SSID() + "\nAdresse : " + WiFi.localIP().toString() + "\nSignal : " +
          String(WiFi.RSSI()) + " dBm\nWeb : http://" + bf::hostName() + ".local/";
    } else {
      w = "Non connecté.";
    }
    if (ap) {
      w += "\n\nPoint d'accès de configuration :\n" + WiFi.softAPSSID() + "  (mot de passe bigfarm-setup)\n" +
           "puis http://" + WiFi.softAPIP().toString() + "/wifi";
    }
    if (gActions.hasPassword) {
      w += gActions.hasPassword() ? "\nMot de passe BigFarm : défini"
                                  : "\nMot de passe BigFarm : aucun (modules ouverts à tout le réseau)";
    }
    lv_label_set_text(gSetWifi, w.c_str());

    String s = "Nom sur le réseau : " + bf::hostName() + ".local\nIdentifiant : " + bf::moduleId() + "\nFirmware : " + String(bf::firmwareVersion()) +
               "\nHeure : " + bf::nowText() + "\nEn marche depuis : " + uptimeText() +
               "\nMémoire libre : " + bf::humanBytes(ESP.getFreeHeap()) + " interne, " +
               bf::humanBytes(ESP.getFreePsram()) + " PSRAM";
    lv_label_set_text(gSetSystem, s.c_str());
  }
  (void)gHomeAlerts;
}

// ---------------------------------------------------------------------------
// Clavier AZERTY (minuscules / majuscules) ; le mode « 1# » reste celui de LVGL.

#define BF_KB_FLAGS (LV_BTNMATRIX_CTRL_NO_REPEAT | LV_BTNMATRIX_CTRL_CLICK_TRIG | LV_BTNMATRIX_CTRL_CHECKED)
#define BF_KB_KEY(w) (LV_BTNMATRIX_CTRL_POPOVER | (w))

static const char *kAzertyLower[] = {"1#", "a", "z", "e", "r", "t", "y", "u", "i", "o", "p", LV_SYMBOL_BACKSPACE, "\n",
                                     "ABC", "q", "s", "d", "f", "g", "h", "j", "k", "l", "m", LV_SYMBOL_NEW_LINE, "\n",
                                     "_", "-", "w", "x", "c", "v", "b", "n", ".", ",", "@", "\n",
                                     LV_SYMBOL_KEYBOARD, LV_SYMBOL_LEFT, " ", LV_SYMBOL_RIGHT, LV_SYMBOL_OK, ""};
static const char *kAzertyUpper[] = {"1#", "A", "Z", "E", "R", "T", "Y", "U", "I", "O", "P", LV_SYMBOL_BACKSPACE, "\n",
                                     "abc", "Q", "S", "D", "F", "G", "H", "J", "K", "L", "M", LV_SYMBOL_NEW_LINE, "\n",
                                     "_", "-", "W", "X", "C", "V", "B", "N", ".", ",", "@", "\n",
                                     LV_SYMBOL_KEYBOARD, LV_SYMBOL_LEFT, " ", LV_SYMBOL_RIGHT, LV_SYMBOL_OK, ""};
static const lv_btnmatrix_ctrl_t kAzertyCtrl[] = {
    // ligne 1 : 1# + 10 lettres + effacer
    BF_KB_FLAGS | 5, BF_KB_KEY(4), BF_KB_KEY(4), BF_KB_KEY(4), BF_KB_KEY(4), BF_KB_KEY(4), BF_KB_KEY(4),
    BF_KB_KEY(4), BF_KB_KEY(4), BF_KB_KEY(4), BF_KB_KEY(4), LV_BTNMATRIX_CTRL_CHECKED | 7,
    // ligne 2 : ABC + 10 lettres + entrée
    BF_KB_FLAGS | 5, BF_KB_KEY(4), BF_KB_KEY(4), BF_KB_KEY(4), BF_KB_KEY(4), BF_KB_KEY(4), BF_KB_KEY(4),
    BF_KB_KEY(4), BF_KB_KEY(4), BF_KB_KEY(4), BF_KB_KEY(4), LV_BTNMATRIX_CTRL_CHECKED | 7,
    // ligne 3 : _ - + 6 lettres + . , @
    LV_BTNMATRIX_CTRL_CHECKED | BF_KB_KEY(1), LV_BTNMATRIX_CTRL_CHECKED | BF_KB_KEY(1), BF_KB_KEY(1), BF_KB_KEY(1),
    BF_KB_KEY(1), BF_KB_KEY(1), BF_KB_KEY(1), BF_KB_KEY(1), LV_BTNMATRIX_CTRL_CHECKED | BF_KB_KEY(1),
    LV_BTNMATRIX_CTRL_CHECKED | BF_KB_KEY(1), LV_BTNMATRIX_CTRL_CHECKED | BF_KB_KEY(1),
    // ligne 4
    BF_KB_FLAGS | 2, LV_BTNMATRIX_CTRL_CHECKED | 2, 6, LV_BTNMATRIX_CTRL_CHECKED | 2, BF_KB_FLAGS | 2};

static lv_obj_t *fullScreenPanel() {
  lv_obj_t *p = lv_obj_create(lv_layer_top());
  lv_obj_set_size(p, kW, 480);
  lv_obj_set_style_bg_color(p, colorBg(), 0);
  lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(p, 0, 0);
  lv_obj_set_style_radius(p, 0, 0);
  lv_obj_set_style_pad_all(p, 12, 0);
  lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE);
  return p;
}

void closeTextInput() {
  if (gInput != nullptr) {
    lv_obj_del(gInput);
    gInput = nullptr;
    gInputTa = nullptr;
    gInputDone = nullptr;
  }
}

static void inputCloseCb(lv_event_t *) { closeTextInput(); }

static void inputReadyCb(lv_event_t *) {
  if (gInputTa == nullptr) return;
  const String text = lv_textarea_get_text(gInputTa);
  TextDoneFn done = gInputDone;
  closeTextInput();
  if (done != nullptr) done(text.c_str());
}

static void inputEyeCb(lv_event_t *) {
  if (gInputTa == nullptr) return;
  lv_textarea_set_password_mode(gInputTa, !lv_textarea_get_password_mode(gInputTa));
}

void openTextInput(const char *title, const char *hint, const char *initial, bool password, uint8_t maxLen,
                   TextDoneFn done) {
  closeTextInput();
  gInputDone = done;
  gInput = fullScreenPanel();

  lv_obj_t *t = makeLabel(gInput, title, &bf_font_24, colorText());
  lv_obj_align(t, LV_ALIGN_TOP_LEFT, 0, 2);
  lv_obj_t *close = lv_btn_create(gInput);
  lv_obj_set_size(close, 48, 40);
  styleSecondary(close);
  lv_obj_align(close, LV_ALIGN_TOP_RIGHT, 0, 0);
  lv_obj_t *cl = lv_label_create(close);
  lv_label_set_text(cl, LV_SYMBOL_CLOSE);
  lv_obj_center(cl);
  lv_obj_add_event_cb(close, inputCloseCb, LV_EVENT_CLICKED, nullptr);

  if (hint != nullptr && hint[0]) {
    lv_obj_t *h = makeWrapLabel(gInput, hint, &bf_font_14, colorMuted(), kW - 24);
    lv_obj_align(h, LV_ALIGN_TOP_LEFT, 0, 48);
  }

  gInputTa = lv_textarea_create(gInput);
  lv_textarea_set_one_line(gInputTa, true);
  lv_textarea_set_max_length(gInputTa, maxLen);
  lv_textarea_set_text(gInputTa, initial != nullptr ? initial : "");
  lv_textarea_set_password_mode(gInputTa, password);
  lv_obj_set_style_text_font(gInputTa, &bf_font_24, 0);
  lv_obj_set_width(gInputTa, password ? kW - 24 - 58 : kW - 24);
  lv_obj_align(gInputTa, LV_ALIGN_TOP_LEFT, 0, 96);
  lv_obj_add_state(gInputTa, LV_STATE_FOCUSED);  // curseur visible
  lv_obj_add_event_cb(gInputTa, inputReadyCb, LV_EVENT_READY, nullptr);
  lv_obj_add_event_cb(gInputTa, inputCloseCb, LV_EVENT_CANCEL, nullptr);

  if (password) {
    lv_obj_t *eye = lv_btn_create(gInput);
    lv_obj_set_size(eye, 50, 50);
    styleSecondary(eye);
    lv_obj_align(eye, LV_ALIGN_TOP_RIGHT, 0, 96);
    lv_obj_t *el = lv_label_create(eye);
    lv_label_set_text(el, LV_SYMBOL_EYE_OPEN);
    lv_obj_center(el);
    lv_obj_add_event_cb(eye, inputEyeCb, LV_EVENT_CLICKED, nullptr);
  }

  lv_obj_t *kb = lv_keyboard_create(gInput);
  lv_obj_set_size(kb, kW, 250);
  lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 12);
  lv_obj_set_style_text_font(kb, &bf_font_18, 0);
  lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_TEXT_LOWER, kAzertyLower, kAzertyCtrl);
  lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_TEXT_UPPER, kAzertyUpper, kAzertyCtrl);
  lv_keyboard_set_mode(kb, LV_KEYBOARD_MODE_TEXT_LOWER);
  lv_keyboard_set_popovers(kb, true);
  lv_keyboard_set_textarea(kb, gInputTa);
}

// ---------------------------------------------------------------------------
// Panneau d'information, message

void showOverlay(const char *title, const char *text, int percent) {
  if (gOverlay == nullptr) {
    gOverlay = fullScreenPanel();
    lv_obj_t *t = makeLabel(gOverlay, "", &bf_font_24, colorAccent());
    lv_obj_align(t, LV_ALIGN_CENTER, 0, -60);
    lv_obj_t *m = makeWrapLabel(gOverlay, "", &bf_font_18, colorText(), kW - 60);
    lv_obj_set_style_text_align(m, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(m, LV_ALIGN_CENTER, 0, 0);
    lv_obj_t *bar = lv_bar_create(gOverlay);
    lv_obj_set_size(bar, kW - 100, 16);
    lv_obj_align(bar, LV_ALIGN_CENTER, 0, 60);
    lv_bar_set_range(bar, 0, 100);
  }
  lv_obj_t *t = lv_obj_get_child(gOverlay, 0);
  lv_obj_t *m = lv_obj_get_child(gOverlay, 1);
  lv_obj_t *bar = lv_obj_get_child(gOverlay, 2);
  lv_label_set_text(t, title);
  lv_obj_align(t, LV_ALIGN_CENTER, 0, -60);
  lv_label_set_text(m, text);
  if (percent >= 0) {
    lv_bar_set_value(bar, percent, LV_ANIM_OFF);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(bar, LV_OBJ_FLAG_HIDDEN);
  }
  lv_refr_now(nullptr);
}

void hideOverlay() {
  if (gOverlay != nullptr) {
    lv_obj_del(gOverlay);
    gOverlay = nullptr;
  }
}

static void messageCb(lv_event_t *e) { lv_msgbox_close(lv_event_get_current_target(e)); }

void showMessage(const char *title, const char *text) {
  static const char *btns[] = {"OK", ""};
  lv_obj_t *box = lv_msgbox_create(nullptr, title, text, btns, false);
  lv_obj_set_width(box, 380);
  lv_obj_center(box);
  lv_obj_add_event_cb(box, messageCb, LV_EVENT_VALUE_CHANGED, nullptr);
}

}  // namespace ui
