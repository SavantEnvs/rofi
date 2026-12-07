/* Theme/config (.rasi) parser: the flex/bison grammar in lexer/, theme.c, css-colors.c and the
 * configuration{} block handling in xrmoptions.c, through the public rofi_theme_parse_string(). */
#include "config.h"
#include "rofi-types.h"
#include "settings.h"
#include "theme.h"
#include <glib.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static Settings config_snapshot;

int LLVMFuzzerInitialize(int *argc, char ***argv) {
  (void)argc; (void)argv;
  /* A GLib critical is a programming error: abort so Mayhem gets a backtrace. */
  g_log_set_always_fatal(G_LOG_FATAL_MASK | G_LOG_LEVEL_CRITICAL);
  /* @import/@theme resolve relative paths against the cwd: run from an empty scratch dir. */
  const char *tmp = getenv("TMPDIR");
  char *dir = g_build_filename(tmp ? tmp : "/tmp", "rofi-theme-XXXXXX", NULL);
  if (g_mkdtemp(dir) != NULL && chdir(dir) != 0) { perror("chdir"); }
  config_snapshot = config;
  return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  char *str = g_malloc(size + 1);
  memcpy(str, data, size);
  str[size] = '\0';
  FILE *devnull = fopen("/dev/null", "w");
  if (rofi_theme_parse_string(str) == FALSE) {
    rofi_theme_parse_process_conditionals();
    rofi_theme_parse_process_links();
    /* rofi_theme_print writes to stdout: redirect so the fuzzer log stays readable. */
    fflush(stdout);
    int saved = dup(STDOUT_FILENO);
    if (devnull) dup2(fileno(devnull), STDOUT_FILENO);
    rofi_theme_print(rofi_theme);
    fflush(stdout);
    if (saved >= 0) { dup2(saved, STDOUT_FILENO); close(saved); }
  }
  if (devnull) fclose(devnull);
  rofi_theme_free(rofi_theme);
  rofi_theme = NULL;
  rofi_theme_free_parsed_files();
  /* A configuration{} block writes the global Settings: restore it so each input starts equal. */
  config = config_snapshot;
  g_free(str);
  return 0;
}
