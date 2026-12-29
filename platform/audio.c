/* The sound output: each vsync the SPU mixes that vsync's worth of samples
   (spu.c) into an SDL audio stream. The queue is kept about three vsyncs
   long by mixing a little more or less, so it never runs dry or lags. When
   the game stops for longer than that (a load), the audio thread mixes on
   from the same voices (fill), fading out, instead of the sound being cut. */
#include <SDL3/SDL.h>
#include "platform.h"

static SDL_AudioStream *s_stream;
static FILE *s_dump; /* DW3_WAV=<file>: the mix as raw s16 stereo 44.1 kHz, to check by ear or by script */
static int s_failed;
static int s_muted; /* the window is inactive (inactive_window = 1) */
static SDL_Mutex *s_lock; /* NULL until there is a stream: SDL takes it as nothing to lock */
static SDL_AtomicInt s_silent, s_filled; /* what was queued last is silence; the frames filled since */
#define FILL_MAX (AUDIO_RATE / 4) /* the notes held go on this long, the second half fading: a longer stop is a pause */

void audio_mute(int on) {
    s_muted = on;
    SDL_SetAtomicInt(&s_silent, on);
}

void audio_lock(void) {
    SDL_LockMutex(s_lock);
}

void audio_unlock(void) {
    SDL_UnlockMutex(s_lock);
}

/* The device wants NEED bytes more than are queued. On the audio thread, with the stream locked: the game's thread
   never touches the stream while it holds audio_lock */
static void SDLCALL fill(void *user, SDL_AudioStream *stream, int need, int total) {
    static int16_t buf[1024 * 2];
    int frames = (need + 3) / 4, i;

    while (frames > 0 && !SDL_GetAtomicInt(&s_silent)) {
        int at = SDL_GetAtomicInt(&s_filled), n = SDL_min(SDL_min(frames, 1024), FILL_MAX - at);

        if (n <= 0) {
            return;
        }
        spu_render(buf, n);
        for (i = 0; i < n * 2; i++) {
            buf[i] = (int16_t)(buf[i] * SDL_min(1.0f, (FILL_MAX - at - i / 2) * 2.0f / FILL_MAX));
        }
        SDL_PutAudioStreamData(stream, buf, n * 4);
        SDL_AddAtomicInt(&s_filled, n);
        frames -= n;
    }
}

static void mix_vblank(int rate) {
    static int16_t buf[AUDIO_RATE / 25 * 2];
    static int frac;
    int base, frames, queued, target;

    if (g_render_sounds) {
        return; /* the sounds are mixed by the render, not played */
    }

    if (s_dump == NULL && SDL_getenv("DW3_WAV") != NULL) {
        s_dump = fopen(SDL_getenv("DW3_WAV"), "wb");
    }
#ifdef DW3_TESTFIGHT /* build.py --testfight: DW3_TEST_MUTE, no sound device at all (tools/testshots.py, testmeasure.py); the mix goes on */
    if (s_stream == NULL && !s_failed && SDL_getenv("DW3_TEST_MUTE") != NULL) {
        LOG("sound: muted, no device opened");
        s_failed = 1;
    }
#endif
    if (s_stream == NULL && !s_failed) {
        SDL_AudioSpec spec = {SDL_AUDIO_S16, 2, AUDIO_RATE};

        if (!SDL_InitSubSystem(SDL_INIT_AUDIO) ||
            (s_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL)) == NULL) {
            LOG("no sound: %s", SDL_GetError());
            s_failed = 1;
        } else {
            s_lock = SDL_CreateMutex();
            if (s_lock != NULL) { /* without one, as before: a long stop is silent */
                SDL_SetAudioStreamGetCallback(s_stream, fill, NULL);
            }
            SDL_ResumeAudioStreamDevice(s_stream);
        }
    }
    frac += AUDIO_RATE;
    base = frac / rate;
    frac %= rate;
    frames = base;
    if (s_stream != NULL) {
        queued = SDL_GetAudioStreamQueued(s_stream) / 4;
        target = base * 3;
        if (queued > target * 4) {
            SDL_ClearAudioStream(s_stream); /* after a long stall: catch up */
            queued = 0;
        }
        frames += (target - queued) / 8;
        frames = frames < base / 2 ? base / 2 : frames > base * 2 ? base * 2 : frames;
    }
    if (s_stream != NULL) {
        SDL_LockAudioStream(s_stream); /* fill must not put in what comes after this before this is in: the two would play the wrong way round */
    }
    spu_render(buf, frames);
    snd_heard();
    native_sfx_mix(buf, frames);
    if (g_log & LOG_SND) {
        static int count;
        int n, env, active = 0, rel = 0;

        for (n = 0; n < SPU_VOICES; n++) {
            int st = spu_voice_state(n, &env);

            active += st == 2;
            rel += st == 1;
        }
        if (++count % 25 == 0) {
            LOG("voices: %d playing, %d releasing", active, rel);
        }
    }
    SDL_SetAtomicInt(&s_silent, s_muted || native_skip_blank() == 255); /* a skip under way is silent (mods.c) */
    if ((g_log & LOG_SND) && SDL_GetAtomicInt(&s_filled) > 0) {
        LOG("sound: the game was late, %d frames mixed without it", SDL_GetAtomicInt(&s_filled));
    }
    SDL_SetAtomicInt(&s_filled, 0);
    if (SDL_GetAtomicInt(&s_silent)) {
        SDL_memset(buf, 0, frames * 4);
    }
    if (s_stream != NULL) {
        SDL_PutAudioStreamData(s_stream, buf, frames * 4);
        SDL_UnlockAudioStream(s_stream);
    }
    if (s_dump != NULL) {
        fwrite(buf, 4, frames, s_dump);
        fflush(s_dump);
    }
}

void audio_vblank(int rate) {
    perf_in("audio");
    mix_vblank(rate);
    perf_out("audio");
}
