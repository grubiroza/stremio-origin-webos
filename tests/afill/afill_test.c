/* domar (0079): afill.c on the PC (zig cc as a plain C compiler). TS segments as the converter makes them (here: by
   ffmpeg's segment muxer, -c copy, -output_ts_offset 10) go through the filter one after another, handed on with the
   carry, each written out (odd write sizes: packets cut between writes, as the muxer's 32 KB do), for ffprobe / ffmpeg
   to read back.
     zig cc -std=c11 -Isrc tests/afill/afill_test.c src/core/afill.c -o build/afill_test.exe
     build/afill_test.exe <out%02d.ts> <channels> <seg0.ts>:<seconds> [<seg1.ts>:<seconds> ...] */
#include "core/afill.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int put(void *ud, const unsigned char *p, int n) { return fwrite(p, 1, (size_t)n, (FILE *)ud) == (size_t)n ? n : -1; }

int main(int argc, char **argv) {
  if (argc < 4) { fprintf(stderr, "usage: afill_test out%%02d.ts channels seg.ts:seconds ...\n"); return 2; }
  int ch = atoi(argv[2]); AfillCarry carry = AFILL_CARRY0; long tot = 0;
  for (int k = 3; k < argc; k++) {
    char nm[1024]; snprintf(nm, sizeof nm, "%s", argv[k]); char *c = strrchr(nm, ':'); double dur = 0; if (c && c > nm + 1) { dur = atof(c + 1); *c = 0; }
    FILE *in = fopen(nm, "rb"); if (!in) { perror(nm); return 2; }
    fseek(in, 0, SEEK_END); long n = ftell(in); fseek(in, 0, SEEK_SET);
    unsigned char *b = malloc((size_t)n + 1); if (!b || fread(b, 1, (size_t)n, in) != (size_t)n) { fprintf(stderr, "read\n"); return 2; } fclose(in);
    char on[1024]; snprintf(on, sizeof on, argv[1], k - 3); FILE *out = fopen(on, "wb"); if (!out) { perror(on); return 2; }
    Afill *f = afill_new(ch, dur, &carry, put, out); if (!f) return 2;
    long at = 0; while (at < n) { int cc = (int)(n - at > 7001 ? 7001 : n - at); if (afill_write(f, b + at, cc) != cc) { fprintf(stderr, "write failed\n"); return 1; } at += cc; }
    if (afill_flush(f) < 0) { fprintf(stderr, "flush failed\n"); return 1; }
    long fr; double fs, fa; afill_stats(f, &fr, &fs, &fa); afill_carry(f, &carry); afill_free(f); fclose(out); free(b); tot += fr;
    printf("segment %d (%.3f s): %ld silent frames (%.2f s), the file's sound %s%.3f s into it\n", k - 3, dur, fr, fs, fa < 0 ? "none, " : "", fa < 0 ? 0 : fa);
  }
  printf("%ld silent frames in all\n", tot);
  return 0;
}
