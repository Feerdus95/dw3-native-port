/* See mod_say.h */
#include <stdarg.h>
#include <stdio.h>
#include <SDL3/SDL.h>
#include "platform.h"
#include "mod_say.h"

static char s_said[4096];
static int s_keep, s_more;

void mod_say_keep(void) {
    s_keep = 1;
}

void mod_say(const char *fmt, ...) {
    char text[1400];
    size_t n = SDL_strlen(s_said);
    va_list ap;

    va_start(ap, fmt);
    SDL_vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    if (!s_keep) {
        LOG("%s", text);
    } else if (n + SDL_strlen(text) + 2 < sizeof s_said) {
        SDL_snprintf(s_said + n, sizeof s_said - n, "%s\n", text);
    } else {
        s_more++;
    }
}

int mod_verdict(int ok, const char *fmt, ...) {
    static const char *const WORD[] = {"skipped", "disabled", "REJECTED", "loaded"};
    char *line, *next;
    va_list ap;

    printf("%-9s ", WORD[ok + 2]);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    putchar('\n');
    for (line = s_said; *line != 0; line = next + 1) {
        next = SDL_strchr(line, '\n'), *next = 0;
        printf("          %s: %s\n", ok == 1 ? "warning" : "why", line);
    }
    if (s_more > 0) {
        printf("          and %d more\n", s_more);
    }
    s_said[0] = 0, s_more = 0;
    return ok == 0;
}

int mod_schema(Json *root, JsonInfo *info) {
    Json *v = json_get(root, "schema_version");

    if (v == NULL || (v->type == 'n' && v->num == 1)) {
        return 1;
    }
    SDL_strlcpy(info->msg, "schema_version is not 1 (a newer one belongs to a newer port)", sizeof info->msg);
    info->line = 1, info->unopened = 0;
    return 0;
}
