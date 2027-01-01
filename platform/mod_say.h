/* What a reader of data/mods has to say of a file (mod_say.c): to the log while the game runs; under its folder's verdict in --check-mods */
#ifndef DW3_MOD_SAY_H
#define DW3_MOD_SAY_H
#include "json.h"

void mod_say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void mod_say_keep(void); /* --check-mods: from now on what is said waits for the next verdict */
/* A folder's verdict: OK 1 loaded, 0 rejected, -1 disabled, -2 skipped; the line, then
   what was said. Returns 1 when it was rejected */
int mod_verdict(int ok, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
/* ROOT, a mod's file: 1 when its schema_version is 1 or isn't there; 0 with INFO's message for a newer port's */
int mod_schema(Json *root, JsonInfo *info);
#endif
