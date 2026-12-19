/* domar (0066): hvccfix.c on the PC (zig cc as a plain C compiler). A Matroska file is read as the converter would read
   it; the plan is printed, and with an out name the whole file is written with the patches over it (for ffmpeg /
   mkvinfo to read back). Reads come in odd-sized pieces, so patches across a read's edge are tried too.
     zig cc -std=c11 -Isrc tests/hvccfix/hvccfix_test.c src/core/hvccfix.c -o build/hvccfix_test.exe
     build/hvccfix_test.exe <in.mkv> [out.mkv] */
#include "core/hvccfix.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *in;
static long reads;
static int rd(void *ud, long long pos, unsigned char *buf, int n) {
  (void)ud; reads++;
  if (n > 7777) n = 7777; /* (as the app's reader: fewer bytes than asked now and then) */
  if (fseek(in, (long)pos, SEEK_SET)) return -1;
  return (int)fread(buf, 1, (size_t)n, in);
}

int main(int argc, char **argv) {
  if (argc < 2) { fprintf(stderr, "usage: hvccfix_test in.mkv [out.mkv]\n"); return 2; }
  in = fopen(argv[1], "rb"); if (!in) { perror("open"); return 2; }
  HvccPatch p[4]; char why[400];
  int cll = 0, mast = 0; int np = hvcc_fix_plan(rd, NULL, p, 4, why, sizeof why, &cll, &mast);
  printf("the first keyframe's HDR10 values: MaxCLL %d, mastering %d nits\n", cll, mast); /* domar (0099) */
  printf("plan %d (%ld reads): %s\n", np, reads, why);
  for (int i = 0; i < np; i++) {
    printf("  patch at %lld, %d B, type %d:", p[i].at, p[i].len, p[i].type);
    for (int k = 0; k < p[i].len; k++) printf(" %02x", p[i].b[k]);
    printf("\n");
  }
  if (argc > 2) {
    FILE *o = fopen(argv[2], "wb"); if (!o) { perror("out"); return 2; }
    unsigned char buf[5000]; long long pos = 0; int k;
    while ((k = rd(NULL, pos, buf, 4999)) > 0) { hvcc_fix_apply(p, np > 0 ? np : 0, pos, buf, k); fwrite(buf, 1, (size_t)k, o); pos += k; }
    fclose(o); printf("written %lld B\n", pos);
  }
  return 0;
}
