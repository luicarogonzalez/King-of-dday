// p_death.c: what killed him.
//
// Every hit that a player takes goes to a list (Death_Hit, from T_Damage), the ones in a row of the same enemy, with the
// same and in the same place as one. When he dies it is kept, with who did it, and shown instead of the scores: the tab
// "Death" of the panel of our client (Death_Build in p_panel.c), where it can be read again later, or a text on the
// screen for the others. It does not make him wait: it goes away when he comes in.
//
// cvar: death_report 1 (0: the scores, as always; 2: the text for everybody)

#include "g_local.h"
#include "p_soldier.h"
#include "p_panel.h"
#include "x_fire.h"

#define HITS_KEPT		16
#define HITS_WINDOW		20.0f		// seconds before his death that count
#define HITS_MERGE		1.5f		// between two that are still one
#define HITS_MERGE_SLOW	7.0f		// the same for bleeding and burning
#define UNITS_PER_METER	32

typedef struct
{
	int			count;
	death_hit_t	hit[HITS_KEPT];		// the last one at the end
} hits_t;

static hits_t	hits[MAX_CLIENTS];
static death_t	deaths[MAX_CLIENTS];

static cvar_t	*death_report;

const char	*death_where[WHERE_COUNT] = { "-", "Head", "Chest", "Stomach", "Leg", "Feet" };

static int Death_Slot (edict_t *ent)
{
	return ent - g_edicts - 1;
}

void Death_Init (void)
{
	death_report = gi.cvar ("death_report", "1", 0);
	memset (hits, 0, sizeof(hits));
	memset (deaths, 0, sizeof(deaths));
}

// a new player in this slot
void Death_Clear (edict_t *ent)
{
	memset (&hits[Death_Slot (ent)], 0, sizeof(hits_t));
	memset (&deaths[Death_Slot (ent)], 0, sizeof(death_t));
}

death_t *Death_Last (edict_t *ent)
{
	death_t	*d = &deaths[Death_Slot (ent)];

	return d->count ? d : NULL;
}

static const char *Death_With (int mod, edict_t *by)
{
	switch (mod)
	{
	case MOD_PISTOL:
	case MOD_SHOTGUN:
	case MOD_SHOTGUN2:
	case MOD_RIFLE:
	case MOD_LMG:
	case MOD_HMG:
	case MOD_SUBMG:
	case MOD_SNIPER:
	case MOD_BROWNING:
		if (by && by->client && by->client->turret)
			return "Machine gun";
		return (by && by->client && by->client->pers.weapon) ? by->client->pers.weapon->pickup_name : "Bullet";
	case MOD_KNIFE:				return "Knife";
	case MOD_FISTS:				return "Fists";
	case MOD_BAYONET:			return "Bayonet";
	case MOD_HELMET:			return "Helmet";
	case MOD_BOTTLE:			return "Bottle";
	case MOD_PLONK:				return "Landed on you";
	case MOD_GRENADE:
	case MOD_G_SPLASH:
	case MOD_HANDGRENADE:
	case MOD_HG_SPLASH:
	case MOD_HELD_GRENADE:		return "Grenade";
	case MOD_ROCKET:
	case MOD_R_SPLASH:			return "Rocket";
	case MOD_TNT:
	case MOD_TNT1:
	case MOD_HELD_TNT:
	case MOD_TNT_SPLASH:
	case MOD_TNT1_SPLASH:		return "TNT";
	case MOD_CHARGE:			return "TNT charge";
	case MOD_MINE:				return "Landmine";
	case MOD_WIRE:				return "Barbed wire";
	case MOD_BEARTRAP:			return "Bear trap";
	case MOD_FAKEBAG:			return "Trap bag";
	case MOD_AIRSTRIKE:
	case MOD_AIRSTRIKE_SPLASH:	return "Airstrike";
	case MOD_FIRE:
	case MOD_FIRE_SPLASH:
	case MOD_ON_FIRE:
	case MOD_FIREBALL:			return "Fire";
	case MOD_WOUND:				return "Bleeding";
	case MOD_TANKHIT:			return "Fuel tank";
	case MOD_FALLING:			return "Fall";
	case MOD_WATER:				return "Drowning";
	case MOD_SLIME:
	case MOD_LAVA:				return "Burns";
	case MOD_CRUSH:				return "Crushed";
	case MOD_EXPLOSIVE:
	case MOD_BARREL:
	case MOD_BOMB:				return "Explosion";
	}
	return "The map";
}

static int Death_Where (int mod, int location)
{
	switch (location)
	{
	case HEAD_WOUND:	return WHERE_HEAD;
	case CHEST_WOUND:	return WHERE_CHEST;
	case STOMACH_WOUND:	return WHERE_STOMACH;
	case LEG_WOUND:		return WHERE_LEG;
	case FEET_WOUND:	return WHERE_FEET;
	}
	return (mod == MOD_BEARTRAP) ? WHERE_LEG : WHERE_NONE;
}

// from T_Damage, before the health goes down. location: what Damage_Loc said; damage 0 with helmet: it stopped the shot
void Death_Hit (edict_t *ent, edict_t *by, int mod, int location, int damage, qboolean helmet)
{
	hits_t		*h = &hits[Death_Slot (ent)];
	death_hit_t	one, *last;
	float		merge;
	int			i;

	if ((damage <= 0 && !helmet) || ent->deadflag || ent->health <= 0)
		return;
	// what he threw or left, not the player
	if (by && !by->client && by->owner && by->owner->client)
		by = by->owner;

	memset (&one, 0, sizeof(one));
	one.mod = mod & ~MOD_FRIENDLY_FIRE;
	one.where = Death_Where (one.mod, location);
	one.helmet = helmet;
	one.by = (by && by->client) ? Death_Slot (by) : -1;
	one.times = 1;
	one.damage = helmet ? 0 : (damage > Soldier_MaxHealth (ent)) ? Soldier_MaxHealth (ent) : damage;	// a headshot is a hundred times
	one.health = ent->health;
	one.first = one.time = level.time;
	Com_sprintf (one.with, sizeof(one.with), "%s", Death_With (one.mod, by));
	Com_sprintf (one.name, sizeof(one.name), "%s", (one.by < 0) ? "" : (by == ent) ? "You" : by->client->pers.netname);

	// the time starts again in each map
	if (h->count && h->hit[h->count - 1].time > level.time)
		h->count = 0;

	merge = (one.mod == MOD_WOUND || !strcmp (one.with, "Fire")) ? HITS_MERGE_SLOW : HITS_MERGE;
	for (i = h->count - 1; i >= 0; i--)
	{
		last = &h->hit[i];
		if (last->by != one.by || last->where != one.where || last->helmet != helmet || last->time < level.time - merge ||
			strcmp (last->with, one.with) || strcmp (last->name, one.name))
			continue;
		one.times += last->times;
		one.damage += last->damage;
		one.health = last->health;
		one.first = last->first;
		break;
	}
	if (i < 0 && h->count == HITS_KEPT)
		i = 0;							// no room: without the oldest
	if (i >= 0)
	{
		memmove (&h->hit[i], &h->hit[i + 1], (h->count - 1 - i) * sizeof(one));
		h->count--;
	}
	h->hit[h->count++] = one;
}

// health that one took from the other since the other came in
static int Death_Taken (edict_t *from, edict_t *by)
{
	hits_t	*h = &hits[Death_Slot (from)];
	int		i, sum = 0;

	for (i = 0; i < h->count; i++)
		if (h->hit[i].by == Death_Slot (by) && h->hit[i].time <= level.time)
			sum += h->hit[i].damage;
	return sum;
}

static void Death_Killer (edict_t *ent, edict_t *killer, death_t *d)
{
	vec3_t	dist;

	d->killer = true;
	Com_sprintf (d->name, sizeof(d->name), "%s", killer->client->pers.netname);
	d->level = Soldier_Level (killer);
	if (killer->client->resp.team_on && killer->client->resp.mos > NONE && killer->client->resp.mos < MAX_MOS &&
		killer->client->resp.team_on->mos[killer->client->resp.mos])
		Com_sprintf (d->mos, sizeof(d->mos), "%s", killer->client->resp.team_on->mos[killer->client->resp.mos]->name);
	Panel_Look (killer, d->skin, sizeof(d->skin), d->hands, sizeof(d->hands));
	d->health = (killer->health > 0 && !killer->deadflag) ? killer->health : 0;
	d->max_health = Soldier_MaxHealth (killer);
	d->back = Death_Taken (killer, ent);
	VectorSubtract (ent->s.origin, killer->s.origin, dist);
	d->meters = (int)(VectorLength (dist) / UNITS_PER_METER + 0.5f);
}

// a text for the clients that are not ours, in the panel of the scores (320 x 332, dark from x 23 to 297 and from y 28 to 270)
#define TEXT_Y		-46
#define TEXT_X		40

static void Death_Text (edict_t *ent, death_t *d)
{
	static char	*where[WHERE_COUNT] = { "-", "head", "chest", "stomach", "leg", "feet" };
	char		string[1000], row[128], text[40];
	int			i, y = TEXT_Y + 84;

	Com_sprintf (text, sizeof(text), d->killer ? "KILLED BY %.15s" : "YOU DIED", d->name);
	Com_sprintf (string, sizeof(string), "xv 0 yv %d picn " FFA_PIC_SCORE " xv %d yv %d string2 \"%s\" ",
		TEXT_Y, 160 - 4 * (int)strlen (text), TEXT_Y + 30, text);
	if (d->killer)
	{
		Com_sprintf (text, sizeof(text), "Level %i %.16s", d->level, d->mos);
		Com_sprintf (row, sizeof(row), "xv %d yv %d string \"%s\" ", 160 - 4 * (int)strlen (text), TEXT_Y + 42, text);
		strcat (string, row);
		Com_sprintf (text, sizeof(text), "%i of %i health left", d->health, d->max_health);
		Com_sprintf (row, sizeof(row), "xv %d yv %d string \"%s\" ", 160 - 4 * (int)strlen (text), TEXT_Y + 52, text);
		strcat (string, row);
	}
	Com_sprintf (row, sizeof(row), "xv %d yv %d string2 \"Before Hit by        Where Dmg\" ", TEXT_X, TEXT_Y + 70);
	strcat (string, row);

	// two lines for each one: they are 30 letters
	for (i = 0; i < d->count; i++, y += 22)
	{
		death_hit_t	*h = &d->hit[i];

		Com_sprintf (text, sizeof(text), (h->times > 1) ? "%.18s x%i" : "%.18s", h->with, h->times);
		Com_sprintf (row, sizeof(row), "yv %d %s \"%4.1fs %-11.11s %7s %4i\" yv %d string \"      %s\" ", y, i ? "string" : "string2",
			d->time - h->time, h->name[0] ? h->name : "-", h->helmet ? "helmet" : where[h->where], h->damage, y + 9, text);
		if (strlen (string) + strlen (row) >= sizeof(string))
			break;
		strcat (string, row);
	}

	ent->client->layout_type = SHOW_DEATH;
	gi.WriteByte (svc_layout);
	gi.WriteString (string);
	gi.unicast (ent, true);
}

// from player_die: keeps what happened, and shows it. false: the scores go there, as always
qboolean Death_Show (edict_t *ent, edict_t *killer)
{
	hits_t		*h = &hits[Death_Slot (ent)];
	death_t		*d = &deaths[Death_Slot (ent)];
	int			i, mod = meansOfDeath & ~MOD_FRIENDLY_FIRE;
	qboolean	tell = (!ent->ai && h->count && Mode_Classes () && !level.intermissiontime && mod != MOD_SUICIDE &&
		mod != MOD_CHANGETEAM && mod != MOD_CHANGETEAM_WOUNDED && mod != MOD_PENALTY && mod != MOD_SPAWNCAMP);

	if (tell)
	{
		// whoever gets the kill (Killed in g_combat.c)
		if (killer && !killer->client && killer->owner && killer->owner->client)
			killer = killer->owner;
		if (!killer || !killer->client || killer == ent)
			killer = ent->client->last_wound_inflictor;

		memset (d, 0, sizeof(*d));
		d->time = level.time;
		for (i = h->count - 1; i >= 0 && d->count < DEATH_HITS; i--)
			if (h->hit[i].time <= level.time && h->hit[i].time > level.time - HITS_WINDOW)
				d->hit[d->count++] = h->hit[i];
		if (killer && killer->inuse && killer->client && killer != ent)
			Death_Killer (ent, killer, d);
	}
	h->count = 0;
	if (!tell || !d->count || (death_report && !death_report->value) || ent->client->menu)
		return false;

	if ((death_report && death_report->value == 2) || !Panel_OpenDeath (ent))
		Death_Text (ent, d);
	return true;
}
