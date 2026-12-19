# What this fork is

A fork of [stremio-origin/webos](https://github.com/stremio-origin/webos) at **1.1.1**, with the changes I run every
day on one TV: an LG OLED65C9PLA (webOS 4.10.2, the consumer "webOS 4.5"), Magic Remote, rooted, Homebrew Channel.

Each change is **one commit** on the branch `fixes-1.1.1`, with the reason in its message, and each fix is reported
upstream. The fork exists so that a report can point at the exact change. It is not a second app: there are no
releases and no support here. The app, its releases and its author are upstream.

When upstream takes a change, it leaves this list as the fork moves to the next version. Commits already published on
this branch are not rewritten, so links to them keep working.

## Fixes (reported upstream)

| Commit | What | Report |
|---|---|---|
| [c9db9c8](https://github.com/grubiroza/stremio-origin-webos/commit/c9db9c85e3032f11b21b3ba1aa896954cf76228a) | webOS 4.x: the Magic Remote pointer never came back after the app hid it (the call is left out on every webOS: on 5 and later, where it works, the app no longer hides the TV's cursor itself) | [#89](https://github.com/stremio-origin/webos/issues/89) |
| [60d3abe](https://github.com/grubiroza/stremio-origin-webos/commit/60d3abe65313f6b85d9c3e56af842b9b1be5876b) | webOS 4.x: the TV's screen-saver request has no `state` and was dropped | [#90](https://github.com/stremio-origin/webos/issues/90) |
| [a1db198](https://github.com/grubiroza/stremio-origin-webos/commit/a1db198f589e212b30553f46d1e4b64ae0e303df) | the screen-saver request is registered from the start, not from the first film | [#90](https://github.com/stremio-origin/webos/issues/90) |
| [1a83c9b](https://github.com/grubiroza/stremio-origin-webos/commit/1a83c9b92167cf5904cf65b641e5aedb0bef97ae) | a paused film is told to the TV (ACB), so the TV's screen saver covers the whole screen and not only a frame around the picture; over a paused film and the menus the TV's own comes at its own time (about two minutes without a key), after the app's own when that is set to one minute in Settings | [#90](https://github.com/stremio-origin/webos/issues/90) |
| [8d356b5](https://github.com/grubiroza/stremio-origin-webos/commit/8d356b5ea9bf04f57cb7ce5343295d4594c4b383) | the pointer during playback as in 1.0.0; a click on a focused button's name no longer pauses (the left group's last button: fe8f436, below) | [#95](https://github.com/stremio-origin/webos/issues/95) |
| [638e5cb](https://github.com/grubiroza/stremio-origin-webos/commit/638e5cbe59d14edb95c75a2cb29fb3a447e199e5) | player menus: what the pointer is over is shown, and the list no longer moves under it | [#95](https://github.com/stremio-origin/webos/issues/95) |
| [eb3e830](https://github.com/grubiroza/stremio-origin-webos/commit/eb3e8307b33ce74674d968abbe83d9ced94a3648) | player: the subtitle style cards take the pointer (a value, Done, beside the card) | [#95](https://github.com/stremio-origin/webos/issues/95) |
| [feef8c6](https://github.com/grubiroza/stremio-origin-webos/commit/feef8c695fd0e585a57694909e373d8715c8aa31) | seek previews with a server that answers several ranges with one plain part (Real-Debrid): no previews at all before | [#81](https://github.com/stremio-origin/webos/issues/81) |
| [0e1c537](https://github.com/grubiroza/stremio-origin-webos/commit/0e1c537147a23bf18fccd6d3256ec77d542484c3) | an addon's address is no longer cut at 511 characters (Comet: "obsolete configuration") | [#30](https://github.com/stremio-origin/webos/issues/30) |
| [b21f173](https://github.com/grubiroza/stremio-origin-webos/commit/b21f17371a8ce4b370ed4812f7740326edfa3482) | the same for catalogs and for a subtitle's own address | [#30](https://github.com/stremio-origin/webos/issues/30) |
| [9a717d2](https://github.com/grubiroza/stremio-origin-webos/commit/9a717d2c9bfbe8a53f8f9f469ee982821ebb236a) | a remembered link that now plays something else (a debrid notice clip) no longer marks the episode watched and loses its place (on Trakt too since 09d41b1, below) | [#102](https://github.com/stremio-origin/webos/issues/102) |
| [0733ea9](https://github.com/grubiroza/stremio-origin-webos/commit/0733ea972004ac12706003b045a42fb5a3010266) | ... and the same file is asked for again by itself and played from the kept place | [#102](https://github.com/stremio-origin/webos/issues/102) |
| [2f844e2](https://github.com/grubiroza/stremio-origin-webos/commit/2f844e22e27cb62b4f1ac1120cf07089009c5535) | player: Sources is never wider than the screen (with several addons its list could not be seen) | [#103](https://github.com/stremio-origin/webos/issues/103) |
| [e085a97](https://github.com/grubiroza/stremio-origin-webos/commit/e085a973fd5ae966e7919d3baf2b1a6e70697cb3) | player: Sources has no tab for an addon that answered with nothing | [#103](https://github.com/stremio-origin/webos/issues/103) |
| [1845297](https://github.com/grubiroza/stremio-origin-webos/commit/18452973cc94448dfd08e0fbb5c75dadb1c26ee4) | the pointer never scrolls a page, and no longer takes the highlight just before an arrow key | [#104](https://github.com/stremio-origin/webos/issues/104) |
| [90f2fa2](https://github.com/grubiroza/stremio-origin-webos/commit/90f2fa2b6ef32f692f126773188895b916e51254) | streams sheet: the pointer held on a row opens its details, as the OK key held does | [#104](https://github.com/stremio-origin/webos/issues/104) |
| [4e88341](https://github.com/grubiroza/stremio-origin-webos/commit/4e883413f76f05c32440503615faac394df24051) | an addon's `?query` after /manifest.json stays on every request, as the official core sends it (it was dropped) | [#107](https://github.com/stremio-origin/webos/issues/107) |
| [4daf860](https://github.com/grubiroza/stremio-origin-webos/commit/4daf86081d0ede35941fd6da2f3d0a2aa3184f2f) | a correction to b21f173: an addon's subtitle with an address of 1024 characters or more was still left out of the list | [#30](https://github.com/stremio-origin/webos/issues/30) |
| [bc5b785](https://github.com/grubiroza/stremio-origin-webos/commit/bc5b78531c3e5a0adc79de6788126bf1a80f0246) | webOS 3 / 4: an HDR10 film's own mastering values and colour description are passed on to the TV (they went blank); a switch in Settings > Playback (shown on any TV with HDR; it does something on webOS 3 / 4 only) | another user's [#106](https://github.com/stremio-origin/webos/issues/106), fixed upstream for the next update |
| [446e2d8](https://github.com/grubiroza/stremio-origin-webos/commit/446e2d87cb66d0ac70e0b6f59b488c666973ee00) | Dolby Vision profile 5 in a Matroska file (web copies with no HDR10 base: washed out and green as the TV plays them) goes through the local stream and shows as Dolby Vision; it has a lesson of its own, so a TV that once showed HDR10 for a profile 7 or 8 picture still converts it | [#109](https://github.com/stremio-origin/webos/issues/109) (related: [#2](https://github.com/stremio-origin/webos/issues/2)) |
| [3d8e89a](https://github.com/grubiroza/stremio-origin-webos/commit/3d8e89ac6dd1c765f59a447d55915f543a0ba0f6) | the converted stream reads its file in requests of up to 8 MiB (2 MiB before): a 20 Mbit/s film was made at about its own speed and the TV stopped to buffer | [#110](https://github.com/stremio-origin/webos/issues/110) |
| [d91e053](https://github.com/grubiroza/stremio-origin-webos/commit/d91e053c4b31a2ac47c088a34020af1d7d38728e) | the converted stream decodes each keyframe with its own HEVC parameter sets: a Matroska header's stale PPS no longer wins (pale, pink picture; FFmpeg 7.1.1's `hevc_mp4toannexb`), see "Changes of 2026-11-29" below | [#131](https://github.com/stremio-origin/webos/issues/131) |

### Upstream's answers so far (2026-11-22)

- [#102](https://github.com/stremio-origin/webos/issues/102): fixed for the next update. A file far shorter than the one
  the place was kept in is no longer resumed, saved or marked watched. The automatic search for the same file (0733ea9)
  is not included.
- [#103](https://github.com/stremio-origin/webos/issues/103): the width is fixed for the next update, and the desktop
  app's Local Files addon is no longer asked on the TV. Other addons with no streams keep their tab.
- [#104](https://github.com/stremio-origin/webos/issues/104): not taken, as it changes how the remote feels everywhere.
  Both commits stay here for those who use a Magic Remote the way I do.
- [#30](https://github.com/stremio-origin/webos/issues/30): fixed for the next update. Addon addresses get room for
  4,000 characters everywhere they are used, and a subtitle's own address 2,000.

Upstream 1.2.0 (2026-12-01) and 1.2.1 (2026-12-02) ship their own fixes for #89, #90, #102, #103, #107, #109, #110,
#131 and the Real-Debrid previews of #81 (see its release notes). This branch stays on 1.1.1 for now, with the few
upstream fixes listed under "Changes of 2026-12-02" carried back; a branch on 1.2.x may follow.

## Features and preferences (not reported yet; here as they are)

| Commit | What |
|---|---|
| [a6516f3](https://github.com/grubiroza/stremio-origin-webos/commit/a6516f32a0105201a23e97cbaee9fae38ac52a88) | player: a "Subtitle delay" button in the row of buttons, straight to the delay card |
| [a786233](https://github.com/grubiroza/stremio-origin-webos/commit/a786233cae5647e470f00ae645ca52023825f020) | a subtitle picked by hand is kept: for a film too, always, and the very file |
| [83ff21c](https://github.com/grubiroza/stremio-origin-webos/commit/83ff21c8bc9877695b01fe3225a7cc339ac937ce) | a second subtitle language (Settings > Subtitles), taken when a film has none in the first |
| [3da1c7e](https://github.com/grubiroza/stremio-origin-webos/commit/3da1c7e55a2b6f6f3e0a1cd3f69b21ff28fb6814) | subtitle size in steps of 5 % (70 to 180) |
| [fc963e3](https://github.com/grubiroza/stremio-origin-webos/commit/fc963e331249f3af9a910c7f8ad4add457188b56) | the subtitles go while a player menu is open (they showed through a tall one); the Subtitles menu keeps them in view beside it since a2d99d6 |
| [3857c32](https://github.com/grubiroza/stremio-origin-webos/commit/3857c32323b2ec5e4118ead955e5053db5a8a844) | streams sheet: a film's or an episode's stream in two lines, as the player's Sources lists it; held OK shows everything the addon wrote |
| [ff3bf77](https://github.com/grubiroza/stremio-origin-webos/commit/ff3bf774f44f5cae4a0ac616d39710aed47f6526) | an episode the metadata still calls "TBA" takes its name from TMDB (with the user's key) |
| [e908360](https://github.com/grubiroza/stremio-origin-webos/commit/e908360722746f653c3c90ab6ffc9693661314e3) | the log kept on the TV is 4 MB, not 400 KB |
| [1aad379](https://github.com/grubiroza/stremio-origin-webos/commit/1aad379be4d09d3796ee615834b8bdc23a8d2519) | a preferred subtitle addon (Settings > Subtitles): after the file's own track, its subtitles come before the built-in list's and the other addons' |
| [8ba4ed9](https://github.com/grubiroza/stremio-origin-webos/commit/8ba4ed97c3f7ef83ff3e86948426a898a294f4b7) | a debrid file in its service's cloud, or not there yet, is marked in the stream lists (a bolt, an hourglass) |

The last two, and the `?query` fix above, came from reading
[betterstremio/origin](https://github.com/betterstremio/origin), a fork of Stremio Origin 1.0.0 that went its own way
(a new Home, other platforms). It has had them since its 2.1.8 and 3.0.7. They are written here for this code; the
marks read beside a debrid file are the ones it reads.

## Corrections after a review (2026-11-24)

The changes above were read again by two independent reviewers. Each finding was checked on the code first, and on
the TV where it could be shown; these commits correct the ones that held. Findings that did not hold, or that are
upstream's own design, are not listed. The commit each one corrects is in the last column.

| Commit | What | Corrects |
|---|---|---|
| [bd46130](https://github.com/grubiroza/stremio-origin-webos/commit/bd461307003acd29efa6c3c5f71e4100b2efa8ee) | streams sheet: the press that opened a row's details no longer puts them away when it is let go beside a panel narrower than the row; a row pressed before the highlight reached it opens its own details | 90f2fa2 |
| [09d41b1](https://github.com/grubiroza/stremio-origin-webos/commit/09d41b113c4c0fd93defd9392b9614373f8c50ab) | a remembered link that plays something else: Trakt is told nothing of it (the notice clip played to its end was scrobbled as watched); found so again, the link is forgotten; the file's name stays out of the log | 9a717d2, 0733ea9 |
| [8a599fd](https://github.com/grubiroza/stremio-origin-webos/commit/8a599fd9fef931c1450442a3816299812fe74595) | subtitles: a file kept from the built-in list waits for that list, not only for the addons' (an addon's file was put on first; upstream's own wait for a show, which a786233 uses for films too); the second language waits for one retry of a failing list, not all three | a786233, 83ff21c |
| [fe8f436](https://github.com/grubiroza/stremio-origin-webos/commit/fe8f4364d01ed47043ebd10ace1b52ac268cf167) | player: a click on the name of the left group's last button ("Play from the beginning") takes that button; while the buttons slide, a pill stops at the next icon (from betterstremio/origin 4d11eae) | 8d356b5 |
| [a8da46c](https://github.com/grubiroza/stremio-origin-webos/commit/a8da46c89a2f76085a302358eb626266c2cfbb00) | player: Back from the delay card its own button opened puts it away (it opened Subtitles); a full row of buttons takes no more | a6516f3 |
| [0c93d2d](https://github.com/grubiroza/stremio-origin-webos/commit/0c93d2d2f66d48efd5ef3ba847837a1626bcb5fd) | player menus: a key that moves the focus ends the pointer's hold on the list | 638e5cb |
| [8211006](https://github.com/grubiroza/stremio-origin-webos/commit/8211006037fa63bc01182bc88acb025b4b017a99) | player: the subtitle size card slides with the pointer too (it stayed among the seven sizes shown first) | 3da1c7e, eb3e830 |
| [ecefb51](https://github.com/grubiroza/stremio-origin-webos/commit/ecefb51f73842cc8feb7c9d5035ccc548fb26af9) | Dolby Vision profile 5: one file shown otherwise no longer turns a learned "yes" off for good | 446e2d8 |
| [b3e359d](https://github.com/grubiroza/stremio-origin-webos/commit/b3e359daa54889662309d0e828cc0cb56c13c070) | seek previews: a plain part from where the link led is one range at a time there too; that place is no longer dropped for every reader | feef8c6 |

## Changes of 2026-11-25 (not reported yet)

From a night of watching: an 8K file offered as any other and said to fail on its sound, the failed file kept as the
one to resume, a stream list that called converted sound unplayable, and subtitles in parts (one per disc) whose first
part ended mid-film.

| Commit | What |
|---|---|
| [02c8f54](https://github.com/grubiroza/stremio-origin-webos/commit/02c8f5400ccaa58e7bec441fa4074c8043e71d8f) | an 8K file (named 4320p or 8K) is known as one: above a 4K panel it is left out of the best pick and goes to the end of Sources, and its failure says "This TV can't play 8K video" (the TV refuses its picture, 601, often its sound first, 200: it was said as the sound); a stream that never played is not the remembered one (the one before it is put back); HEVC from the local stream, once seen playing, stays learned when one file's converted stream fails; the file's audio tracks in the log |
| [b5363cb](https://github.com/grubiroza/stremio-origin-webos/commit/b5363cb4537ad7e46c9aab831319b3d3899be0dd) | sound this TV can't decode but the app converts: the stream lists say "TrueHD sound: converted on this TV" (or DTS), not that it can't play, and after a too-heavy warning |
| [3d8400b](https://github.com/grubiroza/stremio-origin-webos/commit/3d8400b42c6ef6dfb7b3f8d2bc654c114a0b7d6f) | a subtitle in parts (titlovi.com lists each disc's file as a subtitle, timed from its own start): one row, the parts laid end to end, each placed by a whole subtitle of the film in the same language (words matched, Cyrillic read as Latin, the frame-rate ratio that fits), else by the lines both parts repeat, else after the last line; only while they fit the film |
| [ffad5ad](https://github.com/grubiroza/stremio-origin-webos/commit/ffad5adce61a9a5ce4a928add00656ccac3dfa63) | Auto-sync: the subtitle checked by itself at the start waits for the picture (a resumed film was checked at 0 s, where nothing was read, and the check gave up) |
| [a2d99d6](https://github.com/grubiroza/stremio-origin-webos/commit/a2d99d67eba0141f04dd9b4a1449be4b1fc4654d) | the Subtitles menu keeps the subtitles in view, beside it and smaller, so a subtitle just picked can be seen against the film |

## Changes of 2026-11-27 (not reported yet)

Dolby Vision for HDR10: on a TV with Dolby Vision, an HDR10 film is shown in the TV's Dolby Vision modes. Tried by
hand first (an HDR10 clip with a static profile 8.1 RPU, through the app's converter: the TV said DolbyVision), then
in the app on an LG C9 (webOS 4.5) with two HDR10 clips (AAC and E-AC3 sound, 3840x2160 and 3840x1608): both
DolbyVision, `dynamicRange: dolbyHdr`. The values are static (no new picture data), so what it brings is the TV's own
Dolby Vision processing; an HDR10+ source's dynamic values are not used (yet).

| Commit | What |
|---|---|
| [4c7fd02](https://github.com/grubiroza/stremio-origin-webos/commit/4c7fd02f99950b7ba7b7d609c0767ede1e864bae) | once the TV says the file plays as HDR10 (HEVC in Matroska, no Dolby Vision of its own, at most 35 Mbit/s), the picture goes the way a web copy's profile 8 goes (converted on the TV, from local HLS), and on its way (`dvts.c`) each frame gets a static profile 8.1 RPU made beforehand by dovi_tool 2.3.4 from the film's MaxCLL and mastering peak (`dvstatic_rpu.h`), and the PMT's HEVC entry the DOVI registration and the Dolby Vision video stream descriptor; the base layer is untouched. Settings > Playback > "Dolby Vision for HDR10" (on); its own lesson (`dvHdrHls`) |

## Changes of 2026-11-28 (not reported yet)

Dolby Vision for SDR: on a TV with Dolby Vision, an SDR film (HEVC 10-bit) is shown in the TV's Dolby Vision modes,
the way some streaming boxes send everything as Dolby Vision. The RPU maps the SDR signal into PQ (white at 203 nits,
or "Brighter" with the highlights spread up to ~500), checked first on the PC (libplacebo's own Dolby Vision decoding
gives the intended nits on real frames) and then on an LG C9 (webOS 4.5): a 4K SDR clip showed as DolbyVision,
`dynamicRange: dolbyHdr`, with the picture as the SDR one. Worth knowing for anyone making such RPUs: on this TV an RPU
whose luma polynomial had a coefficient of 73.7 gave no picture at all, while dovi_tool's 8.4 RPU (up to 61.9) plays.

The same day, H.264 too: the C9 takes Dolby Vision profile 9 (an 8-bit AVC base layer, SDR) from a TS stream. A test
pattern sent as H.264 with the 8-bit RPU and as HEVC 10-bit with the profile 8 one gave the same screenshot within
one code, so the TV reads the 8-bit pivots as meant.

Interlaced H.264 on this TV, for anyone trying the same: a Blu-ray 1080i25 copy (MBAFF, picture timing with
`ct_type` progressive) plays as profile 9; x264's interlaced (MBAFF) and fake-interlaced streams, with the same RPU,
make the pipeline die ("1000 pipeline died abnormally"), with or without audio, and play fine without it.

| Commit | What |
|---|---|
| [dedb6c6](https://github.com/grubiroza/stremio-origin-webos/commit/dedb6c61c97793dcea8150a8b0663bdbf0c758cf) | once the TV says the file plays as SDR (HEVC Main 10 in Matroska, no Dolby Vision of its own, at most 35 Mbit/s), the picture goes the HDR10 way above, with a static RPU that maps SDR (BT.709, gamma 2.4) into PQ: luma in 8 second-order pieces, chroma by third-order MMR fitted in ICtCp, BT.709 matrices and L9 (`dvsdr_rpu.h`); the descriptor marks the base layer SDR (compatibility 2). An RPU now spans as many TS packets as it needs. Settings > Playback > "Dolby Vision for SDR" (Off / On / Brighter; on); its own lesson (`dvSdrHls`); `tests/dvts` runs the filter on the PC |
| [3a6cc05](https://github.com/grubiroza/stremio-origin-webos/commit/3a6cc05d41b99f5fa64b5b82d36a2d5b400afdcb) | the same for an H.264 film (8-bit 4:2:0 by its avcC, progressive), as Dolby Vision **profile 9** (AVC base layer, SDR): the RPU made for an 8-bit base (`DVS_SDR8`), carried in a NAL unit of type 28 with the same two-byte header 7C 01 (as Dolby's dlb_mp4base and GPAC know it), the PMT's H.264 entry marked with profile 9; its own lesson (`dvSdr9Hls`) |
| [28805fb](https://github.com/grubiroza/stremio-origin-webos/commit/28805fb02396f56efef05a755e23d61c698fb4da) | after the first evening with real films: DTS is made Dolby Digital instead of copied (in the converted stream the TV saw no audio track at all); interlaced pictures are tried too (a Blu-ray 1080i25 copy plays with the RPU, x264's interlaced ones make the pipeline die: then the plain file, nothing learned); nothing is decided while the TV plays something else than the file (a debrid notice clip: its length against the Matroska Duration); error 600 behind another app is a pipeline to load again once back, not a failure (a paused film behind YouTube ended in "Playback error"); another audio track keeps the Dolby Vision of HDR10 / SDR |

## Changes of 2026-11-28, evening (not reported yet)

Back in the player, as one viewer asked for it: it puts away what is on screen before it leaves the film.

| Commit | What |
|---|---|
| [c08cbbb](https://github.com/grubiroza/stremio-origin-webos/commit/c08cbbb7f23a38ebb6c113804b77a2b81bcd7369) | paused, the first Back puts the controls away (the paused picture alone, without the shade and "Paused"), the next one leaves (upstream it left at once); a menu's Back closes it at once, from its tabs too, and the controls with it (they stayed up for 5 s, and while paused until another key); any key or the pointer brings them back |

## Changes of 2026-11-29 (reported: [#131](https://github.com/stremio-origin/webos/issues/131))

A converter fix that is not about Dolby Vision, though Dolby Vision is how it showed: a web copy whose Matroska header
holds a PPS other than the ones its keyframes carry (a hybrid release; its keyframes bring a different PPS chunk by
chunk) came through the converted stream pale and pink, and right when played straight from the file. The converter's
FFmpeg 7.1.1 puts the header's parameter sets after each keyframe's own, so they win; FFmpeg 8.0 no longer does. Any
file that goes through the converter (Dolby Vision, DTS / TrueHD sound) is concerned.

| Commit | What |
|---|---|
| [d91e053](https://github.com/grubiroza/stremio-origin-webos/commit/d91e053c4b31a2ac47c088a34020af1d7d38728e) | the bytes the converter reads are mended on their way: a header (hvcC) parameter set of a kind the first keyframe carries itself, but not that very one, becomes a filler SEI of the same length, so each keyframe decodes with its own sets; a header that agrees, or a stream without sets of its own, is left as it was. Checked on the PC (7.1.1's insertion emulated: every frame bit for bit as the stream with its own sets) and on the C9 (screenshots before / after); `tests/hvccfix` |

## Changes of 2026-11-30 (not reported yet)

A next episode that started on its own came without its Dolby Vision, and right when started again by hand: its start
had read the place its debrid link led to when the episode's previews were made ahead, minutes before, and that place
held something else than the file.

| Commit | What |
|---|---|
| [53cd4e5](https://github.com/grubiroza/stremio-origin-webos/commit/53cd4e5317c988fef289ded3ab2f4ef06a47377e) | a session whose first read went straight to a place learnt before, and found no Matroska there, forgets that place (for every reader) and reads the head once more through the link, before the film is handed to the TV as it is. Tried on the C9 through the cast receiver with a local link that led first to a small MP4, then to a Dolby Vision clip: before, HDR10 straight from the TV; after, converted, Dolby Vision |

## Changes of 2026-12-02: carried back from upstream 1.2.0 / 1.2.1

Upstream's own fixes that apply to 1.1.1 as it is, taken into this branch; credit to upstream
([stremio-origin/webos](https://github.com/stremio-origin/webos), tags `v1.2.0`, `v1.2.1`).

| Commit | What |
|---|---|
| [1e52d02](https://github.com/grubiroza/stremio-origin-webos/commit/1e52d021edb9369b19bd54c36b3be1a9384cee9d) | two crashes in 1.1.1's own code: a wrapped line that starts on a blank line read past its text (`wrap_lines`, 1.2.1), and a library field set from its own old value read freed memory (`set_str`, 1.2.0) |
| [4ce3d2e](https://github.com/grubiroza/stremio-origin-webos/commit/4ce3d2e5f009eb62596efb5dc1798231071fb608) | stream addons asked as the official apps ask them: six at once (three before), 60 s for streams, 15 s to connect for a slow request, up to 10 redirects, JSON after a byte-order mark (1.2.0) |
| [a814f7b](https://github.com/grubiroza/stremio-origin-webos/commit/a814f7bb3fedb44732c102c4115b7f687f60bfca) | upstream's two additions to this fork's `wrong_file()` (#102): a file of 10 minutes or more is the wrong one only when it ends before the kept place, and 10 minutes played make it the film after all (1.2.0) |

Tried on the C9: two Dolby Vision profile 8 films through the converter (one of them with a stale PPS in its Matroska
header, #131, still made filler by d91e053), shown as Dolby Vision; their places kept as usual; the player's Sources
filled from three addons. On this TV the build runs with `libsbdts.so` from the official 1.2.1 package, whose interface is the
same as 1.1.1's (`sbd_get` 2, `sbd_prev_get` 1): its seek previews of an HDR or Dolby Vision film are tone-mapped,
where 1.1.1's showed them flat and grey, and its FFmpeg carries the #131 change at the root.

## Changes of 2026-12-02, evening (not reported yet)

A film shown in Dolby Vision through the converter lost it for good when something of the TV's took the decoder, and
a paused film could be left only with the remote laid still.

| Commit | What |
|---|---|
| [488a36e](https://github.com/grubiroza/stremio-origin-webos/commit/488a36e21f4b7de6da1b7e872d8f4562ca90abb3) | in the player Back puts the pointer away, as an arrow does: a Magic Remote only held in the hand no longer brings the controls back before the next Back (Back first puts them away, c08cbbb). Tried with the pointer hook: eight small moves after Back leave the picture alone, the next Back leaves; a real move brings the controls back |
| [18ce5aa](https://github.com/grubiroza/stremio-origin-webos/commit/18ce5aa143e6fc37ec03a18a7b611cd389af39d4) | "VDEC resource is released by policy action" (600) is a pipeline that died wherever it comes from (it was so only behind another app): loaded again once the app has the focus, never played on as the plain file; a film loaded again stands at its place at once (paused, it stood at 0, and Back kept 0). Tried with HDMI 4 in front of a paused Dolby Vision episode: loaded again at its place, still Dolby Vision; the overlay case itself was not reproduced |

## Changes of 2026-12-03 (not reported yet)

An episode whose audio track starts 10 s after its picture never showed in Dolby Vision (the TV refused the converted
stream: "Audio Codec Not Supported"); OK, Back and the wheel in the player now behave as Netflix's app has them, less
its habit of waking the controls with the hand's first move.

| Commit | What |
|---|---|
| [258a3ee](https://github.com/grubiroza/stremio-origin-webos/commit/258a3ee63ebdc99c70ed366708d765829306500f) | OK (the wheel pressed), a click on the picture or on play / pause: playing, it pauses with the controls up, the focus on play / pause; paused, it plays on and the controls go at once (after Back too). Back, and OK playing on, keep the pointer from bringing the controls back for 2 s, a real move after that does. The wheel wakes the controls in every state and no longer moves along them or puts them away. Tried on the C9 step by step with screenshots (keys, the wheel, moves and clicks through the pointer hook) |
| [9869940](https://github.com/grubiroza/stremio-origin-webos/commit/98699404d720a8e889a4bb1b02ab233685277a2f) | the converted stream gets frames of digital silence (AC-3 / E-AC-3, the track's layout) where a segment's own sound starts more than half a second after its picture, or not at all: the TV takes such a stream only with audio from its first segment. Everything else passes byte for byte. Tried on the PC (`tests/afill`) and on the C9 with a 42 s cut of the file: before, error 200 and SDR; after, Dolby Vision and the sound from 10 s |
| [9f4ef91](https://github.com/grubiroza/stremio-origin-webos/commit/9f4ef916c562b80f8ab0eabb02acd5f34ca896d7) | a link that gives the file reader no Matroska while the stream's name says .mkv (a notice clip first) is asked again 2 s and 4 s later, so the film's Dolby Vision, embedded subtitles and seek previews still come. Not tried on the TV (the clip came once in three days of logs) |

## Changes of 2026-12-05 (not reported yet)

A resumed film starts faster: the TV is asked to begin at the place instead of at 0 with a seek once the picture is
up, a converted stream is loaded the moment the converter is open, and the stream's link gets one hit fewer. The idea
for the first and the last two came from the betterstremio fork (#57, #62, by nesgarbo), which left the converted
stream out.

| Commit | What |
|---|---|
| [9db205c](https://github.com/grubiroza/stremio-origin-webos/commit/9db205c2fcdd6c89cfa8d5ce82647405942730cf) | the resume place goes with the stream's first load (LG's media option `transmission.playTime.start`), the converted stream's too (its HLS, or `?t=` for the one that can't seek); the TV's first report of its time says whether it began there, and one that began far before it gets the jump as before. Tried on the C9: the TV takes the place from a debrid MKV and from the local HLS alike; the converted stream of an SDR episode shown as Dolby Vision from its load to its picture 11.2 s before, 6.4-7.7 s now; a 2-minute clip in place of the link and a dead link handled as before |
| [5d580ad](https://github.com/grubiroza/stremio-origin-webos/commit/5d580ad06515f7da5076a7199a0e8b83ada4ab3e) | the converter's answer is read every frame while it opens, and the conversions that start from the file's head or the TV's word on the picture are decided every frame in a stream's first minute (once a second before: up to a second each). Tried on the C9: the converted stream loaded the moment the converter opened (0.84 s later before) |
| [5ed8820](https://github.com/grubiroza/stremio-origin-webos/commit/5ed8820141814b3392a17b8be6a3f65fa1c5f386) | the stream's size and its server's answer come from the file reader's first read of the link, not from a request of the player's own as a film starts (a link that unlocks the debrid file on each hit took two); only a stream that fails before the reader has an answer asks the link, then. Tried on the C9: the same sizes as before; a dead link's reason said at once |

## Changes of 2026-12-08 (not reported yet)

Auto-sync keeps a subtitle in sync over the whole film, not only where it was pressed: the speed (24 / 23.976) comes
from checks far apart instead of being guessed from the minutes one check reads, the app checks again by itself every
15 minutes of film, a whole other subtitle made for the file shows where this one jumps, a subtitle picked by hand is
checked too, and the one made for the file is marked Best. The idea for the last two came from the official app's
Auto Sync (Tech Update #92, 2026-12-07), whose own workings are not published.

| Commit | What |
|---|---|
| [d71068e](https://github.com/grubiroza/stremio-origin-webos/commit/d71068e223df3e9b8e7ad731f50ff675b7f002bd) | the answer is a map (one speed, stretches with their own shift); near the playhead a ratio is tried only where it moves the lines 0.6 s or more over the stretch matched (24 / 23.976 never, the big ratios always); each check is a point, the map is the one the points ask for, and a check is made again by itself 15 minutes of film from every point (playing on or after a seek); against a whole subtitle made for the file the film is matched every 150 s and the jumps found with the line they start at; the quiet check also for a subtitle picked by hand and for files with tracks of their own in other languages; Best marks in the lists. `tests/subsync` (made-up films with known answers, and a mode for two real subtitles). Tried on the C9 |

## Changes of 2026-12-18 (not reported yet)

An SDR film in HEVC Main (8-bit), as most 4K web copies in SDR are, is shown as Dolby Vision too; until now only HEVC
Main 10 and H.264 were. The library sync reads the nanosecond times other apps write (from jespinolao's upstream PR
#154), and a converted film is read through three connections where one brings little (upstream 1.2's lanes with
kbarni05's #147 threshold). A Home row from a catalog with no skip shows its whole answer, not 16 titles.

| Commit | What |
|---|---|
| [b14d4a3](https://github.com/grubiroza/stremio-origin-webos/commit/b14d4a3a6dadbdec84a88c1c40eaeb5abeef97ae) | profile 8 with the static RPU made for an 8-bit base (profile 9's, in a NAL unit of type 62), a lesson of its own (`dvSdrH8Hls`); the hvcC's chroma format is not trusted, its profile and bit depths are. Tried on the C9: a test pattern as HEVC Main from local HLS showed as DolbyVision and looked the same as the HEVC Main 10 and H.264 ones within one code; a 4K HEVC Main web copy through the app showed as DolbyVision 4 s after the start |
| [f37d528](https://github.com/grubiroza/stremio-origin-webos/commit/f37d528128c5afa7d43540e2c7e5682be114a65f) | an ISO `_mtime`'s fraction read as milliseconds whatever its digits (#154, by jespinolao): nanosecond times added up to 11.6 days, so such titles were sent again on every sync, a change from another device inside that margin was written over, and Continue Watching ordered them by it. Tried on the C9: 62 titles sent on every sync before, 2 (the ones changed) after |
| [c9e6125](https://github.com/grubiroza/stremio-origin-webos/commit/c9e6125cd6af8db427e42ce3d4cb3443122764b6) | the converter's reading through three connections where one brings less than 6 MB/s (upstream 1.2's lanes, #147's threshold), requests up to 16 MiB, a 1 MiB first look after a seek, a 32 MiB ring with memory to spare, a 256 KiB curl buffer. Tried on the C9, the same 31 Mbit/s remux shown as Dolby Vision 9: made 1.24 times as fast as it played before (reading 37 Mbit/s), 1.61 times now (53 Mbit/s) |
| [d3d3833](https://github.com/grubiroza/stremio-origin-webos/commit/d3d383311ec24f2d877d6782af7452f07d52a554) | a Home row from a catalog with no skip in its manifest keeps its whole answer (up to 200) under a kept copy of its own, instead of its first 16 and no way on (Streaming Catalogs: about 100 a service, every row ended at the 16th card). Tried on the C9: the Netflix movies row to its 97th card |

## Corrections after a second review (2026-12-19)

The changes since the first review (0040 on) were read again by two independent reviewers; as the first time, each
finding was checked on the code, and on the TV where it could be shown. The commit each row corrects is in the last
column. A third fault, not in either review, showed in the trial on the TV the same day (second row).

| Commit | What | Corrects |
|---|---|---|
| [c3417c2](https://github.com/grubiroza/stremio-origin-webos/commit/c3417c20edd06ff777586bfcc6c5d2f40763bfe5) | a trailer still in the decoder (from the page under the player, before the film's own load: a source resolving, the first load held for the file's head, a conversion opening) is never taken for the film: not a remembered link's wrong file, not its place, not told to Trakt; a failed Dolby Vision conversion of a film whose sound plays here as it is goes on with the plain file again (a DTS track had gone on to a conversion of the sound alone, contrary to what 28805fb said); the same file asked for again is waited for 62 s (addons get 60); a Home row kept whole is asked with 45 s on the slow workers as the other Home rows, its empty answer an empty row; the parameter sets' reading has a bound for every loop, reads a NAL length without overflowing a 32-bit long, frees a second Tracks' copy, takes a BlockGroup with a ReferenceBlock for no keyframe, and makes a header set filler only where the keyframe carries one of the same kind and ID; a conversion's last unref waits for its lanes' connections on a thread of its own, not on the drawing thread; `ref_region` has `by_timing`'s bound; the Dolby Vision level takes the width into account (2048x858 is level 4); at most a minute of silence at once. Tried on the C9: an interlaced x264 file with DTS 5.1 whose converted picture the pipeline refuses went on as the plain file with its DTS in a second (before: the sound alone converted) | 09d41b1, 28805fb, 4ce3d2e, d3d3833, d91e053, c9e6125, d71068e, 4c7fd02, 9869940 |
| [0f28646](https://github.com/grubiroza/stremio-origin-webos/commit/0f286461a1d002cad4ef2b16127996e81fa4638a) | a remembered link's wrong file is known with the kept place still at the start too: an episode begun for 3 s, its debrid link bound to the line's address of the night before, played the two-minute notice clip as the episode, and Back moved the series on to the next one. Tried on the C9 with that episode: the clip seen as not the film, the same file asked for again, the episode played in Dolby Vision from its place | 9a717d2, 09d41b1 |

Claims above made exact: 9869940's "everything else passes byte for byte" holds until the first silence; after it the
audio packets' continuity counters run on from the silence's. dedb6c6's "HEVC Main 10" is any 10-bit luma (a 4:2:2 or
4:4:4 file would be tried; the TV decodes none of them), and its RPU "in as many TS packets as it needs" is three at
most, as many as the RPUs made here ever take. Left as they are, on purpose: upstream 1.2's `|| P.startAt < 0` in
`wrong_file` (a notice clip played from the beginning would run to its end and mark the film watched), and a stream
let go with Back before its picture stays the remembered one (Back is no failure; the one before it was often the
dead link).

## Changes of 2026-12-19, evening: a converted film starts sooner (not reported yet)

A film resumed through the converter waited for segment 0's run before the place's segment began; an HDR10 or SDR film
went the Dolby Vision way only after the TV had played the plain file and said what it was; the converter's opening
read the file's end only after its head. Measured on the TV, from OK to the Dolby Vision picture: an HDR10 web copy
resumed at 7-9 min: 12.5 s before (2026-12-18, the plain picture first), 10.2 s with the first change, 6.1 s with the second, 5.8 s
with the third (its opening 1.6 s → 0.6 s).

| Commit | What |
|---|---|
| [7ff40b2](https://github.com/grubiroza/stremio-origin-webos/commit/7ff40b278def9c6dd1df652c8a6576f0afdddb10) | a conversion's runs take turns by ticket in the order asked; a request for any other segment than the next of the last one asked stops the run in progress, its read in progress too (libcurl's transfer callback: `net_range_stop_on`), and leaves those waiting before it unmade. Segment 0 stopped 52 ms after the place's was asked (1.4 s before) |
| [2a8f742](https://github.com/grubiroza/stremio-origin-webos/commit/2a8f742eb4e45bf1b80a5fef1e79bf2884e51211) | HDR10 and SDR shown as Dolby Vision decided from the file's head before the TV is given it: `vhead.c` reads the hvcC / avcC (the SPS's VUI transfer and primaries, interlacing, timing; HDR10 SEI), `mkvsubs.c` the Video element (size, FlagInterlaced, DefaultDuration, Colour); an hvcC with no arrays has its first keyframe read for its SPS; HDR10 values the header lacks are the first keyframe's own, read by the converter. HLG, BT.2020 primaries without PQ, an unread head or no frame rate: the TV's word as before. Every SPS of 260 HEVC and 706 H.264 files' headers read on the PC, the same as an independent parser read it (`tests/vhead`) |
| [e1d71f8](https://github.com/grubiroza/stremio-origin-webos/commit/e1d71f83d8a04b3ac730b2dfdb280d9b97e82180) | the converter reads the file's last 256 KiB (the Cues, a second SeekHead) on a connection of its own while it reads the head, the size from the app's own reader of the file; the opening 1.6 s → 0.5-0.6 s (Real-Debrid and TorBox files) |

## Local aids (not meant for upstream)

| Commit | What |
|---|---|
| [2548fb5](https://github.com/grubiroza/stremio-origin-webos/commit/2548fb554f956f3b368020e479fe5c6d315568a1) | with a file `update.pin` in the app's data folder, Install in Settings > About installs nothing (a patched build would lose its changes); without the file nothing changes |
| [ef556e5](https://github.com/grubiroza/stremio-origin-webos/commit/ef556e50ea0c376a1a136e082bcc70328f039c45) | pointer commands read from a file `dev.cmd` in the data folder, to try pointer changes without a hand on the remote; without the file nothing happens (the app only looks for it, four times a second) |

## How it was tried

On the one TV above, every change before it was kept:

- **screen:** pictures taken with `com.webos.service.tv.capture`;
- **keys:** written to the remote's input device;
- **pointer:** through the testing hook, since the Magic Remote cannot be driven from outside the TV's input stack;
- **log:** the app's own.

Each commit message says what was seen. The upstream reports say what was not tried. Other webOS versions and other
TVs were not tried at all.

## Building

As upstream builds it: `tools/build.sh webos`, with Zig 0.17.0 and the sysroot of the webOS SDK
([openlgtv/buildroot-nc4](https://github.com/openlgtv/buildroot-nc4), release `2026.08-webos`) given in `ZIG` and
`SDK`. A clean build of 1.1.1 made this way matches the official binary: the same libraries and the same 280
imported functions.

A build made without upstream's private keys file has no TMDB or Trakt key built in. Add your own in
Settings > Keys. The torrent and DTS libraries are taken from the official package of the same version (since
2026-12-02 the DTS one, `libsbdts.so`, from 1.2.1: the same interface).

## How it was made

The changes were written with an AI coding assistant (Claude Code) working on my PC and my TV, at my request. Each
one was run on the TV before it was kept; what was seen is in its commit message. If one of them is wrong for your
TV, the upstream report it belongs to is the place to say so.

Licence: GPL-3.0, as upstream.
