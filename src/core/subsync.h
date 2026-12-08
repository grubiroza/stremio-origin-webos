/* Auto-sync: lines a downloaded subtitle up with a reference that is right for THIS video, the file's own subtitle
   tracks, else another subtitle made for this file (any language: only WHEN lines are spoken matters). The same words
   on both sides vote for one shift; else every offset within +-30 s (50 ms steps) is tried at the usual frame-rate
   ratios and the best overlap wins only when it clearly beats the rest. The answer is new time = old * f + d. The
   matching runs on a thread of its own over bounded copies of both lists; it can be cancelled at any time (the job
   frees itself). */
#ifndef SB_SUBSYNC_H
#define SB_SUBSYNC_H
#include "core/subs.h"
typedef struct SubSync SubSync;
typedef struct { double s, e; const char *t; } SyncLine;
enum { SYNC_RUNNING = 0, SYNC_OK = 1, SYNC_UNSURE = 2, SYNC_NOSUB = 3, SYNC_NOREF = 4 }; /* NOREF: no other subtitle made for this file */
/* domar (0086): the answer as stretches of the film. From each stretch's start (x0, the subtitle's own time) on, a line's
   new time = its own time * f + that stretch's d; one speed for the film. One stretch is what Auto-sync always gave; a
   subtitle that jumps somewhere (a scene more or less than this cut has, a second disc) needs more */
#define SYNC_SEGS 8
typedef struct { int n; double f; double x0[SYNC_SEGS], d[SYNC_SEGS]; } SyncMap;          /* n 0: nothing; x0[0] unused (from the start) */
double syncmap_at(const SyncMap *m, double x);                    /* a line's new time */
double syncmap_back(const SyncMap *m, double t, double *rate);    /* a film time on the subtitle's own timeline (rate: its seconds per film second) */
/* the points the checks found while the film plays: the subtitle's own time x belongs at film time t. The map they ask
   for: one speed (the frame-rate ratios only), as few stretches as fit every point within 0.35 s. A speed other than
   1 is believed from points far apart (two checks 15 minutes apart), never from the three minutes one check reads */
typedef struct { double x, t; } SyncAnchor;
int  syncmap_fit(const SyncAnchor *a, int n, double fHint, SyncMap *out);   /* stretches (0: no points); fHint: the speed one point alone keeps */
/* whole: the answer came from a whole other subtitle made for this file and its map covers the film (no checks later);
   map.n 0: f and d alone (one stretch) */
typedef struct { int st; double d, f; float score; int byWords; SyncMap map; int whole; } SyncResult;
#define SYNC_BEHIND_S 180.0   /* the reference is read around the playhead: this much before it... */
#define SYNC_AHEAD_S 260.0    /* ...and this much after */
/* X: the subtitle's own times (original, unshifted); R: the reference's lines near center (copied, any order).
   domar (0086) again: X the lines as they show now (already lined up), and only how far they are off here is asked
   (no speed: the points decide it) */
SubSync *subsync_start(const Cue *X, int nx, const SyncLine *R, int nr, double center, int again);
/* When the file has no text track: another subtitle made for this file as the reference, looked for, downloaded and
   matched on the job's thread (by the file's hash on OpenSubtitles first, then refs: hm / own first, then by how well
   rel matches the file's name; curUrl, the subtitle being synced, is never its own reference). q: the stream (its
   hash is worked out when it can be read in ranges). Logged as [sync]. */
typedef struct { char url[SB_SUB_URL], lang[24], rel[96], from[64]; int hm, own; double fps; } SyncRef;   /* own: the stream carried it; fps: what it was timed for (0 unknown) */
SubSync *subsync_start_ref(const Cue *X, int nx, double center, const SubQuery *q, const char *curUrl, const char *curLang, const SyncRef *refs, int nrefs, int again);
/* domar (0086): how surely a listed subtitle was made for this very file: 3 found by its hash, 2 carried by the stream,
   1 its file name matches the stream's (not another episode, not one disc of several), 0 none of these. file: the
   stream's file name ("" unknown) */
int  subsync_fits(const char *file, const SubEntry *e);
int  subsync_stage(SubSync *j);                   /* 1 while the reference is looked for and read, 0 while matching */
int  subsync_poll(SubSync *j, SyncResult *out);   /* 1 once answered (out filled), 0 while it runs */
void subsync_drop(SubSync *j);                    /* cancels it if still running; the handle is gone after this */
#endif
