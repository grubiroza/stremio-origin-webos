#include "core/hproxy.h"
#include "core/net.h"
#include "core/sbdts.h"
#include "core/dvts.h"
#include "core/hvccfix.h"
#include "core/afill.h"
#include "platform/plat.h"
#include "platform/mem.h"
#include <SDL2/SDL.h>
#include <dlfcn.h>
#include <time.h>
#include <sys/resource.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <pthread.h>
#include <unistd.h>
#include <math.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

/* the streams behind local addresses: a few at a time is plenty (the one playing, the next episode's) */
#define NENT 8
typedef struct { unsigned id; char url[4096], req[512], resp[256]; } Ent;
static Ent ents[NENT]; static int entAt; static unsigned nextId = 1;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t turnCv = PTHREAD_COND_INITIALIZER; /* domar (0098): a conversion's runs take turns (conv_serve) */
static int lsock = -1, port;

static int send_all(int fd, const void *p, size_t n) { const char *c = p; while (n) { ssize_t k = send(fd, c, n, MSG_NOSIGNAL); if (k <= 0) return 0; c += k; n -= (size_t)k; } return 1; }
/* one answer's head, kept until its end so it is sent once, for the last hop (redirects are followed here) */
typedef struct { int fd, head, sent, status, failed; char hdr[2048]; size_t hl; const Ent *e;
  int pl, sniff; char base[4096]; unsigned char *buf; size_t bl, bc; char pend[3072]; int pendN; } Conn;
/* pl: an HLS playlist, kept whole to be rewritten; base: its address after redirects; sniff: its first bytes awaited
   (a playlist by its content though not by its address or type), its head (pend) held until they tell */
/* an address another one points to (a playlist's line, a redirect): absolute, from the root, or beside it */
static void url_resolve(const char *base, const char *ref, char *out, size_t cap) {
  if (strstr(ref, "://")) { snprintf(out, cap, "%s", ref); return; }
  const char *sch = strstr(base, "://"); if (!sch) { snprintf(out, cap, "%s", ref); return; }
  if (ref[0] == '/' && ref[1] == '/') { snprintf(out, cap, "%.*s%s", (int)(sch - base + 1), base, ref); return; }
  const char *host = sch + 3, *path = strchr(host, '/'); if (!path) path = host + strlen(host);
  if (ref[0] == '/') { snprintf(out, cap, "%.*s%s", (int)(path - base), base, ref); return; }
  const char *q = strpbrk(path, "?#"), *end = q ? q : path + strlen(path), *sl = end; while (sl > path && sl[-1] != '/') sl--;
  snprintf(out, cap, "%.*s%s", (int)(sl - base), base, ref);
}
static void pct_enc(const char *s, char *out, size_t cap) { size_t o = 0; static const char *H = "0123456789ABCDEF";
  for (; *s && o + 4 < cap; s++) { unsigned char c = (unsigned char)*s; if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || strchr("-_.~", c)) out[o++] = (char)c; else { out[o++] = '%'; out[o++] = H[c >> 4]; out[o++] = H[c & 15]; } } out[o] = 0; }
static void pct_dec(const char *s, char *out, size_t cap) { size_t o = 0; for (; *s && o + 1 < cap; s++) { if (*s == '%' && s[1] && s[2]) { char h[3] = { s[1], s[2], 0 }; out[o++] = (char)strtol(h, NULL, 16); s += 2; } else out[o++] = *s; } out[o] = 0; }
static int looks_playlist(const char *url) { const char *q = strpbrk(url, "?#"); size_t n = q ? (size_t)(q - url) : strlen(url); return (n > 5 && !strncasecmp(url + n - 5, ".m3u8", 5)) || (n > 4 && !strncasecmp(url + n - 4, ".m3u", 4)); }
/* the start of a playlist (after a byte order mark): 1 yes, 0 no, -1 too few bytes yet */
static int m3u_start(const unsigned char *b, size_t n) { size_t o = n >= 3 && b[0] == 0xEF && b[1] == 0xBB && b[2] == 0xBF ? 3 : 0;
  if (n - o < 7) return n && memcmp(b + o, "#EXTM3U", n - o) ? 0 : -1; return !memcmp(b + o, "#EXTM3U", 7); }
static int buf_add(Conn *c, const unsigned char *p, size_t n) {
  if (c->bl + n + 1 > c->bc) { size_t nc = (c->bl + n + 1) * 2; unsigned char *nb = realloc(c->buf, nc); if (!nb) return 0; c->buf = nb; c->bc = nc; }
  memcpy(c->buf + c->bl, p, n); c->bl += n; c->buf[c->bl] = 0; return 1; }
/* the held head and what came so far, sent as they are: not a playlist after all */
static int sniff_pass(Conn *c) { c->sniff = 0; int ok = send_all(c->fd, c->pend, (size_t)c->pendN) && (!c->bl || send_all(c->fd, c->buf, c->bl)); c->bl = 0; if (!ok) c->failed = 1; return ok; }
static const char *const PASS[] = { "content-type:", "content-length:", "content-range:", "accept-ranges:", "last-modified:", "etag:", NULL };
static int overridden(const Ent *e, const char *line) { /* the addon's response headers win over the server's */
  const char *c = strchr(line, ':'); if (!c) return 0; size_t n = (size_t)(c - line);
  for (const char *p = e->resp; *p; ) { const char *nl = strchr(p, '\n'); const char *pc = strchr(p, ':'); if (pc && (!nl || pc < nl) && (size_t)(pc - p) == n && !strncasecmp(p, line, n)) return 1; if (!nl) break; p = nl + 1; }
  return 0;
}
static void on_hdr(const char *line, void *ud) {
  Conn *c = ud; if (c->sent) return;
  int code; if (sscanf(line, "HTTP/%*s %d", &code) == 1) { c->status = code; c->hl = 0; return; } /* a new hop */
  if (!strncasecmp(line, "location:", 9)) { char loc[4096], nb[4096]; const char *v = line + 9; while (*v == ' ') v++; snprintf(loc, sizeof loc, "%.*s", (int)strcspn(v, "\r\n"), v); url_resolve(c->base, loc, nb, sizeof nb); snprintf(c->base, sizeof c->base, "%s", nb); } /* where the playlist really is: its own lines are beside it */
  if (line[0] == '\r' || line[0] == '\n') { if (c->status < 200 || (c->status >= 300 && c->status < 400)) return; /* the end of a redirect's head */
    if (c->status < 300 && !c->head && (c->pl || strcasestr(c->hdr, "mpegurl") || strcasestr(c->e->resp, "mpegurl"))) { c->pl = 1; c->sent = 1; return; } /* a playlist (by its address or its type): kept whole, rewritten, sent after */
    char head[3072]; int k = snprintf(head, sizeof head, "HTTP/1.1 %d %s\r\n%.*s", c->status, c->status < 300 ? "OK" : "Error", (int)c->hl, c->hdr);
    for (const char *p = c->e->resp; *p && k < (int)sizeof head - 4; ) { const char *nl = strchr(p, '\n'); size_t l = nl ? (size_t)(nl - p) : strlen(p); k += snprintf(head + k, sizeof head - k, "%.*s\r\n", (int)l, p); if (!nl) break; p = nl + 1; }
    k += snprintf(head + k, sizeof head - k, "Connection: close\r\n\r\n");
    k = k < (int)sizeof head ? k : (int)sizeof head - 1;
    if (c->status < 300 && !c->head) { memcpy(c->pend, head, (size_t)k); c->pendN = k; c->sniff = 1; c->sent = 1; return; } /* its first bytes decide */
    c->sent = 1; if (!send_all(c->fd, head, (size_t)k)) c->failed = 1; return; }
  for (int i = 0; PASS[i]; i++) if (!strncasecmp(line, PASS[i], strlen(PASS[i])) && !overridden(c->e, line)) { size_t l = strlen(line); if (c->hl + l < sizeof c->hdr) { memcpy(c->hdr + c->hl, line, l); c->hl += l; } }
}
static int on_body(const unsigned char *p, size_t n, void *ud) { Conn *c = ud; if (c->failed) return 0; if (!p) return 1; if (!c->sent) return 1;
  if (c->sniff) { if (!buf_add(c, p, n)) { c->failed = 1; return 0; } int m = m3u_start(c->buf, c->bl); if (m < 0) return 1;
    if (m) { c->sniff = 0; c->pl = 1; return 1; } return sniff_pass(c); } /* a playlist by its first line: kept whole as one */
  if (c->pl) { if (c->bl + n > 8u << 20) { c->failed = 1; return 0; } /* (a playlist is a few KB; 8 MB is not one) */
    if (!buf_add(c, p, n)) { c->failed = 1; return 0; } return 1; }
  if (!send_all(c->fd, p, n)) { c->failed = 1; return 0; } return 1; }
/* an HLS playlist through here: every address in it (variants, segments, keys, init sections, audio and subtitle
   renditions) made one of ours, so each is fetched with the stream's headers too. Before, the playlist came through
   with them and everything it named went straight to its server without: a stream whose server checks them played
   for some channels and not others */
static void send_playlist(Conn *c, unsigned id) {
  size_t cap = c->bl * 3 + 65536, o = 0; char *out = malloc(cap); if (!out) return;
  char abs[4096], enc[12300];
  #define PUT(s, n) do { size_t _n = (n); if (o + _n < cap) { memcpy(out + o, (s), _n); o += _n; } } while (0)
  #define OURS(u) do { url_resolve(c->base, (u), abs, sizeof abs); pct_enc(abs, enc, sizeof enc); char _p[64]; int _k = snprintf(_p, sizeof _p, "http://127.0.0.1:%d/s/%u/u/", port, id); PUT(_p, (size_t)_k); PUT(enc, strlen(enc)); } while (0)
  for (char *ln = (char *)c->buf; ln && *ln; ) {
    char *nl = strchr(ln, '\n'); size_t L = nl ? (size_t)(nl - ln) : strlen(ln); size_t T = L; if (T && ln[T - 1] == '\r') T--;
    char save = ln[T]; ln[T] = 0;
    if (T && ln[0] != '#') OURS(ln); /* a variant or a segment */
    else { char *u = strstr(ln, "URI=\""); /* a key, an init section, a rendition */
      if (u) { u += 5; char *q = strchr(u, '"'); if (q) { *q = 0; PUT(ln, (size_t)(u - ln)); OURS(u); *q = '"'; PUT(q, strlen(q)); } else PUT(ln, T); }
      else PUT(ln, T); }
    ln[T] = save; PUT("\n", 1); ln = nl ? nl + 1 : NULL; }
  #undef OURS
  #undef PUT
  char head[256]; int k = snprintf(head, sizeof head, "HTTP/1.1 200 OK\r\nContent-Type: application/vnd.apple.mpegurl\r\nContent-Length: %zu\r\nCache-Control: no-cache\r\nConnection: close\r\n\r\n", o);
  if (send_all(c->fd, head, (size_t)k)) send_all(c->fd, out, o); free(out);
}
/* ---- a file's sound converted for the TV: a local HLS stream ----
   One conversion at a time (the film playing). Its reading goes through one kept-alive range connection with a ring of
   the last 16 or 32 MiB read (the demuxer steps back a little now and then; 32 where the TV has memory to spare), and
   through three at once where one brings little (domar 0091); the library itself is loaded on the first
   conversion only. The playlist is the file's keyframes grouped into segments; each segment is made when the TV asks
   for it, on that request's own thread, and written through as it is made. A request arriving while another runs
   stops it (the TV moved on), then takes its place. */
#define RING (16 << 20)
/* domar (0091): 32 MiB with the TV's memory to spare (upstream 1.2's RING_BIG; this C9 has 450-490 MB free while a
   film plays) */
#define RING_BIG (32 << 20)
#define WANT_MIN (2 << 20)
#define WANT_MAX (16 << 20) /* domar (0091): 16 MiB (was 8; at most half the ring): each request waits a third to half a second for its first byte */
static int start(void);
static double mono_s(void);
/* domar (0091, upstream 1.2's lanes with #147's threshold by kbarni05): reading on where one connection brings less than
   6 MB/s, the next stretch is read as three pieces on three connections at once, put in the ring in order. Measured
   from this C9 (2026-12-18, a Real-Debrid and a TorBox file): one connection 46 Mbit/s for 24 MiB, three at once
   56-59; inside the app, while a film plays, one connection brought 8 MiB in about 2 s (33 Mbit/s), so a 31 Mbit/s
   remux shown as Dolby Vision was made only 1.4-1.5 times as fast as it played (340 of 1850 segments slower than
   their own length) */
#define LANES 3
#define LANE_BELOW (6 << 20)
typedef struct { char url[4096]; NetRange *net; long long size; unsigned char *ring; long long start; int len; volatile int *stop; int contig, cap; double rate;
  NetRange *lane[LANES]; int lanesSaid; pthread_t warm[LANES]; int warmOn[LANES];
  HvccPatch pat[4]; int npat; int opening; long long sizeHint; struct TailPf *tail; } Reader; /* cap: the ring's size; rate: bytes a second the last request brought, its wait for the first byte included; lane / warm: the other connections, opened as the conversion opens; domar (0066) pat: the header's stale HEVC parameter sets, made filler on their way to the converter (hvccfix.h) */
static int ring_put(Reader *r, long long at, const unsigned char *b, int n) { /* appends at = start + len */
  for (int i = 0; i < n; ) { int o = (int)((at + i) % r->cap), k = n - i < r->cap - o ? n - i : r->cap - o; memcpy(r->ring + o, b + i, k); i += k; }
  r->len += n; if (r->len > r->cap) { r->start += r->len - r->cap; r->len = r->cap; } return n;
}
typedef struct { NetRange *net; const char *url; long long at; int want; unsigned char *b; long g; long long total; int e, st; } LaneJob;
static void *lane_run(void *x) { LaneJob *j = x; j->e = net_range_get(j->net, j->url, j->at, j->want, &j->b, &j->g, &j->total, &j->st, 15000); return NULL; }
/* domar (0100): the file's end read beside its start as the conversion opens. Matroska keeps its index (Cues) and often
   a second SeekHead or Tags at the end: the demuxer reads the head, then jumps there (two reads of its own, 0.15 s on a
   TorBox file, 0.65 s on a Real-Debrid one: each waits for its first byte), then back. The last 256 KiB come on a
   connection of their own while the head is read (the file's size from the app's own reader of it: hls_conv_size) */
#define TAIL_PF (256 << 10)
typedef struct TailPf { LaneJob j; pthread_t th; int on, joined; } TailPf;
static void tail_join(Reader *r) { if (r->tail && r->tail->on && !r->tail->joined) { pthread_join(r->tail->th, NULL); r->tail->joined = 1; } }
static void tail_free(Reader *r) { if (!r->tail) return; tail_join(r); net_range_free(r->tail->j.net); free(r->tail->j.b); free(r->tail); r->tail = NULL; }
static void tail_start(Reader *r, volatile int *stop) {
  if (r->sizeHint < 8 * TAIL_PF || !strncmp(r->url, "http://127.0.0.1", 16)) return; /* (a local stream, or a small one: nothing to gain) */
  TailPf *t = calloc(1, sizeof *t); if (!t) return; t->j.net = net_range_new(); if (!t->j.net) { free(t); return; } net_range_stop_on(t->j.net, stop);
  t->j.url = r->url; t->j.at = r->sizeHint - TAIL_PF; t->j.want = TAIL_PF; r->tail = t; t->on = !pthread_create(&t->th, NULL, lane_run, &t->j); }
/* a read in the prefetched end: its bytes become the ring's window (1), else 0 (the end's size not as said, or it failed) */
static int tail_take(Reader *r, long long pos) {
  TailPf *t = r->tail; if (!t || !t->on || pos < t->j.at || pos >= t->j.at + t->j.want) return 0;
  tail_join(r); if (t->j.g <= 0 || pos >= t->j.at + t->j.g || (t->j.total > 0 && r->size > 0 && t->j.total != r->size)) return 0;
  r->start = t->j.at; r->len = 0; ring_put(r, t->j.at, t->j.b, (int)t->j.g); r->contig = 0;
  if (r->opening) fprintf(stderr, "[dts] opening: %d KB at %lld from the end read beside the head\n", (int)(t->j.g / 1024), pos); return 1; }
/* the lanes' connections opened as the conversion opens (TLS took 2 to 2.5 s each on a one-core TV): one small read each */
static void *lane_warm(void *x) { LaneJob *j = x; j->e = net_range_get(j->net, j->url, 0, 1, &j->b, &j->g, &j->total, &j->st, 15000); free(j->b); free(j); return NULL; }
static void lanes_warm(Reader *r) { if (!strncmp(r->url, "http://127.0.0.1", 16)) return; /* (a local stream: nothing to warm) */
  for (int k = 1; k < LANES; k++) { if (r->lane[k] || r->warmOn[k]) continue; r->lane[k] = net_range_new(); LaneJob *j = r->lane[k] ? calloc(1, sizeof *j) : NULL; if (!j) continue; j->net = r->lane[k]; j->url = r->url; net_range_stop_on(r->lane[k], r->stop); /* domar (0098): (the conversion's end) */
    r->warmOn[k] = !pthread_create(&r->warm[k], NULL, lane_warm, j); if (!r->warmOn[k]) free(j); } }
static void lanes_join(Reader *r) { for (int k = 1; k < LANES; k++) if (r->warmOn[k]) { pthread_join(r->warm[k], NULL); r->warmOn[k] = 0; } }
/* the next stretch on LANES connections at once: 1 put in the ring (at least the first piece), 0 the first piece failed */
static int lanes_read(Reader *r, long long at) {
  lanes_join(r);
  int per = (int)fmin(fmax(1 << 20, r->rate * 4), 4 << 20); if (per * LANES > r->cap / 2) per = r->cap / 2 / LANES; /* (each about four seconds of one connection, 1 to 4 MiB: a small piece is all round trip and slow start) */
  LaneJob J[LANES]; pthread_t th[LANES]; int up[LANES] = { 0 }; memset(J, 0, sizeof J);
  for (int k = 0; k < LANES; k++) { if (k && !r->lane[k]) r->lane[k] = net_range_new(); J[k].net = k ? r->lane[k] : r->net; net_range_stop_on(J[k].net, r->stop); J[k].url = r->url; J[k].at = at + (long long)k * per; J[k].want = per;
    if (r->size > 0 && J[k].at >= r->size) { J[k].net = NULL; continue; } if (k && J[k].net) up[k] = !pthread_create(&th[k], NULL, lane_run, &J[k]); }
  double t0 = mono_s(); lane_run(&J[0]); double dt = mono_s() - t0;
  for (int k = 1; k < LANES; k++) if (up[k]) pthread_join(th[k], NULL); else if (J[k].net) lane_run(&J[k]); /* (no thread: in turn) */
  if (J[0].g > 0 && dt > 0.05 && !(r->stop && *r->stop)) r->rate = (double)J[0].g / dt; /* (domar 0098: not from a piece broken off) */ for (int k = 0; k < LANES; k++) if (J[k].total > 0) r->size = J[k].total;
  int ok = 0; long long want = at;
  for (int k = 0; k < LANES; k++) { if (J[k].g > 0 && J[k].at == want) { ring_put(r, want, J[k].b, (int)J[k].g); want += J[k].g; ok = 1; } else break; } /* (in order; a short piece ends it there) */
  for (int k = 0; k < LANES; k++) free(J[k].b);
  if (ok && r->opening) fprintf(stderr, "[dts] opening: %lld KB at %lld on %d connections in %.0f ms\n", (want - at) / 1024, at, LANES, (mono_s() - t0) * 1000); /* domar (C) */
  if (ok && !r->lanesSaid) { r->lanesSaid = 1; fprintf(stderr, "[dts] one connection brings %.1f Mbit/s: reading on %d at once\n", r->rate * 8 / 1e6, LANES); }
  return ok; }
static int rd_read(void *ud, long long pos, unsigned char *buf, int n) {
  Reader *r = ud; if (r->size > 0 && pos >= r->size) return 0;
  if (!(pos >= r->start && pos < r->start + r->len)) {
    long long end = r->start + r->len, at = pos;
    if (r->len && pos >= end && pos - end < (1 << 20)) at = end; else { r->start = pos; r->len = 0; } /* a short hop forward reads through */
    net_range_stop_on(r->net, r->stop); /* domar (0098): a run stopped breaks its read in progress off too (a request for another segment, the conversion's end) */
    if (tail_take(r, pos)) goto have; /* domar (0100) */
    /* reading on: larger requests; a seek's first look: a small one. Each request waits for its first byte (a third
       of a second on a debrid server), so at 2 MiB a time a 65 Mbit/s line was read at 15 to 28 Mbit/s and a 20 Mbit/s
       film fell behind (the TV stopped to buffer every half minute): a request is as large as the line brought in the
       last one's second, from 2 MiB up to 16 (0091; at most half the ring). domar (0091, #147): a seek's first look
       1 MiB, and reading on from the second request after it (fewer round trips after a seek) */
    int want = 1 << 20;
    if (r->contig >= 1) { int top = WANT_MAX < r->cap / 2 ? WANT_MAX : r->cap / 2; double w = r->rate; want = w < WANT_MIN ? WANT_MIN : w > top ? top : (int)w; }
    static int oneLane = -1; if (oneLane < 0) oneLane = getenv("SB_DTS_ONE_LANE") != NULL; /* (development: one connection, as before, to compare) */
    if (!oneLane && r->contig >= 1 && r->rate > 0 && r->rate < LANE_BELOW && !(r->stop && *r->stop) && lanes_read(r, at)) goto got; /* (a slow connection: several at once) */
    for (int tries = 0;; tries++) {
      if (r->stop && *r->stop) return -1;
      unsigned char *b = NULL; long g = 0; long long total = -1; int st = 0; double t0 = mono_s();
      int e = net_range_get(r->net, r->url, at, want, &b, &g, &total, &st, 15000);
      if (total > 0) r->size = total;
      if (g > 0) { double dt = mono_s() - t0; if (dt > 0.05 && !(r->stop && *r->stop)) r->rate = (double)g / dt; ring_put(r, at, b, (int)g); free(b);
        if (r->opening) fprintf(stderr, "[dts] opening: %ld KB at %lld in %.0f ms\n", g / 1024, at, dt * 1000); /* domar (C): what the opening reads */
        break; }
      free(b);
      if (r->stop && *r->stop) return -1; /* domar (0098): broken off, not failed: no wait, no try again */
      if (e == NR_OK || (r->size > 0 && at >= r->size)) return 0;
      if ((e != NR_NET && e != NR_TIMEOUT && e != NR_BUSY) || tries >= 3) { fprintf(stderr, "[dts] read at %lld failed (%d, HTTP %d)\n", at, e, st); return -1; }
      SDL_Delay(500u << tries);
    }
  got:
    r->contig = at == end ? r->contig + 1 : 0;
  have:
    if (!(pos >= r->start && pos < r->start + r->len)) return -1;
  }
  int k = (int)(r->start + r->len - pos); if (k > n) k = n;
  for (int i = 0; i < k; ) { int o = (int)((pos + i) % r->cap), m = k - i < r->cap - o ? k - i : r->cap - o; memcpy(buf + i, r->ring + o, m); i += m; }
  if (r->npat) hvcc_fix_apply(r->pat, r->npat, pos, buf, k); /* domar (0066) */
  return k;
}
static const sbd_api *D; static int dTried;
static int dts_load(void) { /* the converter library, beside the app */
  if (D) return 1; if (dTried) return 0; dTried = 1;
  char *base = SDL_GetBasePath(), p[1200];
#ifdef __APPLE__
  snprintf(p, sizeof p, "%slibsbdts.dylib", base ? base : "");
#else
  snprintf(p, sizeof p, "%slibsbdts.so", base ? base : "");
#endif
  SDL_free(base);
  void *h = dlopen(p, RTLD_NOW | RTLD_LOCAL); if (!h) { fprintf(stderr, "[dts] no converter library: %s\n", dlerror()); return 0; }
  const sbd_api *(*get)(void) = (const sbd_api *(*)(void))dlsym(h, "sbd_get");
  if (!get || !get() || get()->api() != SBD_API_VERSION) { fprintf(stderr, "[dts] the converter library does not match\n"); return 0; }
  D = get(); fprintf(stderr, "[dts] converter %s\n", D->version()); return 1;
}
int hls_conv_available(void) {
  if (D) return 1; char *base = SDL_GetBasePath(), p[1200];
#ifdef __APPLE__
  snprintf(p, sizeof p, "%slibsbdts.dylib", base ? base : "");
#else
  snprintf(p, sizeof p, "%slibsbdts.so", base ? base : "");
#endif
  SDL_free(base); return access(p, R_OK) == 0;
}
static double mono_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static int rss_mb(void) {
#ifdef __APPLE__
  struct rusage u; getrusage(RUSAGE_SELF, &u); return (int)(u.ru_maxrss >> 20); /* (the peak, on the Mac) */
#else
  FILE *f = fopen("/proc/self/statm", "r"); long a = 0, b = 0; if (f) { if (fscanf(f, "%ld %ld", &a, &b) != 2) b = 0; fclose(f); } return (int)(b * (sysconf(_SC_PAGESIZE) / 1024) / 1024);
#endif
}
typedef struct Conv { unsigned id; int ord, flags, state, refs, running, lastAsked; unsigned tick, turn, jumpAt; volatile int stop, dead; char err[160]; Reader rd; SbdSrc *src; sbd_info info; double t0;
  int fakeDv, dvCll, dvMast, dvLevel, dvSdr, dvAvc; DvtsCarry dvCarry; AfillCarry afCarry; } Conv; /* domar: HDR10 shown as Dolby Vision (dvts.c): its values, and what one segment hands the next; 0057: dvSdr 1 / 2 an SDR picture (preset + 1) */
static int dvCll_, dvMast_, dvLevel_ = 6, dvSdr_, dvAvc_;
static long long sizeHint_; /* domar (0100) */
void hls_conv_size(long long size) { sizeHint_ = size; }
void hls_conv_dv(int maxCll, int mastMax, int level) { dvCll_ = maxCll; dvMast_ = mastMax; dvLevel_ = level; dvSdr_ = 0; dvAvc_ = 0; }
void hls_conv_dvsdr(int bright, int avc, int level) { dvSdr_ = 1 + (bright > 0); dvAvc_ = avc; dvLevel_ = level; dvCll_ = dvMast_ = 0; } /* domar (0057; 0060 avc 1: H.264 as profile 9; 0088 avc 2: HEVC Main, profile 8 with the 8-bit RPU) */
static Conv *conv; static unsigned convN; /* the current one, under mu */
static void conv_free(Conv *c) { if (c->src) D->close(c->src); lanes_join(&c->rd); tail_free(&c->rd); net_range_free(c->rd.net); for (int k = 1; k < LANES; k++) net_range_free(c->rd.lane[k]); free(c->rd.ring); free(c); }
static void *conv_free_run(void *a) { plat_thread_background(5); conv_free(a); return NULL; }
static void conv_unref(Conv *c) { /* the last holder frees it (the run in progress, the opening thread, the current slot) */
  pthread_mutex_lock(&mu); int last = --c->refs == 0; pthread_mutex_unlock(&mu); if (!last) return;
  /* domar (second review): a lane still opening its connection (0091: TLS 2-2.5 s, 15 s at most) is waited for on a
     thread of its own: the last holder is the drawing thread when the player lets go (Back, a failed conversion), and
     it stood still until the connection was up */
  int warm = c->rd.tail && c->rd.tail->on && !c->rd.tail->joined; for (int k = 1; k < LANES; k++) warm |= c->rd.warmOn[k]; /* (domar 0100: the end's read too) */
  pthread_t t; if (warm && !pthread_create(&t, NULL, conv_free_run, c)) { pthread_detach(t); return; }
  conv_free(c);
}
static Conv *conv_get(unsigned id) { pthread_mutex_lock(&mu); Conv *c = conv && conv->id == id ? conv : NULL; if (c) c->refs++; pthread_mutex_unlock(&mu); return c; }
static void *conv_open(void *a) {
  plat_thread_background(5); Conv *c = a; char err[160] = ""; SbdSrc *s = NULL;
  c->rd.net = net_range_new(); c->rd.stop = &c->dead;
  { int fr = plat_mem_free_mb(); c->rd.cap = fr >= 300 ? RING_BIG : RING; /* domar (0091): the TV's memory before its player takes the film's */
    c->rd.ring = malloc((size_t)c->rd.cap); if (!c->rd.ring && c->rd.cap > RING) { c->rd.cap = RING; c->rd.ring = malloc(RING); }
    fprintf(stderr, "[dts] reading through a ring of %d MiB (TV free %d MB)\n", c->rd.cap >> 20, fr); }
  c->rd.opening = 1; tail_start(&c->rd, &c->dead); /* domar (0100) */
  if (!c->rd.net || !c->rd.ring) snprintf(err, sizeof err, "out of memory");
  else if (!dts_load()) snprintf(err, sizeof err, "no converter library");
  else { unsigned char b1; if (rd_read(&c->rd, 0, &b1, 1) < 1) snprintf(err, sizeof err, "the file can't be read"); /* (its first bytes, and its size with them) */
    else {
      if (!getenv("SB_DTS_ONE_LANE")) lanes_warm(&c->rd); /* domar (0091): the other connections opened now, after the first read learned where the link leads (they go straight there: no more hits on a link that unlocks the file each time) */
      /* domar (0066): an HEVC Matroska header's parameter sets the keyframes don't carry made filler before the
         converter reads the header (its FFmpeg 7.1.1 would put them after each keyframe's own, and they would win) */
      char why[400] = ""; int kc = 0, km = 0; int np = hvcc_fix_plan(rd_read, &c->rd, c->rd.pat, 4, why, sizeof why, &kc, &km);
      /* domar (0099): HDR10 shown as Dolby Vision decided from the file's head before the TV saw it: values its header
         didn't say are the first keyframe's own (the TV read them from the pictures the same way) */
      if (c->fakeDv && !c->dvSdr && !c->dvCll && !c->dvMast && (kc || km)) { c->dvCll = kc; c->dvMast = km; fprintf(stderr, "[dv] HDR10 values from the first keyframe: MaxCLL %d, mastering %d nits\n", kc, km); }
      if (np > 0) c->rd.npat = np;
      if (why[0]) fprintf(stderr, "[dts] %s\n", why);
      s = D->open(rd_read, &c->rd, c->rd.size, c->ord, c->flags, 2.0, &c->dead, err, sizeof err); } }
  c->rd.opening = 0;
  pthread_mutex_lock(&mu);
  if (s) { c->src = s; c->info = *D->info(s); c->state = 1; } else { c->state = -1; snprintf(c->err, sizeof c->err, "%s", err[0] ? err : "failed"); }
  pthread_mutex_unlock(&mu);
  if (s) fprintf(stderr, "[dts] path: converted, %s (%s %dx%d, %d %s), %d segments of %.0f s, opened in %.1f s, %d MB\n", c->info.path, c->info.vcodec, c->info.width, c->info.height,
                 c->info.inCh, c->info.acodec, c->info.nseg, c->info.dur, mono_s() - c->t0, rss_mb());
  else fprintf(stderr, "[dts] the converter can't take this file: %s\n", c->err);
  conv_unref(c); return NULL;
}
void hls_conv_start(const char *url, int audioOrd, int flags) {
  hls_conv_stop();
  Conv *c = calloc(1, sizeof *c); if (!c) return;
  snprintf(c->rd.url, sizeof c->rd.url, "%s", url); c->rd.size = -1; c->running = -100; c->ord = audioOrd; c->flags = (flags & HC_NOINDEX ? SBD_NOINDEX : 0) | (flags & HC_DV81 ? SBD_DV81 : 0) | (flags & HC_COPYAUDIO ? SBD_COPYAUDIO : 0); c->refs = 2; c->t0 = mono_s(); c->lastAsked = -100;
  { AfillCarry a0 = AFILL_CARRY0; c->afCarry = a0; } /* domar (0079) */
  c->rd.sizeHint = sizeHint_; sizeHint_ = 0; /* domar (0100) */
  if (flags & HC_FAKEDV) { DvtsCarry z = DVTS_CARRY0; c->fakeDv = 1; c->dvCll = dvCll_; c->dvMast = dvMast_; c->dvLevel = dvLevel_; c->dvSdr = dvSdr_; c->dvAvc = dvAvc_; c->dvCarry = z; } /* domar */
  if (!start()) { c->state = -1; snprintf(c->err, sizeof c->err, "no local server"); }
  pthread_mutex_lock(&mu); c->id = ++convN; conv = c; pthread_mutex_unlock(&mu);
  if (c->state < 0) { conv_unref(c); return; }
  pthread_t t; if (pthread_create(&t, NULL, conv_open, c)) { c->state = -1; snprintf(c->err, sizeof c->err, "thread"); conv_unref(c); return; } pthread_detach(t);
}
int hls_conv_poll(char *url, size_t cap, char *why, size_t whyCap, HlsConvInfo *info) {
  pthread_mutex_lock(&mu); Conv *c = conv; int st = c ? c->state : -1;
  if (c && st > 0) { if (c->info.indexed) snprintf(url, cap, "http://127.0.0.1:%d/h/%u/index.m3u8", port, c->id); else snprintf(url, cap, "http://127.0.0.1:%d/h/%u/all.ts", port, c->id);
    if (info) { memset(info, 0, sizeof *info); info->indexed = c->info.indexed; info->dur = c->info.dur; info->outCh = c->info.outCh; info->dvIn = c->info.dvIn; info->dvOut = c->info.dvOut;
      snprintf(info->vcodec, sizeof info->vcodec, "%s", c->info.vcodec); snprintf(info->path, sizeof info->path, "%s", c->info.path); } }
  if (st < 0 && why) snprintf(why, whyCap, "%s", c ? c->err : "none");
  pthread_mutex_unlock(&mu); return st;
}
void hls_conv_stop(void) {
  pthread_mutex_lock(&mu); Conv *c = conv; conv = NULL; if (c) { c->dead = 1; c->stop = 1; } pthread_mutex_unlock(&mu);
  if (c) { fprintf(stderr, "[dts] conversion ended (%d MB)\n", rss_mb()); conv_unref(c); }
}
static int fd_write(void *ud, const unsigned char *p, int n) { /* one HTTP chunk per write (the muxer's 32 KB) */
  int fd = *(int *)ud; char h[16]; int hl = snprintf(h, sizeof h, "%x\r\n", n);
  return send_all(fd, h, (size_t)hl) && send_all(fd, p, (size_t)n) && send_all(fd, "\r\n", 2) ? n : -1; }
static void conv_serve(int fd, unsigned id, const char *path, int head) {
  Conv *c = conv_get(id); int seg = -1; double from = 0; const char *nm = strchr(path + 3, '/');
  if (!c || c->state <= 0 || !nm) { const char *b = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"; send_all(fd, b, strlen(b)); if (c) conv_unref(c); return; }
  nm++;
  if (!strncmp(nm, "index.m3u8", 10)) { /* the keyframe index as a VOD playlist */
    int n = c->info.nseg; size_t cap = 256 + (size_t)n * 40; char *pl = malloc(cap); size_t k = 0; double mx = 1;
    for (int i = 0; i < n; i++) { double d = D->seg_dur(c->src, i); if (d > mx) mx = d; }
    k += snprintf(pl + k, cap - k, "#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-TARGETDURATION:%d\n#EXT-X-MEDIA-SEQUENCE:0\n#EXT-X-PLAYLIST-TYPE:VOD\n", (int)ceil(mx));
    for (int i = 0; i < n && k < cap; i++) k += snprintf(pl + k, cap - k, "#EXTINF:%.3f,\n%d.ts\n", D->seg_dur(c->src, i), i);
    if (k < cap) k += snprintf(pl + k, cap - k, "#EXT-X-ENDLIST\n");
    char h[200]; int hl = snprintf(h, sizeof h, "HTTP/1.1 200 OK\r\nContent-Type: application/vnd.apple.mpegurl\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n", k);
    send_all(fd, h, (size_t)hl); if (!head) send_all(fd, pl, k); free(pl); conv_unref(c); return;
  }
  if (sscanf(nm, "%d.ts", &seg) != 1) { seg = -1; const char *t = strstr(nm, "t="); from = t ? atof(t + 2) : 0; if (strncmp(nm, "all.ts", 6)) { conv_unref(c); return; } }
  if (seg >= c->info.nseg || (seg >= 0 && !c->info.indexed)) { const char *b = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"; send_all(fd, b, strlen(b)); conv_unref(c); return; }
  /* the length is not known before the segment is made: sent in chunks, the last one saying it is complete */
  const char *h = "HTTP/1.1 200 OK\r\nContent-Type: video/mp2t\r\nCache-Control: no-cache\r\nTransfer-Encoding: chunked\r\nConnection: close\r\n\r\n";
  if (head) { send_all(fd, h, strlen(h)); conv_unref(c); return; }
  /* the segment after the one being made waits for it (players fetch the next one ahead) and then continues it; any
     other stops the run in progress (a seek, or the same segment asked again) */
  /* (the head goes out at once: a player opening the next segment while still reading this one waits for it, and this
     one's run would wait for that player) */
  if (!send_all(fd, h, strlen(h))) { conv_unref(c); return; }
  /* domar (0098): the runs take turns in the order asked (a ticket each; it was a mutex: whichever waiting request got
     it ran, the TV's latest or not). "Follows" is the next of the last segment asked, made or not (it was the next of
     the one running only: the TV's next-but-one asked ahead stopped the run it was waiting for). Any other request
     stops the run in progress (its read in progress too: net_range_stop_on) and every one waiting before it is not
     made: the TV has moved on. A film loaded at its place: the TV reads segment 0 first (its streams), then asks for the
     place's; segment 0's run went on reading until its 3 x 4 MiB had come (1 to 1.5 s more) before the place's began */
  pthread_mutex_lock(&mu);
  unsigned my = c->tick++; int follows = seg >= 0 && seg == c->lastAsked + 1, busy = c->running != -100;
  if (!follows) { c->stop = 1; c->jumpAt = my; } c->lastAsked = seg;
  if (!follows && (busy || my != c->turn)) fprintf(stderr, "[dts] segment %d asked: %s%s\n", seg, busy ? "the run in progress stopped" : "nothing running", my - c->turn > (unsigned)busy ? ", the ones waiting not made" : "");
  while (c->turn != my) pthread_cond_wait(&turnCv, &mu);
  if (my < c->jumpAt) { c->turn++; pthread_cond_broadcast(&turnCv); pthread_mutex_unlock(&mu); fprintf(stderr, "[dts] segment %d: not made, another was asked meanwhile\n", seg); conv_unref(c); return; }
  c->stop = c->dead; c->running = seg; pthread_mutex_unlock(&mu);
  {
    sbd_stats st; char err[160] = ""; c->rd.stop = &c->stop;
    /* domar: HDR10 shown as Dolby Vision: the converter's TS goes through dvts on its way (an RPU in each frame, the PMT
       marked); the runs of one conversion hand each other the continuity counter (dvts.h) */
    DvTs *dt = !c->fakeDv ? NULL : c->dvSdr ? dvts_new_sdr(c->dvSdr - 1, c->dvAvc, c->dvLevel, &c->dvCarry, fd_write, &fd) : dvts_new(c->dvCll, c->dvMast, c->dvLevel, &c->dvCarry, fd_write, &fd);
    /* domar (0079): first the sound where the file has none yet (afill.h): silence before it, so the TV takes the
       stream (its first segments without audio: "Audio Codec Not Supported" and no Dolby Vision) */
    Afill *af = seg >= 0 && !getenv("SB_NO_AFILL") ? afill_new(c->info.outCh, D->seg_dur(c->src, seg), &c->afCarry, dt ? dvts_write : fd_write, dt ? (void *)dt : (void *)&fd) : NULL;
    sbd_write w1 = af ? afill_write : dt ? dvts_write : fd_write; void *u1 = af ? (void *)af : dt ? (void *)dt : (void *)&fd;
    int r = D->run(c->src, seg, from, w1, u1, &c->stop, &st, err, sizeof err);
    if (af) { if (r == 0 && afill_flush(af) < 0) r = -1; long fr; double fs, fa; afill_stats(af, &fr, &fs, &fa); afill_carry(af, &c->afCarry);
      if (fr && fa >= 0) fprintf(stderr, "[dts] segment %d: the file's sound starts %.1f s into it: %.1f s of silence before it (%ld frames)\n", seg, fa, fs, fr);
      else if (fr) fprintf(stderr, "[dts] segment %d: no sound of the file's own in it: %.1f s of silence (%ld frames)\n", seg, fs, fr);
      afill_free(af); }
    if (dt) { if (r == 0 && dvts_flush(dt) < 0) r = -1; long ra, pa, oa; dvts_stats(dt, &ra, &pa, &oa); dvts_carry(dt, &c->dvCarry);
      if (seg <= 0 || oa || (r == 0 && !ra)) fprintf(stderr, "[dv] segment %d: %ld static RPUs added, %ld PMTs marked%s\n", seg, ra, pa, oa ? ", some packets passed as they were" : "");
      dvts_free(dt); }
    if (r == 0) send_all(fd, "0\r\n\r\n", 5); /* (a run cut short ends without it: the player sees it incomplete) */
    c->rd.stop = &c->dead;
    if (seg < 0) fprintf(stderr, "[dts] stream from %.0f s: %s, %.1f MB, cpu %.1f s over %.0f s\n", from, r == 0 ? "to the end" : r == -2 ? "stopped" : err, st.bytes / 1048576.0, st.cpu, st.wall);
    else fprintf(stderr, "[dts] segment %d%s: %.1f-%.1f s, %s, %.0f KB, cpu %.0f ms, wall %.0f ms (reading %.0f), queue %.1f MB, %d MB\n", seg, st.fresh ? " (seek)" : "", D->seg_start(c->src, seg), D->seg_start(c->src, seg) + D->seg_dur(c->src, seg),
                 r == 0 ? "done" : r == -2 ? "stopped" : err, st.bytes / 1024.0, st.cpu * 1000, st.wall * 1000, st.readWait * 1000, st.peakQueue / 1048576.0, rss_mb());
    if (st.rpuBad || (seg <= 0 && st.rpuOk)) fprintf(stderr, "[dv] segment %d: %ld RPUs converted, %ld left out, %ld enhancement-layer units dropped\n", seg, st.rpuOk, st.rpuBad, st.elDropped);
  }
  pthread_mutex_lock(&mu); c->running = -100; c->turn++; pthread_cond_broadcast(&turnCv); pthread_mutex_unlock(&mu);
  conv_unref(c);
}

static void *serve(void *a) {
  plat_thread_background(5);
  int fd = (int)(intptr_t)a; char req[8192]; size_t got = 0;
  while (got < sizeof req - 1) { ssize_t k = recv(fd, req + got, sizeof req - 1 - got, 0); if (k <= 0) break; got += (size_t)k; req[got] = 0; if (strstr(req, "\r\n\r\n")) break; }
  req[got] = 0; char method[8] = "", path[8192] = ""; unsigned id = 0; /* (a playlist's address of ours carries a whole address) */
  if (sscanf(req, "%7s %8191s", method, path) == 2 && sscanf(path, "/h/%u/", &id) == 1) { conv_serve(fd, id, path, !strcmp(method, "HEAD")); close(fd); return NULL; }
  if (sscanf(path, "/s/%u", &id) == 1) {
    Ent e; int found = 0; pthread_mutex_lock(&mu); for (int i = 0; i < NENT; i++) if (ents[i].id == id) { e = ents[i]; found = 1; } pthread_mutex_unlock(&mu);
    if (found) {
      char hdrs[1024]; snprintf(hdrs, sizeof hdrs, "%s", e.req);
      const char *rg = strcasestr(req, "\r\nrange:"); if (rg) { rg += 8; while (*rg == ' ') rg++; size_t l = strcspn(rg, "\r\n"); size_t hl = strlen(hdrs); snprintf(hdrs + hl, sizeof hdrs - hl, "Range: %.*s\n", (int)(l < 200 ? l : 200), rg); }
      /* /s/<id>/u/<address>: one an HLS playlist of this stream names (see send_playlist), else the stream itself */
      char target[4096]; const char *us = strchr(path + 3, '/'); if (us && !strncmp(us, "/u/", 3)) pct_dec(us + 3, target, sizeof target); else snprintf(target, sizeof target, "%s", e.url);
      Conn c; memset(&c, 0, sizeof c); c.fd = fd; c.e = &e; c.head = !strcmp(method, "HEAD"); snprintf(c.base, sizeof c.base, "%s", target); c.pl = looks_playlist(target);
      Uint32 tq = SDL_GetTicks(); int st = net_pipe_sync(target, hdrs, c.head, on_hdr, on_body, &c, 60);
      if (getenv("SB_HPROXY_LOG")) { const char *q = strpbrk(target, "?"); const char *b2 = target; for (const char *p2 = target; *p2 && (!q || p2 < q); p2++) if (*p2 == '/') b2 = p2 + 1; int bl = (int)(q ? q - b2 : (long)strlen(b2)); fprintf(stderr, "[hproxy] %s %.*s -> %d (%s, %u ms)\n", c.head ? "HEAD" : "GET", bl > 60 ? 60 : bl, b2, c.status, c.pl ? "playlist" : "data", SDL_GetTicks() - tq); } /* (development: what the TV fetched through here) */
      if (c.sniff) { if (!c.failed) sniff_pass(&c); else { const char *b = "HTTP/1.1 502 Bad Gateway\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"; send_all(fd, b, strlen(b)); } } /* (it ended before its first line said anything) */
      if (c.pl && c.sent && !c.failed && c.bl > 3 && c.buf[0] == 0xEF && c.buf[1] == 0xBB && c.buf[2] == 0xBF) { memmove(c.buf, c.buf + 3, c.bl - 2); c.bl -= 3; } /* (its byte order mark: off) */
      if (c.pl && c.sent && !c.failed && c.bl && !strncmp((const char *)c.buf, "#EXTM3U", 7)) send_playlist(&c, id);
      else if (c.pl && c.sent && c.bl && !c.failed) { char b[160]; int k = snprintf(b, sizeof b, "HTTP/1.1 200 OK\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n", c.bl); if (send_all(fd, b, (size_t)k)) send_all(fd, c.buf, c.bl); } /* named like one, but not: as it came */
      else if (c.pl && c.sent) { const char *b = "HTTP/1.1 502 Bad Gateway\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"; send_all(fd, b, strlen(b)); fprintf(stderr, "[hproxy] a playlist failed (HTTP %d)\n", st); } /* (nothing went out yet for it) */
      free(c.buf);
      if (!c.sent) { char b[128]; int k = snprintf(b, sizeof b, "HTTP/1.1 502 Bad Gateway\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"); send_all(fd, b, (size_t)k); fprintf(stderr, "[hproxy] the source failed (HTTP %d)\n", st); }
    } else { const char *b = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"; send_all(fd, b, strlen(b)); } }
  close(fd); return NULL;
}
static void *accept_loop(void *a) {
  (void)a; plat_thread_background(5);
  for (;;) { int fd = accept(lsock, NULL, NULL); if (fd < 0) continue;
#ifdef SO_NOSIGPIPE
    int one = 1; setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
    pthread_t t; if (pthread_create(&t, NULL, serve, (void *)(intptr_t)fd)) close(fd); else pthread_detach(t); }
  return NULL;
}
static int start(void) {
  if (lsock >= 0) return 1;
  int s = socket(AF_INET, SOCK_STREAM, 0); if (s < 0) return 0;
  struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); a.sin_port = 0; /* this device only, any free port */
  socklen_t al = sizeof a;
  if (bind(s, (struct sockaddr *)&a, sizeof a) || listen(s, 16) || getsockname(s, (struct sockaddr *)&a, &al)) { close(s); return 0; }
  port = ntohs(a.sin_port); lsock = s;
  pthread_t t; if (pthread_create(&t, NULL, accept_loop, NULL)) { close(s); lsock = -1; return 0; } pthread_detach(t);
  fprintf(stderr, "[hproxy] on 127.0.0.1:%d\n", port); return 1;
}
int hproxy_url(const char *url, const char *req, const char *resp, char *out, size_t cap) {
  if (!start()) { snprintf(out, cap, "%s", url); return 0; }
  pthread_mutex_lock(&mu);
  Ent *e = NULL; for (int i = 0; i < NENT; i++) if (ents[i].id && !strcmp(ents[i].url, url) && !strcmp(ents[i].req, req ? req : "") && !strcmp(ents[i].resp, resp ? resp : "")) e = &ents[i];
  if (!e) { e = &ents[entAt]; entAt = (entAt + 1) % NENT; e->id = nextId++; snprintf(e->url, sizeof e->url, "%s", url); snprintf(e->req, sizeof e->req, "%s", req ? req : ""); snprintf(e->resp, sizeof e->resp, "%s", resp ? resp : ""); }
  /* the file's name stays at the end: players and the subtitle reader guess the container from it */
  const char *q = strchr(url, '?'), *sl = url; for (const char *p = url; *p && (!q || p < q); p++) if (*p == '/') sl = p + 1;
  size_t nl = q ? (size_t)(q - sl) : strlen(sl); if (nl > 120) nl = 0;
  snprintf(out, cap, "http://127.0.0.1:%d/s/%u/%.*s", port, e->id, (int)nl, sl);
  pthread_mutex_unlock(&mu); return 1;
}
