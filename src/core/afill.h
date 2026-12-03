/* domar (0079): the converted stream's sound where the file has none yet. A Matroska file whose audio track starts
   later than its picture (2026-12-02, an episode's Netflix WEB-DL copy: the E-AC-3 track from 10.007 s, the picture
   from 0) gave the converter's first segments no audio at all; the TV, asked for that stream, answered "Audio Codec
   Not Supported" (error 200) at once, and the film fell back to the file as it is: no Dolby Vision (three times that
   night). The TV plays the file itself (Matroska) fine: only a stream whose sound is missing at its start fails.
   Proven on the TV (LG C9) 2026-12-03 with a 42 s cut of that file: without this filter the same error 200; with it
   Dolby Vision (dolbyHdr) and the sound from 10 s, as in the file.
   This filter, between the converter and the TV (before dvts), holds each segment's packets until the first audio
   packet of the segment says when the sound starts: within half a second of the picture, everything goes on as it came;
   later, or not at all in the segment, frames of digital silence of the same kind (AC-3 / E-AC-3, the track's layout,
   48 kHz: afill_frames.h) fill the time before it, interleaved with the picture by their times, and the audio's
   continuity counter runs on through them. Any other audio (AAC, MP3, none) passes untouched. Whole TS packets in and out. */
#ifndef SB_AFILL_H
#define SB_AFILL_H
typedef int (*afill_out)(void *ud, const unsigned char *p, int n);   /* n, or < 0 to stop */
typedef struct Afill Afill;
/* what one segment hands the next: the PIDs (a segment that continues the one before may start without its tables),
   the audio's last continuity counter out and the shift of the converter's own numbers, whether silence was ever
   added (only then is anything renumbered), the audio PES stream id seen. AFILL_CARRY0 at the first */
typedef struct { int pmtPid, vidPid, audPid, astype, eac3, lastCc, sid, shift, everFilled; long long next; } AfillCarry; /* next: where the last silence ended (90 kHz), -1 none */
#define AFILL_CARRY0 { -1, -1, -1, 0, -1, -1, 0, 0, 0, -1 }
/* ch: the audio track's channels as the converter writes it (its info outCh); segDur: this segment's length (s), the
   end of a segment with no sound of its own at all */
Afill *afill_new(int ch, double segDur, const AfillCarry *carry, afill_out out, void *ud);
int    afill_write(void *f, const unsigned char *p, int n);        /* the converter's writer: n, or < 0 to stop */
int    afill_flush(Afill *f);                                      /* the end of the segment: 0, < 0 failed */
void   afill_stats(const Afill *f, long *frames, double *secs, double *firstAt); /* silent frames added, their seconds; where the file's own sound came in the segment (s after its picture, -1 none) */
void   afill_carry(const Afill *f, AfillCarry *carry);
void   afill_free(Afill *f);
#endif
