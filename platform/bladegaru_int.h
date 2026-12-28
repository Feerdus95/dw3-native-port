/* What the pieces of BladeGarurumon's maker share (bladegaru*.c) */
#ifndef BLADEGARU_INT_H
#define BLADEGARU_INT_H
#include <stdint.h>
#include "../include/native.h"
#include "model_file.h"

#define NEW_FID NATIVE_BLADEGARURUMON_FILE /* the Japanese MSAMTMAP, which the European game never reads */
#define NEW_MODEL 471
#define BG_SKEL 73
#define IDLE_END 110 /* BladeGarurumon's idle, kept: motion 0, t 10-109 */
#define REF_T 10     /* both models' pose of reference: their idle's start */
#define ATK_SHIFT 2000
#define TURN (6.283185307179586 / 4096)
#define NODES NATIVE_BLADEGARURUMON_NODES

typedef struct {
    int joint[3], paw[2]; /* skeleton nodes: hip, knee, ankle, and the ankle's claws */
} Leg;

extern const Leg BLADEGARU_LEGS[4];

typedef struct {
    int parent; /* skeleton node, -1 for the control block */
    Blob verts; /* the mesh's first entry: s16 count, then from byte 6 the vertices, 3 s16 each */
} Node;

typedef int Pose[3][3]; /* a node's position, rotation and scale */

/* what a leg is solved against: the nodes, their pose at rest, and the pose to solve */
typedef struct {
    Node nodes[NODES];
    Pose rest[NODES], now[NODES];
    int count;
    double floor_y, thigh_y[4];
} Body;

typedef struct {
    double m[3][3], p[3];
} World;

/* The matrices already worked out for one pose and D */
typedef struct {
    World w[NODES];
    char has[NODES];
} Memo;

/* bladegaru_pose.c */
World bladegaru_world(const Body *body, const Pose *pose, int node, const Leg *leg, const int *d, Memo *memo);
double bladegaru_low_of(const Body *body, const Pose *pose, const int *set, int n_set, const Leg *leg, const int *d, Memo *memo);
double bladegaru_lowest(const Body *body, const Pose *pose, const Leg *leg, int first, const int *d, Memo *memo);
double bladegaru_under(const Body *body, const Pose *pose, const Leg *leg, const int *d, double floor_y, double thigh_y, Memo *memo);
int bladegaru_read_body(Body *body, Keys (*keys)[4], const Blob *subs, int nb, Blob skel);
int bladegaru_pose_depth(const uint8_t *model, long size, const Pose *pose, int count);
/* bladegaru_legs.c */
void bladegaru_plant_legs(Blob *out, int nb, Blob skel);
/* bladegaru_model.c */
uint8_t *bladegaru_build_model(const uint8_t *bgf, long bgsize, const uint8_t *mgf, long mgsize, long *size);
/* bladegaru_fighters.c */
uint8_t *bladegaru_build_fighters(const uint8_t *f, long size, long *out_size, int *bg_fid, int *mg_fid);
uint8_t *bladegaru_add_mod(const uint8_t *f, long size, long *out_size, const NativeMod *mod);

/* bladegaru_texts.c */
extern const uint8_t BLADEGARU_LASER_NAME[];
extern const uint8_t *const BLADEGARU_LASER_HELP[5];

typedef struct {
    uint32_t index;
    const uint8_t *text;
    int over; /* in place of the file's own string */
} Add;

uint8_t *bladegaru_with_strings(int fid, const Add *add, int n_add, long *size);
uint8_t *bladegaru_glyphs(const char *s, uint8_t *out);

#endif
