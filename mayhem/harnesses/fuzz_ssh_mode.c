/* ssh mode through the Mode API: mode_init(&ssh_mode) parses $HOME/.ssh/config (Host/Include/
 * UserKnownHostsFile), $HOME/.ssh/known_hosts and the ssh history cache in cache_dir.
 * Input layout: three sections separated by a NUL byte: known_hosts \0 ssh config \0 history. */
#include "config.h"
#include "helper.h"
#include "mode.h"
#include "modes/ssh.h"
#include "rofi.h"
#include "rofi-types.h"
#include "settings.h"
#include <glib.h>
#include <glib/gstdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char *home, *sshdir, *known_hosts, *ssh_config, *history_file, *included;
static rofi_int_matcher **tokens;

static void write_part(const char *path, const uint8_t *p, size_t n) {
  if (!g_file_set_contents(path, (const char *)p, n, NULL)) abort();
}

int LLVMFuzzerInitialize(int *argc, char ***argv) {
  (void)argc; (void)argv;
  /* A GLib critical is a programming error: abort so Mayhem gets a backtrace. */
  g_log_set_always_fatal(G_LOG_FATAL_MASK | G_LOG_LEVEL_CRITICAL);
  const char *tmp = getenv("TMPDIR");
  home = g_build_filename(tmp ? tmp : "/tmp", "rofi-ssh-XXXXXX", NULL);
  if (g_mkdtemp(home) == NULL) abort();
  /* glib caches the home dir on first use: set HOME before any g_get_home_dir() call. */
  setenv("HOME", home, 1);
  sshdir = g_build_filename(home, ".ssh", NULL);
  g_mkdir_with_parents(sshdir, 0700);
  known_hosts = g_build_filename(sshdir, "known_hosts", NULL);
  ssh_config = g_build_filename(sshdir, "config", NULL);
  history_file = g_build_filename(home, "rofi-2.sshcache", NULL);
  included = g_build_filename(sshdir, "included", NULL);
  cache_dir = home;
  if (chdir(home) != 0) abort();
  config.parse_known_hosts = TRUE;
  config.parse_hosts = FALSE; /* /etc/hosts is not fuzzer input */
  config.disable_history = FALSE;
  tokens = helper_tokenize("a", FALSE);
  return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  const uint8_t *parts[3] = {data, NULL, NULL};
  size_t lens[3] = {size, 0, 0};
  for (int i = 0; i < 2; i++) {
    const uint8_t *nul = memchr(parts[i], 0, lens[i]);
    if (nul == NULL) break;
    parts[i + 1] = nul + 1;
    lens[i + 1] = lens[i] - (size_t)(nul + 1 - parts[i]);
    lens[i] = (size_t)(nul - parts[i]);
  }
  write_part(known_hosts, parts[0], lens[0]);
  write_part(ssh_config, parts[1] ? parts[1] : (const uint8_t *)"", lens[1]);
  write_part(history_file, parts[2] ? parts[2] : (const uint8_t *)"", lens[2]);
  /* An "Include included" line in the config pulls the known_hosts bytes in as a config too. */
  write_part(included, parts[0], lens[0]);

  if (mode_init(&ssh_mode)) {
    unsigned int n = mode_get_num_entries(&ssh_mode);
    for (unsigned int i = 0; i < n; i++) {
      int state = 0;
      GList *attrs = NULL;
      char *v = mode_get_display_value(&ssh_mode, i, &state, &attrs, TRUE);
      g_free(v);
      g_list_free_full(attrs, (GDestroyNotify)pango_attribute_destroy);
      (void)mode_token_match(&ssh_mode, tokens, i);
      g_free(mode_get_completion(&ssh_mode, i));
    }
  }
  mode_destroy(&ssh_mode);
  return 0;
}
