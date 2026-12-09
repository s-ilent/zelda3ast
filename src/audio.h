#ifndef ZELDA3_AUDIO_H_
#define ZELDA3_AUDIO_H_

#include "types.h"

// Things for msu
bool ZeldaIsPlayingMusicTrack(uint8 track);
bool ZeldaIsPlayingMusicTrackWithBug(uint8 track);
void ZeldaPlayMsuAudioTrack(uint8 track);
bool ZeldaIsMusicPlaying();

void ZeldaEnableMsu(uint8 enable);

void ZeldaRenderAudio(int16 *audio_buffer, int samples, int channels);
void ZeldaDiscardUnusedAudioFrames();
void ZeldaRestoreMusicAfterLoad_Locked(bool is_reset);
void ZeldaSaveMusicStateToRam_Locked();
void ZeldaPushApuState();
// Caller holds the audio lock.
bool ZeldaApuHasPendingFrames(void);

// Original AST only: cache validated ROM-backed startup, outdoor and dungeon transfers.
bool ZeldaConfigureAstOverworldSpc(const uint8 *rom, size_t size);
// Original startup upload at $80:894D. Independent boot owner only.
void ZeldaAstInitializeSpc(void);
// Original $82:852B through RTS; call after outdoor properties, before map loading.
void ZeldaAstFinishOverworldSpc(void);
// Original $82:9BFC, call at the original dungeon song-bank boundary.
void ZeldaAstLoadDungeonSpcIfNeeded(void);

#endif  // ZELDA3_AUDIO_H_
