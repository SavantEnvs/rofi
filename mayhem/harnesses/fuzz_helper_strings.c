/* helper.c string utilities that take user-supplied strings: command-template expansion
 * (helper_parse_setup: {key} substitution + g_shell_parse_argv, used for -ssh-command/-run-command),
 * range lists (parse_ranges: -u/-a), the -format output formatter (rofi_output_formatted_line),
 * {key} replacement (helper_string_replace_if_exists) and UTF-8/Latin-1 repair.
 * Input: byte 0 selects the function, the rest is the string. */
#include "config.h"
#include "helper.h"
#include "rofi-types.h"
#include "settings.h"
#include <glib.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>

static int devnull_fd = -1;

int LLVMFuzzerInitialize(int *argc, char ***argv) {
  (void)argc; (void)argv;
  /* A GLib critical is a programming error: abort so Mayhem gets a backtrace. */
  g_log_set_always_fatal(G_LOG_FATAL_MASK | G_LOG_LEVEL_CRITICAL);
  devnull_fd = open("/dev/null", O_WRONLY);
  return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size < 1) return -1;
  uint8_t sel = data[0] % 5;
  char *raw = g_strndup((const char *)data + 1, size - 1);
  char *str = rofi_force_utf8(raw, strlen(raw));
  switch (sel) {
  case 0: {
    char **args = NULL;
    int argc = 0;
    if (helper_parse_setup(str, &args, &argc, "{host}", "example.org", "{port}", "22",
                           "{cmd}", "ls -l", (char *)0) == TRUE)
      g_strfreev(args);
    break;
  }
  case 1: {
    rofi_range_pair *list = NULL;
    unsigned int len = 0;
    parse_ranges(str, &list, &len);
    g_free(list);
    break;
  }
  case 2: {
    /* rofi_output_formatted_line writes to stdout: point it at /dev/null. */
    const char *nul = memchr(data + 1, 0, size - 1);
    char *line = nul ? rofi_force_utf8(nul + 1, (data + size) - (const uint8_t *)(nul + 1))
                     : g_strdup("entry one");
    fflush(stdout);
    int saved = dup(STDOUT_FILENO);
    if (devnull_fd >= 0) dup2(devnull_fd, STDOUT_FILENO);
    rofi_output_formatted_line(str, line, 3, "filter text");
    fflush(stdout);
    if (saved >= 0) { dup2(saved, STDOUT_FILENO); close(saved); }
    g_free(line);
    break;
  }
  case 3:
    g_free(helper_string_replace_if_exists(str, "{host}", "example.org", "{port}", "22",
                                           "{cmd}", "ls", (char *)0));
    break;
  case 4:
    g_free(rofi_latin_to_utf8_strdup(raw, (gssize)(size - 1)));
    break;
  }
  g_free(str);
  g_free(raw);
  return 0;
}
