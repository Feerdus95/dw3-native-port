/* PsyQ's libgpu.h, its macros that link primitives with the port's tags (native_tag.h) */
#ifndef NATIVE_LIBGPU_H
#define NATIVE_LIBGPU_H
#include_next <libgpu.h>
#include "native_tag.h"

#undef setaddr
#undef getaddr
#undef nextPrim  /* the game uses neither */
#undef termPrim
#define setaddr(p, _addr) (((P_TAG *)(p))->addr = NATIVE_TAG(_addr))
#define getaddr(p) ((u_long)NATIVE_TAG_PTR(((P_TAG *)(p))->addr))

#endif
