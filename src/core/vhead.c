/* domar (0099): a video track's CodecPrivate read for what its picture is (vhead.h) */
#include "core/vhead.h"
#include <string.h>
#include <stdlib.h>

typedef struct { const unsigned char *b; long n, at; int bad; } Br; /* bits, the emulation prevention bytes already out */
static unsigned br_u(Br *r, int k) { unsigned v = 0; while (k-- > 0) { if (r->at >= r->n * 8) { r->bad = 1; return 0; } v = v << 1 | ((r->b[r->at >> 3] >> (7 - (r->at & 7))) & 1u); r->at++; } return v; }
static void br_skip(Br *r, long k) { r->at += k; if (r->at > r->n * 8) r->bad = 1; }
static unsigned br_ue(Br *r) { int z = 0; while (!br_u(r, 1)) { if (r->bad || ++z > 31) { r->bad = 1; return 0; } } return z ? (1u << z) - 1 + br_u(r, z) : 0; }
static int br_se(Br *r) { unsigned k = br_ue(r); return k & 1 ? (int)((k + 1) / 2) : -(int)(k / 2); }
/* a NAL unit's payload without its emulation prevention bytes (00 00 03), from skip bytes on; malloc'd */
static unsigned char *unesc(const unsigned char *p, long n, long skip, long *out) {
  unsigned char *o = malloc(n > 0 ? (size_t)n : 1); long m = 0; int z = 0; if (!o) return NULL;
  for (long i = skip; i < n; i++) { if (z >= 2 && p[i] == 3) { z = 0; continue; } z = p[i] ? 0 : z + 1; o[m++] = p[i]; }
  *out = m; return o;
}
static void vui_colour(Br *r, VHead *o) { /* video_signal_type: video_format, full range, then the colour description */
  br_u(r, 3); br_u(r, 1); if (br_u(r, 1)) { int pr = (int)br_u(r, 8), tr = (int)br_u(r, 8); br_u(r, 8); if (!r->bad) { o->prim = pr; o->trc = tr; } }
}
static int hevc_sps(const unsigned char *nal, long len, VHead *o) {
  long m; unsigned char *b = unesc(nal, len, 2, &m); if (!b) return 0; Br r = { b, m, 0, 0 };
  br_u(&r, 4); int msl = (int)br_u(&r, 3); br_u(&r, 1);
  br_u(&r, 8); br_u(&r, 32); int prog = (int)br_u(&r, 1), intl = (int)br_u(&r, 1); br_skip(&r, 2 + 43 + 1 + 8); /* the general profile_tier_level */
  int pp[8] = { 0 }, lp[8] = { 0 }; for (int i = 0; i < msl; i++) { pp[i] = (int)br_u(&r, 1); lp[i] = (int)br_u(&r, 1); }
  if (msl > 0) br_skip(&r, 2 * (8 - msl));
  for (int i = 0; i < msl; i++) br_skip(&r, (pp[i] ? 88 : 0) + (lp[i] ? 8 : 0));
  br_ue(&r); unsigned cf = br_ue(&r); if (cf == 3) br_u(&r, 1);
  o->width = (int)br_ue(&r); o->height = (int)br_ue(&r);
  if (br_u(&r, 1)) { br_ue(&r); br_ue(&r); br_ue(&r); br_ue(&r); }
  o->bitDepth = (int)br_ue(&r) + 8; br_ue(&r);
  if (r.bad || o->bitDepth > 16) { free(b); o->bitDepth = 0; return 0; } /* (the size and bit depth: read, or nothing) */
  int lpoc = (int)br_ue(&r) + 4; int ordAll = (int)br_u(&r, 1);
  for (int i = ordAll ? 0 : msl; i <= msl && !r.bad; i++) { br_ue(&r); br_ue(&r); br_ue(&r); }
  for (int i = 0; i < 6; i++) br_ue(&r);
  if (br_u(&r, 1) && br_u(&r, 1)) /* scaling lists in the SPS */
    for (int sid = 0; sid < 4 && !r.bad; sid++) for (int mid = 0; mid < 6 && !r.bad; mid += sid == 3 ? 3 : 1) {
      if (!br_u(&r, 1)) br_ue(&r);
      else { int cn = 1 << (4 + (sid << 1)); if (cn > 64) cn = 64; if (sid > 1) br_se(&r); for (int i = 0; i < cn && !r.bad; i++) br_se(&r); } }
  br_u(&r, 1); br_u(&r, 1);
  if (br_u(&r, 1)) { br_u(&r, 4); br_u(&r, 4); br_ue(&r); br_ue(&r); br_u(&r, 1); } /* PCM */
  unsigned nst = br_ue(&r); int ndp[65]; if (nst > 64) r.bad = 1;
  for (unsigned i = 0; i < nst && !r.bad; i++) { /* st_ref_pic_set(i) */
    if (i && br_u(&r, 1)) { br_u(&r, 1); br_ue(&r); int c = 0; /* predicted from the one before it (in the SPS: delta_idx is 1) */
      for (int j = 0; j <= ndp[i - 1] && !r.bad; j++) { int used = (int)br_u(&r, 1), ud = 1; if (!used) ud = (int)br_u(&r, 1); if (used || ud) c++; }
      ndp[i] = c; }
    else { unsigned a = br_ue(&r), c = br_ue(&r); if (a > 16 || c > 16) { r.bad = 1; break; } for (unsigned j = 0; j < a + c && !r.bad; j++) { br_ue(&r); br_u(&r, 1); } ndp[i] = (int)(a + c); } }
  if (br_u(&r, 1)) { unsigned nl = br_ue(&r); if (nl > 32) r.bad = 1; for (unsigned i = 0; i < nl && !r.bad; i++) { br_u(&r, lpoc); br_u(&r, 1); } }
  br_u(&r, 1); br_u(&r, 1);
  int fieldSeq = 0; /* (anything not read past here stays "not said") */
  if (!r.bad && br_u(&r, 1)) { /* the VUI */
    if (br_u(&r, 1) && br_u(&r, 8) == 255) br_u(&r, 32);
    if (br_u(&r, 1)) br_u(&r, 1);
    if (br_u(&r, 1)) vui_colour(&r, o);
    if (br_u(&r, 1)) { br_ue(&r); br_ue(&r); }
    br_u(&r, 1); fieldSeq = (int)br_u(&r, 1); br_u(&r, 1); if (r.bad) fieldSeq = 0;
    if (br_u(&r, 1)) { br_ue(&r); br_ue(&r); br_ue(&r); br_ue(&r); }
    if (br_u(&r, 1)) { unsigned nu = br_u(&r, 32), ts = br_u(&r, 32); if (!r.bad && nu && ts) o->fps = (double)ts / nu; } }
  o->interlaced = fieldSeq || (intl && !prog) ? 1 : prog && !intl ? 2 : 0;
  free(b); return 1;
}
void vhead_hevc_sei(const unsigned char *nal, long len, VHead *o) { /* a prefix SEI (the header's, a keyframe's): mastering display, content light level */
  long m; unsigned char *b = unesc(nal, len, 2, &m); if (!b) return;
  for (long i = 0; i < m && b[i] != 0x80; ) {
    long t = 0, s = 0; while (i < m && b[i] == 255) { t += 255; i++; } if (i >= m) break; t += b[i++];
    while (i < m && b[i] == 255) { s += 255; i++; } if (i >= m) break; s += b[i++]; if (i + s > m) break;
    const unsigned char *p = b + i;
    if (t == 137 && s >= 24) { unsigned long v = (unsigned long)p[16] << 24 | p[17] << 16 | p[18] << 8 | p[19]; o->mast = (int)(v / 10000 + (v % 10000 >= 5000)); if (o->mast > 20000) o->mast = 0; }
    if (t == 144 && s >= 4) { o->cll = p[0] << 8 | p[1]; if (o->cll > 20000) o->cll = 0; }
    i += s; }
  free(b);
}
static void head0(VHead *o) { memset(o, 0, sizeof *o); o->trc = o->prim = -1; }
int vhead_hevc(const unsigned char *p, long n, VHead *o) {
  head0(o); if (!p || n < 23 || p[0] != 1) return 0;
  int na = p[22], sps = 0; long i = 23;
  for (int a = 0; a < na && i + 3 <= n; a++) {
    int t = p[i] & 0x3f, cnt = p[i + 1] << 8 | p[i + 2]; i += 3;
    for (int c = 0; c < cnt && i + 2 <= n; c++) { long l = p[i] << 8 | p[i + 1]; i += 2; if (l < 3 || i + l > n) return sps;
      if (t == 33 && !sps) { VHead h; head0(&h); if (hevc_sps(p + i, l, &h)) { h.cll = o->cll; h.mast = o->mast; *o = h; sps = 1; } }
      else if (t == 39 || t == 40) vhead_hevc_sei(p + i, l, o);
      i += l; } }
  return sps;
}
static int avc_high(unsigned prof) { return prof == 100 || prof == 110 || prof == 122 || prof == 244 || prof == 44 || prof == 83 || prof == 86 || prof == 118 || prof == 128 || prof == 138 || prof == 139 || prof == 134 || prof == 135; }
static int avc_sps(const unsigned char *nal, long len, VHead *o) {
  long m; unsigned char *b = unesc(nal, len, 1, &m); if (!b) return 0; Br r = { b, m, 0, 0 };
  unsigned prof = br_u(&r, 8); br_u(&r, 16); br_ue(&r); o->bitDepth = 8;
  if (avc_high(prof)) { unsigned cf = br_ue(&r); if (cf == 3) br_u(&r, 1); o->bitDepth = (int)br_ue(&r) + 8; br_ue(&r); br_u(&r, 1);
    if (br_u(&r, 1)) for (int i = 0; i < (cf != 3 ? 8 : 12) && !r.bad; i++) if (br_u(&r, 1)) { int sz = i < 6 ? 16 : 64, last = 8, next = 8;
        for (int j = 0; j < sz && !r.bad; j++) { if (next) { int d = br_se(&r); next = (last + d + 256) % 256; } last = next ? next : last; } } }
  br_ue(&r); unsigned poc = br_ue(&r);
  if (poc == 0) br_ue(&r); else if (poc == 1) { br_u(&r, 1); br_se(&r); br_se(&r); unsigned c = br_ue(&r); if (c > 255) r.bad = 1; for (unsigned i = 0; i < c && !r.bad; i++) br_se(&r); }
  br_ue(&r); br_u(&r, 1);
  unsigned wm = br_ue(&r) + 1, hm = br_ue(&r) + 1; int fmo = (int)br_u(&r, 1); if (!fmo) br_u(&r, 1);
  if (r.bad || o->bitDepth > 16) { free(b); o->bitDepth = 0; return 0; } /* (the size, the bit depth and the interlacing: read, or nothing) */
  o->width = (int)(wm * 16); o->height = (int)(hm * 16 * (2 - fmo)); o->interlaced = fmo ? 2 : 1;
  br_u(&r, 1); if (br_u(&r, 1)) { br_ue(&r); br_ue(&r); br_ue(&r); br_ue(&r); }
  if (!r.bad && br_u(&r, 1)) { /* the VUI */
    if (br_u(&r, 1) && br_u(&r, 8) == 255) br_u(&r, 32);
    if (br_u(&r, 1)) br_u(&r, 1);
    if (br_u(&r, 1)) vui_colour(&r, o);
    if (br_u(&r, 1)) { br_ue(&r); br_ue(&r); }
    if (br_u(&r, 1)) { unsigned nu = br_u(&r, 32), ts = br_u(&r, 32); if (!r.bad && nu && ts) o->fps = (double)ts / (2.0 * nu); } }
  free(b); return 1;
}
/* a keyframe's own (length-prefixed NAL units, ls bytes each length): its first SPS, its SEI's HDR10 values */
int vhead_hevc_frame(const unsigned char *f, long n, int ls, VHead *o) {
  head0(o); int sps = 0; if (!f || ls < 1 || ls > 4) return 0;
  for (long q = 0; q + ls <= n; ) { long len = 0; for (int i = 0; i < ls; i++) len = len << 8 | f[q + i]; q += ls; if (len < 3 || len > n - q) break;
    int t = (f[q] >> 1) & 0x3f;
    if (t == 33 && !sps) { VHead h; head0(&h); if (hevc_sps(f + q, len, &h)) { h.cll = o->cll; h.mast = o->mast; *o = h; sps = 1; } }
    else if (t == 39) vhead_hevc_sei(f + q, len, o);
    q += len; }
  return sps;
}
int vhead_avc(const unsigned char *p, long n, VHead *o) {
  head0(o); if (!p || n < 8 || p[0] != 1) return 0;
  int ns = p[5] & 31; long i = 6;
  for (int k = 0; k < ns && i + 2 <= n; k++) { long l = p[i] << 8 | p[i + 1]; i += 2; if (l < 4 || i + l > n) return 0;
    if ((p[i] & 31) == 7) return avc_sps(p + i, l, o);
    i += l; }
  return 0;
}
