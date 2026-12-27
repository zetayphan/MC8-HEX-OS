#ifndef MC8_AUDIO_HW14_H
#define MC8_AUDIO_HW14_H
#include <stdint.h>
/* Called on serialized desktop thread at ~100 Hz. 48000 Hz signed 16 bit PCM.
   All counts in frames, playback stereo interleaved, recording mono.
   All calls nonblocking except bounded initialization. No capture until explicitly requested. */
int ah14_open(int choice); /* 0 automatic, 1 HDA, 2 AC97. 1 on success, 0 unavailable */
void ah14_close(void);
const char *ah14_name(void); /* static ASCII diagnostic / device name */
void ah14_pump(void);
int ah14_write(const int16_t *stereo,unsigned frames); /* <=480 frames; returns accepted frames, 0 busy or -1 error */
int ah14_capture(int on); /* return 1 success, 0 unavailable. on=0 must stop capture */
int ah14_read(int16_t *mono,unsigned maxframes); /* <=480 frames. return 0 empty, -1 error */
const char *ah14_input(void); /* status / failure text */
#endif
