/* domar (0079): the converted stream's sound where the file has none yet (afill.h). */
#include "core/afill.h"
#include "core/afill_frames.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define TSP 188
#define HOLD_MAX (48 << 20)   /* a segment held this long without its sound: on as it came */
#define GAP 45000             /* half a second at 90 kHz: sound starting later than this after the picture gets silence before it */
#define FD 2880               /* one AC-3 / E-AC-3 frame, 1536 samples at 48 kHz, in 90 kHz ticks */
#define LEAD 18000            /* the silence goes out up to 0.2 s ahead of the picture it plays with (as a muxer interleaves) */
#define OBUF (64 * 1024)
#define PTS_MASK ((1LL << 33) - 1)

struct Afill {
  afill_out out; void *ud; int ch; double segDur;
  uint8_t part[TSP]; int partN;
  int pmtPid, vidPid, audPid, astype, eac3, sid; /* eac3: 1 E-AC-3, 0 AC-3, -1 not known yet or not a kind it fills */
  int mode;                                      /* 0 holding (this segment's sound not seen yet), 1 passing */
  uint8_t *hold; int holdN, holdCap;
  int64_t v0, a0;                                /* this segment's first video PTS, its first audio PTS (-1 none) */
  /* the audio's continuity counter: the silence takes the next numbers, and the converter's own packets after it are
     shifted to follow on (in every later segment too); with no silence ever added nothing is renumbered */
  int lastOut, shift, everFilled, seenRun;
  int64_t next;                                  /* where the last silence ended (-1 none): a segment right after goes on from there, no gap between them */
  long frames; int odd;
  uint8_t *ob; int obN, fail;
};
static int64_t tsdiff(int64_t a, int64_t b) { int64_t d = (a - b) & PTS_MASK; return d >= (1LL << 32) ? d - (1LL << 33) : d; } /* a - b, the 33-bit wrap allowed for */

Afill *afill_new(int ch, double segDur, const AfillCarry *c, afill_out out, void *ud) {
  Afill *f = calloc(1, sizeof *f); if (!f) return NULL;
  f->ob = malloc(OBUF); if (!f->ob) { free(f); return NULL; }
  f->out = out; f->ud = ud; f->ch = ch; f->segDur = segDur > 0 ? segDur : 0; f->v0 = f->a0 = -1;
  f->pmtPid = c ? c->pmtPid : -1; f->vidPid = c ? c->vidPid : -1; f->audPid = c ? c->audPid : -1; f->astype = c ? c->astype : 0; f->eac3 = c ? c->eac3 : -1; f->sid = c && c->sid ? c->sid : 0xBD;
  f->lastOut = c ? c->lastCc : -1; f->shift = c ? c->shift & 15 : 0; f->everFilled = c ? c->everFilled : 0; f->next = c ? c->next : -1;
  f->mode = 0;
  return f;
}
void afill_free(Afill *f) { if (!f) return; free(f->hold); free(f->ob); free(f); }
void afill_carry(const Afill *f, AfillCarry *c) { c->pmtPid = f->pmtPid; c->vidPid = f->vidPid; c->audPid = f->audPid; c->astype = f->astype; c->eac3 = f->eac3; c->lastCc = f->lastOut; c->sid = f->sid; c->shift = f->shift; c->everFilled = f->everFilled; c->next = f->next; }
void afill_stats(const Afill *f, long *frames, double *secs, double *firstAt) {
  *frames = f->frames; *secs = f->frames * (double)FD / 90000.0;
  *firstAt = f->a0 >= 0 && f->v0 >= 0 ? (double)tsdiff(f->a0, f->v0) / 90000.0 : -1;
  if (f->a0 >= 0 && *firstAt < 0) *firstAt = 0; /* (the sound a little before the picture) */
}

/* ---- output ---- */
static int oflush(Afill *f) {
  if (!f->obN || f->fail) { f->obN = 0; return f->fail ? -1 : 0; }
  int r = f->out(f->ud, f->ob, f->obN); f->obN = 0; if (r < 0) f->fail = 1; return r < 0 ? -1 : 0;
}
static int oput(Afill *f, const uint8_t *p, int n) {
  if (f->fail) return -1;
  if (f->obN + n > OBUF) { if (oflush(f) < 0) return -1; if (n > OBUF) { int r = f->out(f->ud, p, n); if (r < 0) f->fail = 1; return r < 0 ? -1 : 0; } }
  memcpy(f->ob + f->obN, p, (size_t)n); f->obN += n; return 0;
}

/* ---- the tables ---- */
static int payload_at(const uint8_t *t) { if (!(t[3] & 0x10)) return -1; int o = 4; if (t[3] & 0x20) o += 1 + t[4]; return o < TSP ? o : -1; }
static void pat_read(Afill *f, const uint8_t *t) {
  int o = payload_at(t); if (o < 0) return; o += 1 + t[o]; if (o + 8 > TSP || t[o] != 0x00) return;
  int sl = ((t[o + 1] & 0x0f) << 8) | t[o + 2], end = o + 3 + sl - 4; if (end > TSP) end = TSP;
  for (int i = o + 8; i + 4 <= end; i += 4) { int prog = t[i] << 8 | t[i + 1]; if (prog) { f->pmtPid = ((t[i + 2] & 0x1f) << 8) | t[i + 3]; return; } }
}
/* the PMT: the video's PID, and the first audio entry's: AC-3 (0x81, or private data with the AC-3 descriptor 0x6A or
   an "AC-3" registration) and E-AC-3 (0x87, private data with 0x7A or "EAC3") are filled; any other kind is left alone */
static void pmt_read(Afill *f, const uint8_t *t) {
  int o = payload_at(t); if (o < 0) return; o += 1 + t[o]; if (o + 12 > TSP) return;
  const uint8_t *sec = t + o; if (sec[0] != 0x02) return;
  int sl = ((sec[1] & 0x0f) << 8) | sec[2], end = 3 + sl; if (sl < 13 || o + end > TSP) return;
  int pil = ((sec[10] & 0x0f) << 8) | sec[11], at = 12 + pil, aud = 0;
  while (at + 5 <= end - 4) {
    int type = sec[at], pid = ((sec[at + 1] & 0x1f) << 8) | sec[at + 2], eil = ((sec[at + 3] & 0x0f) << 8) | sec[at + 4], de = at + 5 + eil;
    if (de > end - 4) return;
    if (type == 0x1B || type == 0x24) f->vidPid = pid;
    else if (!aud) {
      int k = type == 0x81 ? 0 : type == 0x87 ? 1 : -1, isA = k >= 0 || type == 0x03 || type == 0x04 || type == 0x0F || type == 0x11 || type == 0x80 || type == 0x82 || type == 0x83 || type == 0x84 || type == 0x85 || type == 0x86;
      if (type == 0x06) for (int i = at + 5; i + 1 < de; i += 2 + sec[i + 1]) {
        if (sec[i] == 0x6A) k = 0; else if (sec[i] == 0x7A) k = 1;
        else if (sec[i] == 0x05 && sec[i + 1] >= 4 && i + 6 <= de) { if (!memcmp(sec + i + 2, "AC-3", 4)) k = 0; else if (!memcmp(sec + i + 2, "EAC3", 4)) k = 1; }
        isA = isA || k >= 0 || sec[i] == 0x7B || sec[i] == 0x7C; }
      if (isA) { aud = 1; f->audPid = pid; f->astype = type; f->eac3 = k; } }
    at = de;
  }
}
static int64_t ts5(const uint8_t *b) { return ((int64_t)(b[0] >> 1 & 7) << 30) | ((int64_t)b[1] << 22) | ((int64_t)(b[2] >> 1) << 15) | ((int64_t)b[3] << 7) | (b[4] >> 1); }
/* a PES that starts in this packet: its PTS (-1 none), its DTS (the PTS when it has none), its stream id */
static int64_t pes_ts(const uint8_t *t, int64_t *dts, int *sid) {
  int o = payload_at(t); if (o < 0 || o + 14 > TSP) return -1; const uint8_t *p = t + o;
  if (p[0] || p[1] || p[2] != 1) return -1; if (sid) *sid = p[3];
  int fl = p[7] >> 6; if (!(fl & 2)) return -1; int64_t pts = ts5(p + 9);
  if (dts) *dts = fl == 3 && o + 19 <= TSP ? ts5(p + 14) : pts;
  return pts;
}

/* ---- the silence ---- */
static const AfillFrame *pick(const Afill *f) {
  int want = f->ch >= 3 || f->ch <= 0 ? 6 : f->ch; const AfillFrame *any = NULL;
  for (int i = 0; i < AFILL_FRAMES_N; i++) if (AFILL_FRAMES[i].eac3 == f->eac3) { if (AFILL_FRAMES[i].ch == want) return &AFILL_FRAMES[i]; if (AFILL_FRAMES[i].ch == 6) any = &AFILL_FRAMES[i]; }
  return any;
}
/* one silent frame as a PES (PTS only), in as many TS packets as it takes, the room left over stuffed in the last
   one's adaptation field; the continuity counter runs on from the last audio packet out */
static int put_frame(Afill *f, const AfillFrame *fr, int64_t pts) {
  uint8_t pes[16 + 1536]; int n = 0, L = fr->len; if (L > 1536) return 0;
  pes[n++] = 0; pes[n++] = 0; pes[n++] = 1; pes[n++] = (uint8_t)f->sid; int pl = 3 + 5 + L; pes[n++] = (uint8_t)(pl >> 8); pes[n++] = (uint8_t)pl;
  pes[n++] = 0x84; pes[n++] = 0x80; pes[n++] = 5; pts &= PTS_MASK;
  pes[n++] = (uint8_t)(0x21 | ((pts >> 29) & 0x0e)); pes[n++] = (uint8_t)(pts >> 22); pes[n++] = (uint8_t)(0x01 | ((pts >> 14) & 0xfe)); pes[n++] = (uint8_t)(pts >> 7); pes[n++] = (uint8_t)(0x01 | ((pts << 1) & 0xfe));
  memcpy(pes + n, fr->b, (size_t)L); n += L;
  for (int at = 0, first = 1; at < n; first = 0) {
    uint8_t t[TSP]; int left = n - at, k = left < 184 ? left : 184, af = 184 - k;
    t[0] = 0x47; t[1] = (uint8_t)((first ? 0x40 : 0) | ((f->audPid >> 8) & 0x1f)); t[2] = (uint8_t)f->audPid;
    f->lastOut = (f->lastOut + 1) & 15; t[3] = (uint8_t)((af ? 0x30 : 0x10) | f->lastOut);
    if (af) { t[4] = (uint8_t)(af - 1); if (af > 1) { t[5] = 0x00; memset(t + 6, 0xff, (size_t)(af - 2)); } }
    memcpy(t + 4 + af, pes + at, (size_t)k); at += k;
    if (oput(f, t, TSP) < 0) return -1; }
  f->frames++; return 0;
}
/* the held packets out, the silence for [from, to) (frames ending at `to` when alignEnd, else starting at `from`)
   among them by time: before each video PES, the frames due by its decode time (plus LEAD); the rest at the end */
static int release(Afill *f, int64_t from, int64_t to, int alignEnd) {
  const AfillFrame *fr = f->eac3 >= 0 && f->audPid >= 0 && tsdiff(to, from) > 0 ? pick(f) : NULL;
  if (fr && f->next >= 0 && llabs(tsdiff(f->next, from)) < FD) { from = f->next; alignEnd = 0; } /* right after the segment before's silence: on from where it ended, no gap between them */
  int64_t n = fr && tsdiff(to, from) > 0 ? tsdiff(to, from) / FD : 0, k = 0;
  if (n > 60 * 90000 / FD) n = 60 * 90000 / FD; /* (domar, second review: a minute at most, a segment's length many times over; a made-up file's times asked for hours of it) */
  int64_t first = alignEnd ? to - n * FD : from;
  if (n > 0) { f->everFilled = 1; f->next = (first + n * FD) & PTS_MASK; }
  for (int off = 0; off < f->holdN; off += TSP) { uint8_t *t = f->hold + off;
    if (k < n && t[0] == 0x47 && (t[1] & 0x40) && ((((t[1] & 0x1f) << 8) | t[2]) == f->vidPid)) { int64_t d = -1; if (pes_ts(t, &d, NULL) >= 0)
      while (k < n && first + k * FD <= d + LEAD) { if (put_frame(f, fr, first + k * FD) < 0) return -1; k++; } }
    if (oput(f, t, TSP) < 0) return -1; }
  while (k < n) { if (put_frame(f, fr, first + k * FD) < 0) return -1; k++; }
  f->holdN = 0; f->mode = 1; return 0;
}
/* one of the converter's audio packets on its way out: after silence it follows on from the silence's last number */
static void aud_cc(Afill *f, uint8_t *t) {
  int orig = t[3] & 15, pay = (t[3] & 0x10) != 0;
  if (pay && !f->seenRun) { f->seenRun = 1; f->shift = f->everFilled && f->lastOut >= 0 ? (f->lastOut + 1 - orig) & 15 : 0; }
  int out = (orig + f->shift) & 15; t[3] = (uint8_t)((t[3] & 0xf0) | out); if (pay) f->lastOut = out;
}
static int hold_add(Afill *f, const uint8_t *t) {
  if (f->holdN + TSP > f->holdCap) { int nc = f->holdCap ? f->holdCap * 2 : 1 << 20; if (nc > HOLD_MAX) nc = HOLD_MAX;
    if (f->holdN + TSP > nc) return -2; uint8_t *np = realloc(f->hold, (size_t)nc); if (!np) return -2; f->hold = np; f->holdCap = nc; }
  memcpy(f->hold + f->holdN, t, TSP); f->holdN += TSP; return 0;
}
static int packet(Afill *f, uint8_t *t) {
  if (t[0] != 0x47) { f->odd++; if (f->mode == 0) { int h = hold_add(f, t); if (h == 0) return 0; if (release(f, 0, 0, 0) < 0) return -1; } return oput(f, t, TSP); }
  int pid = ((t[1] & 0x1f) << 8) | t[2], pusi = t[1] & 0x40;
  if (pid == 0 && pusi) pat_read(f, t);
  else if (pusi && f->pmtPid >= 0 && pid == f->pmtPid) { pmt_read(f, t); if (f->mode == 0 && (f->audPid < 0 || f->eac3 < 0)) { if (hold_add(f, t) < 0) { if (release(f, 0, 0, 0) < 0) return -1; return oput(f, t, TSP); } return release(f, 0, 0, 0); } } /* (a sound it doesn't fill, or none: on as it came) */
  if (f->mode == 0 && pid == f->vidPid && pusi && f->v0 < 0) { int64_t p = pes_ts(t, NULL, NULL); if (p >= 0) f->v0 = p; }
  if (f->audPid >= 0 && pid == f->audPid) {
    if (pusi) { int s = 0; int64_t p = pes_ts(t, NULL, &s); if (s >= 0xBD) f->sid = s; if (p >= 0 && f->a0 < 0) f->a0 = p; }
    if (f->mode == 0) { /* this segment's sound: in time, as it came; late, silence before it */
      int64_t a = f->a0, gap = a >= 0 && f->v0 >= 0 ? tsdiff(a, f->v0) : 0; /* (negative: the sound a little before the picture) */
      if (release(f, gap > GAP ? f->v0 : 0, gap > GAP ? a : 0, 1) < 0) return -1; }
    aud_cc(f, t); return oput(f, t, TSP); }
  if (f->mode == 0) { int h = hold_add(f, t); if (h == 0) return 0; f->odd++; if (release(f, 0, 0, 0) < 0) return -1; } /* (held too long: on as it came) */
  return oput(f, t, TSP);
}
int afill_write(void *ud, const unsigned char *p, int n) {
  Afill *f = ud; int k = 0; if (f->fail) return -1;
  if (f->partN) { int c = TSP - f->partN; if (c > n) c = n; memcpy(f->part + f->partN, p, (size_t)c); f->partN += c; k = c;
    if (f->partN < TSP) return n; f->partN = 0; if (packet(f, f->part) < 0) return -1; }
  while (n - k >= TSP) { uint8_t t[TSP]; memcpy(t, p + k, TSP); if (packet(f, t) < 0) return -1; k += TSP; }
  if (n - k > 0) { memcpy(f->part, p + k, (size_t)(n - k)); f->partN = n - k; }
  return oflush(f) < 0 ? -1 : n;
}
int afill_flush(Afill *f) {
  if (f->mode == 0) { /* the whole segment without its own sound: silence through it, from its first picture to its end */
    int64_t end = f->v0 >= 0 && f->segDur > 0 ? f->v0 + (int64_t)(f->segDur * 90000.0) : -1;
    if (release(f, end > 0 ? f->v0 : 0, end > 0 ? end : 0, 0) < 0) return -1; }
  if (f->partN) { f->odd++; if (oput(f, f->part, f->partN) < 0) return -1; f->partN = 0; }
  return oflush(f);
}
