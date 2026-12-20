/* Fast forward and the sounds (platform/snd.c): one the game plays in every vsync starts once for each mix heard, so it is no louder
   than at normal speed; at normal speed, and for different sounds, nothing is held back. Run by run_tests.py */
#include "../platform/snd.c"
#include <assert.h>
#include <stdio.h>

int g_ff_speed = 1, g_log, NTSC_MODE = 1;
static int s_on[SPU_VOICES], s_keyed;

void native_log(const char *fmt, ...) {}
const char *data_dir(void) { return "."; }
void audio_lock(void) {}
void audio_unlock(void) {}
void spu_write(uint32_t addr, const void *src, uint32_t n) {}
void spu_key_on(int v, uint32_t addr, uint16_t a, uint16_t b) { s_on[v] = 2, s_keyed++; }
void spu_key_off(int v) { s_on[v] = 0; }
void spu_voice_stop(int v) { s_on[v] = 0; }
int spu_voice_state(int v, int *env) { return *env = 0, s_on[v]; }
void spu_set_volume(int v, int16_t l, int16_t r) {}
void spu_set_pitch(int v, uint16_t p) {}
void spu_set_voice_reverb(int v, int on) {}
void spu_set_main_volume(int16_t l, int16_t r) {}
void spu_set_cd_volume(int16_t l, int16_t r) {}
void spu_set_reverb(const uint16_t *regs, uint32_t start) {}
void spu_set_reverb_depth(int16_t l, int16_t r) {}
void spu_set_reverb_on(int on) {}

/* PER vsyncs between two mixes, the same sound in each: the voices started over 4 mixes */
static int count(int per, int notes) {
    int i, k, n;

    s_keyed = 0;
    for (i = 0; i < 4; i++) {
        for (k = 0; k < per; k++) {
            for (n = 0; n < notes; n++) {
                assert(SsUtKeyOn(0, 0, 0, (short)(60 + n), 0, 127, 127) >= 0);
            }
        }
        snd_heard();
        SsUtAllKeyOff(0);
    }
    return s_keyed;
}

int main(void) {
    static ProgAtr progs[128];
    static VagAtr tones[16];

    progs[0].tones = 1;
    s_vab[0].open = 1, s_vab[0].progs = progs, s_vab[0].tones = tones;
    assert(count(1, 1) == 4);
    assert(count(2, 1) == 8); /* normal speed: the game's own, twice in one mix */
    g_ff_speed = 3;
    assert(count(3, 1) == 4);
    g_ff_speed = 5;
    assert(count(5, 1) == 4);
    assert(count(5, 2) == 8); /* two sounds are two */
    return 0;
}
