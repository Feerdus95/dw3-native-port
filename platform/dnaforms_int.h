/* What the pieces of the two DNA forms' maker share (dnaforms*.c) */
#ifndef DNAFORMS_INT_H
#define DNAFORMS_INT_H
#include <stdint.h>
#include "model_file.h"

#define NODES 48
#define LEGS 4
#define TRAIL_POINTS 512
#define REF_T 10    /* the models' pose of reference: their idle's start */
#define OWN_FROM 135 /* the form's own keys from here on: its attack and entrance */
#define SHIFT 2000   /* how far they move, past the donor's timeline */
#define SIGNATURE 11

typedef struct {
    int model, motions, scripts, cameras, partner; /* model ids: the DNA form, whose moves, scripts, views and DNA attack */
    int fid;                                       /* the file made for it, one the game doesn't use */
    int body;                                      /* the nodes before the attack's effects */
    int16_t portrait[2][7]; /* the portrait's views, idle and tired: eye, target, projection (the record's cameras 6 and 7) */
    uint64_t neck;  /* the nodes that turn less than the donor's, whose neck is longer: the head would go into the chest */
    uint64_t loose; /* the nodes that trail (hair, tail, wings): turned up where they'd go into the floor */
    uint64_t hair;  /* the nodes that may sink into the floor, as a mane does lying down: they don't hold the body up */
    signed char map[NODES]; /* its node -> the donor's, -1: none */
    signed char legs[LEGS][4]; /* each leg's nodes: thigh, shin, ankle, foot (0: no leg) */
    signed char arms[2][3];    /* each arm's: upper arm, forearm, hand (0: none) */
    signed char lock, back;    /* a long lock of hair (0: none) and the chest whose back it can't go through */
} Form;

typedef struct {
    Blob *subs;
    uint8_t *f;
    int nb, n, parent[NODES], track[NODES], geo[NODES];
    Keys keys[NODES][4];
} Rig;

typedef struct {
    double m[3][3];
} Mat;

static inline int s16(const uint8_t *p) {
    return (int16_t)(p[0] | p[1] << 8);
}

/* dnaforms_rig.c */
long dnaforms_record_of(const uint8_t *f, long size, int model);
void dnaforms_rig_free(Rig *r);
int dnaforms_rig_read(Rig *r, uint8_t *f, long size, int skel);
int dnaforms_rig_of(Rig *r, const uint8_t *fighters, long size, int model, int sub[3]);
int dnaforms_lowest(const Rig *r, int n, const Mat *m, double low[3]);
/* dnaforms_pose.c */
void dnaforms_world_turns(const Rig *r, int t, Mat *w);
void dnaforms_places(const Rig *r, int t, const Mat *w, double at[][3]);
void dnaforms_reach(int up, int down, int end, Mat *w, double at[][3], const double to[3]);
Mat dnaforms_eased(Mat m);
int dnaforms_trails(const Form *form, const Rig *own, int c, int n);
int dnaforms_trailing(const Form *form, const Rig *own, int n, Mat *w, const Mat *local, int (*pos)[3], double out[][3], double tip[3]);
double dnaforms_solid_lowest(const Form *form, const Rig *own, const Rig *donor, const uint8_t *shown, const Mat *w, double at[][3]);
/* dnaforms_retarget.c */
void dnaforms_retarget(const Form *form, const Rig *own, const Rig *donor, Blob *out);
/* dnaforms_scripts.c */
Blob dnaforms_motion_table(Blob donor, Blob scripts, Blob own);
Blob dnaforms_script(Blob a, int k);
int dnaforms_signature(Blob dna, int16_t *out, int cap);
Blob dnaforms_archive(Blob scripts, const int16_t *sig, int words);

#endif
