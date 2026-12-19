/* domar (0099): vhead.c on the PC (zig cc as a plain C compiler). Each stdin line: a Matroska CodecID, a tab, the
   track's CodecPrivate in hex (dump_priv.py makes them from files' heads); out: what vhead read, one line each.
     zig cc -std=c11 -Isrc tests/vhead/vhead_test.c src/core/vhead.c -o build/vhead_test.exe
     python tests/vhead/dump_priv.py < list.txt | build/vhead_test.exe */
#include "core/vhead.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int hexv(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
int main(void) {
  static char line[1 << 20]; static unsigned char b[1 << 19];
  while (fgets(line, sizeof line, stdin)) {
    char *tab = strchr(line, '\t'); if (!tab) continue; *tab = 0; char *h = tab + 1; long n = 0;
    while (hexv(h[0]) >= 0 && hexv(h[1]) >= 0 && n < (long)sizeof b) { b[n++] = (unsigned char)(hexv(h[0]) << 4 | hexv(h[1])); h += 2; }
    VHead v; int ok = strstr(line, "HEVC") ? vhead_hevc(b, n, &v) : strstr(line, "AVC") ? vhead_avc(b, n, &v) : -1;
    if (ok < 0) { printf("-\n"); continue; }
    printf("ok=%d bd=%d trc=%d prim=%d intl=%d w=%d h=%d fps=%.3f cll=%d mast=%d\n", ok, v.bitDepth, v.trc, v.prim, v.interlaced, v.width, v.height, v.fps, v.cll, v.mast);
  }
  return 0;
}
