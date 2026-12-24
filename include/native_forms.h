/* The forms the port adds to a partner (platform/forms.c): kept in the game being played, saved in the side file
   saves/card1.dw3x (include/native_dw3x.h) and, those an older port knows, in the memory card file's unused tail, one area a
   save slot. Included by native.h (the game's) and the platform's own files. */
#ifndef NATIVE_FORMS_H
#define NATIVE_FORMS_H
#include "native_tamer.h"
#include "native_cards.h"

#define NATIVE_SAVE_BYTES 0x26C4 /* a slot's save, the EU's GAME_SAVE_SIZE: platform/memcard.c has no game headers */
#define NATIVE_AREA_FORMS 66     /* records a card area holds: what the tail gets, the side file has no limit */
#define NATIVE_ID_LEGACY_MAX 0xFFFFu

/* A form by its identity: 1..0xFFFF is the game id it has always had (471 BladeGarurumon, 472..475 mods with an "id"),
   0x80000000 | FNV-1a of its uid a mod's that has none. The identity never changes with the order or the set of mods. */
typedef struct NativeForm {
    unsigned identity;
    unsigned exp;    /* 24 bits */
    unsigned skills; /* 24 bits: the form's skills, 3 bits each (known and marked, as the game's flags) */
    unsigned char partner, level;
} NativeForm;

/* whether the partner has the form (1), and its record in OUT */
int native_form_get(int partner, unsigned identity, NativeForm *out);
/* adds the form or replaces its record; 0 only when there's no memory for it */
int native_form_set(const NativeForm *f);
/* the identities of the partner's forms, up to MAX (those of mods not installed too); how many */
int native_form_list(int partner, unsigned *identities, int max);
/* the old way's form (the partner's pad bytes) as a slot just loaded has it: 1 when it became the game's */
int native_form_merge_legacy(const NativeForm *old);
/* a new game has none */
void native_forms_reset(void);
/* a load has put its slot into GAME: the slot's forms are the game's. Also main/game/partner.c's native_extra_loaded,
   which then reads a save from before the areas */
void native_forms_commit(void);

#define NATIVE_NAME_SIZE 24 /* GAME.name */
enum { NATIVE_OVER_NONE, NATIVE_OVER_SAVE, NATIVE_OVER_EARLIER }; /* the side file has it for the save, or only for one before it in the slot */

/* what the side file keeps of a slot besides the forms: the partners' chosen forms (identities, 0 none), the gauges and
   which copy of the underground the player was in (native_pick_kept) */
typedef struct NativeExtra {
    short gauge[8];
    unsigned sel[8][3];
    unsigned battle[8];
    unsigned char underground; /* 0 not known, 1 the normal stages, 2 the extra chapter's */
    /* tamer_level: what the partners' stats pass the original's limits by (native_tamer.h), and the game they are of, for a save
       written since by something without the port (main/game/partner.c, loadStatsOver) */
    unsigned char over_from;   /* NATIVE_OVER_* */
    char name[NATIVE_NAME_SIZE];
    int time;                  /* seconds played */
    int exp[8];
    short over[8][NATIVE_STATS];
    NativeTamerSave tamer;     /* its skills: only the save's own count (over_from SAVE) */
    unsigned char cards[NATIVE_CARD_IDS]; /* the cards' ranks (native_cards.h) */
} NativeExtra;
void native_extra_get(NativeExtra *out);   /* the slot just committed's; zeros when it had none */
void native_extra_set(const NativeExtra *in);
/* when the extra's over is EARLIER: the one from before it, as a card put back from a copy may be of that game (over_from NONE:
   there is none) */
void native_extra_older(NativeExtra *out);

/* main/game/partner.c: a slot is in GAME (stgmcard/saves.c calls it after a load) */
void native_extra_loaded(void);
/* main/game/partner.c: native_extra_set from GAME, before each write of the side file */
void native_extra_snapshot(void);
/* the form's name, for the side file's NAMS (a launcher without its mod shows it); NULL when there's none */
const char *native_form_name(unsigned identity);

/* the card's side (platform/memcard.c): TAIL is the file's last 0x800 bytes */
/* SLOT_CRC is native_slot_crc of the slot's save as it is on the card now; an area written with a different one is STALE: a
   save was written to the slot since by something that doesn't know the areas, so its forms belong to another game */
unsigned native_slot_crc(const unsigned char *save);
int native_forms_stage(const unsigned char *tail, int slot, unsigned slot_crc);
int native_forms_write(unsigned char *tail, int slot, unsigned slot_crc);
int native_forms_area_state(const unsigned char *tail, int slot, unsigned slot_crc);
enum { NATIVE_AREA_BLANK, NATIVE_AREA_OK, NATIVE_AREA_BAD, NATIVE_AREA_NEWER, NATIVE_AREA_FOREIGN, NATIVE_AREA_STALE };

/* the side file (SIDE, SIZE bytes; NULL when there's none). After native_forms_stage: what the file has for slot SLOT, merged
   into the staged forms when it's OK. Its state: BLANK (no file, or nothing of the slot's), OK, STALE, BAD (a damaged file,
   read as none), NEWER */
int native_dw3x_stage(const unsigned char *side, unsigned size, int slot, unsigned slot_crc);
/* the side file with slot SLOT's sections written from the store and the extra: OLD (OLD_SIZE) is the file now, OLD_CRC the
   slot's save before this write (its sections stay, the previous generation), NEW_CRC after. *OUT (malloc'd, *OUT_SIZE) is
   what to write, NULL when nothing is (a NEWER file is never written over, or no memory). The state of OLD as above: BAD
   (damaged or cut short) is the caller's cue to keep the old file aside first */
int native_dw3x_write(const unsigned char *old, unsigned old_size, int slot, unsigned old_crc, unsigned new_crc,
                      unsigned char **out, unsigned *out_size);

#endif
