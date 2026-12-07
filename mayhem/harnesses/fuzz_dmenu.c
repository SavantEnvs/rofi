/* dmenu mode through the Mode API, as `rofi -dmenu -sync` reading rows from stdin: read_input_sync
 * -> read_add (row option parsing "\0icon\x1f...\x1fmeta\x1f..." via script.c
 * dmenuscript_parse_entry_extras), -display-columns, -markup-rows, -u/-a range lists, then
 * display values / matching / completion. Input: byte 0 selects the option set, the rest is stdin. */
#include "config.h"
#include "helper.h"
#include "mode.h"
#include "modes/dmenu.h"
#include "rofi.h"
#include "rofi-types.h"
#include "settings.h"
#include "timings.h"
#include "theme.h"
#include <glib.h>
#include <pango/pango.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Defined in source/modes/dmenu.c; no header exports it. */
extern Mode dmenu_mode;
extern int rofi_is_in_dmenu_mode;

static char *input_path;
static rofi_int_matcher **tokens;

/* Templates; each input gets a fresh writable copy, as parse_ranges() (-u/-a) tokenizes its
 * argument in place and find_arg_str() hands out pointers into argv. */
static const char *argv_sets[4][16] = {
    {"rofi", "-dmenu", "-sync", NULL},
    {"rofi", "-dmenu", "-sync", "-markup-rows", "-u", "0,2-3", "-a", "1-", NULL},
    {"rofi", "-dmenu", "-sync", "-display-columns", "2,1", "-display-column-separator", ":", "-i", NULL},
    /* No -multi-select: its ballot strings (pd->ballot_selected/unselected) are only set by
     * dmenu_mode_dialog(), which needs the view; through mode_init() alone they stay NULL. */
    {"rofi", "-dmenu", "-sync", "-sep", "|", "-markup-rows", "-display-columns", "1,3", NULL},
};

int LLVMFuzzerInitialize(int *argc, char ***argv) {
  (void)argc; (void)argv;
  /* A GLib critical is a programming error: abort so Mayhem gets a backtrace. */
  g_log_set_always_fatal(G_LOG_FATAL_MASK | G_LOG_LEVEL_CRITICAL);
  /* rofi.c main() starts the global timer (TIMINGS_START) before any mode runs; TICK() in the
   * modes reads it. */
  rofi_timings_init();
  const char *tmp = getenv("TMPDIR");
  char *dir = g_build_filename(tmp ? tmp : "/tmp", "rofi-dmenu-XXXXXX", NULL);
  if (g_mkdtemp(dir) == NULL) abort();
  input_path = g_build_filename(dir, "stdin", NULL);
  if (chdir(dir) != 0) abort();
  rofi_is_in_dmenu_mode = 1;
  rofi_theme_parse_string("");  /* dmenu's -l handling expects a theme root */
  tokens = helper_tokenize("a", FALSE);
  return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size < 1) return -1;
  char **args = g_strdupv((char **)argv_sets[data[0] % 4]);
  int n_args = (int)g_strv_length(args);
  if (!g_file_set_contents(input_path, (const char *)data + 1, size - 1, NULL)) abort();
  /* dmenu -sync reads its rows from stdin. */
  if (freopen(input_path, "r", stdin) == NULL) abort();
  cmd_set_arguments(n_args, args);
  unsigned int saved_cs = config.case_sensitive;
  if (mode_init(&dmenu_mode)) {
    unsigned int n = mode_get_num_entries(&dmenu_mode);
    for (unsigned int i = 0; i < n; i++) {
      int state = 0;
      GList *attrs = NULL;
      g_free(mode_get_display_value(&dmenu_mode, i, &state, &attrs, TRUE));
      g_list_free_full(attrs, (GDestroyNotify)pango_attribute_destroy);
      (void)mode_token_match(&dmenu_mode, tokens, i);
      g_free(mode_get_completion(&dmenu_mode, i));
    }
    g_free(mode_get_message(&dmenu_mode));
  }
  mode_destroy(&dmenu_mode);
  cmd_set_arguments(0, NULL);
  g_strfreev(args);
  config.case_sensitive = saved_cs;
  return 0;
}
