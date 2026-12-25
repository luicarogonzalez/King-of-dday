/*
======================================================================

SOLDIER: experience, levels and skills

Every class of a player has its own level, as a character of Vortex: experience comes from kills. The progress is
linear: each level gives some health (level_health) over the one of the class (p_talents.c), one skill point and one point for the weapon of the class, and
every two levels one talent point. There are fewer points than ranks, so a player has to choose. He can always take them back
and put them somewhere else: the ones of skills and of the weapon cost credits (respec_cost), and never in the middle of a
fight (respec_wait).

  skills			menu to spend the points

======================================================================
*/

#include "g_local.h"
#include "p_soldier.h"
#include "p_panel.h"
#include "x_fire.h"

static soldier_t	soldiers[MAX_CLIENTS];

cvar_t			*burn_time;
static cvar_t	*xp_repeat_time, *xp_kill, *xp_kill_bot, *xp_base, *xp_step, *level_max, *level_health;
static cvar_t	*up_damage, *up_firerate, *up_reload, *up_noise, *up_handling;
static cvar_t	*regen_health, *loot_ammo;
static cvar_t	*save_interval, *respec_wait, *respec_cost, *respec_cost_talent, *respec_undo;

const soldier_info_t	skill_info[SKILL_COUNT] =
{
	{ "mines",		"Landmines",	"command \"mine\". More at once and less wait. Crawling does not set them off." },
	{ "wire",		"Barbed wire",	"command \"wire\". Hurts, holds and leaves the enemy bleeding. Explosives clear it." },
	{ "mud",		"Mud",			"command \"mud\". Whoever steps on it moves very slowly." },
	{ "hedgehog",	"Hedgehog",		"command \"hedgehog\". Blocks the way and the bullets until it is destroyed." },
	{ "charge",		"TNT charge",	"command \"c4\": on a wall or on the floor. It goes off when you type \"detonate\"." },
	{ "beartrap",	"Bear trap",	"command \"beartrap\". Bites, holds for some seconds and leaves the enemy bleeding." },
	{ "fakebag",	"Trap bag",		"command \"fakebag\". As the bag of a dead player, but it blows up. A shot sets it off." },
	{ "smoke",		"Smoke grenade",	"command \"smoke\". A cloud that nobody sees through." },
	{ "stamina",	"Stamina",		"+10 maximum stamina and +15% recovery per rank." },
	{ "aid",		"First aid",	"\"bandage\" takes less time and gives back 5 health per rank." },
	{ "ammo",		"Ammo pouch",	"+1 magazine per rank." },
	{ "regen",		"Recovery",		"Health comes back by itself, 1 every 10 seconds per rank, 10 ranks. Not while you bleed or burn." },
	{ "loot",		"Looting",		"Each bag of a dead player also gives ammo, up to what you come in with." },
};

const soldier_info_t	upgrade_info[UPGRADE_COUNT] =
{
	{ "damage",		"Damage",		NULL },
	{ "firerate",	"Fire rate",	NULL },
	{ "reload",		"Reload speed",	NULL },
	{ "noise",		"Silencer",		NULL },
	{ "handling",	"Handling",		NULL },		// recoil, time to aim, and speed while aiming
};

static void (*engine_sound) (edict_t *ent, int channel, int soundindex, float volume, float attenuation, float timeofs);
static void Soldier_Sound (edict_t *ent, int channel, int soundindex, float volume, float attenuation, float timeofs);

void Soldier_Init (void)
{
	xp_kill = gi.cvar ("xp_kill", "100", 0);			// a player of your level
	xp_kill_bot = gi.cvar ("xp_kill_bot", "40", 0);
	burn_time = gi.cvar ("burn_time", "8", 0);			// seconds that a player burns, see x_fire.h
	xp_repeat_time = gi.cvar ("xp_repeat_time", "180", 0);	// seconds without killing somebody to be worth all again
	xp_base = gi.cvar ("xp_base", "1000", 0);			// cost of the first level...
	xp_step = gi.cvar ("xp_step", "1000", 0);			// ...and what each next one adds
	level_max = gi.cvar ("level_max", "20", 0);
	level_health = gi.cvar ("level_health", "2", 0);
	regen_health = gi.cvar ("regen_health", "0.1", 0);	// per second, for each point of Recovery
	loot_ammo = gi.cvar ("loot_ammo", "0.2", 0);		// of the magazines of his weapon, for each bag and point of Looting
	save_interval = gi.cvar ("save_interval", "60", 0);	// seconds; 0 = only when he dies, goes up a level, leaves...

	respec_wait = gi.cvar ("respec_wait", "10", 0);		// seconds without firing or losing health to take a point back; 0 = always
	respec_cost = gi.cvar ("respec_cost", "10", 0);		// credits to take back a point of a skill or of the weapon: the bag of a player
	respec_cost_talent = gi.cvar ("respec_cost_talent", "0", 0);
	respec_undo = gi.cvar ("respec_undo", "30", 0);		// seconds that a point just put comes back for nothing: he pressed the wrong one

	// what each point of the weapon gives, as a fraction
	up_damage = gi.cvar ("up_damage", "0.01", 0);
	up_firerate = gi.cvar ("up_firerate", "0.02", 0);
	up_reload = gi.cvar ("up_reload", "0.03", 0);
	up_noise = gi.cvar ("up_noise", "0.05", 0);
	up_handling = gi.cvar ("up_handling", "0.05", 0);

	memset (soldiers, 0, sizeof(soldiers));
	Guns_Init ();
	Traps_Init ();
	Blood_Init ();
	Smoke_Init ();
	Gear_Init ();
	Death_Init ();
	Spree_Init ();
	Talents_Init ();
	Store_Init ();

	// every shot goes through gi.sound: the silencer is applied there and not in each weapon
	if (gi.sound != Soldier_Sound)
	{
		engine_sound = gi.sound;
		gi.sound = Soldier_Sound;
	}
}

void Soldier_Precache (void)
{
	Traps_Precache ();
	Smoke_Precache ();
	Gear_Precache ();
	gi.soundindex ("misc/secret.wav");
}

soldier_t *Soldier_Get (edict_t *ent)
{
	return &soldiers[ent - g_edicts - 1];
}

// progress of the class he is playing; NULL for bots, observers and the modes without classes
soldier_class_t *Soldier_Class (edict_t *ent)
{
	soldier_t	*s;

	if (!ent || !ent->client || ent->ai || !Mode_Classes ())
		return NULL;

	s = Soldier_Get (ent);
	if (!s->loaded || ent->client->resp.mos <= NONE || ent->client->resp.mos >= MAX_MOS)
		return NULL;

	return &s->mos[ent->client->resp.mos];
}

int Soldier_Skill (edict_t *ent, int skill)
{
	soldier_class_t	*c = Soldier_Class (ent);

	return c ? c->skill[skill] : 0;
}

int Soldier_Level (edict_t *ent)
{
	soldier_class_t	*c = Soldier_Class (ent);

	return c ? c->level : 0;
}

int Soldier_Upgrade (edict_t *ent, int upgrade)
{
	soldier_class_t	*c = Soldier_Class (ent);

	return c ? c->upgrade[upgrade] : 0;
}

// the flamethrower has no recoil and is not aimed
qboolean Soldier_UpgradeWorks (edict_t *ent, int upgrade)
{
	gitem_t	*weapon = FFA_ClassWeapon (ent);

	return (upgrade != UP_HANDLING || !weapon || weapon->position != LOC_FLAME);
}

int Soldier_MaxHealth (edict_t *ent)
{
	return Class_StartHealth (ent) + (int)(level_health->value * Soldier_Level (ent));
}

// the health that he has, or would have, with another class
int Soldier_HealthAs (edict_t *ent, int mos)
{
	return Class_Health (mos) + (int)(level_health->value * Soldier_Get (ent)->mos[mos].level);
}

int Soldier_WeaponPoints (soldier_class_t *c)
{
	int		i, points = c->level;

	for (i = 0; i < UPGRADE_COUNT; i++)
		points -= c->upgrade[i];

	return points;
}

int Soldier_Points (soldier_class_t *c)
{
	int		i, points = c->level;

	for (i = 0; i < SKILL_COUNT; i++)
		points -= c->skill[i];

	return points;
}

int Soldier_TalentPoints (soldier_class_t *c)
{
	int		i, points = c->level / 2;

	for (i = 0; i < TALENTS_PER_CLASS; i++)
		points -= c->talent[i];

	return points;
}

int Soldier_LevelMax (void)
{
	return (int)level_max->value;
}

int Soldier_LevelCost (int lvl)
{
	int		cost = (int)(xp_base->value + xp_step->value * lvl);

	return (cost > 1) ? cost : 1;
}

/*
======================================================================
LOAD AND SAVE
======================================================================
*/

// the name of a player can have anything: only letters and numbers go to the file name, the rest as _xx
static void Soldier_Key (char *name, char *key, int size)
{
	int		n = 0;

	for (; *name && n < size - 4; name++)
	{
		int		c = (byte)*name;

		if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
			key[n++] = c;
		else if (c >= 'A' && c <= 'Z')
			key[n++] = c + 'a' - 'A';
		else
			n += sprintf (key + n, "_%02x", c);
	}
	key[n] = 0;
}

void Soldier_Save (edict_t *ent)
{
	soldier_t	*s;

	if (!ent->client || ent->ai)
		return;

	s = Soldier_Get (ent);
	if (!s->loaded || s->guest)
		return;

	Store_Save (ent, s);
	memcpy (s->saved, s->mos, sizeof(s->saved));
	memcpy (s->saved_gear, s->gear, sizeof(s->saved_gear));
	s->saved_credits = ent->client->pers.credits;
	s->saved_at = Soldier_Clock ();
}

void Soldier_SaveAll (void)
{
	int		i;

	for (i = 1; i <= game.maxclients; i++)
	{
		if (g_edicts[i].inuse && g_edicts[i].client)
			Soldier_Save (&g_edicts[i]);
	}
}

static int	clock_frames;		// level.time starts again with each map

int Soldier_Clock (void)
{
	return (int)(clock_frames * FRAMETIME);
}

int Soldier_Seconds (soldier_t *s)
{
	return s->seconds + Soldier_Clock () - s->since;
}

// if the server crashes nobody loses more than save_interval. One player per frame, and only if he has something new
void Soldier_RunFrame (void)
{
	int		i, now;

	clock_frames++;
	now = Soldier_Clock ();
	Store_RunFrame ();
	if (save_interval->value < 1)
		return;

	for (i = 0; i < game.maxclients; i++)
	{
		soldier_t	*s = &soldiers[i];
		edict_t		*ent = &g_edicts[i + 1];

		if (!s->loaded || s->guest || !ent->inuse || now - s->saved_at < (int)save_interval->value)
			continue;

		s->saved_at = now;
		if (s->saved_credits != ent->client->pers.credits || memcmp (s->saved, s->mos, sizeof(s->saved)) ||
			memcmp (s->saved_gear, s->gear, sizeof(s->saved_gear)))
		{
			Soldier_Save (ent);
			return;
		}
	}
}

// a new player in this slot
void Soldier_Clear (edict_t *ent)
{
	memset (Soldier_Get (ent), 0, sizeof(soldier_t));
}

int Soldier_RankMax (point_kind_t kind, int n)
{
	if (kind == POINT_SKILL)
		return (n == SKILL_REGEN) ? SKILL_REGEN_MAX : SKILL_MAX;
	return (kind == POINT_UPGRADE) ? UPGRADE_MAX : TALENT_MAX;
}

static void Soldier_Limit (soldier_class_t *c, point_kind_t kind)
{
	int		i, count, *ranks = Soldier_Ranks (c, kind, &count);

	for (i = 0; i < count; i++)
	{
		if (ranks[i] < 0)
			ranks[i] = 0;
		if (ranks[i] > Soldier_RankMax (kind, i))
			ranks[i] = Soldier_RankMax (kind, i);
	}
}

// what comes from outside may be edited by hand or from other rules: with more ranks than points he spends them again
static void Soldier_Check (soldier_class_t *c)
{
	if (c->xp < 0)
		c->xp = 0;
	if (c->level < 0)
		c->level = 0;

	Soldier_Limit (c, POINT_SKILL);
	Soldier_Limit (c, POINT_UPGRADE);
	Soldier_Limit (c, POINT_TALENT);

	if (Soldier_Points (c) < 0)
		memset (c->skill, 0, sizeof(c->skill));
	if (Soldier_WeaponPoints (c) < 0)
		memset (c->upgrade, 0, sizeof(c->upgrade));
	if (Soldier_TalentPoints (c) < 0)
		memset (c->talent, 0, sizeof(c->talent));
}

// his soldier goes on in the slot of ent: the connection of before is over, usually a client that crashed. He was just
// saved and loaded from there, so nothing of this slot can be saved again
static void Soldier_HandOver (edict_t *old, edict_t *ent)
{
	soldier_t	*s = Soldier_Get (old);
	int			i;

	Traps_Remove (old);
	memset (s, 0, sizeof(*s));
	s->loaded = s->guest = true;		// so that it is not loaded again until he is out
	old->client->pers.credits = 0;

	// he cannot take his own bag from the other slot either
	for (i = game.maxclients + 1; i < globals.num_edicts; i++)
	{
		if (g_edicts[i].inuse && g_edicts[i].owner == old && g_edicts[i].classname && !strcmp (g_edicts[i].classname, "moneybag"))
			g_edicts[i].owner = ent;
	}
	Gear_NewOwner (old, ent);

	if (old->inuse)
		safe_cprintf (old, PRINT_HIGH, "Your soldier came in from another connection.\n");
	gi.AddCommandString (va ("kick %i\n", (int)(old - g_edicts) - 1));
	gi.dprintf ("%s takes over his soldier from slot %i\n", ent->client->pers.netname, (int)(old - g_edicts) - 1);
	safe_cprintf (ent, PRINT_HIGH, "Your soldier was still in the game from another connection. It goes on here.\n");
}

// once per connection, when he enters the game
void Soldier_Load (edict_t *ent)
{
	soldier_t		*s = Soldier_Get (ent);
	edict_t			*old = NULL;
	store_result_t	result;
	int				i;

	if (s->loaded || ent->ai)
		return;

	memset (s, 0, sizeof(*s));
	Soldier_Key (ent->client->pers.netname, s->key, sizeof(s->key));
	s->loaded = true;

	for (i = 0; i < game.maxclients; i++)
	{
		if (&soldiers[i] != s && soldiers[i].loaded && !soldiers[i].guest && !strcmp (soldiers[i].key, s->key))
			old = &g_edicts[i + 1];
	}
	if (!s->key[0] || (old && old->inuse && !Store_Passwords ()))
	{
		s->guest = true;
		safe_cprintf (ent, PRINT_HIGH, "This name is already playing: your progress will NOT be saved.\n");
		return;
	}

	// still in another slot: with the right password it goes on from what he has there, not from his last save
	if (old && Store_Passwords ())
		Soldier_Save (old);

	// if it is there but cannot be read, playing as a guest does not write over it
	result = Store_Load (ent, s);
	if (result != STORE_LOADED && result != STORE_NEW)
	{
		memset (s->mos, 0, sizeof(s->mos));
		memset (s->gear, 0, sizeof(s->gear));
		ent->client->pers.credits = 0;
		s->guest = true;
		if (result == STORE_ERROR)
			safe_cprintf (ent, PRINT_HIGH, "Your progress could not be loaded: this game will NOT be saved.\nWait a little and type \"reconnect\" to try again.\n");
		return;
	}

	if (old && Store_Passwords ())
		Soldier_HandOver (old, ent);

	memcpy (s->saved, s->mos, sizeof(s->saved));
	memcpy (s->saved_gear, s->gear, sizeof(s->saved_gear));
	s->saved_credits = ent->client->pers.credits;
	s->saved_at = Soldier_Clock ();

	for (i = 1; i < MAX_MOS; i++)
		Soldier_Check (&s->mos[i]);
	Gear_Check (ent);
	if (ent->client->pers.credits < 0)
		ent->client->pers.credits = 0;
}

/*
======================================================================
EXPERIENCE
======================================================================
*/

void Soldier_AddXP (edict_t *ent, int amount)
{
	soldier_class_t	*c = Soldier_Class (ent);
	int				gained = 0;

	if (!c || amount <= 0)
		return;

	safe_cprintf (ent, PRINT_HIGH, "+%i XP\n", amount);

	if (c->level >= (int)level_max->value)
		return;

	c->xp += amount;
	while (c->level < (int)level_max->value && c->xp >= Soldier_LevelCost (c->level))
	{
		c->xp -= Soldier_LevelCost (c->level);
		c->level++;
		gained++;
	}
	if (c->level >= (int)level_max->value)
		c->xp = 0;

	if (gained)
	{
		ent->max_health = Soldier_MaxHealth (ent);
		if (ent->health > 0)
			ent->health += (int)(level_health->value * gained);
		if (ent->health > ent->max_health)
			ent->health = ent->max_health;

		gi.sound (ent, CHAN_ITEM, gi.soundindex ("misc/secret.wav"), 1, ATTN_NORM, 0);
		if (Panel_HasClient (ent))		// the points are in the tabs of the panel, and it may be open
			safe_centerprintf (ent, "LEVEL %i\nYou have new points: {soldier}\n", c->level);	// the client puts its key
		else
			safe_centerprintf (ent, "LEVEL %i\n\nSkill points: %i\nWeapon points: %i\nTalent points: %i\n\ntype \"skills\"\n", c->level,
				Soldier_Points (c), Soldier_WeaponPoints (c), Soldier_TalentPoints (c));
		safe_bprintf (PRINT_HIGH, "%s is now a level %i %s.\n", ent->client->pers.netname, c->level,
			ent->client->resp.team_on->mos[ent->client->resp.mos]->name);
		if (Soldier_Get (ent)->guest)
			safe_cprintf (ent, PRINT_HIGH, "You are a guest: this level will NOT be saved.\n");
		Soldier_Save (ent);
	}
}

static float Kills_Worth (int count)
{
	return (count <= 2) ? 1.0f : (count == 3) ? 0.75f : (count == 4) ? 0.5f : 0;
}

// how much a person is worth: less each time he is killed again soon after, so that a friend (or a second window) who
// lets himself be killed gives no more than a bot
static float Soldier_Repeated (edict_t *killer, edict_t *victim)
{
	soldier_t	*s = Soldier_Get (killer);
	char		*key = Soldier_Get (victim)->key;
	int			i, slot = 0;

	for (i = 0; i < 8; i++)
	{
		if (s->victims[i].time > level.time)		// the time starts again in each map
			s->victims[i].time = 0;
		if (!strcmp (s->victims[i].key, key) && s->victims[i].count)
			break;
		if (s->victims[i].time < s->victims[slot].time)
			slot = i;
	}

	if (i == 8)
	{
		i = slot;
		Com_sprintf (s->victims[i].key, sizeof(s->victims[i].key), "%s", key);
		s->victims[i].count = 0;
	}
	else if (level.time - s->victims[i].time > xp_repeat_time->value)
		s->victims[i].count = 0;

	s->victims[i].time = level.time;
	s->victims[i].count++;

	return Kills_Worth (s->victims[i].count);
}

// the same after Soldier_Kill, without counting another one
float Soldier_Worth (edict_t *killer, edict_t *victim)
{
	soldier_t	*s = Soldier_Get (killer);
	int			i;

	for (i = 0; i < 8; i++)
	{
		if (!strcmp (s->victims[i].key, Soldier_Get (victim)->key))
			return Kills_Worth (s->victims[i].count);
	}
	return 1;
}

// a kill: worth more against somebody of a higher level, less against a lower one
void Soldier_Kill (edict_t *killer, edict_t *victim)
{
	soldier_class_t	*c;
	int				xp;

	if (!killer || !killer->client || killer == victim)
		return;

	Spree_End (victim, killer);
	Spree_Kill (killer, victim);
	c = Soldier_Class (killer);
	if (c)
		c->kills++;

	if (victim->ai)
		xp = (int)xp_kill_bot->value;
	else
	{
		float	f = 1.0f + 0.1f * (Soldier_Level (victim) - Soldier_Level (killer));

		if (f < 0.5f)
			f = 0.5f;
		if (f > 2.0f)
			f = 2.0f;
		xp = (int)(xp_kill->value * f * Soldier_Repeated (killer, victim));
		if (xp < (int)xp_kill_bot->value)
			xp = (int)xp_kill_bot->value;
	}
	Talents_Kill (killer, victim);
	Soldier_AddXP (killer, xp);
}

void Soldier_Death (edict_t *ent)
{
	soldier_class_t	*c = Soldier_Class (ent);

	if (c && meansOfDeath != MOD_CHANGETEAM && Mode_Counts ())
		c->deaths++;
	Spree_End (ent, NULL);
	Soldier_Save (ent);
}

/*
======================================================================
POINTS

They can be put and taken back at any time, so nothing that they gave may stay after they are gone, and nothing may be
filled by taking a point out and putting it in again:
- the traps that are over the new maximum leave, and the wait of the next one is never shorter than with the new ranks
- stamina and health go down to the new maximum; the new point only raises it
- the magazines of Ammo pouch and of the gear are given when he comes in. A rank less takes one of them, and only the ones that
  he gave back come again with the next rank
- the bandage starts again when First aid changes, and the speed is counted again
======================================================================
*/

qboolean Soldier_InPlay (edict_t *ent)
{
	return (ent->health > 0 && !ent->deadflag && !ent->flyingnun && !ent->client->limbo_mode);
}

int Soldier_PointsLeft (soldier_class_t *c, point_kind_t kind)
{
	return (kind == POINT_SKILL) ? Soldier_Points (c) : (kind == POINT_UPGRADE) ? Soldier_WeaponPoints (c) : Soldier_TalentPoints (c);
}

int *Soldier_Ranks (soldier_class_t *c, point_kind_t kind, int *count)
{
	*count = (kind == POINT_SKILL) ? SKILL_COUNT : (kind == POINT_UPGRADE) ? UPGRADE_COUNT : TALENTS_PER_CLASS;
	return (kind == POINT_SKILL) ? c->skill : (kind == POINT_UPGRADE) ? c->upgrade : c->talent;
}

// dead, watching, in the warmup or between two maps there is no fight to change for
int Soldier_RespecWait (edict_t *ent)
{
	soldier_t	*s = Soldier_Get (ent);
	float		last = (s->last_hurt > s->last_shot) ? s->last_hurt : s->last_shot;
	float		left = last + respec_wait->value - level.time;

	if (!Soldier_InPlay (ent) || level.intermissiontime || !Mode_Counts ())
		return 0;
	if (last <= 0 || last > level.time || left <= 0)	// the time starts again in each map
		return 0;
	return (int)ceil (left);
}

static int *Soldier_Fresh (edict_t *ent, point_kind_t kind)
{
	soldier_t	*s = Soldier_Get (ent);

	if (level.time < s->fresh_time || level.time > s->fresh_time + respec_undo->value)	// (the time starts again in each map)
		memset (s->fresh, 0, sizeof(s->fresh));
	return s->fresh[kind];
}

int Soldier_PointCost (edict_t *ent, point_kind_t kind, int n)
{
	soldier_class_t	*c = Soldier_Class (ent);
	int				*fresh = Soldier_Fresh (ent, kind), *ranks, count, i, pay = 0;
	int				cost = (int)((kind == POINT_TALENT) ? respec_cost_talent->value : respec_cost->value);

	if (!c || cost <= 0)
		return 0;
	ranks = Soldier_Ranks (c, kind, &count);
	if (n >= 0)
		return (n < count && fresh[n] < 1) ? cost : 0;
	for (i = 0; i < count; i++)
		if (ranks[i] > fresh[i])
			pay += ranks[i] - fresh[i];
	return pay * cost;
}

// false: he cannot pay it
static qboolean Soldier_CanPay (edict_t *ent, int cost, char *why, int size)
{
	if (cost <= ent->client->pers.credits)
		return true;
	Com_sprintf (why, size, "It costs %i credits, you have %i.", cost, ent->client->pers.credits);
	return false;
}

int Soldier_MoreMags (edict_t *ent)
{
	return Soldier_Skill (ent, SKILL_AMMO) + Gear_Mags (ent);
}

void Soldier_Refit (edict_t *ent, int old_aid)
{
	soldier_t	*s = Soldier_Get (ent);
	int			more;

	Traps_Refit (ent);
	if (!Soldier_InPlay (ent))
		return;		// the rest is made when he comes in

	if (Soldier_Skill (ent, SKILL_AID) != old_aid)
		Traps_StopBandage (ent);
	if (ent->client->jump_stamina > Soldier_MaxStamina (ent))
		ent->client->jump_stamina = Soldier_MaxStamina (ent);
	ent->max_health = Soldier_MaxHealth (ent);
	if (ent->health > ent->max_health)
		ent->health = ent->max_health;

	if (s->mag_item)
	{
		int		*mags = &ent->client->pers.inventory[s->mag_item];

		// what came later than him gives nothing until his next life, so it takes nothing when it goes either
		more = Soldier_MoreMags (ent);
		if (more > s->mags_given)
			more = s->mags_given;
		more -= s->mags_more;
		s->mags_more += more;
		if (more > s->mags_back)
			more = s->mags_back;
		if (more < -*mags)
			more = -*mags;
		*mags += more;
		s->mags_back -= more;
	}
	WeighPlayer (ent);
}

qboolean Soldier_ChangePoint (edict_t *ent, point_kind_t kind, int n, int add, char *why, int size)
{
	static char		*kind_name[POINT_KINDS] = { "skill", "weapon", "talent" };
	soldier_class_t	*c = Soldier_Class (ent);
	int				*ranks, *fresh, count, wait, aid, cost = 0;
	char			*name;

	why[0] = 0;
	if (!c)
		return false;
	ranks = Soldier_Ranks (c, kind, &count);
	if (n < 0 || n >= count)
		return false;
	name = (kind == POINT_SKILL) ? skill_info[n].name : (kind == POINT_UPGRADE) ? upgrade_info[n].name :
		talent_info[ent->client->resp.mos][n].name;
	if (!name)
		return false;

	if (add > 0 && ranks[n] >= Soldier_RankMax (kind, n))
		Com_sprintf (why, size, "%s is at its maximum.", name);
	else if (add > 0 && kind == POINT_UPGRADE && !Soldier_UpgradeWorks (ent, n))
		Com_sprintf (why, size, "%s does nothing with your weapon.", name);
	else if (add > 0 && Soldier_PointsLeft (c, kind) < 1)
		Com_sprintf (why, size, "You have no %s points: one %s.", kind_name[kind], (kind == POINT_TALENT) ? "every two levels" : "each level");
	else if (add < 0 && ranks[n] < 1)
		Com_sprintf (why, size, "%s has no points.", name);
	else if (add < 0 && (wait = Soldier_RespecWait (ent)) > 0)
		Com_sprintf (why, size, "Points back in %i s, out of the fight.", wait);
	else if (add < 0)
		Soldier_CanPay (ent, cost = Soldier_PointCost (ent, kind, n), why, size);
	if (why[0])
		return false;

	ent->client->pers.credits -= cost;
	fresh = Soldier_Fresh (ent, kind);
	if (add > 0)
	{
		fresh[n]++;
		Soldier_Get (ent)->fresh_time = level.time;
	}
	else if (fresh[n] > 0)
		fresh[n]--;

	aid = c->skill[SKILL_AID];
	ranks[n] += (add > 0) ? 1 : -1;
	Soldier_Refit (ent, aid);
	Soldier_Save (ent);
	return true;
}

qboolean Soldier_ResetPoints (edict_t *ent, point_kind_t kind, char *why, int size)
{
	soldier_class_t	*c = Soldier_Class (ent);
	int				*ranks, count, wait, i, spent = 0, aid, cost;

	why[0] = 0;
	if (!c)
		return false;
	ranks = Soldier_Ranks (c, kind, &count);
	for (i = 0; i < count; i++)
		spent += ranks[i];
	if (!spent)
		return false;
	if ((wait = Soldier_RespecWait (ent)) > 0)
	{
		Com_sprintf (why, size, "Points back in %i s, out of the fight.", wait);
		return false;
	}
	cost = Soldier_PointCost (ent, kind, -1);
	if (!Soldier_CanPay (ent, cost, why, size))
		return false;
	ent->client->pers.credits -= cost;
	memset (Soldier_Fresh (ent, kind), 0, sizeof(Soldier_Get (ent)->fresh[kind]));

	aid = c->skill[SKILL_AID];
	memset (ranks, 0, count * sizeof(*ranks));
	Soldier_Refit (ent, aid);
	Soldier_Save (ent);
	return true;
}

// magazines in the bag of a dead player for that rank, at least one
static int Loot_Mags (edict_t *ent, int rank)
{
	const float	*n = Gun_NumbersOf (FFA_ClassWeapon (ent), ent->client->resp.mos);

	return rank ? (int)ceil (loot_ammo->value * rank * (n ? n[GUN_MAGS] : 5) - 0.001) : 0;
}

void Soldier_Loot (edict_t *ent)
{
	soldier_t	*s = Soldier_Get (ent);
	int			rank = Soldier_Skill (ent, SKILL_LOOT), *mags, more;

	if (!rank || !s->mag_item)
		return;
	mags = &ent->client->pers.inventory[s->mag_item];
	more = s->mag_base + Soldier_MoreMags (ent) - *mags;
	if (more > Loot_Mags (ent, rank))
		more = Loot_Mags (ent, rank);
	if (more < 1)
		return;
	*mags += more;
	safe_cprintf (ent, PRINT_HIGH, "+%i magazine%s\n", more, (more == 1) ? "" : "s");
	WeighPlayer (ent);
}

// what a rank gives, in a few letters
void Soldier_SkillText (edict_t *ent, int skill, int rank, char *text, int size)
{
	if (skill == SKILL_STAMINA)
		Com_sprintf (text, size, "%i, +%i%% faster", JUMP_MAX + 10 * rank, 15 * rank);
	else if (skill == SKILL_REGEN)
		Com_sprintf (text, size, "%.1f health a second", regen_health->value * rank);
	else if (skill == SKILL_AMMO)
		Com_sprintf (text, size, "+%i magazine%s", rank, (rank == 1) ? "" : "s");
	else if (skill == SKILL_LOOT)
		Com_sprintf (text, size, "+%i mag%s a bag", Loot_Mags (ent, rank), (Loot_Mags (ent, rank) == 1) ? "" : "s");
	else
		Traps_SkillText (ent, skill, rank, text, size);
}

float Soldier_UpgradeGain (int upgrade, int rank)
{
	cvar_t	*gain = (upgrade == UP_DAMAGE) ? up_damage : (upgrade == UP_FIRERATE) ? up_firerate : (upgrade == UP_RELOAD) ? up_reload :
		(upgrade == UP_NOISE) ? up_noise : up_handling;

	return gain->value * rank;
}

void Soldier_UpgradeText (int upgrade, int rank, char *text, int size)
{
	Com_sprintf (text, size, "%s%i%%", (upgrade == UP_NOISE && rank) ? "-" : "+", (int)(Soldier_UpgradeGain (upgrade, rank) * 100 + 0.5));
}

// the magazines of his weapon when he comes in
void Soldier_GiveMagazines (edict_t *ent, gitem_t *ammo, int mags)
{
	soldier_t	*s = Soldier_Get (ent);
	int			*n = &ent->client->pers.inventory[ITEM_INDEX(ammo)];

	*n = 0;			// a match of teams begins with the players alive: what they had is not added
	if (mags > 0)
		Add_Ammo (ent, ammo, mags);
	s->mag_base = *n;
	s->mags_given = s->mags_more = Soldier_MoreMags (ent);
	*n += s->mags_given;		// over the limit of Add_Ammo, which many classes already reach
	s->mag_item = ITEM_INDEX(ammo);
	s->mags_back = 0;
	s->last_shot = s->last_hurt = 0;		// the fight of his last life is over: a moment ago he was dead and could move his points
}

/*
======================================================================
MENU
======================================================================
*/

#define ROW_SKILLS		5
#define ROW_UPGRADES	(ROW_SKILLS + SKILL_COUNT + 2)
#define ROW_TALENTS		(ROW_UPGRADES + UPGRADE_COUNT + 1)

static void Soldier_Menu (edict_t *ent, int cur);

static void Soldier_MenuPoint (edict_t *ent, int choice, int add)
{
	int		row = choice - ROW_SKILLS;
	char	why[128];

	if (!Soldier_Class (ent))
	{
		PMenu_Close (ent);
		return;
	}

	if (row >= 0 && row < SKILL_COUNT)
	{
		if (Soldier_ChangePoint (ent, POINT_SKILL, row, add, why, sizeof(why)))
			safe_cprintf (ent, PRINT_HIGH, "%s %i: %s\n", skill_info[row].name, Soldier_Skill (ent, row), skill_info[row].help);
	}
	else
		Soldier_ChangePoint (ent, POINT_UPGRADE, choice - ROW_UPGRADES, add, why, sizeof(why));
	if (why[0])
		safe_cprintf (ent, PRINT_HIGH, "%s\n", why);

	Soldier_Menu (ent, choice);
}

static void Soldier_MenuSelect (edict_t *ent, pmenu_t *p, int choice)
{
	Soldier_MenuPoint (ent, choice, Soldier_Get (ent)->menu_take ? -1 : 1);
}

static void Soldier_MenuDrop (edict_t *ent, pmenu_t *p, int choice)
{
	Soldier_MenuPoint (ent, choice, -1);
}

static void Soldier_MenuWay (edict_t *ent, pmenu_t *p, int choice)
{
	Soldier_Get (ent)->menu_take = !Soldier_Get (ent)->menu_take;
	Soldier_Menu (ent, choice);
}

static void Soldier_MenuReset (edict_t *ent, pmenu_t *p, int choice)
{
	char	why[128];

	if (!Soldier_ResetPoints (ent, (p->arg == upgrade_info) ? POINT_UPGRADE : POINT_SKILL, why, sizeof(why)) && why[0])
		safe_cprintf (ent, PRINT_HIGH, "%s\n", why);
	if (Soldier_Class (ent))
		Soldier_Menu (ent, choice);
	else
		PMenu_Close (ent);
}

static void Soldier_MenuTalents (edict_t *ent, pmenu_t *p, int choice)
{
	Talents_Menu (ent);
}

static void Soldier_MenuClose (edict_t *ent, pmenu_t *p, int choice)
{
	PMenu_Close (ent);
}

static void Soldier_Menu (edict_t *ent, int cur)
{
	soldier_t		*s = Soldier_Get (ent);
	soldier_class_t	*c = Soldier_Class (ent);
	gitem_t			*weapon = FFA_ClassWeapon (ent);
	cvar_t			*gain[UPGRADE_COUNT];
	int				i;

	gain[UP_DAMAGE] = up_damage;
	gain[UP_FIRERATE] = up_firerate;
	gain[UP_RELOAD] = up_reload;
	gain[UP_NOISE] = up_noise;
	gain[UP_HANDLING] = up_handling;

	PMenu_Close (ent);
	memset (ent->client->menu_cur, 0, sizeof(ent->client->menu_cur));

	Com_sprintf (s->menu_text[0], 32, "*%.12s LEVEL %i", ent->client->resp.team_on->mos[ent->client->resp.mos]->name, c->level);
	client_menu (ent, 1, s->menu_text[0], PMENU_ALIGN_CENTER, NULL, NULL);
	if (c->level >= (int)level_max->value)
		Com_sprintf (s->menu_text[1], 32, "Maximum level");
	else
		Com_sprintf (s->menu_text[1], 32, "XP %i / %i", c->xp, Soldier_LevelCost (c->level));
	client_menu (ent, 2, s->menu_text[1], PMENU_ALIGN_CENTER, NULL, NULL);
	Com_sprintf (s->menu_text[2], 32, "*Skills: %i point%s", Soldier_Points (c), (Soldier_Points (c) == 1) ? "" : "s");
	client_menu (ent, ROW_SKILLS - 1, s->menu_text[2], PMENU_ALIGN_LEFT, NULL, NULL);

	for (i = 0; i < SKILL_COUNT; i++)
	{
		Com_sprintf (s->menu_text[ROW_SKILLS + i], 32, "%-13s %i/%i", skill_info[i].name, c->skill[i], Soldier_RankMax (POINT_SKILL, i));
		client_menu (ent, ROW_SKILLS + i, s->menu_text[ROW_SKILLS + i], PMENU_ALIGN_LEFT, NULL, Soldier_MenuSelect);
		ent->client->menu_cur[ROW_SKILLS + i].DropFunc = Soldier_MenuDrop;
	}

	Com_sprintf (s->menu_text[3], 32, "*%.13s: %i point%s", weapon ? weapon->pickup_name : "Weapon", Soldier_WeaponPoints (c),
		(Soldier_WeaponPoints (c) == 1) ? "" : "s");
	client_menu (ent, ROW_UPGRADES - 1, s->menu_text[3], PMENU_ALIGN_LEFT, NULL, NULL);
	for (i = 0; i < UPGRADE_COUNT; i++)
	{
		Com_sprintf (s->menu_text[ROW_UPGRADES + i], 32, "%-12s %2i +%i%%", upgrade_info[i].name, c->upgrade[i],
			(int)(gain[i]->value * c->upgrade[i] * 100 + 0.5));
		client_menu (ent, ROW_UPGRADES + i, s->menu_text[ROW_UPGRADES + i], PMENU_ALIGN_LEFT, NULL, Soldier_MenuSelect);
		ent->client->menu_cur[ROW_UPGRADES + i].DropFunc = Soldier_MenuDrop;
	}
	Com_sprintf (s->menu_text[4], 32, "Talents: %i point%s", Soldier_TalentPoints (c), (Soldier_TalentPoints (c) == 1) ? "" : "s");
	client_menu (ent, ROW_TALENTS, s->menu_text[4], PMENU_ALIGN_LEFT, NULL, Soldier_MenuTalents);
	client_menu (ent, ROW_TALENTS + 1, s->menu_take ? "ENTER: takes a point back" : "ENTER: adds a point", PMENU_ALIGN_LEFT, NULL, Soldier_MenuWay);
	Com_sprintf (s->menu_text[ROW_TALENTS + 2], 32, "All skills back: %i cr", Soldier_PointCost (ent, POINT_SKILL, -1));
	client_menu (ent, ROW_TALENTS + 2, s->menu_text[ROW_TALENTS + 2], PMENU_ALIGN_LEFT, (void *)skill_info, Soldier_MenuReset);
	Com_sprintf (s->menu_text[ROW_TALENTS + 3], 32, "The weapon back: %i cr", Soldier_PointCost (ent, POINT_UPGRADE, -1));
	client_menu (ent, ROW_TALENTS + 3, s->menu_text[ROW_TALENTS + 3], PMENU_ALIGN_LEFT, (void *)upgrade_info, Soldier_MenuReset);
	client_menu (ent, ROW_TALENTS + 4, "Close", PMENU_ALIGN_RIGHT, NULL, Soldier_MenuClose);	// no line about the keys: it has to fit in 1024 bytes

	PMenu_Open (ent, ent->client->menu_cur, cur, MENU_MAX);
}

// "soldier": opens his sheet, or closes the panel that is open. "soldier show" only opens it
void Cmd_Soldier_f (edict_t *ent)
{
	qboolean	show = !strcmp (gi.argv (1), "show");

	if (!show && Panel_Toggle (ent, PANEL_LAST))
		return;
	if (Panel_Open (ent, PANEL_SOLDIER))
		return;
	Cmd_Skills_f (ent);		// the menu of text has his level and his experience
}

// the bar of the experience of our client. In the numbers over 31, that travel only to the clients that have them
void Soldier_HudStats (edict_t *ent)
{
	soldier_class_t	*c = Panel_HasClient (ent) ? Soldier_Class (ent) : NULL;
	int				cost = c ? Soldier_LevelCost (c->level) : 0, xp = c ? c->xp : 0;

	if (c && c->level >= Soldier_LevelMax ())
		cost = -1;
	for (; cost > 32000; cost /= 2)		// a short
		xp /= 2;
	ent->client->ps.stats[STAT_XP] = xp;
	ent->client->ps.stats[STAT_XP_LEVEL] = cost;		// 0 = no bar, -1 = the last level
}

// the first time that he comes in to play
void Soldier_Tell (edict_t *ent)
{
	soldier_t	*s = Soldier_Get (ent);

	if (s->told || !Panel_HasClient (ent) || !Soldier_Class (ent))
		return;
	s->told = true;
	safe_centerprintf (ent, "{soldier}: your soldier, experience and skills\n");
}

void Cmd_Skills_f (edict_t *ent)
{
	if (!Soldier_Class (ent))
	{
		safe_cprintf (ent, PRINT_HIGH, "Choose a class first.\n");
		return;
	}
	if (Panel_Toggle (ent, PANEL_SKILLS) || Panel_Open (ent, PANEL_SKILLS))
		return;
	gi.centerprintf (ent, " ");		// the message of the new level would stay over the menu
	Soldier_Menu (ent, ROW_SKILLS);
}

void Soldier_Disconnect (edict_t *ent)
{
	Soldier_Save (ent);
	Traps_Remove (ent);
	Soldier_Clear (ent);
}

/*
======================================================================
HOOKS
======================================================================
*/

// upgrade Silencer: the weapon sounds lower and from less distance
static void Soldier_Sound (edict_t *ent, int channel, int soundindex, float volume, float attenuation, float timeofs)
{
	if ((channel & 7) == CHAN_WEAPON && ent && ent->client && ent->inuse)
	{
		float	quiet = up_noise->value * Soldier_Upgrade (ent, UP_NOISE);

		if (quiet > 0)
		{
			volume *= (quiet < 0.9f) ? 1 - quiet : 0.1f;
			attenuation *= 1 + 2 * quiet;
			if (attenuation > 3.9f)		// it travels in a byte
				attenuation = 3.9f;
		}
	}
	engine_sound (ent, channel, soundindex, volume, attenuation, timeofs);
}

float Soldier_MaxStamina (edict_t *ent)
{
	return JUMP_MAX + 10 * Soldier_Skill (ent, SKILL_STAMINA);
}

// the skill Recovery, the belt and what the Medic has for free. Little, but always: also in the middle of a fight. The bleeding has to be bandaged first
static void Soldier_Regen (edict_t *ent)
{
	soldier_t	*s = Soldier_Get (ent);
	float		health = regen_health->value * Soldier_Skill (ent, SKILL_REGEN) + Gear_Regen (ent) + Class_Regen (ent);	// per second

	if (health <= 0 || !Soldier_InPlay (ent) || ent->health >= Soldier_MaxHealth (ent))
	{
		s->skill_regen = 0;
		return;
	}
	if ((ent->wound_location & (WIRE_WOUND | CHEST_WOUND | FEET_WOUND)) || ent->burnout)
		return;
	s->skill_regen += health * FRAMETIME;
	if (s->skill_regen >= 1)
	{
		s->skill_regen -= 1;
		ent->health++;
		Soldier_Healed (ent);
	}
}

void Soldier_Think (edict_t *ent)
{
	// a press of the button shorter than a frame is not in buttons, but the weapon does fire
	if (Soldier_InPlay (ent) && ((ent->client->buttons & BUTTON_ATTACK) || ent->client->weaponstate == WEAPON_FIRING))
		Soldier_Get (ent)->last_shot = level.time;
	Traps_Think (ent);
	Blood_Think (ent);
	Talents_Think (ent);
	Soldier_Regen (ent);
	Spree_Think (ent);
}

// with all his health back nobody has a part in his next death
void Soldier_Healed (edict_t *ent)
{
	if (ent->health >= Soldier_MaxHealth (ent) && !ent->wound_location && !ent->die_time)
		ent->client->last_wound_inflictor = NULL;
}

// he leaves (observer, disconnect) with somebody after him: the one who wounded him gets the kill
void Soldier_Escape (edict_t *ent)
{
	edict_t	*by = ent->client->last_wound_inflictor;

	if (!Mode_Classes () || !Mode_Counts () || level.intermissiontime)
		return;
	if (ent->health < 1 || ent->deadflag || ent->flyingnun || ent->client->limbo_mode || !ent->client->resp.team_on)
		return;
	if (!by || by == ent || !by->inuse || !by->client || ent->health >= Soldier_MaxHealth (ent))
		return;
	if (level.time > Soldier_Get (ent)->last_hurt + 15)
		return;

	T_Damage (ent, by, by, vec3_origin, ent->s.origin, vec3_origin, ent->health + 999, 0,
		DAMAGE_NO_PROTECTION | DAMAGE_NO_KNOCKBACK, MOD_WOUND);
}

// the class changes: nothing of the old one goes on
void Soldier_NewClass (edict_t *ent)
{
	memset (Soldier_Get (ent)->fresh, 0, sizeof(Soldier_Get (ent)->fresh));
	Traps_Remove (ent);
	if (ent->client->menu)
		PMenu_Close (ent);
}

// the server closes
void Soldier_Shutdown (void)
{
	Soldier_SaveAll ();
	Store_Shutdown ();
}

// sv soldier <id>: what the tests need to know
void Soldier_Print (edict_t *ent)
{
	soldier_class_t	*c = Soldier_Class (ent);
	int				i;

	gi.dprintf ("%s: health %i/%i wounds %i stamina %i/%i credits %i origin %i %i %i speed %i respec %i heal %i mags %i+%i\n", ent->client->pers.netname,
		ent->health, Soldier_MaxHealth (ent), ent->wound_location, (int)ent->client->jump_stamina, (int)Soldier_MaxStamina (ent),
		ent->client->pers.credits, (int)ent->s.origin[0], (int)ent->s.origin[1], (int)ent->s.origin[2], (int)VectorLength (ent->velocity),
		Soldier_RespecWait (ent), Traps_CanHeal (ent) ? Traps_HealWait (ent) : -1,
		ent->client->pers.inventory[Soldier_Get (ent)->mag_item], Soldier_Get (ent)->mags_back);
	if (!c)
		return;

	gi.dprintf ("  class %i level %i xp %i points %i/%i/%i kills %i deaths %i%s\n ", ent->client->resp.mos, c->level, c->xp,
		Soldier_Points (c), Soldier_WeaponPoints (c), Soldier_TalentPoints (c), c->kills, c->deaths,
		Soldier_Get (ent)->guest ? " guest" : "");
	for (i = 0; i < SKILL_COUNT; i++)
		gi.dprintf (" %s %i", skill_info[i].id, c->skill[i]);
	for (i = 0; i < UPGRADE_COUNT; i++)
		gi.dprintf (" %s %i", upgrade_info[i].id, c->upgrade[i]);
	for (i = 0; i < TALENTS_PER_CLASS; i++)
		if (talent_info[ent->client->resp.mos][i].id)
			gi.dprintf (" %s %i", talent_info[ent->client->resp.mos][i].id, c->talent[i]);
	gi.dprintf ("\n");
}
