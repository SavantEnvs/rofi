/* Display/view/icon stubs for rofi fuzz harnesses, modelled on the stubs in upstream test/ files.
 * rofi has no library: the harnesses link rofi's own (sanitized) objects and stub the X11/view
 * layer that needs a live display. Nothing here replaces parsing code. */
#include "config.h"
#include "display.h"
#include "rofi-icon-fetcher.h"
#include "rofi.h"
#include "view.h"
#include "widgets/textbox.h"
#include <glib.h>
#include <stdio.h>

int rofi_is_in_dmenu_mode = 0;
const char *cache_dir = NULL;

uint32_t rofi_icon_fetcher_query(G_GNUC_UNUSED const char *name, G_GNUC_UNUSED const int size) { return 0; }
uint32_t rofi_icon_fetcher_query_advanced(G_GNUC_UNUSED const char *name, G_GNUC_UNUSED const int wsize,
                                          G_GNUC_UNUSED const int hsize) { return 0; }
cairo_surface_t *rofi_icon_fetcher_get(G_GNUC_UNUSED const uint32_t uid) { return NULL; }
gboolean rofi_icon_fetcher_file_is_image(G_GNUC_UNUSED const char *const path) { return FALSE; }
void rofi_clear_error_messages(void) {}
void rofi_clear_warning_messages(void) {}
/* Ownership of the message passes to rofi; free it (rofi would queue it for the error dialog). */
void rofi_add_error_message(GString *msg) { if (msg) g_string_free(msg, TRUE); }
void rofi_add_warning_message(GString *msg) { if (msg) g_string_free(msg, TRUE); }
int rofi_view_error_dialog(G_GNUC_UNUSED const char *msg, G_GNUC_UNUSED int markup) { return TRUE; }
void rofi_view_get_current_monitor(int *width, int *height) {
  if (width) *width = 1920;
  if (height) *height = 1080;
}
double textbox_get_estimated_char_height(void) { return 16.0; }
double textbox_get_estimated_ch(void) { return 8.0; }
int monitor_active(G_GNUC_UNUSED workarea *mon) { return 0; }
void display_startup_notification(G_GNUC_UNUSED RofiHelperExecuteContext *context,
                                  G_GNUC_UNUSED GSpawnChildSetupFunc *child_setup,
                                  G_GNUC_UNUSED gpointer *user_data) {}
guint display_scale(void) { return 1; }
/* Only drun_mode_result (never called by the harnesses) asks for the file completer. */
const Mode *rofi_get_completer(void) { return NULL; }
