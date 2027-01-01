/* A link of the GPU's ordering tables. The PSX kept a byte address in a tag's low 24 bits, which reaches 16 MB; here they count
   words from the start of the exe, so they reach 64 MB of it, wherever it is loaded. The game's tables and primitives are all in the
   exe's image (the heap too, platform/memory.c) and a word apart at least. All ones ends a table, as on the PSX */
#ifndef NATIVE_TAG_H
#define NATIVE_TAG_H

#ifdef __i386__
extern char native_image[] __asm__("___ImageBase"); /* the linker's */
#else
extern char native_image[] __asm__("__ImageBase");
#endif

#define NATIVE_TAG_END 0xFFFFFFu
#define NATIVE_TAG_REACH (NATIVE_TAG_END * 4u) /* bytes from native_image */
#define NATIVE_TAG(p) ((unsigned)(((__UINTPTR_TYPE__)(p) - (__UINTPTR_TYPE__)native_image) >> 2) & NATIVE_TAG_END)
#define NATIVE_TAG_PTR(tag) ((void *)(native_image + ((tag) & NATIVE_TAG_END) * 4u))

#endif
