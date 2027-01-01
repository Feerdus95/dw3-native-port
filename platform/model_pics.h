/* The battle models' PNG textures (model_pics.c, docs/mods.md) */
#ifndef MODEL_PICS_H
#define MODEL_PICS_H
#include "scene.h"

int native_model_pics_load(int say);          /* data/mods/models, at start */
void model_pics_want(int fid);                /* the game reads that file (files.c) */
void model_pics_reset(void);                  /* a savestate is back (scene.c) */
ScenePic *model_pic(int fid, int x, int y, int cx, int cy); /* what the model with its texture at X, Y draws the CLUT CX, CY with */
int native_export_models(const char *which);
#endif
