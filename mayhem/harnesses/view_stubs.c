/* The interactive-view API dmenu.c's dialog code (dmenu_mode_dialog / dmenu_finalize) links
 * against. The dmenu harness only drives the Mode API (init / display / match / destroy), which
 * never reaches these, so each one aborts loudly if that ever changes. */
#include "config.h"
#include "rofi-icon-fetcher.h"
#include "rofi-types.h"
#include "settings.h"
#include "view.h"
#include <glib.h>
#include <stdio.h>
#include <stdlib.h>

#define UNREACHABLE()                                                          \
  do {                                                                         \
    fprintf(stderr, "harness stub %s called\n", __func__);                     \
    abort();                                                                   \
  } while (0)

int mode_lookup(G_GNUC_UNUSED const char *name) { return -1; }
gboolean rofi_icon_fetcher_get_ex(G_GNUC_UNUSED const uint32_t uid, cairo_surface_t **surface) {
  if (surface) *surface = NULL;
  return FALSE;
}
void rofi_set_return_code(G_GNUC_UNUSED int code) {}
RofiViewState *rofi_view_create(G_GNUC_UNUSED Mode *sw, G_GNUC_UNUSED const char *input,
                                G_GNUC_UNUSED MenuFlags menu_flags,
                                G_GNUC_UNUSED void (*finalize)(RofiViewState *)) { UNREACHABLE(); }
void rofi_view_ellipsize_listview(G_GNUC_UNUSED RofiViewState *state,
                                  G_GNUC_UNUSED PangoEllipsizeMode mode) { UNREACHABLE(); }
void rofi_view_free(G_GNUC_UNUSED RofiViewState *state) { UNREACHABLE(); }
RofiViewState *rofi_view_get_active(void) { return NULL; }
Mode *rofi_view_get_mode(G_GNUC_UNUSED RofiViewState *state) { UNREACHABLE(); }
unsigned int rofi_view_get_next_position(G_GNUC_UNUSED const RofiViewState *state) { UNREACHABLE(); }
MenuReturn rofi_view_get_return_value(G_GNUC_UNUSED const RofiViewState *state) { UNREACHABLE(); }
unsigned int rofi_view_get_selected_line(G_GNUC_UNUSED const RofiViewState *state) { UNREACHABLE(); }
const char *rofi_view_get_user_input(G_GNUC_UNUSED const RofiViewState *state) { UNREACHABLE(); }
void rofi_view_reload(void) {}
void rofi_view_restart(G_GNUC_UNUSED RofiViewState *state) { UNREACHABLE(); }
void rofi_view_set_active(G_GNUC_UNUSED RofiViewState *state) { UNREACHABLE(); }
void rofi_view_set_overlay(G_GNUC_UNUSED RofiViewState *state, G_GNUC_UNUSED const char *text) { UNREACHABLE(); }
void rofi_view_set_selected_line(G_GNUC_UNUSED RofiViewState *state,
                                 G_GNUC_UNUSED unsigned int selected_line) { UNREACHABLE(); }
