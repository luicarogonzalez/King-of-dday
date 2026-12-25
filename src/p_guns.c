/*
======================================================================

GUNS: the numbers of the weapon of each class, in the modes with classes

Each class has one weapon, and the ones of two nations are not the same but are worth the same: the one that hits less
shoots faster, reloads sooner or has more rounds. The number to compare them is the time to kill of somebody who hits
with 30, 50 or 70% of his bullets, reloads included (tools/test/gun_balance.py works it out from this table).

  gun_<id>			"damage rate reload rounds mags spread hip" of a weapon. The numbers of the table are the default
  gun_dday			1 = all of them as in D-Day, to compare (not the splash of the launchers: there it was 500 anywhere inside)
  rocket_radius, rocket_full		of every launcher: the splash falls from its damage, up to that part of the radius, to 0

  damage	of a bullet before the part of the body (chest x2, stomach x1.5, leg x1.15). For the launchers it is the
			splash, a direct hit is always 1000; for the flamethrower, a percentage
  rate		speed of all it takes to shoot again: 1.5 is half as much faster than in D-Day
  reload	speed of the reload
  mags		magazines he comes in with, besides the one in the weapon. Not over the limit of the type of ammunition (Add_Ammo)
  spread	added when aiming, in units at a distance of 8192. 160 is half the width of a player at 860 units
  hip		without aiming. 0 = the one of D-Day, about 600 and to the right
  kick		degrees that a shot raises the view, see RECOIL. 0 = the code of the weapon does it, as in D-Day

======================================================================
*/

#include "g_local.h"
#include "p_soldier.h"
#include "x_fire.h"

typedef struct
{
	char	*id;			// gun_<id>
	char	*classname;		// of the item; several nations share some of them
	int		mos;			// only for this class, before the one for all of them (NONE)
	char	*numbers;
	char	*dday;			// damage, rounds and mags of the original, and its shots per second and seconds of reload, measured
} gun_t;

static const gun_t	guns[] =
{
	//											 damage rate reload rounds mags spread hip kick
	// Infantry
	{ "m1",			"weapon_m1",			NONE,		"50   0.9  1    8   8  180 0  1.8",		"50 8 8 3 1.8" },		// USA, Marines
	{ "m98k",		"weapon_mauser98k",		NONE,		"90   1.65 1.3  5   8  160 0  3.2",		"100 5 8 0.76 2.4" },		// Germany
	{ "enfield",	"weapon_enfield",		NONE,		"90   1.55 1    10  5  160 0  3",		"100 10 4 0.76 2.6" },		// Great Britain
	{ "m9130",		"weapon_m9130",			NONE,		"90   1.65 1.3  5   8  160 0  3.2",		"100 5 6 0.76 2.4" },		// Russia
	{ "svt",		"weapon_svt",			NONE,		"50   0.9  0.8  10  7  180 0  2",		"50 10 8 3 1.8" },		// Poland
	{ "carcano",	"weapon_carcano",		NONE,		"90   1.6  1.2  6   7  160 0  2.8",		"100 6 8 0.76 2.4" },		// Italy
	{ "arisaka",	"weapon_arisaka",		NONE,		"90   1.65 1.4  5   8  160 0  2.8",		"100 5 6 0.76 2.5" },		// Japan

	// Officer: the best one from the hip
	{ "thompson",	"weapon_thompson",		NONE,		"28   0.95 1    30  5  120 380  0.5",	"25 30 5 10 2.7" },
	{ "mp40",		"weapon_mp40",			NONE,		"26   1    1.2  32  5  80  400  0.45",	"25 32 5 10 2.7" },
	{ "sten",		"weapon_sten",			NONE,		"28   0.95 1.1  32  5  120 400  0",	"25 32 5 10 2.7" },
	{ "ppsh41",		"weapon_ppsh41",		NONE,		"21   0.95 1    71  2  140 420  0",	"25 71 2 15 3.7" },
	{ "mors",		"weapon_mors",			NONE,		"28   0.95 1.4  25  5  80  400  0.5",	"25 25 5 10 2.7" },
	{ "b38",		"weapon_b38",			NONE,		"26   1    0.9  40  4  80  400  0.45",	"25 40 5 10 2.7" },
	{ "type100",	"weapon_type_100",		NONE,		"28   0.95 1.2  30  5  100 400  0.5",	"25 30 5 10 3.3" },

	// Airborne, of every nation: the best one far away, the worst from the hip
	{ "mp43_airborne", "weapon_mp43",		SPECIAL,	"34   0.75 1    30  5  30  700  0.4",	"35 35 5 10 2.7" },

	// Light Gunner: more damage, on slower feet
	{ "bar",		"weapon_BAR",			NONE,		"45   0.75 1.2  20  7  0   600  0.9",	"45 20 7 10 2.6" },
	{ "mp43",		"weapon_mp43",			NONE,		"35   0.95 1.1  35  5  0   600  0.75",	"35 35 5 10 2.7" },
	{ "bren",		"weapon_Bren",			NONE,		"42   0.75 1    30  5  40  600  0",	"45 30 5 10 2.6" },
	{ "pps43",		"weapon_pps43",			NONE,		"33   0.95 1    35  5  60  600  0.7",	"35 35 4 10 2.7" },
	{ "rkm",		"weapon_RKM",			NONE,		"42   0.8  1.2  20  7  40  600  0.85",	"45 20 5 10 2.6" },
	{ "k43",		"weapon_k43",			NONE,		"72   1.4  1.2  10  9  60  600  0",	"50 10 5 2.9 1.8" },		// one shot each time
	{ "type99",		"weapon_type_99",		NONE,		"42   0.75 1.1  30  5  40  600  0",	"45 30 5 10 2.9" },

	// Heavy Gunner
	{ "m1919",		"weapon_30cal",			NONE,		"50   1    1    100 4  0   0  0",		"50 100 5 10 1.9" },
	{ "mg42",		"weapon_mg42",			NONE,		"43   1.2  1    100 4  0   0  0",		"50 100 5 10 1.8" },
	{ "vickers",	"weapon_vickers",		NONE,		"34   1    1.2  96  4  0   0  0",		"50 96 5 15 3.3" },		// 15 per second
	{ "dpm",		"weapon_dpm",			NONE,		"50   1    1.5  47  8  0   0  0",		"50 47 7 10 1.9" },
	{ "mg34",		"weapon_mg34",			NONE,		"34   1    1    75  5  0   0  0",		"50 75 7 15 1.9" },		// 15 per second
	{ "breda",		"weapon_breda",			NONE,		"50   1    1.5  30  7  60  0  0",		"45 20 5 10 1.9" },

	// Sniper: one hit, anywhere, kills anybody. The bolt rifles of the Infantry need the chest at level 20, and are less precise
	{ "m1903",		"weapon_sniper",		NONE,		"125  1.6  1    5   5  0   0  4",		"100 5 5 0.29 1.8" },
	{ "m98ks",		"weapon_m98ks",			NONE,		"125  1.65 1.3  5   5  0   0  4",		"100 5 5 0.28 1.8" },
	{ "enfields",	"weapon_enfields",		NONE,		"125  1.15 1    10  3  0   0  3.6",		"100 10 5 0.41 2.7" },
	{ "m9130s",		"weapon_m9130s",		NONE,		"125  1.4  1.2  5   5  0   0  4",		"100 5 3 0.34 1.7" },
	{ "pol98ks",	"weapon_POL_m98ks",		NONE,		"125  1.5  1    5   5  0   0  4",		"100 5 5 0.31 1.7" },
	{ "arisakas",	"weapon_arisakas",		NONE,		"125  1.7  1.2  5   5  0   0  4",		"100 5 5 0.275 2.4" },

	// Engineer: the damage is the splash
	{ "bazooka",	"weapon_bazooka",		NONE,		"170  1.1  1    1   5  0   0  6",		"180 1 5 0.28 2.1" },
	{ "panzer",		"weapon_panzer",		NONE,		"190  1    1    1   5  0   0  7",		"180 1 5 0.27 2" },
	{ "piat",		"weapon_piat",			NONE,		"165  1    1    1   5  0   0  0",		"180 1 5 0.32 1.4" },
	{ "rpg1",		"weapon_rpg1",			NONE,		"165  0.9  1    1   5  0   0  6",		"180 1 5 0.35 2.1" },
	{ "panzerfaust", "weapon_panzerfaust",	NONE,		"150  1    1    1   5  0   0  0",		"180 1 5 0.37 1.3" },

	// Medic and Flamethrower, the same for every nation. The real Browning had 13 rounds
	{ "browning",	"weapon_browning",		NONE,		"30   1    1    13  4  0   0  0.9",		"17 10 2 5.3 1.6" },
	{ "flamethrower", "weapon_flamethrower",	NONE,	"100  1    1    100 1  0   0  0",		"100 100 0 10 1.1" },
};

#define NUM_GUNS	(sizeof(guns) / sizeof(guns[0]))

static cvar_t	*gun_cvar[NUM_GUNS], *gun_dday;
static float	gun_number[NUM_GUNS][GUN_NUMBERS], gun_dday_number[NUM_GUNS][GUN_NUMBERS], gun_real[NUM_GUNS][2];
static cvar_t	*up_damage, *up_firerate, *up_reload;	// what a point of the weapon gives, see p_soldier.c
static cvar_t	*rocket_full, *recoil, *recoil_back;
cvar_t			*rocket_radius;

void Guns_Init (void)
{
	int		i;

	for (i = 0; i < NUM_GUNS; i++)
	{
		gun_cvar[i] = gi.cvar (va("gun_%s", guns[i].id), guns[i].numbers, 0);
		gun_cvar[i]->modified = true;

		gun_dday_number[i][GUN_RATE] = gun_dday_number[i][GUN_RELOAD] = 1;
		sscanf (guns[i].dday, "%f %f %f %f %f", &gun_dday_number[i][GUN_DAMAGE], &gun_dday_number[i][GUN_ROUNDS],
			&gun_dday_number[i][GUN_MAGS], &gun_real[i][0], &gun_real[i][1]);
	}
	gun_dday = gi.cvar ("gun_dday", "0", 0);

	up_damage = gi.cvar ("up_damage", "0.01", 0);
	up_firerate = gi.cvar ("up_firerate", "0.02", 0);
	up_reload = gi.cvar ("up_reload", "0.03", 0);

	rocket_full = gi.cvar ("rocket_full", "0.2", 0);
	rocket_radius = gi.cvar ("rocket_radius", "225", 0);

	recoil = gi.cvar ("recoil", "1", 0);				// times the kick of the table; 0 = each weapon as in D-Day
	recoil_back = gi.cvar ("recoil_back", "0.72", 0);	// what is left of it a tenth of a second later
}

static void Gun_Read (int i)
{
	float	*n = gun_number[i];

	gun_cvar[i]->modified = false;
	sscanf (guns[i].numbers, "%*f %*f %*f %*f %*f %*f %*f %f", &n[GUN_KICK]);		// it may be left out
	if (sscanf (gun_cvar[i]->string, "%f %f %f %f %f %f %f %f", &n[0], &n[1], &n[2], &n[3], &n[4], &n[5], &n[6], &n[7]) >= GUN_NUMBERS - 1 &&
		n[GUN_DAMAGE] >= 0 && n[GUN_RATE] >= 0.2f && n[GUN_RATE] <= 2 && n[GUN_RELOAD] >= 0.2f && n[GUN_RELOAD] <= 2 &&
		n[GUN_ROUNDS] >= 1 && n[GUN_ROUNDS] <= 250 && n[GUN_MAGS] >= 0 && n[GUN_SPREAD] >= 0 && n[GUN_HIP] >= 0 &&
		n[GUN_KICK] >= 0 && n[GUN_KICK] <= 10)
		return;

	gi.dprintf ("%s: it has to be \"damage rate reload rounds mags spread hip kick\", with rate and reload from 0.2 to 2 and kick up to 10. The default is used.\n",
		gun_cvar[i]->name);
	sscanf (guns[i].numbers, "%f %f %f %f %f %f %f %f", &n[0], &n[1], &n[2], &n[3], &n[4], &n[5], &n[6], &n[7]);
}

static int Gun_Find (gitem_t *item, int mos)
{
	int		i;

	if (!item || !item->classname)
		return -1;

	for (i = 0; i < NUM_GUNS; i++)
	{
		if (!strcmp (guns[i].classname, item->classname) && (guns[i].mos == NONE || guns[i].mos == mos))
			return i;
	}
	return -1;
}

// the numbers of a weapon (GUN_DAMAGE...) in the hands of a class; NULL if it is not in the table
const float *Gun_NumbersOf (gitem_t *item, int mos)
{
	int		i = Gun_Find (item, mos);

	if (i < 0)
		return NULL;
	if (gun_dday->value)
		return gun_dday_number[i];
	if (gun_cvar[i]->modified)
		Gun_Read (i);
	return gun_number[i];
}

// what a player understands of them, without his upgrades; 0 if the weapon is not in the table
void Gun_Real (gitem_t *item, int mos, float *shots_per_second, float *reload_seconds)
{
	const float	*n = Gun_NumbersOf (item, mos);
	int			i = Gun_Find (item, mos);

	*shots_per_second = n ? gun_real[i][0] * n[GUN_RATE] : 0;
	*reload_seconds = n ? gun_real[i][1] / n[GUN_RELOAD] / Class_Reload (mos) : 0;
}

// the ones of the weapon of his class, whatever he has in his hands; NULL in the modes without classes
static const float *Gun_Numbers (edict_t *ent)
{
	if (!ent || !ent->client || !Mode_Classes ())
		return NULL;

	return Gun_NumbersOf (FFA_ClassWeapon (ent), ent->client->resp.mos);
}

static qboolean Gun_InHand (edict_t *ent)
{
	return (ent->client->pers.weapon && ent->client->pers.weapon == FFA_ClassWeapon (ent));
}

// a magazine of that many of the table, with his gear and the talent Big drum
int Gun_FullRounds (edict_t *ent, int magazine)
{
	return magazine + Gear_Rounds (ent, magazine) + Talents_Rounds (ent, magazine);
}

// rounds of a full magazine of a weapon
int Gun_Rounds (edict_t *ent, gitem_t *weapon, gitem_t *ammo)
{
	const float	*n = (weapon && ent->client && Mode_Classes () && weapon == FFA_ClassWeapon (ent)) ? Gun_Numbers (ent) : NULL;

	return n ? Gun_FullRounds (ent, (int)n[GUN_ROUNDS]) : ammo->quantity;
}

// magazines he comes in with
int Gun_Mags (edict_t *ent)
{
	const float	*n = Gun_Numbers (ent);

	return n ? (int)n[GUN_MAGS] : 0;
}

// spread of a shot of his weapon that is not one of the constants of the weapon code
int Gun_Spread (edict_t *ent)
{
	const float	*n = Gun_Numbers (ent);

	return (n && Gun_InHand (ent)) ? (int)n[GUN_SPREAD] : 0;
}

int Gun_HipSpread (edict_t *ent)
{
	const float	*n = Gun_Numbers (ent);

	if (n && Gun_InHand (ent) && n[GUN_HIP] > 0)
		return (int)n[GUN_HIP];
	return (ent->client->pers.weapon && ent->client->pers.weapon->guninfo) ? ent->client->pers.weapon->guninfo->hip_spread : 0;
}

// how many times this frame of the weapon runs: 1, and at times 0 or 2 with the numbers of the gun, the upgrades Fire
// rate and Reload speed. A frame is a tenth of a second, so the difference is kept until it
// makes a whole one
int Gun_Frames (edict_t *ent)
{
	soldier_t	*s = Soldier_Get (ent);
	weaponstate_t	state = ent->client->weaponstate;
	const float	*n = Gun_Numbers (ent);
	float		rate, speed = 1;
	int			position;
	qboolean	firing;

	if (!n || !Gun_InHand (ent))
		return 1;

	position = ent->client->pers.weapon->position;
	// the automatic weapons go back to READY after each bullet, with the trigger still pressed
	firing = (state == WEAPON_FIRING || state == WEAPON_END_MAG || ent->client->next_fire_frame > level.framenum ||
		(state == WEAPON_READY && (ent->client->buttons & BUTTON_ATTACK)));
	rate = n[GUN_RATE] + up_firerate->value * Soldier_Upgrade (ent, UP_FIRERATE);

	if (state == WEAPON_RELOADING)
	{
		speed = (n[GUN_RELOAD] + up_reload->value * Soldier_Upgrade (ent, UP_RELOAD)) * Class_Reload (ent->client->resp.mos);
		if (position == LOC_ROCKET)		// one rocket each time: to reload is part of the shot
			speed += rate - 1;
	}
	else if (state == WEAPON_RAISE || state == WEAPON_LOWER)
	{
		// so is to lower the sniper rifle, move the bolt (it is in RAISE) and aim again
		if (position == LOC_SNIPER || position == LOC_ROCKET || firing)
			speed = rate;
		else
			speed = 1 + Soldier_UpgradeGain (UP_HANDLING, Soldier_Upgrade (ent, UP_HANDLING));
	}
	else if (firing)
		speed = rate;

	if (speed == 1)
		return 1;
	if (speed > 2)
		speed = 2;		// the most that two runs can give

	s->extra_frames += speed - 1;
	if (s->extra_frames >= 1)
	{
		s->extra_frames -= 1;
		if (ent->client->next_fire_frame > level.framenum)
			ent->client->next_fire_frame--;
		return 2;
	}
	if (s->extra_frames <= -1)
	{
		s->extra_frames += 1;
		if (ent->client->next_fire_frame > level.framenum)
			ent->client->next_fire_frame++;
		return 0;
	}
	return 1;
}

/*
======================================================================
RECOIL

Each shot raises the view a bit and it comes back on its own: a burst climbs until what a shot adds is what comes back in the
meantime (2.6 times the kick for 10 shots per second), and whoever pulls the mouse down keeps it on the target. The next shot
goes where the view is, so what he sees is what he hits. Bots do not have it: they would not correct it.

The original D-Day had one for each weapon and D-Day Chile (cvar chile) left it out of most of them.
======================================================================
*/

// his weapon has a kick in the table: the code of the weapon does not add its own
qboolean Recoil_On (edict_t *ent)
{
	const float	*n = Gun_Numbers (ent);

	return (n && !ent->ai && n[GUN_KICK] > 0 && recoil->value > 0 && Gun_InHand (ent));
}

// also for the weapons with the kick of D-Day, in g_weapon.c
float Gun_Steady (edict_t *ent)
{
	float	f = Gun_InHand (ent) ? 1 - Soldier_UpgradeGain (UP_HANDLING, Soldier_Upgrade (ent, UP_HANDLING)) : 1;

	return (f > 0.2f) ? f : 0.2f;
}

// never faster than without aiming
float Gun_AimWalk (edict_t *ent)
{
	float	f = Gun_InHand (ent) ? 1 + Soldier_UpgradeGain (UP_HANDLING, Soldier_Upgrade (ent, UP_HANDLING)) : 1;

	return (f < TRUESIGHT_FACTOR) ? f : TRUESIGHT_FACTOR;
}

void Recoil_Shot (edict_t *ent)
{
	soldier_t	*s = Soldier_Get (ent);
	float		kick, side;

	if (!Recoil_On (ent))
		return;

	kick = Gun_Numbers (ent)[GUN_KICK] * recoil->value * Gun_Steady (ent);
	if (!ent->client->aim)
		kick *= 1.25f;
	if (ent->stanceflags == STANCE_DUCK)
		kick *= 0.8f;
	else if (ent->stanceflags == STANCE_CRAWL)
		kick *= 0.6f;
	side = crandom () * kick * 0.35f;

	s->recoil[PITCH] -= kick;
	s->recoil[YAW] += side;
	ent->client->kick_angles[PITCH] -= kick;
	ent->client->kick_angles[YAW] += side;
}

// at the end of each server frame, when the kicks of the view have been sent and cleared
void Recoil_Frame (edict_t *ent)
{
	soldier_t	*s = Soldier_Get (ent);
	int			i;

	if (!s->recoil[PITCH] && !s->recoil[YAW])
		return;
	for (i = PITCH; i <= YAW; i++)
	{
		s->recoil[i] *= recoil_back->value;
		if (!Soldier_InPlay (ent) || fabs (s->recoil[i]) < 0.1f)
			s->recoil[i] = 0;
		ent->client->kick_angles[i] = s->recoil[i];
	}
}

// splash of a rocket on a player; radius is the one for him
float Gun_Splash (edict_t *attacker, float dist, float radius)
{
	const float	*n = Gun_Numbers (attacker);
	float		damage = n ? n[GUN_DAMAGE] : 180, full = radius * rocket_full->value;

	if (dist <= full)
		return damage;
	return damage * (radius - dist) / (radius - full);
}

// damage of the shots of the weapon, with the upgrade Damage; not the traps or the bleeding
int Soldier_Damage (edict_t *attacker, int damage, int mod)
{
	GunInfo_t	*info;
	const float	*n;
	float		d, f = 1;

	switch (mod)
	{
	case MOD_PISTOL:	case MOD_SHOTGUN:	case MOD_SHOTGUN2:	case MOD_RIFLE:		case MOD_LMG:	case MOD_HMG:
	case MOD_SUBMG:		case MOD_SNIPER:	case MOD_BROWNING:
	case MOD_FIRE_SPLASH:	case MOD_ON_FIRE:	case MOD_FIREBALL:
		n = Gun_Numbers (attacker);
		if (!n || damage <= 0)
			return damage;
		info = FFA_ClassWeapon (attacker)->guninfo;		// the flamethrower has none
		f = n[GUN_DAMAGE] / ((info && info->damage_direct > 0) ? info->damage_direct : 100);
		break;
	case MOD_ROCKET:	case MOD_R_SPLASH:		// Gun_Splash
		break;
	default:
		return damage;
	}

	damage = Talents_FirstBullet (attacker, damage);
	f *= 1.0f + up_damage->value * Soldier_Upgrade (attacker, UP_DAMAGE);
	if (f == 1 || damage <= 0)
		return damage;

	// the decimals are drawn: with little damage per bullet the first points would do nothing
	d = damage * f;
	damage = (int)d;
	if (random() < d - damage)
		damage++;
	return damage;
}
