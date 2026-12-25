/*
======================================================================

CLASSES: the health each one starts with and what it does a bit better than the others, from the level 0 and for no points.
Both numbers are in the cvar class_<id>, "health gain": class_sniper "80 0.65" is 80 of health and 65% quieter. The bots
have them too.

TALENTS: passives with ranks, one point every two levels

Three are for everybody and each class has one of its own: five ranks each, 20 in all for the 10 points of level 20, to have
to choose. What one rank gives is in the cvar talent_<id>, with its sign: -0.05 is 5% less. Bots have none, and nobody gets
anything from his own shots and explosions.

  talents			menu to spend the points

======================================================================
*/

#include "g_local.h"
#include "p_soldier.h"
#include "p_panel.h"
#include "x_fire.h"

#define ROW_TALENTS		4		// two rows each: the name and what a rank gives

typedef struct
{
	char	*id;		// for the storage and the cvar: never change it
	char	*name;
	char	*rank;		// default of the cvar
	char	*help;		// with the value of a rank. The menu has room for 25 letters
} talent_t;

static const talent_t	talents[TALENT_COUNT] =
{
	{ NULL },
	{ "adrenaline",		"Adrenaline",		"5",		"%+g health for each kill" },
	{ "runner",			"Runner",			"0.02",		"%+g%% speed" },
	{ "sapper",			"Sapper",			"-0.06",	"%+g%% from explosions" },
	{ "freshclip",		"Fresh clip",		"0.05",		"%+g%% damage, first bullet" },
	{ "quickmag",		"Quick magazine",	"0.1",		"%+g%% magazine each kill" },
	{ "bigdrum",		"Big drum",			"0.06",		"%+g%% rounds a magazine" },
	{ "bulldozer",		"Bulldozer",		"-0.12",	"%+g%% hold of the traps" },
	{ "relocate",		"Relocate",			"0.04",		"%+g%% speed after a shot" },
	{ "bloodtrail",		"Blood trail",		"0.03",		"%+g%% on who is bleeding" },
	{ "demolition",		"Demolition",		"0.05",		"%+g%% explosion radius" },
	{ "surgeon",		"Field surgeon",	"8",		"%+g health each bandage" },
	{ "napalm",			"Napalm",			"0.8",		"%+g s your fire burns" },
};

#define GENERAL			TALENT_ADRENALINE, TALENT_RUNNER, TALENT_SAPPER

// the one of the class goes first. Moving a talent to another place is safe; taking it out gives its points back
static const int	class_talents[MAX_MOS][TALENTS_PER_CLASS] =
{
	{ TALENT_NONE },
	{ TALENT_FRESHCLIP, GENERAL },		// Infantry
	{ TALENT_QUICKMAG, GENERAL },		// Officer
	{ TALENT_BIGDRUM, GENERAL },		// Light Gunner
	{ TALENT_BULLDOZER, GENERAL },		// Heavy Gunner
	{ TALENT_RELOCATE, GENERAL },		// Sniper
	{ TALENT_BLOODTRAIL, GENERAL },		// Airborne
	{ TALENT_DEMOLITION, GENERAL },		// Engineer
	{ TALENT_SURGEON, GENERAL },		// Medic
	{ TALENT_NAPALM, GENERAL },			// Flamethrower
};

typedef struct
{
	char	*id;		// of the cvar, the same as in the storage (class_ids)
	char	*numbers;	// default: health at level 0, gain
	int		effect;		// GAIN_...
	int		sign;		// what the gain does to it: -1 = less damage, less noise...
	char	*help;		// with the gain
} class_gain_t;

static const class_gain_t	classes[MAX_MOS] =
{
	{ NULL },
	{ "infantry",		"100 0.12",	GAIN_RELOAD,		1,	"%g%% faster reload" },
	{ "officer",		"100 0.15",	GAIN_AIM,			-1,	"%g%% less spread from the hip" },
	{ "light_gunner",	"110 0.45",	GAIN_SUPPRESSION,	-1,	"Who you hit is %g%% slower for %g s" },
	{ "heavy_gunner",	"120 0.12",	GAIN_TOUGH,			-1,	"%g%% less damage from bullets" },
	{ "sniper",			"80 0.65",	GAIN_GHOST,			-1,	"%g%% quieter footsteps" },
	{ "airborne",		"90 0.33",	GAIN_SERRATED,		1,	"%g%% of your hits bleed" },
	{ "engineer",		"110 0.47",	GAIN_FIELDCRAFT,	-1,	"%g%% less wait between traps" },
	{ "medic",			"100 0.8",	GAIN_REGEN,			1,	"%g health back a second" },
	{ "flamethrower",	"120 0.5",	GAIN_PRESSURE,		1,	"%g%% more reach of the flames" },
};

static cvar_t	*class_cvar[MAX_MOS];
static float	class_number[MAX_MOS][2];		// health, gain

soldier_info_t	talent_info[MAX_MOS][TALENTS_PER_CLASS];		// made from the two tables, for the storage and the menu

static char		talent_help[TALENT_COUNT][40];
static cvar_t	*talent_rank[TALENT_COUNT];
static cvar_t	*class_slow_time, *relocate_time;

// the texts have the value of the cvars, that can change with the server running
static void Talents_Help (void)
{
	int		i;

	for (i = 1; i < TALENT_COUNT; i++)
		Com_sprintf (talent_help[i], sizeof(talent_help[i]), talents[i].help,
			talent_rank[i]->value * (strstr (talents[i].help, "%%") ? 100 : 1));
}

void Talents_Init (void)
{
	int		i, k;

	for (i = 1; i < TALENT_COUNT; i++)
		talent_rank[i] = gi.cvar (va("talent_%s", talents[i].id), talents[i].rank, 0);
	class_slow_time = gi.cvar ("class_slow_time", "2", 0);				// Light Gunner: seconds after the last hit
	relocate_time = gi.cvar ("talent_relocate_time", "3", 0);			// seconds after the shot

	for (i = 0; i < MAX_MOS; i++)
	{
		for (k = 0; k < TALENTS_PER_CLASS; k++)
		{
			int		t = class_talents[i][k];

			talent_info[i][k].id = talents[t].id;
			talent_info[i][k].name = talents[t].name;
			talent_info[i][k].help = talent_help[t];
		}
	}
	Talents_Help ();

	for (i = 1; i < MAX_MOS; i++)
	{
		class_cvar[i] = gi.cvar (va("class_%s", classes[i].id), classes[i].numbers, 0);
		class_cvar[i]->modified = true;
	}
}

/*
======================================================================
CLASSES
======================================================================
*/

static const float *Class_Numbers (int mos)
{
	float	*n = class_number[mos];

	if (class_cvar[mos]->modified)
	{
		class_cvar[mos]->modified = false;
		if (sscanf (class_cvar[mos]->string, "%f %f", &n[0], &n[1]) < 2 || n[0] < 1 || n[0] > 1000 || n[1] < 0 || n[1] > 10)
		{
			gi.dprintf ("%s: it has to be \"health gain\", with 1 to 1000 of health and a gain from 0 (0.05 is 5%%). The default is used.\n",
				class_cvar[mos]->name);
			sscanf (classes[mos].numbers, "%f %f", &n[0], &n[1]);
		}
	}
	return n;
}

static int Class_Of (edict_t *ent)
{
	int		mos = (ent && ent->client && Mode_Classes ()) ? ent->client->resp.mos : NONE;

	return (mos > NONE && mos < MAX_MOS) ? mos : NONE;
}

// what the class of the player adds to an effect, with its sign
static float Class_Gain (edict_t *ent, int effect)
{
	int		mos = Class_Of (ent);

	return (mos && classes[mos].effect == effect) ? classes[mos].sign * Class_Numbers (mos)[1] : 0;
}

// at level 0
int Class_Health (int mos)
{
	return (mos > NONE && mos < MAX_MOS) ? (int)Class_Numbers (mos)[0] : HEALTH_MAX;
}

int Class_StartHealth (edict_t *ent)
{
	return Class_Health (Class_Of (ent));
}

// times the speed of the reload
float Class_Reload (int mos)
{
	return (mos > NONE && mos < MAX_MOS && classes[mos].effect == GAIN_RELOAD) ? 1 + Class_Numbers (mos)[1] : 1;
}

// health a second
float Class_Regen (edict_t *ent)
{
	return Class_Gain (ent, GAIN_REGEN);
}

void Class_Text (int mos, char *text, int size)
{
	float	gain;

	text[0] = 0;
	if (mos <= NONE || mos >= MAX_MOS || (gain = Class_Numbers (mos)[1]) <= 0)
		return;
	Com_sprintf (text, size, classes[mos].help, gain * (strstr (classes[mos].help, "%%") ? 100 : 1), class_slow_time->value);
}

/*
======================================================================
RANKS
======================================================================
*/

int Soldier_Talent (edict_t *ent, int talent)
{
	soldier_class_t	*c = Soldier_Class (ent);
	int				i;

	if (!c)
		return 0;

	for (i = 0; i < TALENTS_PER_CLASS; i++)
	{
		if (class_talents[ent->client->resp.mos][i] == talent)
			return c->talent[i];
	}
	return 0;
}

static float Talent_Value (edict_t *ent, int effect)
{
	return (effect < TALENT_COUNT) ? talent_rank[effect]->value * Soldier_Talent (ent, effect) : Class_Gain (ent, effect);
}

// what something of the player is multiplied by, for a talent or for what his class does better; 1 if he does not have it
float Talents_Factor (edict_t *ent, int talent)
{
	float	f = 1.0f + Talent_Value (ent, talent);

	return (f > 0.3f) ? f : 0.3f;		// the attenuation of a sound is divided by it, and over 4 stops the server
}

// the decimals are drawn: in a small number a few percent would do nothing
static int Talent_Round (float value)
{
	int		n = (int)value;

	return (random() < value - n) ? n + 1 : n;
}

int Talents_Scale (edict_t *ent, int talent, int amount)
{
	float	f = Talents_Factor (ent, talent);

	return (f == 1.0f || amount <= 0) ? amount : Talent_Round (amount * f);
}

static qboolean Talent_InPlay (edict_t *ent)
{
	return (ent->health > 0 && !ent->deadflag && !ent->flyingnun && !ent->client->limbo_mode);
}

/*
======================================================================
HOOKS
======================================================================
*/

static qboolean Talent_IsBullet (int mod)
{
	switch (mod)
	{
	case MOD_PISTOL:	case MOD_SHOTGUN:	case MOD_SHOTGUN2:	case MOD_RIFLE:		case MOD_LMG:	case MOD_HMG:
	case MOD_SUBMG:		case MOD_SNIPER:	case MOD_BROWNING:
		return true;
	}
	return false;
}

// what another player does to him, before the part of the body counts: Sapper, the Heavy Gunner, and Blood trail of the attacker
int Talents_Damage (edict_t *targ, edict_t *attacker, int damage, int mod)
{
	switch (mod)
	{
	case MOD_GRENADE:		case MOD_G_SPLASH:		case MOD_ROCKET:		case MOD_R_SPLASH:		case MOD_HANDGRENADE:
	case MOD_HG_SPLASH:		case MOD_HELD_GRENADE:	case MOD_EXPLOSIVE:		case MOD_BARREL:		case MOD_BOMB:
	case MOD_TNT:			case MOD_TNT1:			case MOD_HELD_TNT:		case MOD_TNT_SPLASH:	case MOD_TNT1_SPLASH:
	case MOD_AIRSTRIKE:		case MOD_AIRSTRIKE_SPLASH:	case MOD_MINE:			case MOD_CHARGE:
	case MOD_FAKEBAG:
		return Talents_Scale (targ, TALENT_SAPPER, damage);
	}
	if (!Talent_IsBullet (mod))
		return damage;
	if (targ->client && (targ->wound_location & WIRE_WOUND))
		damage = Talents_Scale (attacker, TALENT_BLOODTRAIL, damage);
	return Talents_Scale (targ, GAIN_TOUGH, damage);
}

// Fresh clip: the first bullet of a full magazine, while it is being fired
int Talents_FirstBullet (edict_t *ent, int damage)
{
	return Soldier_Get (ent)->first_bullet ? Talents_Scale (ent, TALENT_FRESHCLIP, damage) : damage;
}

// Big drum: more in a magazine of that many
int Talents_Rounds (edict_t *ent, int magazine)
{
	return (magazine > 1) ? (int)(magazine * Talent_Value (ent, TALENT_BIGDRUM) + 0.5f) : 0;
}

// Bulldozer: the most that he runs inside the wire or the mud, where the others do max
float Talents_Hold (edict_t *ent, float max)
{
	float	run = 2 * PSPEED_FORWARD * ent->client->speedmod;		// the client sends the double

	return (max < run) ? run - (run - max) * Talents_Factor (ent, TALENT_BULLDOZER) : max;
}

// Field surgeon
int Talents_Bandage (edict_t *ent)
{
	return (int)Talent_Value (ent, TALENT_SURGEON);
}

// Napalm: seconds
float Talents_Burn (edict_t *attacker)
{
	return (attacker && attacker->client) ? Talent_Value (attacker, TALENT_NAPALM) : 0;
}

int Talents_Magazine (edict_t *ent, int rounds)
{
	soldier_t	*s = Soldier_Get (ent);
	gitem_t		*weapon = ent->client->pers.weapon;
	int			back = s->rounds_back;

	s->rounds_back = 0;
	s->first_bullet = (rounds > 0 && Soldier_Talent (ent, TALENT_FRESHCLIP) && weapon && weapon->ammo && weapon == FFA_ClassWeapon (ent) &&
		rounds >= Gun_Rounds (ent, weapon, FindItem (weapon->ammo)));
	return back;
}

// Relocate: he has just fired his weapon
void Talents_Shot (edict_t *ent)
{
	soldier_t	*s = Soldier_Get (ent);
	qboolean	on = (s->relocate_end > 0);

	if (!Soldier_Talent (ent, TALENT_RELOCATE))
		return;
	s->relocate_end = level.time + relocate_time->value;
	if (!on)
		WeighPlayer (ent);
}

static qboolean Talent_IsSlowed (soldier_t *s)
{
	// level.time starts again with each map
	return (s->slow_end > level.time && s->slow_end <= level.time + class_slow_time->value);
}

// Light Gunner and Airborne: a bullet of the attacker has hit another player. The caller weighs him afterwards
void Talents_Hit (edict_t *targ, edict_t *attacker, int damage, int mod)
{
	soldier_t	*s = Soldier_Get (targ);
	float		f;

	if (!Talent_IsBullet (mod) || damage <= 0 || damage >= targ->health || !Talent_InPlay (targ) || OnSameTeam (targ, attacker))
		return;

	f = Talents_Factor (attacker, GAIN_SUPPRESSION);
	if (f < 1)
	{
		s->slow = f;
		s->slow_end = level.time + class_slow_time->value;
	}

	if (!(targ->wound_location & WIRE_WOUND) && random() < Talent_Value (attacker, GAIN_SERRATED))
		Traps_Bleed (targ, attacker);
}

// Quick magazine: back into the magazine of his weapon, if it is the one in his hands
static void Talent_Rounds (edict_t *ent)
{
	gitem_t	*weapon = ent->client->pers.weapon;
	int		*rounds = ent->client->p_rnd, full, more;

	if (!Soldier_Talent (ent, TALENT_QUICKMAG) || !rounds || !weapon || weapon != FFA_ClassWeapon (ent) || !weapon->ammo ||
		ent->client->weaponstate == WEAPON_RELOADING)
		return;
	full = Gun_Rounds (ent, weapon, FindItem (weapon->ammo));
	more = (int)(full * Talent_Value (ent, TALENT_QUICKMAG) + 0.5f);
	if (more > full - *rounds)
		more = full - *rounds;
	if (more <= 0)
		return;
	*rounds += more;
	Soldier_Get (ent)->rounds_back += more;
	safe_cprintf (ent, PRINT_HIGH, "+%i rounds\n", more);
}

// Adrenaline and Quick magazine
void Talents_Kill (edict_t *killer, edict_t *victim)
{
	int		heal = Talent_Round (Talent_Value (killer, TALENT_ADRENALINE));
	int		room = Soldier_MaxHealth (killer) - killer->health;

	if (!Talent_InPlay (killer) || OnSameTeam (killer, victim))
		return;
	Talent_Rounds (killer);
	if (heal > room)
		heal = room;
	if (heal <= 0)
		return;

	killer->health += heal;
	Soldier_Healed (killer);
	safe_cprintf (killer, PRINT_HIGH, "+%i health\n", heal);
}

// Demolition and Sapper: radius of an explosion for each one it finds. Who set it off always has the one of the weapon
float Talents_BlastRadius (edict_t *ent, edict_t *attacker, float radius)
{
	if (ent == attacker)
		return radius;

	return radius * Talents_Factor (attacker, TALENT_DEMOLITION) * Talents_Factor (ent, TALENT_SAPPER);
}

// Runner and Relocate, and the Light Gunner who has just hit him
float Talents_Speed (edict_t *ent)
{
	soldier_t	*s = Soldier_Get (ent);

	return (Talents_Factor (ent, TALENT_RUNNER) + ((s->relocate_end > level.time) ? Talent_Value (ent, TALENT_RELOCATE) : 0)) *
		(Talent_IsSlowed (s) ? s->slow : 1);
}

// every server frame, for players and bots
void Talents_Think (edict_t *ent)
{
	soldier_t	*s = Soldier_Get (ent);

	if (s->slow_end && (!Talent_IsSlowed (s) || !Talent_InPlay (ent)))
	{
		s->slow_end = 0;
		WeighPlayer (ent);		// the speed is only counted again when something changes
	}
	// over, or of the map before
	if (s->relocate_end && (s->relocate_end <= level.time || s->relocate_end > level.time + relocate_time->value || !Talent_InPlay (ent)))
	{
		s->relocate_end = 0;
		WeighPlayer (ent);
	}

	if (ent->health < s->last_health)
		s->last_hurt = level.time;
	s->last_health = ent->health;
}

/*
======================================================================
MENU
======================================================================
*/

static void Talents_Open (edict_t *ent, int cur);

// what that rank gives, all of it and not each point
void Talents_Text (int mos, int slot, int rank, char *text, int size)
{
	int		t = class_talents[mos][slot];

	text[0] = 0;
	if (t)
		Com_sprintf (text, size, talents[t].help, rank * talent_rank[t]->value * (strstr (talents[t].help, "%%") ? 100 : 1));
}

static void Talents_MenuPoint (edict_t *ent, pmenu_t *p, int choice, int add)
{
	soldier_info_t	*info = p->arg;
	int				slot;
	char			why[128];

	if (!Soldier_Class (ent))
	{
		PMenu_Close (ent);
		return;
	}

	slot = info - talent_info[ent->client->resp.mos];
	if (slot < 0 || slot >= TALENTS_PER_CLASS)		// he came back with another class and the menu still open
	{
		Talents_Open (ent, ROW_TALENTS);
		return;
	}

	Talents_Help ();
	if (Soldier_ChangePoint (ent, POINT_TALENT, slot, add, why, sizeof(why)))
		safe_cprintf (ent, PRINT_HIGH, "%s %i: %s per rank.\n", info->name, Soldier_Class (ent)->talent[slot], info->help);
	else if (why[0])
		safe_cprintf (ent, PRINT_HIGH, "%s\n", why);

	Talents_Open (ent, choice);
}

static void Talents_MenuSelect (edict_t *ent, pmenu_t *p, int choice)
{
	Talents_MenuPoint (ent, p, choice, Soldier_Get (ent)->menu_take ? -1 : 1);
}

static void Talents_MenuDrop (edict_t *ent, pmenu_t *p, int choice)
{
	Talents_MenuPoint (ent, p, choice, -1);
}

static void Talents_MenuWay (edict_t *ent, pmenu_t *p, int choice)
{
	Soldier_Get (ent)->menu_take = !Soldier_Get (ent)->menu_take;
	Talents_Menu (ent);
}

static void Talents_MenuReset (edict_t *ent, pmenu_t *p, int choice)
{
	char	why[128];

	if (!Soldier_ResetPoints (ent, POINT_TALENT, why, sizeof(why)) && why[0])
		safe_cprintf (ent, PRINT_HIGH, "%s\n", why);
	Talents_Menu (ent);
}

static void Talents_MenuBack (edict_t *ent, pmenu_t *p, int choice)
{
	Cmd_Skills_f (ent);
}

static void Talents_MenuClose (edict_t *ent, pmenu_t *p, int choice)
{
	PMenu_Close (ent);
}

static void Talents_Open (edict_t *ent, int cur)
{
	soldier_t		*s = Soldier_Get (ent);
	soldier_class_t	*c = Soldier_Class (ent);
	soldier_info_t	*info = talent_info[ent->client->resp.mos];
	int				i, row = ROW_TALENTS;

	PMenu_Close (ent);
	memset (ent->client->menu_cur, 0, sizeof(ent->client->menu_cur));
	Talents_Help ();

	Com_sprintf (s->menu_text[0], 32, "*%.12s TALENTS", ent->client->resp.team_on->mos[ent->client->resp.mos]->name);
	client_menu (ent, 1, s->menu_text[0], PMENU_ALIGN_CENTER, NULL, NULL);
	Com_sprintf (s->menu_text[1], 32, "%i point%s", Soldier_TalentPoints (c), (Soldier_TalentPoints (c) == 1) ? "" : "s");
	client_menu (ent, 2, s->menu_text[1], PMENU_ALIGN_CENTER, NULL, NULL);

	for (i = 0; i < TALENTS_PER_CLASS; i++)
	{
		if (!info[i].name)
			continue;
		Com_sprintf (s->menu_text[row], 32, "%-15s  %i/%i", info[i].name, c->talent[i], TALENT_MAX);
		client_menu (ent, row, s->menu_text[row], PMENU_ALIGN_LEFT, &info[i], Talents_MenuSelect);
		ent->client->menu_cur[row].DropFunc = Talents_MenuDrop;
		Com_sprintf (s->menu_text[row + 1], 32, "* %s", info[i].help);
		client_menu (ent, row + 1, s->menu_text[row + 1], PMENU_ALIGN_LEFT, NULL, NULL);
		row += 2;
	}

	client_menu (ent, row, "Each rank gives that much", PMENU_ALIGN_LEFT, NULL, NULL);
	client_menu (ent, row + 2, s->menu_take ? "ENTER: takes a point back" : "ENTER: adds a point", PMENU_ALIGN_LEFT, NULL, Talents_MenuWay);
	client_menu (ent, row + 3, "Take back all talents", PMENU_ALIGN_LEFT, NULL, Talents_MenuReset);
	client_menu (ent, row + 4, "Skills and weapon", PMENU_ALIGN_LEFT, NULL, Talents_MenuBack);
	client_menu (ent, row + 5, "Close", PMENU_ALIGN_RIGHT, NULL, Talents_MenuClose);
	client_menu (ent, row + 7, "*Use [ and ] to select", PMENU_ALIGN_CENTER, NULL, NULL);

	PMenu_Open (ent, ent->client->menu_cur, cur, MENU_MAX);
}

void Talents_Menu (edict_t *ent)
{
	if (!Soldier_Class (ent))
	{
		safe_cprintf (ent, PRINT_HIGH, "Choose a class first.\n");
		return;
	}
	if (!Panel_Toggle (ent, PANEL_TALENTS) && !Panel_Open (ent, PANEL_TALENTS))
		Talents_Open (ent, ROW_TALENTS);
}
