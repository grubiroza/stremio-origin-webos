/* domar (0099): what a Matroska video track's CodecPrivate says of its picture, read before the TV is given the file:
   the bit depth, the transfer (PQ, HLG, SDR), interlacing, the frame rate, and the HDR10 values a header may carry.
   HEVC (hvcC: the first SPS, its VUI; the SEI arrays: mastering display 137, content light level 144) and H.264
   (avcC: the first SPS, its VUI). Pure parsing, no I/O: the player decides with it whether an HDR10 or SDR film goes
   to the Dolby Vision conversion before it loads (instead of after the TV has played the plain file and said what it
   is). Checked on the PC against an independent parser over 260 HEVC and 706 H.264 files' headers (tests/vhead). */
#ifndef SB_VHEAD_H
#define SB_VHEAD_H
typedef struct {
  int bitDepth;        /* luma, from the SPS (the hvcC's own field is not trusted: some web copies say 8 for 10) */
  int trc, prim;       /* the VUI's transfer_characteristics and colour_primaries; -1 not said */
  int interlaced;      /* 1 interlaced (H.264 frame_mbs_only_flag 0; HEVC field_seq_flag or interlaced source only), 2 progressive, 0 not known */
  int width, height;   /* the coded picture's size */
  double fps;          /* from the VUI's timing info (frames a second), 0 not said */
  int cll, mast;       /* HEVC SEI in the header: MaxCLL and the mastering display's peak (nits); 0 not there */
} VHead;
int vhead_hevc(const unsigned char *hvcc, long n, VHead *o); /* 1 its first SPS read, 0 not (o then half-filled) */
int vhead_avc(const unsigned char *avcc, long n, VHead *o);
/* an HEVC SEI NAL unit (its 2-byte header first): a mastering display (137) or content light level (144) in it sets
   o->mast / o->cll, nothing else is touched (the converter reads the first keyframe's: hvccfix.c) */
void vhead_hevc_sei(const unsigned char *nal, long len, VHead *o);
/* an HEVC keyframe as Matroska holds it (NAL units each after an ls-byte length, ls from the hvcC): its first SPS and
   its SEI, as vhead_hevc reads a header's. For a header with no SPS of its own (a web copy's hvcC with no arrays) */
int vhead_hevc_frame(const unsigned char *f, long n, int ls, VHead *o);
#endif
