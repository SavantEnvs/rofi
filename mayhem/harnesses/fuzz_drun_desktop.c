/* drun mode through the Mode API. Default build: the input is a .desktop file in
 * $XDG_DATA_HOME/applications, parsed by drun.c read_desktop_file (GKeyFile fields, categories,
 * keywords, actions) and then rendered/matched. With -DDRUN_CACHE the input is instead the binary
 * drun desktop cache (cache_dir/rofi-drun-desktop.cache) read by drun_read_cache. */
#include "config.h"
#include "helper.h"
#include "mode.h"
#include "modes/drun.h"
#include "rofi.h"
#include "rofi-types.h"
#include "settings.h"
#include "timings.h"
#include <glib.h>
#include <glib/gstdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char *input_path;
static rofi_int_matcher **tokens;

int LLVMFuzzerInitialize(int *argc, char ***argv) {
  (void)argc; (void)argv;
  /* A GLib critical is a programming error: abort so Mayhem gets a backtrace. */
  g_log_set_always_fatal(G_LOG_FATAL_MASK | G_LOG_LEVEL_CRITICAL);
  /* rofi.c main() starts the global timer (TIMINGS_START) before any mode runs; TICK() in the
   * modes reads it. */
  rofi_timings_init();
  const char *tmp = getenv("TMPDIR");
  char *root = g_build_filename(tmp ? tmp : "/tmp", "rofi-drun-XXXXXX", NULL);
  if (g_mkdtemp(root) == NULL) abort();
  char *data_home = g_build_filename(root, "data", NULL);
  char *apps = g_build_filename(data_home, "applications", NULL);
  char *sys = g_build_filename(root, "sys", NULL);
  char *cache = g_build_filename(root, "cache", NULL);
  g_mkdir_with_parents(apps, 0700);
  g_mkdir_with_parents(sys, 0700);
  g_mkdir_with_parents(cache, 0700);
  /* glib caches the XDG dirs on first use: set them before any glib XDG call. Only our own
   * scratch dirs are scanned, never the image's /usr/share/applications. */
  setenv("HOME", root, 1);
  setenv("XDG_DATA_HOME", data_home, 1);
  setenv("XDG_DATA_DIRS", sys, 1);
  setenv("XDG_CURRENT_DESKTOP", "GNOME:fuzz", 1);
  cache_dir = cache;
  if (chdir(root) != 0) abort();
  config.drun_show_actions = TRUE;
#ifdef DRUN_CACHE
  config.drun_use_desktop_cache = TRUE;
  config.drun_reload_desktop_cache = FALSE;
  input_path = g_build_filename(cache, "rofi-drun-desktop.cache", NULL);
#else
  config.drun_use_desktop_cache = FALSE;
  input_path = g_build_filename(apps, "fuzz.desktop", NULL);
#endif
  tokens = helper_tokenize("a", FALSE);
  return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (!g_file_set_contents(input_path, (const char *)data, size, NULL)) abort();
  if (mode_init(&drun_mode)) {
    unsigned int n = mode_get_num_entries(&drun_mode);
    for (unsigned int i = 0; i < n; i++) {
      int state = 0;
      GList *attrs = NULL;
      g_free(mode_get_display_value(&drun_mode, i, &state, &attrs, TRUE));
      g_list_free_full(attrs, (GDestroyNotify)pango_attribute_destroy);
      (void)mode_token_match(&drun_mode, tokens, i);
      g_free(mode_get_completion(&drun_mode, i));
    }
  }
  mode_destroy(&drun_mode);
  return 0;
}
