/* domar (0066): the header's HEVC parameter sets mended to the pictures' own before the converter reads them (hvccfix.h) */
#include "core/hvccfix.h"
#include "core/vhead.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TRACKS_MAX (1 << 20)   /* the Tracks element is read whole up to this */
#define FRAME_HEAD (64 << 10)  /* of the first video block only its start: the parameter sets come before the slices */
#define FAR (512LL << 20)      /* the first Cluster is looked for this far into the file */
#define MAXN 8                 /* parameter sets of one kind looked at */

static int rd_full(hvcc_read rd, void *ud, long long pos, unsigned char *b, int n) { /* n bytes, fewer at the end; -1 failed */
  int got = 0;
  while (got < n) { int k = rd(ud, pos + got, b + got, n - got); if (k < 0) return -1; if (k == 0) break; got += k; }
  return got;
}
/* an EBML element's head in h (n bytes): its ID with the marker bits (as the spec writes IDs), its data size (-1
   unknown) and the head's length; -1 not one */
static int el_parse(const unsigned char *h, long n, unsigned *id, long long *size) {
  if (n < 2) return -1;
  int il = 1; while (il <= 4 && !(h[0] & (0x80 >> (il - 1)))) il++;
  if (il > 4 || il >= n) return -1;
  unsigned v = 0; for (int i = 0; i < il; i++) v = v << 8 | h[i];
  unsigned char s0 = h[il]; int sl = 1; while (sl <= 8 && !(s0 & (0x80 >> (sl - 1)))) sl++;
  if (sl > 8 || il + sl > n) return -1;
  unsigned mask = 0xFFu >> sl; unsigned long long s = s0 & mask; int ones = (s0 & mask) == mask;
  for (int i = 1; i < sl; i++) { s = s << 8 | h[il + i]; if (h[il + i] != 0xFF) ones = 0; }
  *id = v; *size = ones ? -1 : (long long)s; return il + sl;
}
static int el_at(hvcc_read rd, void *ud, long long pos, unsigned *id, long long *size, long long *data) {
  unsigned char h[12]; int n = rd_full(rd, ud, pos, h, 12); if (n < 2) return -1;
  int hl = el_parse(h, n, id, size); if (hl < 0) return -1; *data = pos + hl; return 0;
}
static unsigned long long uint_of(const unsigned char *b, long long n) { unsigned long long v = 0; for (long long i = 0; i < n && i < 8; i++) v = v << 8 | b[i]; return v; }

typedef struct { long long num, cpAt; long cpLen; int type; char codec[40]; } Trk;
static int video_track(const unsigned char *b, long n, long long base, Trk *out) { /* the Tracks element's data: its first video track */
  for (long p = 0; p < n; ) {
    unsigned id; long long sz; int hl = el_parse(b + p, n - p, &id, &sz); if (hl < 0 || sz < 0 || p + hl + sz > n) return 0;
    long d = p + hl;
    if (id == 0xAE) {
      Trk t; memset(&t, 0, sizeof t);
      for (long q = d; q < d + sz; ) {
        unsigned cid; long long csz; int chl = el_parse(b + q, d + sz - q, &cid, &csz); if (chl < 0 || csz < 0 || q + chl + csz > d + sz) break;
        long cd = q + chl;
        if (cid == 0xD7) t.num = (long long)uint_of(b + cd, csz);
        else if (cid == 0x83) t.type = (int)uint_of(b + cd, csz);
        else if (cid == 0x86) { int k = csz < (long long)sizeof t.codec - 1 ? (int)csz : (int)sizeof t.codec - 1; memcpy(t.codec, b + cd, (size_t)k); t.codec[k] = 0; }
        else if (cid == 0x63A2) { t.cpAt = base + cd; t.cpLen = (long)csz; }
        q = cd + csz;
      }
      if (t.type == 1) { *out = t; return 1; }
    }
    p = d + sz;
  }
  return 0;
}

/* ---- the parameter sets ---- */
typedef struct { const unsigned char *b; int len, off, type; } Nal; /* off: within the CodecPrivate (the header's) */
static const char *kind(int t) { return t == 32 ? "VPS" : t == 33 ? "SPS" : "PPS"; }
/* a set's own ID (VPS / SPS / PPS), read from its payload with the emulation prevention bytes taken out; -1 not read */
typedef struct { const unsigned char *b; int n, at; } Bits;
static int bits_u(Bits *r, int k) { int v = 0; while (k-- > 0) { if (r->at >= r->n * 8) return -1; v = v << 1 | ((r->b[r->at >> 3] >> (7 - (r->at & 7))) & 1); r->at++; } return v; }
static int bits_ue(Bits *r) { int z = 0; for (;;) { int b = bits_u(r, 1); if (b < 0) return -1; if (b) break; if (++z > 16) return -1; } int v = bits_u(r, z); return v < 0 ? -1 : (1 << z) - 1 + v; }
static int set_id(const Nal *s) {
  unsigned char rb[192]; int m = 0, z = 0;
  for (int i = 2; i < s->len && m < (int)sizeof rb; i++) { if (z >= 2 && s->b[i] == 3) { z = 0; continue; } z = s->b[i] ? 0 : z + 1; rb[m++] = s->b[i]; }
  Bits r = { rb, m, 0 };
  if (s->type == 32) return bits_u(&r, 4);   /* vps_video_parameter_set_id */
  if (s->type == 34) return bits_ue(&r);     /* pps_pic_parameter_set_id */
  if (bits_u(&r, 4) < 0) return -1; int sub = bits_u(&r, 3); if (sub < 0) return -1; /* SPS: its VPS, sub-layers */
  r.at += 1 + 88 + 8;                        /* temporal_id_nesting, the general profile_tier_level, general_level_idc */
  int pp[8] = { 0 }, lp[8] = { 0 };
  for (int i = 0; i < sub; i++) { pp[i] = bits_u(&r, 1); lp[i] = bits_u(&r, 1); if (pp[i] < 0 || lp[i] < 0) return -1; }
  if (sub > 0) r.at += 2 * (8 - sub);
  for (int i = 0; i < sub; i++) r.at += (pp[i] ? 88 : 0) + (lp[i] ? 8 : 0);
  return bits_ue(&r);                        /* sps_seq_parameter_set_id */
}

int hvcc_fix_plan(hvcc_read rd, void *ud, HvccPatch *out, int max, char *why, int whyn, int *cll, int *mast) {
  if (why && whyn) why[0] = 0; if (cll) *cll = 0; if (mast) *mast = 0;
  unsigned id; long long sz, d;
  if (el_at(rd, ud, 0, &id, &sz, &d) < 0 || id != 0x1A45DFA3 || sz < 0) return -1;               /* the EBML header */
  long long p = d + sz;
  if (el_at(rd, ud, p, &id, &sz, &d) < 0 || id != 0x18538067) return -1;                         /* the Segment */
  long long segEnd = sz < 0 ? -1 : d + sz; p = d;
  Trk v; int haveV = 0; unsigned char *cp = NULL, *fr = NULL; long frLen = 0; int ret = -1;
  for (int steps = 0; steps < 512 && (segEnd < 0 || p < segEnd) && p < FAR; steps++) {
    if (el_at(rd, ud, p, &id, &sz, &d) < 0) break;
    if (id == 0x1654AE6B) { /* Tracks */
      if (sz < 0 || sz > TRACKS_MAX) break;
      unsigned char *tb = malloc((size_t)sz); if (!tb) break;
      int got = rd_full(rd, ud, d, tb, (int)sz); haveV = got == sz && video_track(tb, (long)sz, d, &v); free(tb);
      if (!haveV || strcmp(v.codec, "V_MPEGH/ISO/HEVC") || v.cpLen < 23 || v.cpLen > 65536) break;
      free(cp); /* (a second Tracks element: the first one's let go) */
      cp = malloc((size_t)v.cpLen); if (!cp || rd_full(rd, ud, v.cpAt, cp, (int)v.cpLen) != v.cpLen || cp[0] != 1) break;
    } else if (id == 0x1F43B675) { /* a Cluster: its first block of the video track */
      if (!cp) break;
      long long ce = sz < 0 ? -1 : d + sz; int els = 0;
      for (long long q = d; (ce < 0 || q < ce) && !fr && q < FAR && els++ < 4096; ) { /* (domar, second review: as far and as many as a real first Cluster holds before its first picture) */
        unsigned bid; long long bsz, bd; if (el_at(rd, ud, q, &bid, &bsz, &bd) < 0 || bsz < 0) break;
        if (bid >= 0x10000000u) break; /* (a top-level element: an unknown-size Cluster has ended) */
        long long blk = -1, blen = 0; int refd = 0; /* refd: a BlockGroup's ReferenceBlock, a picture that is not a keyframe */
        if (bid == 0xA3) { blk = bd; blen = bsz; }
        else if (bid == 0xA0) { int gn = 0; for (long long g = bd; g < bd + bsz && gn++ < 64; ) { unsigned gid; long long gsz, gd; if (el_at(rd, ud, g, &gid, &gsz, &gd) < 0 || gsz < 0) break; if (gid == 0xA1 && blk < 0) { blk = gd; blen = gsz; } else if (gid == 0xFB) refd = 1; g = gd + gsz; } }
        if (blk >= 0 && blen > 8) {
          unsigned char h[12]; if (rd_full(rd, ud, blk, h, 12) < 12) break;
          int tl = 1; while (tl <= 8 && !(h[0] & (0x80 >> (tl - 1)))) tl++;
          if (tl <= 4) {
            long long tn = h[0] & (0xFF >> tl); for (int i = 1; i < tl; i++) tn = tn << 8 | h[i];
            if (tn == v.num) {
              if ((h[tl + 2] >> 1) & 3 || (bid == 0xA3 && !(h[tl + 2] & 0x80)) || (bid == 0xA0 && refd)) { if (why) snprintf(why, (size_t)whyn, "parameter sets: the first video block is laced or not a keyframe, not looked at"); ret = 0; goto done; }
              long long fl = blen - tl - 3; frLen = fl > FRAME_HEAD ? FRAME_HEAD : (long)fl;
              fr = malloc((size_t)frLen); if (!fr || rd_full(rd, ud, blk + tl + 3, fr, (int)frLen) != frLen) { free(fr); fr = NULL; goto done; }
            }
          }
        }
        q = bd + bsz;
      }
      if (fr) break;
      if (sz < 0) break;
    } else if (sz < 0) break;
    p = d + sz;
  }
  if (!cp || !fr) goto done;
  { /* the header's sets against the first keyframe's own */
    Nal H[3][MAXN], F[3][MAXN]; int nh[3] = { 0 }, nf[3] = { 0 };
    int ls = (cp[21] & 3) + 1, na = cp[22]; long k = 23;
    for (int a = 0; a < na && k + 3 <= v.cpLen; a++) {
      int cnt = cp[k + 1] << 8 | cp[k + 2]; k += 3;
      for (int c = 0; c < cnt && k + 2 <= v.cpLen; c++) {
        int len = cp[k] << 8 | cp[k + 1]; k += 2; if (len < 3 || k + len > v.cpLen) { k = v.cpLen; break; }
        int t = (cp[k] >> 1) & 0x3f; if (t >= 32 && t <= 34 && nh[t - 32] < MAXN) H[t - 32][nh[t - 32]++] = (Nal){ cp + k, len, (int)k, t };
        k += len;
      }
    }
    for (long q = 0; q + ls <= frLen; ) {
      long long len = 0; for (int i = 0; i < ls; i++) len = len << 8 | fr[q + i]; q += ls;
      if (len < 3 || len > frLen - q) break; /* (domar, second review: never q + len, which a 32-bit long overflows with a length near 2^31) */
      int t = (fr[q] >> 1) & 0x3f; if (t >= 32 && t <= 34 && nf[t - 32] < MAXN) F[t - 32][nf[t - 32]++] = (Nal){ fr + q, (int)len, -1, t };
      if (t == 39 && (cll || mast)) { VHead h; memset(&h, 0, sizeof h); vhead_hevc_sei(fr + q, (long)len, &h); if (cll && h.cll) *cll = h.cll; if (mast && h.mast) *mast = h.mast; } /* domar (0099) */
      q += len;
    }
    /* A header set of a kind the keyframe carries itself, but not this one: stale (the 2026-11-29 file's keyframes
       carry five different PPS in its first 85 s, chunk by chunk, the header a sixth one). It is not swapped for the
       first keyframe's (that one is wrong for the next chunk) but turned into a filler SEI of the same length (payload
       type 3, 0xFF bytes: a prefix SEI may stand before the slices, every decoder skips it), so whatever the converter
       puts in front of a keyframe changes nothing and each keyframe's own sets are the ones used. A header set the
       keyframe carries as it is, or of a kind it doesn't carry (the header's are then the only ones): left.
       domar (second review): nor one whose ID none of the keyframe's sets of its kind has (a header with two PPS, the
       keyframe repeating one): pictures may still need it, and nothing of the keyframe's own takes its place */
    int np = 0, stale = 0, cant = 0, other = 0; char said[160] = "";
    for (int t = 0; t < 3; t++) for (int i = 0; i < nh[t] && nf[t]; i++) {
      const Nal *h = &H[t][i]; int same = 0;
      for (int j = 0; j < nf[t] && !same; j++) same = F[t][j].len == h->len && !memcmp(F[t][j].b, h->b, (size_t)h->len);
      if (same) continue;
      { int hid = set_id(h), over = 0; for (int j = 0; j < nf[t] && !over; j++) { int fid = set_id(&F[t][j]); over = hid < 0 || fid < 0 || fid == hid; } /* (an ID not read: as before, the kind alone) */
        if (!over) { other++; continue; } }
      stale++;
      int pay = h->len - 5; /* NAL header 2, payloadType 1, payloadSize 1, trailing bits 1 */
      if (pay < 1 || pay > 254 || h->len > (int)sizeof out[0].b || np >= max) { cant++; continue; }
      HvccPatch *o = &out[np++]; o->at = v.cpAt + h->off; o->len = h->len; o->type = h->type; memset(o->b, 0xFF, sizeof o->b);
      o->b[0] = 39 << 1; o->b[1] = 1; o->b[2] = 3; o->b[3] = (unsigned char)pay; o->b[h->len - 1] = 0x80;
      size_t sl = strlen(said); snprintf(said + sl, sizeof said - sl, "%s%s (%d B; the keyframe's own: %d)", sl ? ", " : "", kind(h->type), h->len, nf[t]);
    }
    if (why) {
      if (np) snprintf(why, (size_t)whyn, "the file's header holds parameter sets its keyframes don't carry: %s; made filler for the converter, each keyframe's own used%s%s", said, cant ? " (some could not be)" : "", other ? " (one of an ID the keyframe doesn't carry left)" : "");
      else if (stale) snprintf(why, (size_t)whyn, "the file's header holds %d parameter set(s) its keyframes don't carry, which can't be made filler: left as they are", stale);
      else if (other) snprintf(why, (size_t)whyn, "parameter sets: %d of the header's, of an ID the keyframe doesn't carry, left as they are; the rest the keyframe's own", other);
      else if (nf[0] + nf[1] + nf[2]) snprintf(why, (size_t)whyn, "parameter sets: the header's are the keyframe's own");
    }
    ret = np;
  }
done:
  free(cp); free(fr); return ret;
}

void hvcc_fix_apply(const HvccPatch *p, int np, long long pos, unsigned char *buf, int n) {
  for (int i = 0; i < np; i++) {
    long long a = p[i].at > pos ? p[i].at : pos, e = p[i].at + p[i].len < pos + n ? p[i].at + p[i].len : pos + n;
    if (a < e) memcpy(buf + (a - pos), p[i].b + (a - p[i].at), (size_t)(e - a));
  }
}
