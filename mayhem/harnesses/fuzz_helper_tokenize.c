/* Matcher construction and matching: helper_tokenize() (normal/regex/glob/fuzzy/prefix, '-'
 * negation, GRegex), helper_token_match(), and the fuzzy/fzf scorers and levenshtein.
 * Input: byte 0 picks matching method / tokenize / case-sensitivity; the rest is
 * "pattern\0haystack". */
#include "config.h"
#include "helper.h"
#include "rofi-types.h"
#include "settings.h"
#include <glib.h>
#include <stdint.h>
#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size < 1) return -1;
  uint8_t sel = data[0];
  data++; size--;
  const uint8_t *nul = memchr(data, 0, size);
  size_t plen = nul ? (size_t)(nul - data) : size;
  /* rofi forces every user string to valid UTF-8 (rofi_force_utf8) before matching. */
  char *pattern = rofi_force_utf8((const char *)data, plen);
  char *hay = nul ? rofi_force_utf8((const char *)nul + 1, size - plen - 1) : g_strdup("");

  MatchingMethod saved_mm = config.matching_method;
  unsigned int saved_tok = config.tokenize;
  config.matching_method = (MatchingMethod)(sel % MM_NUM_MATCHERS);
  config.tokenize = (sel >> 3) & 1;
  int cs = (sel >> 4) & 1;

  rofi_int_matcher **tokens = helper_tokenize(pattern, cs);
  if (tokens) (void)helper_token_match(tokens, hay);
  helper_tokenize_free(tokens);

  glong pl = g_utf8_strlen(pattern, -1), hl = g_utf8_strlen(hay, -1);
  (void)rofi_scorer_fuzzy_evaluate(pattern, pl, hay, hl, cs);
  int s = rofi_scorer_fzf_v2_evaluate(pattern, pl, hay, hl, cs);
  (void)rofi_scorer_fzf_v2_sort_key(s, hay);
  (void)levenshtein(pattern, pl, hay, hl, cs);

  config.matching_method = saved_mm;
  config.tokenize = saved_tok;
  g_free(pattern);
  g_free(hay);
  return 0;
}
