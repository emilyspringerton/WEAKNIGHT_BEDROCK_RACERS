/* sp_audio.h -- the speaker. The engine owns the device; what comes out is the game's SpView.mix, called on the audio thread.
 * Change anything mix reads only between lock and unlock. No device: everything here quietly does nothing. */
#ifndef SP_AUDIO_H
#define SP_AUDIO_H
#include "sp_game.h"

#define SP_AUDIO_RATE 22050              /* stereo float */

int sp_audio_open(const SpView *v, void *view);
void sp_audio_close(void);
void sp_audio_lock(void);
void sp_audio_unlock(void);
#endif
