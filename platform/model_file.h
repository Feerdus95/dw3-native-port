/* The model files' format, shared by the port's makers of models (bladegaru.c, dnaforms.c) */
#ifndef MODEL_FILE_H
#define MODEL_FILE_H
#include <stdint.h>

#define MODEL_END 30000 /* the t of the tracks' last keys */

typedef struct {
    uint8_t *p;
    uint32_t n;
} Blob;

typedef struct {
    int v[4]; /* x, y, z, t */
} Key;

typedef struct {
    Key *k;
    int n, cap;
} Keys;

/* a file of entries: u32 offsets (0: a null one), then the entries */
int model_split(const uint8_t *b, long size, Blob **out);
uint8_t *model_join(const Blob *subs, int n, long *size);
/* keyframe tracks: 4 sections (translation, rotation, scale, extra) */
int model_parse_track(Blob b, Keys out[4]);
Blob model_build_track(Keys secs[4]);
void model_push(Keys *s, int x, int y, int z, int t);
void model_sample(const Keys *s, int t, int out[3]);
void model_free_keys(Keys k[4]);
/* marks in KEEP the ticks between LO and HI that a straight line can't give */
void model_keep_keys(const int *value, uint8_t *keep, int lo, int hi);
/* a skeleton's node: {parent + 1, geometry entry, track entry} */
int model_skeleton(Blob b, uint32_t node, int what);
/* round(a + d * f) as the Python that made the PSX mod */
int model_round(int a, int d, double f);
/* the fighters' file */
#define MODEL_RECORD 196    /* a partner's FighterInfo, in bytes */
long model_find_key(const uint8_t *f, long size, int model, uint32_t *end);
uint8_t *model_insert_record(const uint8_t *f, long size, long *out_size, int model, const uint8_t *rec, int kind);

/* the bytes of a partner's record with the cameras the DNA forms have at 0 (6, 7, 10, 11) */
#define MODEL_CAM_FILLS 6
extern const int MODEL_CAM_FILL[MODEL_CAM_FILLS][2];

#endif
