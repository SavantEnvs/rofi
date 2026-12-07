/* History file parser and rewriter (source/history.c): history_get_list() parses the
 * "<count> <entry>" lines, history_set()/history_remove() parse, sort, truncate and rewrite the
 * file, skipping entries that start with one of config.ignored_prefixes.
 *
 * Input layout: byte 0 sets config.max_history_size (0..63, the -max-history-size option); then a
 * line of ';'-separated ignored prefixes (-ignored-prefixes), a line holding the entry to add and
 * remove (what a mode passes after the user picks a row), and the rest is the history file. */
#include "config.h"
#include "history.h"
#include "rofi-types.h"
#include "settings.h"
#include <glib.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char *path;

/* Splits the next '\n'-terminated line off *data (the whole rest when there is no newline). */
static char *next_line(const uint8_t **data, size_t *size) {
  const uint8_t *nl = memchr(*data, '\n', *size);
  size_t n = nl ? (size_t)(nl - *data) : *size;
  char *line = g_strndup((const char *)*data, n);
  *data += nl ? n + 1 : n;
  *size -= nl ? n + 1 : n;
  return line;
}

int LLVMFuzzerInitialize(int *argc, char ***argv) {
  (void)argc; (void)argv;
  /* A GLib critical is a programming error: abort so Mayhem gets a backtrace. */
  g_log_set_always_fatal(G_LOG_FATAL_MASK | G_LOG_LEVEL_CRITICAL);
  const char *tmp = getenv("TMPDIR");
  char *dir = g_build_filename(tmp ? tmp : "/tmp", "rofi-history-XXXXXX", NULL);
  if (g_mkdtemp(dir) == NULL) abort();
  path = g_build_filename(dir, "history", NULL);
  config.disable_history = FALSE;
  return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size < 1) return -1;
  unsigned int saved_max = config.max_history_size;
  char *saved_prefixes = config.ignored_prefixes;
  config.max_history_size = data[0] % 64;
  data++; size--;
  /* history_set() strtok()s config.ignored_prefixes in place: give it a fresh copy per input. */
  char *prefixes = next_line(&data, &size);
  char *entry = next_line(&data, &size);
  if (!g_file_set_contents(path, (const char *)data, size, NULL)) abort();

  unsigned int n = 0;
  char **list = history_get_list(path, &n);
  g_strfreev(list);
  config.ignored_prefixes = prefixes;
  history_set(path, entry);
  history_set(path, entry);
  g_free(prefixes);
  config.ignored_prefixes = g_strdup("");
  history_remove(path, entry);
  n = 0;
  list = history_get_list(path, &n);
  g_strfreev(list);

  g_free(config.ignored_prefixes);
  g_free(entry);
  config.ignored_prefixes = saved_prefixes;
  config.max_history_size = saved_max;
  return 0;
}
