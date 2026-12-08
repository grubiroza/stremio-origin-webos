/* tests/subsync/subsync_test.c : Auto-sync over made-up subtitles whose right answer is known (domar 0086): the
   matchers near the playhead (no 24 / 23.976 guessed from minutes, the big frame-rate ratios still found, a check of
   lines already lined up), a whole other subtitle made for the file (one speed for the film, the stretches of a
   subtitle that jumps and where), the map the checks' points ask for (the speed from points far apart, a jump, noise),
   and which listed subtitle was made for this file. No threads (fake/pthread.h: each job runs on the caller's thread),
   no network (a stub hands the reference over). Build and run: see run.sh */
#include "../../src/core/subsync.c"

/* ---- what subsync.c calls outside itself ---- */
static char *refBody; static size_t refLen;
int net_stream_sync(const char *url, int timeoutMs, NetSink sink, void *ud) { (void)url; (void)timeoutMs; if (!refBody) return 0; sink((const unsigned char *)refBody, refLen, ud); return 200; }
void addon_url(char *out, size_t cap, const char *base, const char *resource, const char *type, const char *id, const char *extra) { snprintf(out, cap, "%s/%s/%s/%s/%s.json", base, resource, type, id, extra ? extra : ""); }
void addon_extra_add(char *ex, size_t cap, const char *name, const char *value) { size_t l = strlen(ex); snprintf(ex + l, cap - l, "%s%s=%s", l ? "&" : "", name, value); }
void subs_entry_facts(SubEntry *e, const struct cJSON *s) { (void)e; (void)s; }
const char *subs_lang_canon(const char *code, char *out, size_t cap) { snprintf(out, cap, "%s", code ? code : ""); return out; }
int subs_os_hash(const char *url, double *size, char out[17]) { (void)url; (void)size; (void)out; return 0; }
void subs_free(Cue *c, int n) { for (int i = 0; i < n; i++) free(c[i].t); free(c); }
/* the reference's body as the stub hands it over: one line per subtitle line, "start end words" (seconds) */
int subs_parse_body(const unsigned char *body, size_t len, Cue **out) {
  int cap = 4096, n = 0; Cue *c = malloc(cap * sizeof *c); const char *p = (const char *)body, *end = p + len;
  while (p < end && n < cap) { double s, e; int k = 0; if (sscanf(p, "%lf %lf %n", &s, &e, &k) < 2) break;
    const char *t = p + k, *nl = memchr(t, '\n', end - t); if (!nl) nl = end;
    c[n].s = s; c[n].e = e; c[n].t = malloc(nl - t + 1); memcpy(c[n].t, t, nl - t); c[n].t[nl - t] = 0; n++; p = nl + 1; }
  *out = c; return n;
}

/* ---- made-up subtitles ---- */
static unsigned seed = 12345;
static double rnd(void) { seed = seed * 1103515245u + 12345u; return ((seed >> 8) & 0xffffff) / (double)0x1000000; }
typedef struct { double s, e; char t[96]; } Ln;
#define FILM 3000.0
static Ln R[2000]; static int nR;
/* the reference (the film's own timing): lines of 1-4.5 s, gaps of 0.3-6 s, now and then a scene without words */
static void make_ref(void) {
  nR = 0; double t = 5;
  while (t < FILM && nR < 2000) { Ln *x = &R[nR++]; double len = 1 + rnd() * 3.5; x->s = t; x->e = t + len; int nw = 3 + (int)(rnd() * 6), o = 0;
    for (int k = 0; k < nw; k++) o += snprintf(x->t + o, sizeof x->t - o, "%sw%d", k ? " " : "", (int)(rnd() * 500));
    t = x->e + 0.3 + rnd() * 5.7; if (rnd() < 0.05) t += 10 + rnd() * 30; }
}
/* the subtitle to sync: the reference's lines on the subtitle's own timeline (truth: its own time -> the film's), a
   little jitter, 8 % of the lines missing and 3 % of its own; same: the same words (the same language), else others */
static Cue *make_sub(const SyncMap *truth, int same, int *n) {
  Cue *c = malloc((nR + nR / 10 + 8) * sizeof *c); int k = 0; char w[96];
  for (int i = 0; i < nR; i++) { if (rnd() < 0.08) continue;
    double r1 = 0, r2 = 0, xs0 = syncmap_back(truth, R[i].s, &r1);
    if (fabs(syncmap_at(truth, xs0) - R[i].s) > 1e-6) continue; /* in the film where the subtitle's cut has nothing (a jump forward skips it) */
    c[k].s = xs0 + (rnd() - .5) * 0.08; c[k].e = syncmap_back(truth, R[i].e, &r2) + (rnd() - .5) * 0.08;
    if (same) snprintf(w, sizeof w, "%s", R[i].t); else { int o = 0, nw = 3 + (int)(rnd() * 6); for (int q = 0; q < nw; q++) o += snprintf(w + o, sizeof w - o, "%sv%d", q ? " " : "", (int)(rnd() * 500)); }
    c[k].t = strdup(w); k++;
    if (rnd() < 0.03) { double s = c[k - 1].e + 0.2; c[k].s = s; c[k].e = s + 1.5; c[k].t = strdup("xx yy zz"); k++; } }
  *n = k; return c;
}
static SyncMap one(double f, double d) { SyncMap m; memset(&m, 0, sizeof m); m.n = 1; m.f = f; m.d[0] = d; return m; }
static void ref_body(void) { /* the reference as a file */
  free(refBody); refBody = malloc(nR * 120 + 1); size_t o = 0; for (int i = 0; i < nR; i++) o += sprintf(refBody + o, "%.3f %.3f %s\n", R[i].s, R[i].e, R[i].t); refLen = o; }

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* the file's own track near the playhead, as the player hands it over (the reader keeps 60 s behind, 150 s ahead) */
static SyncResult local_job(const Cue *X, int nx, double center, int again) {
  SyncLine *rl = malloc(nR * sizeof *rl); int k = 0;
  for (int i = 0; i < nR; i++) if (R[i].e > center - 60 && R[i].s < center + 150) { rl[k].s = R[i].s; rl[k].e = R[i].e; rl[k].t = R[i].t; k++; }
  SubSync *j = subsync_start(X, nx, rl, k, center, again); free(rl); SyncResult r; memset(&r, 0, sizeof r);
  CHECK(j && subsync_poll(j, &r), "the job answered"); subsync_drop(j); return r;
}
static SyncResult ref_job(const Cue *X, int nx, double center, int hm, int again) {
  ref_body(); SubQuery q; memset(&q, 0, sizeof q); snprintf(q.type, sizeof q.type, "movie"); snprintf(q.vid, sizeof q.vid, "tt0000001");
  snprintf(q.url, sizeof q.url, "http://x/Film.2024.1080p.WEB.mkv"); SyncRef rf; memset(&rf, 0, sizeof rf); snprintf(rf.url, sizeof rf.url, "t://ref"); snprintf(rf.lang, sizeof rf.lang, "eng"); rf.hm = hm; snprintf(rf.from, sizeof rf.from, "test");
  if (!hm) snprintf(rf.rel, sizeof rf.rel, "Some.Other.Release.720p");
  SubSync *j = subsync_start_ref(X, nx, center, &q, "t://me", "srp", &rf, 1, again); SyncResult r; memset(&r, 0, sizeof r);
  CHECK(j && subsync_poll(j, &r), "the job answered"); subsync_drop(j); return r;
}
static void free_sub(Cue *c, int n) { subs_free(c, n); }
/* the subtitle's lines the found map puts more than 0.25 s from where the truth has them (a jump between two lines may
   sit anywhere between them: only the lines count) */
static int misplaced(const Cue *X, int n, const SyncMap *found, const SyncMap *truth) {
  int bad = 0; for (int i = 0; i < n; i++) if (strcmp(X[i].t, "xx yy zz") && fabs(syncmap_at(found, X[i].s) - syncmap_at(truth, X[i].s)) > 0.25) bad++; return bad; }

/* two real subtitles (each a file of "start end words" lines): the first synced against the second as a subtitle made
   for this file, the whole film's answer printed (a pair that needs no jump must not get one) */
static int real_pair(const char *xf, const char *rf, double center) {
  FILE *a = fopen(xf, "rb"), *b = fopen(rf, "rb"); if (!a || !b) { printf("cannot read %s / %s\n", xf, rf); return 2; }
  static char xb[1 << 21]; size_t xl = fread(xb, 1, sizeof xb - 1, a); fclose(a); free(refBody); refBody = malloc(1 << 21); refLen = fread(refBody, 1, (1 << 21) - 1, b); fclose(b);
  Cue *X = NULL; int n = subs_parse_body((const unsigned char *)xb, xl, &X);
  SubQuery q; memset(&q, 0, sizeof q); snprintf(q.type, sizeof q.type, "series"); snprintf(q.vid, sizeof q.vid, "tt0000001:1:1");
  SyncRef r1; memset(&r1, 0, sizeof r1); snprintf(r1.url, sizeof r1.url, "t://ref"); snprintf(r1.lang, sizeof r1.lang, "eng"); r1.hm = 1; snprintf(r1.from, sizeof r1.from, "test");
  SubSync *j = subsync_start_ref(X, n, center, &q, "t://me", "srp", &r1, 1, 0); SyncResult r; memset(&r, 0, sizeof r); subsync_poll(j, &r); subsync_drop(j);
  printf("%s vs %s: st %d, x%.4f, %d stretch(es):", xf, rf, r.st, r.map.f, r.map.n); for (int k = 0; k < r.map.n; k++) printf(" %+.2f s from %.0f", r.map.d[k], r.map.x0[k]); printf(", whole %d\n", r.whole);
  subs_free(X, n); free(refBody); refBody = NULL; return 0;
}

int main(int argc, char **argv) {
  const double F24 = 24 / 23.976, F25 = 25 / 23.976;
  if (argc >= 3) return real_pair(argv[1], argv[2], argc > 3 ? atof(argv[3]) : 600);
  if (getenv("SEED")) seed = (unsigned)atoi(getenv("SEED")); /* (other made-up films: SEED=n) */
  make_ref();
  /* 1. near the playhead, a subtitle 24 / 23.976 off: no speed from three minutes, the shift right where it is watched */
  { SyncMap t = one(F24, 2.0); int n; Cue *X = make_sub(&t, 0, &n); SyncResult r = local_job(X, n, 1500, 0);
    double xc = syncmap_back(&t, 1500, NULL), sh = xc * r.f + r.d - 1500;
    CHECK(r.st == SYNC_OK, "1: answered (st %d)", r.st); CHECK(r.f == 1, "1: ratio 1 near the playhead (x%.4f)", r.f); CHECK(fabs(sh) < 0.2, "1: in place at the playhead (%.2f s off)", sh);
    CHECK(r.map.n == 1 && !r.whole, "1: one stretch, not the whole film"); free_sub(X, n); }
  /* 2. a 25 fps subtitle on a 23.976 film: that big a ratio is still found near the playhead */
  { SyncMap t = one(F25, 0.5); int n; Cue *X = make_sub(&t, 0, &n); SyncResult r = local_job(X, n, 1500, 0);
    CHECK(r.st == SYNC_OK && fabs(r.f - F25) < 1e-6, "2: 25 / 23.976 found (st %d, x%.4f)", r.st, r.f); CHECK(fabs(r.d - 0.5) < 0.2, "2: shift %.2f (0.5)", r.d); free_sub(X, n); }
  /* 3. a check of lines already lined up (again): only how far off they are here, ratio 1 */
  { SyncMap t = one(1, 0.4); int n; Cue *X = make_sub(&t, 1, &n); SyncResult r = local_job(X, n, 2200, 1);
    CHECK(r.st == SYNC_OK && r.f == 1 && fabs(r.d - 0.4) < 0.12, "3: again: %.2f s x%.4f (0.4, 1)", r.d, r.f); free_sub(X, n); }
  /* 4. a whole other subtitle made for this file, other words: one speed for the film (24 / 23.976 is told over it) */
  { SyncMap t = one(F24, -0.8); int n; Cue *X = make_sub(&t, 0, &n); SyncResult r = ref_job(X, n, 600, 1, 0);
    CHECK(r.st == SYNC_OK && fabs(r.f - F24) < 1e-6, "4: whole film x%.4f (st %d)", r.f, r.st); CHECK(fabs(r.d + 0.8) < 0.2, "4: shift %.2f (-0.8)", r.d);
    CHECK(r.map.n == 1, "4: one stretch (%d)", r.map.n); CHECK(r.whole, "4: the whole film"); free_sub(X, n); }
  /* 5. a subtitle that jumps 6 s at 28:20, timing only: two stretches, the jump in its place */
  { SyncMap t; memset(&t, 0, sizeof t); t.n = 2; t.f = 1; t.d[0] = 1.0; t.d[1] = 7.0; t.x0[1] = 1700; int n; Cue *X = make_sub(&t, 0, &n); SyncResult r = ref_job(X, n, 600, 1, 0);
    CHECK(r.st == SYNC_OK, "5: answered (st %d)", r.st); CHECK(r.map.n == 2, "5: two stretches (%d)", r.map.n);
    if (r.map.n == 2) { CHECK(fabs(r.map.d[0] - 1) < 0.15 && fabs(r.map.d[1] - 7) < 0.15, "5: shifts %.2f %.2f (1, 7)", r.map.d[0], r.map.d[1]); int bad = misplaced(X, n, &r.map, &t); CHECK(bad <= 1, "5: %d of %d lines misplaced (jump at %.1f, 1700)", bad, n, r.map.x0[1]); }
    CHECK(r.whole, "5: the whole film"); free_sub(X, n); }
  /* 6. the same with the same words, and the playhead after the jump */
  { SyncMap t; memset(&t, 0, sizeof t); t.n = 2; t.f = 1; t.d[0] = -2.0; t.d[1] = 3.5; t.x0[1] = 2100; int n; Cue *X = make_sub(&t, 1, &n); SyncResult r = ref_job(X, n, 2600, 1, 0);
    CHECK(r.st == SYNC_OK && r.map.n == 2, "6: two stretches (st %d, %d)", r.st, r.map.n);
    if (r.map.n == 2) { CHECK(fabs(r.map.d[0] + 2) < 0.12 && fabs(r.map.d[1] - 3.5) < 0.12, "6: shifts %.2f %.2f (-2, 3.5)", r.map.d[0], r.map.d[1]); int bad = misplaced(X, n, &r.map, &t); CHECK(bad <= 1, "6: %d of %d lines misplaced (jump at %.1f, 2100)", bad, n, r.map.x0[1]); }
    free_sub(X, n); }
  /* 6b. a jump back: the subtitle has 20 s of its own (a scene this cut doesn't have) */
  { SyncMap t; memset(&t, 0, sizeof t); t.n = 2; t.f = 1; t.d[0] = 2.0; t.d[1] = -18.0; t.x0[1] = 1520; int n; Cue *X = make_sub(&t, 0, &n);
    for (int i = 0; i < n; i++) if (X[i].s > 1500 && X[i].s < 1520) { free(X[i].t); X[i].t = strdup("qq rr ss"); } /* (its own lines there: nothing in the film) */
    Cue *Y = realloc(X, (n + 6) * sizeof *X); X = Y; for (int k = 0; k < 6; k++) { X[n].s = 1501 + k * 3; X[n].e = X[n].s + 2; X[n].t = strdup("xx yy zz"); n++; }
    SyncResult r = ref_job(X, n, 2500, 1, 0); int bad = r.map.n ? misplaced(X, n, &r.map, &t) : n;
    CHECK(r.st == SYNC_OK && r.map.n == 2 && bad <= 2, "6b: st %d, %d stretches (%.2f %.2f from %.1f), %d misplaced", r.st, r.map.n, r.map.d[0], r.map.d[1], r.map.x0[1], bad); free_sub(X, n); }
  /* 6c. a jump of 45 s (a long scene): found too */
  { SyncMap t; memset(&t, 0, sizeof t); t.n = 2; t.f = 1; t.d[0] = 0.5; t.d[1] = 45.5; t.x0[1] = 1200; int n; Cue *X = make_sub(&t, 0, &n); SyncResult r = ref_job(X, n, 400, 1, 0); int bad = r.map.n ? misplaced(X, n, &r.map, &t) : n;
    CHECK(r.st == SYNC_OK && r.map.n == 2 && bad <= 1, "6c: st %d, %d stretches (%.2f %.2f from %.1f), %d misplaced, whole %d", r.st, r.map.n, r.map.d[0], r.map.n > 1 ? r.map.d[1] : 0, r.map.x0[1], bad, r.whole); free_sub(X, n); }
  /* 7. another subtitle of this video (not made for this file): one stretch, not taken for the whole film */
  { SyncMap t = one(1, 1.2); int n; Cue *X = make_sub(&t, 0, &n); SyncResult r = ref_job(X, n, 900, 0, 0);
    CHECK(r.st == SYNC_OK && r.map.n == 1 && !r.whole && fabs(r.d - 1.2) < 0.2, "7: st %d, %d stretch(es), whole %d, %.2f s", r.st, r.map.n, r.whole, r.d); free_sub(X, n); }
  /* 8. the points' map */
  { SyncMap m; SyncAnchor a[8];
    a[0] = (SyncAnchor){ 400, 400.3 }; CHECK(syncmap_fit(a, 1, 1, &m) == 1 && m.f == 1 && fabs(m.d[0] - 0.3) < 1e-9, "8a: one point");
    for (int i = 0; i < 3; i++) { double tt = 300 + i * 900.0; a[i].t = tt; a[i].x = (tt - 0.5) / F24 + (i == 1 ? 0.05 : -0.04); }
    CHECK(syncmap_fit(a, 3, 1, &m) == 1 && fabs(m.f - F24) < 1e-9, "8b: 24 / 23.976 from points 15 min apart (x%.4f, %d)", m.f, m.n);
    CHECK(fabs(syncmap_at(&m, (2100 - 0.5) / F24) - 2100) < 0.1, "8b: in place at the last point");
    a[0] = (SyncAnchor){ 399.7, 400 }; a[1] = (SyncAnchor){ 1199.7, 1200 }; a[2] = (SyncAnchor){ 2093.7, 2100 }; a[3] = (SyncAnchor){ 2993.7, 3000 };
    CHECK(syncmap_fit(a, 4, 1, &m) == 2 && m.f == 1, "8c: a jump: 2 stretches (%d, x%.4f)", m.n, m.f);
    if (m.n == 2) CHECK(fabs(m.d[0] - 0.3) < 1e-6 && fabs(m.d[1] - 6.3) < 1e-6 && m.x0[1] > 1199.7 && m.x0[1] < 2093.7, "8c: %.2f %.2f from %.1f", m.d[0], m.d[1], m.x0[1]);
    a[0] = (SyncAnchor){ 374.67, 375 }; a[1] = (SyncAnchor){ 421.7, 422 }; /* 12-07: two presses 47 s apart */
    CHECK(syncmap_fit(a, 2, 1, &m) == 1 && m.f == 1, "8d: 47 s apart: ratio 1 (x%.4f)", m.f);
    a[0] = (SyncAnchor){ 500, 500.2 }; a[1] = (SyncAnchor){ 1400, 1399.9 }; a[2] = (SyncAnchor){ 2300, 2300.15 };
    CHECK(syncmap_fit(a, 3, 1, &m) == 1 && m.f == 1, "8e: noise 0.2 s: one stretch, ratio 1 (%d, x%.4f)", m.n, m.f);
    a[0] = (SyncAnchor){ 1929.25, 1929 }; a[1] = (SyncAnchor){ 2079.25, 2079 }; a[2] = (SyncAnchor){ 2278, 2278 }; /* the TV, 2026-12-08: three checks over 6 minutes */
    CHECK(syncmap_fit(a, 3, 1, &m) == 1 && m.f == 1, "8g: 6 minutes, 0.25 s apart: ratio 1 (x%.4f)", m.f);
    a[0] = (SyncAnchor){ 1000 / F25, 1000.4 }; a[1] = (SyncAnchor){ 1900 / F25, 1900.3 };
    CHECK(syncmap_fit(a, 2, F25, &m) == 1 && fabs(m.f - F25) < 1e-9, "8f: the big ratio kept (x%.4f)", m.f); }
  /* 9. the map both ways, over a jump forward and one back */
  { SyncMap m; memset(&m, 0, sizeof m); m.n = 3; m.f = 1; m.d[0] = 0; m.d[1] = 5; m.x0[1] = 1000; m.d[2] = 2; m.x0[2] = 2000;
    CHECK(syncmap_at(&m, 999) == 999 && syncmap_at(&m, 1000) == 1005 && syncmap_at(&m, 2500) == 2502, "9: at");
    double r; CHECK(fabs(syncmap_back(&m, 1500, &r) - 1495) < 1e-9 && r == 1 && fabs(syncmap_back(&m, 2003, NULL) - 2001) < 1e-9 && fabs(syncmap_back(&m, 500, NULL) - 500) < 1e-9, "9: back"); }
  /* 10. made for this file */
  { SubEntry e; memset(&e, 0, sizeof e); e.from = SUB_ADDON; const char *file = "Show.S02E04.2160p.WEB-DL.DDP5.1.DV.HDR.H.265-GRP.mkv";
    e.hm = 1; CHECK(subsync_fits(file, &e) == 3, "10: by the hash"); e.hm = 0; e.from = SUB_STREAM; CHECK(subsync_fits(file, &e) == 2, "10: the stream's own"); e.from = SUB_ADDON;
    snprintf(e.rel, sizeof e.rel, "Show.S02E04.1080p.WEB-DL.H.264-GRP"); CHECK(subsync_fits(file, &e) == 1, "10: the file name");
    snprintf(e.rel, sizeof e.rel, "Show.S02E05.1080p.WEB-DL.H.264-GRP"); CHECK(subsync_fits(file, &e) == 0, "10: another episode");
    snprintf(e.rel, sizeof e.rel, "Another Film 2024"); CHECK(subsync_fits(file, &e) == 0, "10: another title");
    CHECK(subsync_fits("", &e) == 0, "10: the stream's name unknown"); }
  free(refBody);
  if (fails) { printf("%d FAILED\n", fails); return 1; }
  printf("all ok\n"); return 0;
}
