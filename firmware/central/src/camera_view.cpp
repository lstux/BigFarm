#include "camera_view.h"

#include <Arduino.h>

#include "camera_client.h"
#include "ui.h"

namespace camview {

static const lv_coord_t kAreaW = 456;
static const lv_coord_t kAreaH = 300;
static const lv_coord_t kHomePreviewH = 100;

static lv_img_dsc_t gDsc;
static uint32_t gSequence = 0;
static bool gHasImage = false;

// Page Caméra
static lv_obj_t *gArea = nullptr;
static lv_obj_t *gImg = nullptr;
static lv_obj_t *gPlaceholder = nullptr;
static lv_obj_t *gInfo = nullptr;
static lv_obj_t *gPauseLabel = nullptr;
static lv_obj_t *gResLabel = nullptr;
static lv_obj_t *gResMenu = nullptr;
static bool gPaused = false;

// Plein écran
static lv_obj_t *gFull = nullptr;
static lv_obj_t *gFullImg = nullptr;

// Accueil
static lv_obj_t *gHomeState = nullptr;
static lv_obj_t *gHomeImg = nullptr;

// Modules
static lv_obj_t *gModState = nullptr;
static lv_obj_t *gModDetail = nullptr;

static String gTransient;  // message temporaire (résultat de photo…)
static uint32_t gTransientUntil = 0;
static bool gPhotoPending = false;

static uint16_t zoomToFit(uint16_t w, uint16_t h, lv_coord_t maxW, lv_coord_t maxH) {
  if (w == 0 || h == 0) return LV_IMG_ZOOM_NONE;
  const uint32_t zw = static_cast<uint32_t>(maxW) * 256 / w;
  const uint32_t zh = static_cast<uint32_t>(maxH) * 256 / h;
  const uint32_t z = zw < zh ? zw : zh;
  return static_cast<uint16_t>(z > 1024 ? 1024 : z);
}

// ---------------------------------------------------------------------------
// Construction

static void photoCb(lv_event_t *) {
  camclient::requestPhoto();
  gPhotoPending = true;
  gTransient = "Photo demandée…";
  gTransientUntil = millis() + 10000;
}

static void pauseCb(lv_event_t *) {
  gPaused = !gPaused;
  lv_label_set_text(gPauseLabel, gPaused ? LV_SYMBOL_PLAY : LV_SYMBOL_PAUSE);
}

static void closeFullCb(lv_event_t *) {
  if (gFull != nullptr) {
    lv_obj_del(gFull);
    gFull = nullptr;
    gFullImg = nullptr;
  }
}

static void openFullCb(lv_event_t *) {
  if (gFull != nullptr || !gHasImage) return;
  gFull = lv_obj_create(lv_layer_top());
  lv_obj_set_size(gFull, 480, 480);
  lv_obj_set_style_bg_color(gFull, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(gFull, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(gFull, 0, 0);
  lv_obj_set_style_radius(gFull, 0, 0);
  lv_obj_set_style_pad_all(gFull, 0, 0);
  lv_obj_clear_flag(gFull, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(gFull, closeFullCb, LV_EVENT_CLICKED, nullptr);
  gFullImg = lv_img_create(gFull);
  lv_img_set_src(gFullImg, &gDsc);
  lv_img_set_size_mode(gFullImg, LV_IMG_SIZE_MODE_REAL);
  lv_img_set_pivot(gFullImg, 0, 0);
  lv_img_set_zoom(gFullImg, zoomToFit(gDsc.header.w, gDsc.header.h, 480, 480));
  lv_obj_center(gFullImg);
  lv_obj_t *hint = ui::makeLabel(gFull, "Toucher pour fermer", &bf_font_14, ui::colorMuted());
  lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -6);
}

// Choix de la résolution (valable pour le flux et pour les photos).
static void closeResMenu() {
  if (gResMenu != nullptr) {
    lv_obj_del(gResMenu);
    gResMenu = nullptr;
  }
}

static void resPickCb(lv_event_t *e) {
  const int id = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
  camclient::setResolution(id);
  gTransient = "Résolution demandée…";
  gTransientUntil = millis() + 4000;
  closeResMenu();
}

static void resCancelCb(lv_event_t *) { closeResMenu(); }

static void openResMenu(lv_event_t *) {
  const int n = camclient::resolutionCount();
  if (gResMenu != nullptr || n == 0) return;
  gResMenu = lv_obj_create(lv_layer_top());
  lv_obj_set_size(gResMenu, 480, 480);
  lv_obj_set_style_bg_color(gResMenu, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(gResMenu, LV_OPA_90, 0);
  lv_obj_set_style_border_width(gResMenu, 0, 0);
  lv_obj_set_style_radius(gResMenu, 0, 0);
  lv_obj_set_style_pad_all(gResMenu, 12, 0);
  lv_obj_set_style_pad_row(gResMenu, 6, 0);
  lv_obj_set_flex_flow(gResMenu, LV_FLEX_FLOW_COLUMN);
  lv_obj_add_flag(gResMenu, LV_OBJ_FLAG_SCROLLABLE);
  ui::makeLabel(gResMenu, "Résolution (flux et photos)", &bf_font_18, ui::colorText());
  const int current = camclient::currentResolutionId();
  for (int i = n - 1; i >= 0; i--) {  // de la plus grande à la plus petite
    const int id = camclient::resolutionId(i);
    lv_obj_t *b = lv_btn_create(gResMenu);
    lv_obj_set_size(b, 440, 40);
    if (id == current) {
      lv_obj_set_style_bg_color(b, ui::colorAccent(), 0);
      lv_obj_set_style_text_color(b, ui::colorAccentText(), 0);
    } else {
      ui::styleSecondary(b);
    }
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, camclient::resolutionName(i).c_str());
    lv_obj_set_style_text_font(l, &bf_font_18, 0);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, resPickCb, LV_EVENT_CLICKED, reinterpret_cast<void *>(static_cast<intptr_t>(id)));
  }
  lv_obj_t *c = lv_btn_create(gResMenu);
  lv_obj_set_size(c, 440, 40);
  ui::styleSecondary(c);
  lv_obj_set_style_radius(c, 8, 0);
  lv_obj_t *cl = lv_label_create(c);
  lv_label_set_text(cl, "Annuler");
  lv_obj_set_style_text_font(cl, &bf_font_18, 0);
  lv_obj_center(cl);
  lv_obj_add_event_cb(c, resCancelCb, LV_EVENT_CLICKED, nullptr);
}

static lv_obj_t *smallButton(lv_obj_t *parent, const char *text, lv_event_cb_t cb, lv_obj_t **labelOut) {
  lv_obj_t *b = lv_btn_create(parent);
  lv_obj_set_height(b, 40);
  lv_obj_set_style_bg_color(b, ui::colorAccent(), 0);
  lv_obj_set_style_text_color(b, ui::colorAccentText(), 0);
  lv_obj_set_style_radius(b, 10, 0);
  lv_obj_t *l = lv_label_create(b);
  lv_label_set_text(l, text);
  lv_obj_set_style_text_font(l, &bf_font_18, 0);
  lv_obj_center(l);
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
  if (labelOut != nullptr) *labelOut = l;
  return b;
}

// ---------------------------------------------------------------------------
// Timelapse : état, commandes et réglages (panneau plein écran).

static lv_obj_t *gTlPanel = nullptr;
static lv_obj_t *gTlState = nullptr;
static lv_obj_t *gTlResult = nullptr;
static lv_obj_t *gTlStart = nullptr;
static lv_obj_t *gTlStop = nullptr;
static lv_obj_t *gTlResume = nullptr;
static lv_obj_t *gTlInterval = nullptr;
static lv_obj_t *gTlRange = nullptr;
static lv_obj_t *gTlRes = nullptr;
static bool gTlPending = false;
static bool gTlEdited = false;      // réglages modifiés à l'écran, pas encore envoyés
static uint32_t gTlFilledMs = 0;    // lecture utilisée pour remplir les réglages
static String gTlStartText, gTlEndText;
static int gTlResIds[16];
static int gTlResCount = 0;

static const uint32_t kIntervals[] = {10, 20, 30, 60, 120, 300, 600, 900, 1800, 3600, 7200, 10800, 21600, 43200, 86400};
static const int kIntervalCount = sizeof(kIntervals) / sizeof(kIntervals[0]);

static String durationText(uint32_t s) {
  if (s < 60) return String(s) + " s";
  if (s < 3600) return String(s / 60) + " min" + (s % 60 ? " " + String(s % 60) + " s" : String());
  return String(s / 3600) + " h" + (s % 3600 ? " " + String((s % 3600) / 60) + " min" : String());
}

// Styles de bouton du panneau : principal (accent), secondaire, ou danger.
enum { BTN_MAIN = 0, BTN_SECOND = 1, BTN_DANGER = 2 };

static lv_obj_t *panelButton(lv_obj_t *parent, const char *text, lv_event_cb_t cb, lv_coord_t w, int kind) {
  lv_obj_t *b = smallButton(parent, text, cb, nullptr);
  lv_obj_set_width(b, w);
  if (kind != BTN_MAIN) ui::styleSecondary(b);
  if (kind == BTN_DANGER) lv_obj_set_style_text_color(b, ui::colorError(), 0);
  return b;
}

static lv_obj_t *panelRow(lv_obj_t *parent) {
  lv_obj_t *row = lv_obj_create(parent);
  lv_obj_set_size(row, 452, LV_SIZE_CONTENT);
  lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(row, 0, 0);
  lv_obj_set_style_pad_all(row, 0, 0);
  lv_obj_set_style_pad_column(row, 8, 0);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
  return row;
}

static lv_obj_t *panelDropdown(lv_obj_t *parent, lv_coord_t w) {
  lv_obj_t *d = lv_dropdown_create(parent);
  lv_obj_set_width(d, w);
  lv_obj_set_style_text_font(d, &bf_font_18, 0);
  lv_obj_set_style_text_font(lv_dropdown_get_list(d), &bf_font_18, 0);
  return d;
}

static void tlMarkEdited(lv_event_t *) { gTlEdited = true; }

static void tlUpdateRange() {
  if (gTlRange == nullptr) return;
  const String t = (gTlStartText.length() && gTlEndText.length())
                       ? "Plage : " + gTlStartText + " " LV_SYMBOL_RIGHT " " + gTlEndText
                       : String("Plage : toute la journée");
  lv_label_set_text(gTlRange, t.c_str());
}

// Saisie « HH:MM » (vide = toute la journée).
static bool validClock(const char *t) {
  const String s(t);
  if (s.length() == 0) return true;
  if (s.length() != 5 || s[2] != ':') return false;
  const int h = s.substring(0, 2).toInt(), m = s.substring(3).toInt();
  return isdigit(s[0]) && isdigit(s[1]) && isdigit(s[3]) && isdigit(s[4]) && h < 24 && m < 60;
}

static void tlEndDone(const char *text) {
  if (!validClock(text)) {
    ui::showMessage("Plage horaire", "Heure invalide : format HH:MM, par exemple 19:00.");
    return;
  }
  gTlEndText = text;
  if (gTlEndText.length() == 0 || gTlStartText.length() == 0) gTlStartText = gTlEndText = "";
  gTlEdited = true;
  tlUpdateRange();
}

static void tlStartDone(const char *text) {
  if (!validClock(text)) {
    ui::showMessage("Plage horaire", "Heure invalide : format HH:MM, par exemple 07:00.");
    return;
  }
  gTlStartText = text;
  if (gTlStartText.length() == 0) {
    gTlEndText = "";
    gTlEdited = true;
    tlUpdateRange();
    return;
  }
  ui::openTextInput("Fin de la plage", "Heure de fin, HH:MM (ex. 19:00 ; avant le début = sur la nuit)",
                    gTlEndText.c_str(), false, 5, tlEndDone);
}

static void tlRangeCb(lv_event_t *) {
  ui::openTextInput("Début de la plage", "Heure de début, HH:MM (ex. 07:00). Vide = toute la journée.",
                    gTlStartText.c_str(), false, 5, tlStartDone);
}

static void tlAllDayCb(lv_event_t *) {
  gTlStartText = gTlEndText = "";
  gTlEdited = true;
  tlUpdateRange();
}

static void tlCommandCb(lv_event_t *e) {
  const int cmd = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
  camclient::timelapseCommand(static_cast<camclient::TimelapseCommand>(cmd));
  gTlPending = true;
  lv_label_set_text(gTlResult, "Envoi à la caméra…");
}

static void tlSaveCb(lv_event_t *) {
  const uint16_t i = lv_dropdown_get_selected(gTlInterval);
  if (i >= kIntervalCount) return;
  const uint16_t r = lv_dropdown_get_selected(gTlRes);
  const int res = r < gTlResCount ? gTlResIds[r] : -1;
  camclient::timelapseConfigure(kIntervals[i], gTlStartText, gTlEndText, res);
  gTlPending = true;
  gTlEdited = false;
  lv_label_set_text(gTlResult, "Envoi des réglages…");
}

static void closeTimelapseCb(lv_event_t *) {
  if (gTlPanel != nullptr) lv_obj_del(gTlPanel);
  gTlPanel = nullptr;
  gTlState = gTlResult = gTlStart = gTlStop = gTlResume = gTlInterval = gTlRange = gTlRes = nullptr;
  camclient::watchTimelapse(false);
}

// Remplit les réglages depuis la dernière lecture (sauf modifications en cours).
static void tlFillSettings(const camclient::Timelapse &t) {
  if (!t.known || gTlEdited || t.readMs == gTlFilledMs) return;
  gTlFilledMs = t.readMs;
  int best = 0;
  for (int i = 0; i < kIntervalCount; i++) {
    if (kIntervals[i] <= t.intervalS) best = i;
  }
  lv_dropdown_set_selected(gTlInterval, best);
  gTlStartText = t.start;
  gTlEndText = t.end;
  tlUpdateRange();
  for (int i = 0; i < gTlResCount; i++) {
    if (gTlResIds[i] == t.resolution) lv_dropdown_set_selected(gTlRes, i);
  }
}

static void tlUpdate() {
  if (gTlPanel == nullptr) return;
  const camclient::Timelapse t = camclient::timelapse();
  String st;
  if (!t.known) {
    st = "Lecture de l'état de la caméra…";
  } else {
    st = String(t.active ? "En marche" : "Arrêté") + (t.state.length() && t.state != "arrêté" ? " · " + t.state : String());
    if (t.series.length()) st += "\nSérie " + t.series + " · " + String(t.images) + " image" + (t.images > 1 ? "s" : "");
    if (t.lastTime.length()) st += "\nDernière image : " + t.lastTime + (t.lastSize.length() ? " (" + t.lastSize + ")" : String());
    if (t.active && t.nextInS >= 0) {
      const int32_t left = t.nextInS - static_cast<int32_t>((millis() - t.readMs) / 1000);
      st += "\nProchaine : " + (left > 0 ? "dans " + durationText(static_cast<uint32_t>(left)) : String("imminente"));
    }
    if (t.freeSpace.length()) st += "\nCarte : " + t.freeSpace + " libres";
    if (t.lastError.length()) st += "\nErreur : " + t.lastError;
    st += "\nLu il y a " + String((millis() - t.readMs) / 1000) + " s";
  }
  lv_label_set_text(gTlState, st.c_str());
  // Boutons utiles seulement
  if (t.known) {
    if (t.active) {
      lv_obj_add_flag(gTlStart, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(gTlResume, LV_OBJ_FLAG_HIDDEN);
      lv_obj_clear_flag(gTlStop, LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_obj_clear_flag(gTlStart, LV_OBJ_FLAG_HIDDEN);
      if (t.series.length()) lv_obj_clear_flag(gTlResume, LV_OBJ_FLAG_HIDDEN);
      else lv_obj_add_flag(gTlResume, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(gTlStop, LV_OBJ_FLAG_HIDDEN);
    }
  }
  tlFillSettings(t);
  if (gTlPending) {
    const String r = camclient::timelapseResult();
    if (r.length()) {
      gTlPending = false;
      lv_label_set_text(gTlResult, r == "OK" ? "Fait." : r.c_str());
      if (r != "OK") gTlEdited = true;  // garder la saisie pour corriger
    }
  }
}

static void openTimelapseCb(lv_event_t *) {
  if (gTlPanel != nullptr) return;
  camclient::watchTimelapse(true);
  gTlEdited = false;
  gTlFilledMs = 0;
  gTlPending = false;

  gTlPanel = lv_obj_create(lv_layer_top());
  lv_obj_set_size(gTlPanel, 480, 480);
  lv_obj_set_style_bg_color(gTlPanel, ui::colorBg(), 0);
  lv_obj_set_style_bg_opa(gTlPanel, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(gTlPanel, 0, 0);
  lv_obj_set_style_radius(gTlPanel, 0, 0);
  lv_obj_set_style_pad_all(gTlPanel, 12, 0);
  lv_obj_set_style_pad_row(gTlPanel, 8, 0);
  lv_obj_set_flex_flow(gTlPanel, LV_FLEX_FLOW_COLUMN);
  lv_obj_add_flag(gTlPanel, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *head = panelRow(gTlPanel);
  lv_obj_t *title = ui::makeLabel(head, LV_SYMBOL_LOOP "  Timelapse", &bf_font_24, ui::colorText());
  lv_obj_set_flex_grow(title, 1);
  panelButton(head, LV_SYMBOL_CLOSE, closeTimelapseCb, 60, BTN_SECOND);

  gTlState = ui::makeLabel(gTlPanel, "", &bf_font_14, ui::colorMuted());
  lv_label_set_long_mode(gTlState, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(gTlState, 452);

  lv_obj_t *cmds = panelRow(gTlPanel);
  gTlStart = panelButton(cmds, LV_SYMBOL_PLAY " Nouvelle série", tlCommandCb, 200, BTN_MAIN);
  lv_obj_remove_event_cb(gTlStart, tlCommandCb);
  lv_obj_add_event_cb(gTlStart, tlCommandCb, LV_EVENT_CLICKED, reinterpret_cast<void *>(static_cast<intptr_t>(camclient::TL_START)));
  gTlResume = panelButton(cmds, LV_SYMBOL_REFRESH " Reprendre", tlCommandCb, 160, BTN_SECOND);
  lv_obj_remove_event_cb(gTlResume, tlCommandCb);
  lv_obj_add_event_cb(gTlResume, tlCommandCb, LV_EVENT_CLICKED, reinterpret_cast<void *>(static_cast<intptr_t>(camclient::TL_RESUME)));
  gTlStop = panelButton(cmds, LV_SYMBOL_STOP " Arrêter", tlCommandCb, 160, BTN_DANGER);
  lv_obj_remove_event_cb(gTlStop, tlCommandCb);
  lv_obj_add_event_cb(gTlStop, tlCommandCb, LV_EVENT_CLICKED, reinterpret_cast<void *>(static_cast<intptr_t>(camclient::TL_STOP)));
  lv_obj_add_flag(gTlStop, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(gTlResume, LV_OBJ_FLAG_HIDDEN);

  gTlResult = ui::makeLabel(gTlPanel, "", &bf_font_14, ui::colorAccent());
  lv_label_set_long_mode(gTlResult, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(gTlResult, 452);

  ui::makeLabel(gTlPanel, "Réglages", &bf_font_18, ui::colorText());
  lv_obj_t *r1 = panelRow(gTlPanel);
  ui::makeLabel(r1, "Intervalle", &bf_font_18, ui::colorMuted());
  gTlInterval = panelDropdown(r1, 200);
  String opts;
  for (int i = 0; i < kIntervalCount; i++) opts += (i ? "\n" : "") + durationText(kIntervals[i]);
  lv_dropdown_set_options(gTlInterval, opts.c_str());
  lv_obj_add_event_cb(gTlInterval, tlMarkEdited, LV_EVENT_VALUE_CHANGED, nullptr);

  lv_obj_t *r2 = panelRow(gTlPanel);
  ui::makeLabel(r2, "Résolution", &bf_font_18, ui::colorMuted());
  gTlRes = panelDropdown(r2, 260);
  String ropts;
  gTlResCount = 0;
  for (int i = camclient::resolutionCount() - 1; i >= 0 && gTlResCount < 16; i--) {
    ropts += (gTlResCount ? "\n" : "") + camclient::resolutionName(i);
    gTlResIds[gTlResCount++] = camclient::resolutionId(i);
  }
  if (gTlResCount == 0) ropts = "(inconnue)";
  lv_dropdown_set_options(gTlRes, ropts.c_str());
  lv_obj_add_event_cb(gTlRes, tlMarkEdited, LV_EVENT_VALUE_CHANGED, nullptr);

  gTlRange = ui::makeLabel(gTlPanel, "", &bf_font_18, ui::colorMuted());
  lv_obj_t *r3 = panelRow(gTlPanel);
  panelButton(r3, LV_SYMBOL_EDIT " Changer la plage", tlRangeCb, 230, BTN_SECOND);
  panelButton(r3, "Toute la journée", tlAllDayCb, 200, BTN_SECOND);
  tlUpdateRange();

  panelButton(gTlPanel, LV_SYMBOL_SAVE " Enregistrer les réglages", tlSaveCb, 452, BTN_MAIN);
  ui::makeLabel(gTlPanel, "Le timelapse a sa propre résolution : le flux en direct n'est pas modifié.", &bf_font_14,
                ui::colorMuted());
  tlUpdate();
}


void buildPage(lv_obj_t *page) {
  lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(page, 8, 0);
  lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);

  gArea = lv_obj_create(page);
  lv_obj_set_size(gArea, kAreaW, kAreaH);
  lv_obj_set_style_bg_color(gArea, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(gArea, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(gArea, 0, 0);
  lv_obj_set_style_radius(gArea, 8, 0);
  lv_obj_set_style_pad_all(gArea, 0, 0);
  lv_obj_clear_flag(gArea, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(gArea, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(gArea, openFullCb, LV_EVENT_CLICKED, nullptr);

  gImg = lv_img_create(gArea);
  lv_obj_add_flag(gImg, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(gImg, LV_OBJ_FLAG_CLICKABLE);

  gPlaceholder = ui::makeLabel(gArea, "", &bf_font_18, ui::colorMuted());
  lv_label_set_long_mode(gPlaceholder, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(gPlaceholder, kAreaW - 40);
  lv_obj_set_style_text_align(gPlaceholder, LV_TEXT_ALIGN_CENTER, 0);
  // Fond sombre : le texte reste lisible par-dessus la dernière image.
  lv_obj_set_style_bg_color(gPlaceholder, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(gPlaceholder, LV_OPA_80, 0);
  lv_obj_set_style_pad_all(gPlaceholder, 10, 0);
  lv_obj_set_style_radius(gPlaceholder, 6, 0);
  lv_obj_center(gPlaceholder);

  // État du flux en surimpression (coin haut gauche de l'image).
  gInfo = ui::makeLabel(gArea, "", &bf_font_14, ui::colorText());
  lv_label_set_long_mode(gInfo, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(gInfo, 200);
  lv_obj_set_style_bg_color(gInfo, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(gInfo, LV_OPA_60, 0);
  lv_obj_set_style_pad_all(gInfo, 6, 0);
  lv_obj_set_style_radius(gInfo, 6, 0);
  lv_obj_align(gInfo, LV_ALIGN_TOP_LEFT, 6, 6);

  lv_obj_t *row = lv_obj_create(page);
  lv_obj_set_size(row, kAreaW, 40);
  lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(row, 0, 0);
  lv_obj_set_style_pad_all(row, 0, 0);
  lv_obj_set_style_pad_column(row, 6, 0);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *res = smallButton(row, "Rés.", openResMenu, &gResLabel);
  ui::styleSecondary(res);
  lv_obj_set_width(res, 104);
  lv_obj_t *photo = smallButton(row, LV_SYMBOL_IMAGE " Photo", photoCb, nullptr);
  lv_obj_set_width(photo, 106);
  lv_obj_t *tl = smallButton(row, LV_SYMBOL_LOOP " Timelapse", openTimelapseCb, nullptr);
  lv_obj_set_width(tl, 140);
  lv_obj_t *pause = smallButton(row, LV_SYMBOL_PAUSE, pauseCb, &gPauseLabel);
  ui::styleSecondary(pause);
  lv_obj_set_width(pause, 82);
}

void buildHome(lv_obj_t *card) {
  gHomeState = static_cast<lv_obj_t *>(lv_obj_get_user_data(card));
  gHomeImg = lv_img_create(card);
  lv_img_set_size_mode(gHomeImg, LV_IMG_SIZE_MODE_REAL);
  lv_img_set_pivot(gHomeImg, 0, 0);
  lv_obj_add_flag(gHomeImg, LV_OBJ_FLAG_HIDDEN);
  lv_obj_align(gHomeImg, LV_ALIGN_RIGHT_MID, 0, 0);
}

void buildModuleCard(lv_obj_t *list) {
  lv_obj_t *c = ui::makeCard(list, 456, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
  ui::makeLabel(c, LV_SYMBOL_VIDEO "  BigFarm Cam", &bf_font_18, ui::colorText());
  gModState = ui::makeLabel(c, "", &bf_font_14, ui::colorMuted());
  gModDetail = ui::makeLabel(c, "", &bf_font_14, ui::colorMuted());
}

// ---------------------------------------------------------------------------
// Mise à jour

static void showFrame(const camclient::Frame &f) {
  lv_img_cache_invalidate_src(&gDsc);
  gDsc.header.always_zero = 0;
  gDsc.header.cf = LV_IMG_CF_TRUE_COLOR;
  gDsc.header.w = f.width;
  gDsc.header.h = f.height;
  gDsc.data_size = static_cast<uint32_t>(f.width) * f.height * sizeof(uint16_t);
  gDsc.data = reinterpret_cast<const uint8_t *>(f.pixels);
  gHasImage = true;

  if (gImg != nullptr) {
    lv_img_set_src(gImg, &gDsc);
    lv_obj_clear_flag(gImg, LV_OBJ_FLAG_HIDDEN);
    lv_obj_center(gImg);
    lv_obj_invalidate(gImg);
    lv_obj_add_flag(gPlaceholder, LV_OBJ_FLAG_HIDDEN);
  }
  if (gHomeImg != nullptr && ui::currentPage() == ui::PAGE_HOME) {
    lv_img_set_src(gHomeImg, &gDsc);
    lv_img_set_zoom(gHomeImg, zoomToFit(f.width, f.height, 200, kHomePreviewH));
    lv_obj_clear_flag(gHomeImg, LV_OBJ_FLAG_HIDDEN);
    lv_obj_align(gHomeImg, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_invalidate(gHomeImg);
  }
  if (gFullImg != nullptr) {
    lv_img_set_src(gFullImg, &gDsc);
    lv_img_set_zoom(gFullImg, zoomToFit(f.width, f.height, 480, 480));
    lv_obj_center(gFullImg);
    lv_obj_invalidate(gFullImg);
  }
}

static void updateTexts(const camclient::Status &s) {
  const bool fresh = s.lastFrameMs != 0 && millis() - s.lastFrameMs < 5000;
  char info[128];
  if (s.state == camclient::STATE_LIVE && fresh) {
    snprintf(info, sizeof info, "En direct\n%.1f img/s · %lu ms", static_cast<double>(s.fps),
             static_cast<unsigned long>(s.decodeMs));
  } else if (gPaused && s.host.length()) {
    snprintf(info, sizeof info, "En pause · %s", s.host.c_str());
  } else {
    snprintf(info, sizeof info, "%s", camclient::stateText(s.state));
  }

  // Résultat de photo
  if (gPhotoPending) {
    const String r = camclient::photoResult();
    if (r.length()) {
      gPhotoPending = false;
      gTransient = r;
      gTransientUntil = millis() + 5000;
    }
  }
  // Bouton de résolution : taille courante (« 800x600 »), sinon « Rés. ».
  if (gResLabel != nullptr) {
    String t = "Rés.";
    const int cur = camclient::currentResolutionId();
    for (int i = 0; i < camclient::resolutionCount(); i++) {
      if (camclient::resolutionId(i) == cur) {
        const String n = camclient::resolutionName(i);
        const int sp = n.indexOf(' ');
        t = sp >= 0 ? n.substring(sp + 1) : n;
        break;
      }
    }
    if (t != lv_label_get_text(gResLabel)) lv_label_set_text(gResLabel, t.c_str());
  }
  const bool transient = gTransient.length() && millis() < gTransientUntil;
  lv_label_set_text(gInfo, transient ? gTransient.c_str() : info);

  // Image absente ou ancienne : texte explicite sur la zone d'image.
  if (!gHasImage || !fresh) {
    String p;
    if (gHasImage) {
      p = "Dernière image il y a " + String((millis() - s.lastFrameMs) / 1000) + " s\n";
    }
    p += camclient::stateText(s.state);
    if (s.message.length()) p += "\n" + s.message;
    if (s.state == camclient::STATE_NOT_FOUND) {
      p += "\n\nVérifier que la caméra est allumée et sur le même réseau, ou fixer son adresse : "
           "commande série « camera <ip> » ou page web de la centrale.";
    }
    lv_label_set_text(gPlaceholder, p.c_str());
    lv_obj_clear_flag(gPlaceholder, LV_OBJ_FLAG_HIDDEN);
    if (gHasImage) lv_obj_move_foreground(gPlaceholder);
  } else {
    lv_obj_add_flag(gPlaceholder, LV_OBJ_FLAG_HIDDEN);
  }

  // Accueil
  if (gHomeState != nullptr) {
    String h = camclient::stateText(s.state);
    if (s.state == camclient::STATE_LIVE && fresh) {
      char b[24];
      snprintf(b, sizeof b, " · %.0f img/s", static_cast<double>(s.fps));
      h += b;
    }
    const camclient::Timelapse t = camclient::timelapse();
    if (t.known && t.active) h += "\nTimelapse : " + String(t.images) + " images";
    lv_label_set_text(gHomeState, h.c_str());
    lv_obj_set_style_text_color(gHomeState, fresh ? ui::colorAccent() : ui::colorMuted(), 0);
  }

  // Modules
  const bool known = s.host.length() > 0 && s.state != camclient::STATE_NOT_FOUND;
  const bool online = known && s.state != camclient::STATE_ERROR;
  if (gModState != nullptr) {
    lv_label_set_text(gModState, known ? (online ? "En ligne" : "Hors ligne") : camclient::stateText(s.state));
    lv_obj_set_style_text_color(gModState, online ? ui::colorAccent() : ui::colorWarning(), 0);
    String d;
    if (known) {
      d = (s.id.length() ? s.id : String("caméra")) + " · " + s.host;
      if (s.firmware.length()) d += " · " + s.firmware;
      if (s.manual) d += " (adresse fixée)";
    } else if (s.message.length()) {
      d = s.message;
    }
    lv_label_set_text(gModDetail, d.c_str());
  }
  ui::setModuleCounts(1 + (online ? 1 : 0), 1 + (known ? 1 : 0));
}

void openTimelapse() { openTimelapseCb(nullptr); }
void closeTimelapse() { closeTimelapseCb(nullptr); }

void loop() {
  if (gInfo == nullptr) return;
  const ui::Page page = ui::currentPage();
  const bool visible = (page == ui::PAGE_CAMERA || page == ui::PAGE_HOME || gFull != nullptr);
  camclient::setWanted(visible && !gPaused);

  camclient::Frame f;
  if (camclient::takeFrame(gSequence, f)) {
    gSequence = f.sequence;
    showFrame(f);
  }

  static uint32_t lastText = 0;
  if (millis() - lastText >= 500) {
    lastText = millis();
    updateTexts(camclient::status());
    tlUpdate();
  }
}

}  // namespace camview
