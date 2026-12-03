#ifndef TAMA_AUDIO_H
#define TAMA_AUDIO_H
#include "base.h"
#include "sfx_gen.h"

void audio_init(void);
void audio_frame(int screen_on);
void sfx(int id);
void sfx_note(int freq_hz, int dur_ms);

int audio_mix(s16 *out, int frames);
int audio_busy(void);
int audio_wanted(void);
void audio_stop(void);
void audio_clear(void);
#if TAMA_DBG
int sfx_find(const char *name);
#endif

#endif
