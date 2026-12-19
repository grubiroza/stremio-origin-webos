/* domar (0066): an HEVC Matroska file whose header (the track's CodecPrivate, hvcC) holds a parameter set other than the
   one its own pictures carry. The converter (libsbdts, FFmpeg 7.1.1's hevc_mp4toannexb) puts the header's parameter
   sets in front of each keyframe's first slice, after the keyframe's own: the header's then win, and every picture is
   decoded with them. 2026-11-29 a web copy of a series (a hybrid Dolby Vision release) had in its header a PPS with
   chroma QP offsets -6 / -8, its pictures one with 0 / 0: through the converter the TV showed it pale and pink (its
   colours decoded wrong), played straight from the file it was right. FFmpeg 8.0 puts the header's sets before the
   keyframe's own instead; the library here is 7.1.1, so the bytes the converter reads are mended on their way to it:
   a header set of a kind the first keyframe carries itself, but not that very one, is turned into a filler SEI of the
   same length, so what goes in front of each keyframe changes nothing and the keyframe's own sets are used. (Not
   swapped for the first keyframe's: that file's keyframes carry a different PPS chunk by chunk.) */
#ifndef SB_HVCCFIX_H
#define SB_HVCCFIX_H
typedef struct { long long at; int len, type; unsigned char b[512]; } HvccPatch;   /* at: the file offset; type: 32 VPS, 33 SPS, 34 PPS */
typedef int (*hvcc_read)(void *ud, long long pos, unsigned char *buf, int n);       /* as sbd_read: bytes read, 0 at the end, < 0 failed */
/* reads the Matroska head and the first video block through rd; the patches (up to max) in out, their count (0: the
   header agrees with the keyframe, or nothing to mend), -1 not an HEVC Matroska file or not understood. why: what was
   found, for the log (empty when there is nothing to say) */
int  hvcc_fix_plan(hvcc_read rd, void *ud, HvccPatch *out, int max, char *why, int whyn, int *cll, int *mast);
/* domar (0099): cll / mast (may be NULL): the first keyframe's own HDR10 values (its SEI: MaxCLL, the mastering
   display's peak in nits), 0 when it carries none; set whenever the keyframe was read */
/* the patches over n bytes of the file read from pos into buf */
void hvcc_fix_apply(const HvccPatch *p, int np, long long pos, unsigned char *buf, int n);
#endif
