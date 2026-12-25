// Shared by the files of the progression: p_soldier.c (experience, menu, weapon), p_store.c (where it is kept),
// p_traps.c (traps, bleeding and bandages) and p_talents.c. The rest of the game uses the prototypes of g_local.h.

#ifndef __P_SOLDIER_H__
#define __P_SOLDIER_H__

#include "p_menu.h"

#define SKILL_MAX			5
#define SKILL_REGEN_MAX		10
#define UPGRADE_MAX			10
#define TALENT_MAX			5
#define TALENTS_PER_CLASS	4		// the one of the class and the three of everybody

// the order of these can change: the storage uses the id strings of the tables, never the numbers
typedef struct
{
	int		xp;							// towards the next level
	int		level;
	int		kills;
	int		deaths;
	int		skill[SKILL_COUNT];			// 1 point per level
	int		upgrade[UPGRADE_COUNT];		// weapon of the class, 1 point per level
	int		talent[TALENTS_PER_CLASS];	// passives of the class, 1 point every 2 levels
} soldier_class_t;

// which save of the database his progress comes from, so that an old one never goes over a newer one (p_store.c)
typedef struct
{
	long long	id;								// 0 = he is not in the database
	long long	session, revision;				// this visit, and how many times it was saved
	long long	base_session, base_revision;	// what was there when it began
} store_row_t;

// what killed him the last time (p_death.c)
typedef enum { WHERE_NONE, WHERE_HEAD, WHERE_CHEST, WHERE_STOMACH, WHERE_LEG, WHERE_FEET, WHERE_COUNT } where_t;

#define DEATH_HITS			6

typedef struct
{
	int			by;					// number of the player, -1: the map
	char		name[16], with[24];	// who, and with what
	int			mod;
	int			where;				// where_t
	qboolean	helmet;				// it stopped the shot
	int			times, damage;
	int			health;				// what he had before the first
	float		first, time;		// of the first and of the last one
} death_hit_t;

typedef struct
{
	float		time;
	int			count;				// 0 = he has not died yet
	death_hit_t	hit[DEATH_HITS];	// the last one first
	qboolean	killer;				// a player: the next ones are his
	char		name[16], mos[24], skin[MAX_QPATH], hands[MAX_QPATH];
	int			level, health, max_health, meters;
	int			back;				// health that he took from his killer
} death_t;

extern const char	*death_where[WHERE_COUNT];

death_t *Death_Last (edict_t *ent);			// NULL: none

typedef enum { POINT_SKILL, POINT_UPGRADE, POINT_TALENT, POINT_KINDS } point_kind_t;

// what he wears and his backpack (p_gear.c)
typedef enum { GEAR_HELMET, GEAR_ARMOR, GEAR_WEAPON, GEAR_BELT, GEAR_BOOTS, GEAR_KINDS } gear_kind_t;
typedef enum { AFFIX_DAMAGE, AFFIX_HEADSHOT, AFFIX_BLEED, AFFIX_ROUNDS, AFFIX_MAGS, AFFIX_REGEN, AFFIX_SPEED, AFFIX_COUNT } gear_affix_t;

#define GEAR_QUALITIES		3
#define GEAR_PACK			12
#define GEAR_PLACES			(GEAR_KINDS + GEAR_PACK)	// what he wears, one place for each kind, and then the backpack

typedef struct
{
	int		quality;				// 1 Standard, 2 Veteran, 3 Elite; 0 = there is nothing here
	int		kind;
	int		affix[AFFIX_COUNT];		// 0 = it does not have it
} gear_t;

typedef struct
{
	qboolean		loaded;
	qboolean		guest;				// nothing of him is saved
	char			key[MAX_QPATH];		// name in the storage, from the one he had when he came in
	soldier_class_t	mos[MAX_MOS];
	store_row_t		row;
	int				seconds;			// played before this visit...
	int				since;				// ...which began here (Soldier_Clock)
	soldier_class_t	saved[MAX_MOS];		// as they were in the last save, to know if there is something new
	int				saved_credits;
	gear_t			gear[GEAR_PLACES], saved_gear[GEAR_PLACES];
	int				saved_at;			// Soldier_Clock

	float			next_trap[SKILL_COUNT];		// by the skill of the trap
	float			bandage_end;		// > 0: bandaging until then
	vec3_t			bandage_origin;
	float			next_bleed;
	float			bleed_since;
	edict_t			*bleed_by;			// author of the wound of the wire: his is what it takes, whoever shoots meanwhile
	float			slow_time;			// inside the wire or the mud until then...
	float			slow_max;			// ...and no faster than this. 0 = he is not
	float			next_lay;			// next try to lay a trap
	float			laid[SKILL_COUNT];	// when he laid the last one of each kind
	float			next_heal;			// the Medic on himself
	float			trap_rest;			// just out of a bear trap: no other one takes him until then
	int				mag_base;			// magazines he came in with, without the skill
	int				mag_item, mags_back;	// magazines of his weapon, and the ones that he gave back in this life
	int				mags_given, mags_more;	// over the ones of his weapon: when he came in, and the part of them that he has now a right to
	float			extra_frames;		// part of a weapon frame gained with the upgrades
	char			menu_text[MENU_MAX][32];
	qboolean		menu_take;			// in the text menus ENTER takes a point back

	// p_talents.c
	float			slow_end, slow;		// a Light Gunner has hit him: until when, and his speed is multiplied by this
	float			relocate_end;		// Relocate: faster until then
	qboolean		first_bullet;		// Fresh clip: the magazine was full when this frame of the weapon began
	int				rounds_back;		// Quick magazine: the ones that this frame of the weapon has put in it
	float			skill_regen;		// part of a point of health of the skill Recovery and the belt
	int				last_health;		// one frame ago

	int				blood_frame, blood_hits;	// p_blood.c: messages of blood in this frame
	int				drips;				// of his dead body
	float			next_drip;

	float			recoil[2];			// PITCH and YAW of the view, from his shots (p_guns.c)
	qboolean		told;				// how to see his soldier: once

	int				fresh[POINT_KINDS][SKILL_COUNT];	// points just put, that come back for nothing... (no kind has more than the skills)
	float			fresh_time;			// ...until respec_undo seconds after the last one

	float			no_bleed;			// p_gear.c: his armor has just stopped a wound, nothing makes him bleed until then
	float			full_told;			// and when to say again that his backpack is full
	int				sell_place;			// the one that he asked to sell once...
	float			sell_end;			// ...and until when the second time counts
	qboolean		gear_new;			// there is something in the backpack that he has not seen

	int				spree;				// kills without dying (p_spree.c)
	float			last_hurt;			// when he lost health...
	float			last_shot;			// ...and when he fired
	struct
	{
		char	key[MAX_QPATH];
		float	time;
		int		count;
	}				victims[8];			// people he killed lately, see Soldier_Repeated
} soldier_t;

typedef struct
{
	char	*id;		// for the storage: never change it
	char	*name;
	char	*help;
} soldier_info_t;


extern const soldier_info_t	skill_info[SKILL_COUNT];
extern const soldier_info_t	upgrade_info[UPGRADE_COUNT];
extern soldier_info_t	talent_info[MAX_MOS][TALENTS_PER_CLASS];	// name NULL = there is none

// p_soldier.c
soldier_t *Soldier_Get (edict_t *ent);
soldier_class_t *Soldier_Class (edict_t *ent);		// of the class he is playing; NULL for bots and observers
int Soldier_Points (soldier_class_t *c);
int Soldier_WeaponPoints (soldier_class_t *c);
int Soldier_TalentPoints (soldier_class_t *c);
int Soldier_Upgrade (edict_t *ent, int upgrade);
qboolean Soldier_UpgradeWorks (edict_t *ent, int upgrade);	// with the weapon of his class
qboolean Soldier_InPlay (edict_t *ent);		// alive and in the battle
int Soldier_PointsLeft (soldier_class_t *c, point_kind_t kind);
int *Soldier_Ranks (soldier_class_t *c, point_kind_t kind, int *count);
int Soldier_RankMax (point_kind_t kind, int n);
int Soldier_PointCost (edict_t *ent, point_kind_t kind, int n);	// credits to take back one of n; n -1: all of them
int Soldier_RespecWait (edict_t *ent);		// seconds until he can take a point back, 0 = now
qboolean Soldier_ChangePoint (edict_t *ent, point_kind_t kind, int n, int add, char *why, int size);	// add 1 or -1
qboolean Soldier_ResetPoints (edict_t *ent, point_kind_t kind, char *why, int size);	// false: why has one line, or nothing
void Soldier_SkillText (edict_t *ent, int skill, int rank, char *text, int size);		// what that rank gives
float Soldier_UpgradeGain (int upgrade, int rank);		// as a fraction
void Soldier_UpgradeText (int upgrade, int rank, char *text, int size);
int Soldier_LevelCost (int lvl);
int Soldier_LevelMax (void);
int Soldier_HealthAs (edict_t *ent, int mos);		// the most, with that class
int Soldier_Seconds (soldier_t *s);		// played, with this visit
int Soldier_Clock (void);				// seconds the server has been running: the clock of the system can go back
int Soldier_MoreMags (edict_t *ent);		// magazines over the ones of his weapon: Ammo pouch and gear
void Soldier_Refit (edict_t *ent, int old_aid);			// his points or his gear have changed
float Soldier_Worth (edict_t *killer, edict_t *victim);		// what killing him is worth now, see Soldier_Repeated
void Soldier_Healed (edict_t *ent);			// call it after giving health or curing a wound

// p_store.c
typedef enum
{
	STORE_LOADED,
	STORE_NEW,		// first time: with the database, the name is his from now on
	STORE_ERROR,	// it could not be read. This one and the next ones: he plays as a guest
	STORE_FREE,		// nobody has the name, and he did not send a password
	STORE_LOCKED,	// the name has a password, and he did not send one
	STORE_WRONG,	// that is not the password, or there were too many wrong ones and it was not even looked at
	STORE_MANY		// a new name, but too many new ones came from his address
} store_result_t;

void Store_Init (void);
void Store_Shutdown (void);
store_result_t Store_Load (edict_t *ent, soldier_t *s);		// fills s->mos and pers.credits; key is already set.
														// Tells the player what happened, except for STORE_ERROR
void Store_Save (edict_t *ent, soldier_t *s);
void Store_RunFrame (void);
qboolean Store_Passwords (void);						// false with the text files: a name does not prove anything

// p_traps.c
void Traps_Init (void);
void Traps_Precache (void);
void Traps_Think (edict_t *ent);			// bleeding and bandages, every server frame
void Traps_Bleed (edict_t *ent, edict_t *by);	// leaves him bleeding until he bandages
void Traps_Remove (edict_t *ent);			// all the ones of a player
void Traps_Refit (edict_t *ent);			// his ranks have changed
void Traps_StopBandage (edict_t *ent);
qboolean Traps_CanHeal (edict_t *ent);		// he is a Medic, who heals himself with the bandage
int Traps_HealWait (edict_t *ent);			// seconds until the next time, 0 = now
int Traps_HealAmount (edict_t *ent);		// health of each time, 0 = the Medic cannot. NULL: without talents
void Traps_SkillText (edict_t *ent, int skill, int rank, char *text, int size);
void Traps_Reset (edict_t *ent);			// he starts again: no wound, no bandage and no wait for the traps

// p_blood.c
void Blood_Init (void);
void Blood_Think (edict_t *ent);			// every server frame

// p_gear.c
typedef struct
{
	char	*id;		// for the storage: never change it
	char	*name;
	char	*model;
} gear_info_t;

extern const gear_info_t	gear_info[GEAR_KINDS];
void Gear_Init (void);
void Gear_Precache (void);
void Gear_Check (edict_t *ent);							// what has just been loaded
int Gear_Total (edict_t *ent, int affix);				// of everything that he wears
int Gear_Mags (edict_t *ent);
float Gear_Regen (edict_t *ent);						// health per second
void Gear_NewOwner (edict_t *old, edict_t *ent);
void Gear_Name (const gear_t *g, char *text, int size);
void Gear_Text (edict_t *ent, const gear_t *g, qboolean brief, const char *sep, char *text, int size);
void Gear_KindText (edict_t *ent, int kind, const char *sep, char *text, int size);		// what it can give
int Gear_Price (const gear_t *g);
qboolean Gear_IsBetter (edict_t *ent, const gear_t *g);
qboolean Gear_Use (edict_t *ent, int place, char *why, int size);	// puts it on, or takes it off
qboolean Gear_Sell (edict_t *ent, int place, char *why, int size);	// the second time that he asks for it
void Gear_Write (const gear_t *g, char *text, int size);			// for the storage
qboolean Gear_Read (gear_t *g, const char *kind, int quality, const char *affixes);

// p_smoke.c
extern cvar_t	*smoke_delay;
void Smoke_Init (void);
void Smoke_Precache (void);
float Smoke_Seconds (int rank);
void Smoke_Throw (edict_t *ent, int rank);

// p_guns.c: numbers of the weapon of each class. What each one is, over its table
#define GUN_NUMBERS			8

typedef enum { GUN_DAMAGE, GUN_RATE, GUN_RELOAD, GUN_ROUNDS, GUN_MAGS, GUN_SPREAD, GUN_HIP, GUN_KICK } gun_number_t;

void Guns_Init (void);
const float *Gun_NumbersOf (gitem_t *item, int mos);	// GUN_NUMBERS of them; NULL if the weapon is not in the table
int Gun_FullRounds (edict_t *ent, int magazine);		// a magazine of that many of the table, with what he has
void Gun_Real (gitem_t *item, int mos, float *shots_per_second, float *reload_seconds);

// p_spree.c
void Spree_Init (void);
void Spree_Kill (edict_t *killer, edict_t *victim);
void Spree_End (edict_t *ent, edict_t *killer);
void Spree_Think (edict_t *ent);

// p_talents.c
int Class_Health (int mos);					// at level 0
int Class_StartHealth (edict_t *ent);
float Class_Reload (int mos);				// times the speed of the reload
float Class_Regen (edict_t *ent);			// health a second
int Talents_Bandage (edict_t *ent);			// what Field surgeon adds to the bandage of the Medic
int Talents_Rounds (edict_t *ent, int magazine);	// and Big drum to a magazine of that many
float Talents_Hold (edict_t *ent, float max);
void Talents_Init (void);
void Talents_Think (edict_t *ent);			// every server frame
void Talents_Text (int mos, int slot, int rank, char *text, int size);	// what that rank gives

#endif
