/*
======================================================================

GEAR: what a soldier wears

Five pieces: helmet, armor, weapon kit, belt and boots. They fall from the players that others kill, at times, and whoever
walks over one takes it: he puts it on if he has none of that kind, or it goes to his backpack. They belong to the soldier,
whatever the class he plays, and stay with him (p_store.c).

Each piece has a quality. Standard has one of the things that its kind can give, in the lower half of its range; Veteran and
Elite have all of them, and more. What each one gives is counted when it is used, never kept anywhere else: nothing stays
after taking a piece off.

  gear				the tab of the panel, or the menu of text

  gear_drop			% of the players killed that leave a piece
  gear_drop_bot		the same for the bots
  gear_time			seconds that it stays on the ground
  gear_quality		"veteran elite": % of each one, the rest are Standard
  gear_sell			credits for a Standard piece; Veteran 3 times that, Elite 6
  gear_<affix>		"min max" of what a piece can give, see affix_info

  damage		less from each hit: bullets, blades, explosions and traps. Never more than gear_most of it, and nothing against fire
				and bleeding, that take a few points many times
  headshot		% of the headshots that the helmet stops. Everybody has the 9% of D-Day: it counts the best of the two
  bleed			% of the wounds that do not bleed
  rounds		more in each magazine. The number is for a magazine of 30 or more; a smaller one gets its part, at least one.
				A launcher has room for one rocket only: one more to carry for every 5
  mags			more magazines when he comes in
  regen			tenths of health every 2 seconds
  speed			% faster

======================================================================
*/

#include "g_local.h"
#include "p_soldier.h"
#include "p_panel.h"

#define GEAR_SOUND		"items/pkup.wav"
#define NO_BLEED_TIME	3.0f	// the wire would try again every second
#define SELL_TIME		4.0f	// seconds to ask for the sale the second time
#define MAX_CREDITS		32000	// as p_moneybag.c

#define KIND(k)			(1 << (k))

const gear_info_t	gear_info[GEAR_KINDS] =
{
	{ "helmet",	"helmet",		"models/gear/helmet/tris.md2" },
	{ "armor",	"armor",		"models/gear/armor/tris.md2" },
	{ "weapon",	"weapon kit",	"models/gear/weapon/tris.md2" },
	{ "belt",	"belt",			"models/gear/belt/tris.md2" },
	{ "boots",	"boots",		"models/gear/boots/tris.md2" },
};

static const char	*quality_name[GEAR_QUALITIES + 1] = { "", "Standard", "Veteran", "Elite" };

static const struct
{
	char	*id;		// for the storage: never change it
	int		kinds;		// that can have it
	char	*range;		// "min max"
	char	*text;		// of the panel
	char	*brief;		// of the menu of text
} affix_info[AFFIX_COUNT] =
{
	{ "damage",		KIND(GEAR_HELMET) | KIND(GEAR_ARMOR),	"1 5",		"-%s damage from each hit",	"-%sdmg" },
	{ "headshot",	KIND(GEAR_HELMET),						"10 33",	"%s%% to stop a headshot",	"%s%%head" },
	{ "bleed",		KIND(GEAR_ARMOR),						"10 33",	"%s%% not to bleed",		"%s%%bleed" },
	{ "rounds",		KIND(GEAR_WEAPON),						"5 15",		NULL,						"+%srds" },
	{ "mags",		KIND(GEAR_WEAPON),						"1 3",		NULL,						"+%smag" },
	{ "regen",		KIND(GEAR_BELT),						"2 10",		"+%s health every 2 s",		"+%shp" },
	{ "speed",		KIND(GEAR_BOOTS),						"1 8",		"+%s%% speed",				"+%s%%spd" },
};

static cvar_t	*gear_drop, *gear_drop_bot, *gear_time, *gear_quality, *gear_sell;
static cvar_t	*gear_most;		// of a hit, the most that it takes away: 0.15 is 15%
static cvar_t	*affix_cvar[AFFIX_COUNT];
static gear_t	ground[MAX_EDICTS];		// the one of each entity that lies there

void Gear_Init (void)
{
	int		i;

	gear_drop = gi.cvar ("gear_drop", "15", 0);
	gear_drop_bot = gi.cvar ("gear_drop_bot", "8", 0);
	gear_time = gi.cvar ("gear_time", "45", 0);
	gear_most = gi.cvar ("gear_most", "0.15", 0);
	gear_quality = gi.cvar ("gear_quality", "25 6", 0);
	gear_sell = gi.cvar ("gear_sell", "3", 0);
	for (i = 0; i < AFFIX_COUNT; i++)
		affix_cvar[i] = gi.cvar (va("gear_%s", affix_info[i].id), affix_info[i].range, 0);
}

void Gear_Precache (void)
{
	int		i;

	for (i = 0; i < GEAR_KINDS; i++)
		gi.modelindex (gear_info[i].model);
	gi.soundindex (GEAR_SOUND);
	for (i = 0; i < game.maxclients; i++)		// the time starts again with each map
	{
		Soldier_Get (&g_edicts[i + 1])->no_bleed = 0;
		Soldier_Get (&g_edicts[i + 1])->full_told = 0;
		Soldier_Get (&g_edicts[i + 1])->sell_end = 0;
	}
}

/*
======================================================================
A PIECE
======================================================================
*/

static void Affix_Range (int affix, int *min, int *max)
{
	if (sscanf (affix_cvar[affix]->string, "%i %i", min, max) != 2 || *min < 1 || *max < *min || *max > 1000)
		sscanf (affix_info[affix].range, "%i %i", min, max);
}

static void Gear_Make (gear_t *g, int kind, int quality)
{
	// the part of the range of each quality
	static const float	from[GEAR_QUALITIES + 1] = { 0, 0, 0.2f, 0.6f }, to[GEAR_QUALITIES + 1] = { 0, 0.5f, 0.75f, 1 };
	int		list[AFFIX_COUNT], count = 0, i, min, max, only;

	memset (g, 0, sizeof(*g));
	g->kind = kind;
	g->quality = quality;
	for (i = 0; i < AFFIX_COUNT; i++)
		if (affix_info[i].kinds & KIND(kind))
			list[count++] = i;

	only = (quality == 1) ? rand () % count : -1;
	for (i = 0; i < count; i++)
	{
		if (only >= 0 && i != only)
			continue;
		Affix_Range (list[i], &min, &max);
		g->affix[list[i]] = min + (int)((max - min) * (from[quality] + random () * (to[quality] - from[quality])) + 0.5f);
	}
}

static int Gear_Quality (void)
{
	float	veteran = 0, elite = 0, r = random () * 100;

	sscanf (gear_quality->string, "%f %f", &veteran, &elite);
	return (r < elite) ? 3 : (r < elite + veteran) ? 2 : 1;
}

// how good it is, from 0 to 1 for each thing that it gives: to compare two of the same kind
static float Gear_Score (const gear_t *g)
{
	float	score = 0;
	int		i, min, max;

	for (i = 0; g->quality && i < AFFIX_COUNT; i++)
	{
		if (!g->affix[i])
			continue;
		Affix_Range (i, &min, &max);
		score += 0.1f + (float)(g->affix[i] - min) / (max - min + 1);
	}
	return score;
}

int Gear_Price (const gear_t *g)
{
	static const int	times[GEAR_QUALITIES + 1] = { 0, 1, 3, 6 };

	return (gear_sell->value > 0) ? (int)gear_sell->value * times[g->quality] : 0;
}

// "Elite helmet"
void Gear_Name (const gear_t *g, char *text, int size)
{
	Com_sprintf (text, size, "%s %s", quality_name[g->quality], gear_info[g->kind].name);
}

// ---- for the storage. The thread of p_store.c also uses these two: nothing of gi here

// "damage 5 headshot 33"
void Gear_Write (const gear_t *g, char *text, int size)
{
	int		i, len = 0;

	text[0] = 0;
	for (i = 0; i < AFFIX_COUNT && len < size - 1; i++)
		if (g->affix[i])
			len += snprintf (text + len, size - len, "%s%s %i", len ? " " : "", affix_info[i].id, g->affix[i]);
}

// false: this build does not know that kind
qboolean Gear_Read (gear_t *g, const char *kind, int quality, const char *affixes)
{
	char	id[32];
	int		i, value, used;

	memset (g, 0, sizeof(*g));
	for (i = 0; i < GEAR_KINDS && strcmp (gear_info[i].id, kind); i++)
		;
	if (i == GEAR_KINDS || quality < 1 || quality > GEAR_QUALITIES)
		return false;
	g->kind = i;
	g->quality = quality;
	for (; sscanf (affixes, "%31s %i%n", id, &value, &used) == 2; affixes += used)
	{
		for (i = 0; i < AFFIX_COUNT; i++)
			if (!strcmp (affix_info[i].id, id))
				g->affix[i] = value;
	}
	return true;
}

// what comes from outside may be edited by hand or from other rules
void Gear_Check (edict_t *ent)
{
	gear_t	*g = Soldier_Get (ent)->gear;
	int		place, i, min, max;

	for (place = 0; place < GEAR_PLACES; place++, g++)
	{
		if (!g->quality)
			continue;
		if (place < GEAR_KINDS && g->kind != place)		// boots on the head
		{
			memset (g, 0, sizeof(*g));
			continue;
		}
		for (i = 0; i < AFFIX_COUNT; i++)
		{
			Affix_Range (i, &min, &max);
			if (!(affix_info[i].kinds & KIND(g->kind)) || g->affix[i] <= 0)
				g->affix[i] = 0;
			else
				g->affix[i] = (g->affix[i] < min) ? min : (g->affix[i] > max) ? max : g->affix[i];
		}
	}
}

/*
======================================================================
WHAT IT GIVES
======================================================================
*/

// of everything that he wears; 0 for bots, observers and the modes without classes
int Gear_Total (edict_t *ent, int affix)
{
	soldier_t	*s;
	int			i, total = 0;

	if (!Soldier_Class (ent))
		return 0;
	s = Soldier_Get (ent);
	for (i = 0; i < GEAR_KINDS; i++)
		if (s->gear[i].quality)
			total += s->gear[i].affix[affix];
	return total;
}

static qboolean Gear_IsLauncher (edict_t *ent)
{
	gitem_t	*weapon = FFA_ClassWeapon (ent);

	return (weapon && weapon->position == LOC_ROCKET);
}

// how many more fit in a magazine of that many, for a piece that says rounds
static int Rounds_Of (int rounds, int magazine)
{
	int		more;

	if (!rounds || magazine < 2)
		return 0;
	if (magazine >= 30)
		return rounds;
	more = (int)((float)rounds * magazine / 30 + 0.5f);
	return (more > 1) ? more : 1;
}

int Gear_Rounds (edict_t *ent, int magazine)
{
	return Rounds_Of (Gear_Total (ent, AFFIX_ROUNDS), magazine);
}

int Gear_Mags (edict_t *ent)
{
	return Gear_Total (ent, AFFIX_MAGS) + (Gear_IsLauncher (ent) ? Gear_Total (ent, AFFIX_ROUNDS) / 5 : 0);
}

// health per second
float Gear_Regen (edict_t *ent)
{
	return Gear_Total (ent, AFFIX_REGEN) * 0.05f;
}

float Gear_Speed (edict_t *ent)
{
	return 1 + Gear_Total (ent, AFFIX_SPEED) * 0.01f;
}

// of 100 headshots, how many his helmet stops. always: the ones that anybody stops
int Gear_Headshot (edict_t *ent, int always)
{
	int		chance = Gear_Total (ent, AFFIX_HEADSHOT);

	return (chance > always) ? chance : always;
}

// what is left of a hit
int Gear_Damage (edict_t *targ, int damage, int mod)
{
	int		less;

	switch (mod)
	{
	case MOD_PISTOL:	case MOD_SHOTGUN:	case MOD_SHOTGUN2:	case MOD_RIFLE:		case MOD_LMG:		case MOD_HMG:
	case MOD_SUBMG:		case MOD_SNIPER:	case MOD_BROWNING:
	case MOD_KNIFE:		case MOD_BAYONET:	case MOD_FISTS:		case MOD_HELMET:	case MOD_BOTTLE:	case MOD_PLONK:
	case MOD_GRENADE:	case MOD_G_SPLASH:	case MOD_ROCKET:	case MOD_R_SPLASH:	case MOD_HANDGRENADE:	case MOD_HG_SPLASH:
	case MOD_HELD_GRENADE:	case MOD_EXPLOSIVE:	case MOD_BARREL:	case MOD_TNT:	case MOD_TNT1:		case MOD_HELD_TNT:
	case MOD_TNT_SPLASH:	case MOD_TNT1_SPLASH:	case MOD_AIRSTRIKE:	case MOD_AIRSTRIKE_SPLASH:
	case MOD_MINE:		case MOD_WIRE:		case MOD_CHARGE:	case MOD_FAKEBAG:	case MOD_BEARTRAP:
		break;
	default:
		return damage;
	}

	less = Gear_Total (targ, AFFIX_DAMAGE);
	if (less > (int)(damage * gear_most->value + 0.5f))
		less = (int)(damage * gear_most->value + 0.5f);
	return (less > 0) ? damage - less : damage;
}

// a wound that would bleed: does his armor stop it? Then nothing makes him bleed for a moment
qboolean Gear_StopsBleeding (edict_t *ent)
{
	soldier_t	*s;
	int			chance = Gear_Total (ent, AFFIX_BLEED);

	if (!chance)
		return false;
	s = Soldier_Get (ent);
	if (level.time < s->no_bleed)
		return true;
	if (rand () % 100 >= chance)
		return false;
	s->no_bleed = level.time + NO_BLEED_TIME;
	safe_cprintf (ent, PRINT_HIGH, "Your armor: the wound does not bleed.\n");
	return true;
}

// ---- in words

static char *Gear_Number (int affix, int n)
{
	return (affix == AFFIX_REGEN) ? va ("%.1f", n * 0.1f) : va ("%i", n);
}

// what one of them gives with the weapon of his class. from lo to hi, when it is not a piece but what one can have
static void Affix_Text (edict_t *ent, int affix, int lo, int hi, qboolean brief, char *text, int size)
{
	const char	*format = brief ? affix_info[affix].brief : affix_info[affix].text;
	const float	*gun = Gun_NumbersOf (FFA_ClassWeapon (ent), ent->client->resp.mos);
	char		number[24], what[40];

	if (affix == AFFIX_ROUNDS || affix == AFFIX_MAGS)
	{
		if (Gear_IsLauncher (ent))
		{
			if (affix == AFFIX_ROUNDS)
			{
				lo /= 5;
				hi /= 5;
			}
			format = brief ? "+%srkt" : (hi == 1) ? "+%s rocket" : "+%s rockets";
		}
		else if (affix == AFFIX_MAGS)
			format = brief ? format : (hi == 1) ? "+%s magazine" : "+%s magazines";
		else
		{
			if (gun)
			{
				lo = Rounds_Of (lo, (int)gun[GUN_ROUNDS]);
				hi = Rounds_Of (hi, (int)gun[GUN_ROUNDS]);
			}
			if (!brief)
			{
				Com_sprintf (what, sizeof(what), "+%%s round%s in each magazine", (hi == 1) ? "" : "s");
				format = what;
			}
		}
	}

	Com_sprintf (number, sizeof(number), "%s", Gear_Number (affix, lo));
	if (hi != lo)
		Com_sprintf (number + strlen (number), sizeof(number) - strlen (number), " to %s", Gear_Number (affix, hi));
	Com_sprintf (text, size, (char *)format, number);
}

// everything that a piece gives, with sep between one and the next
void Gear_Text (edict_t *ent, const gear_t *g, qboolean brief, const char *sep, char *text, int size)
{
	char	one[64];
	int		i, len = 0;

	text[0] = 0;
	for (i = 0; i < AFFIX_COUNT; i++)
	{
		if (!g->affix[i])
			continue;
		Affix_Text (ent, i, g->affix[i], g->affix[i], brief, one, sizeof(one));
		Com_sprintf (text + len, size - len, "%s%s", len ? sep : "", one);
		len = strlen (text);
	}
}

// what a kind can give
void Gear_KindText (edict_t *ent, int kind, const char *sep, char *text, int size)
{
	char	one[64];
	int		i, min, max, len = 0;

	text[0] = 0;
	for (i = 0; i < AFFIX_COUNT; i++)
	{
		if (!(affix_info[i].kinds & KIND(kind)))
			continue;
		Affix_Range (i, &min, &max);
		Affix_Text (ent, i, min, max, false, one, sizeof(one));
		Com_sprintf (text + len, size - len, "%s%s", len ? sep : "", one);
		len = strlen (text);
	}
}

// better than the one of its kind that he wears
qboolean Gear_IsBetter (edict_t *ent, const gear_t *g)
{
	return (Gear_Score (g) > Gear_Score (&Soldier_Get (ent)->gear[g->kind]) + 0.001f);
}

/*
======================================================================
WHAT HE DOES WITH IT
======================================================================
*/

static int Pack_Free (soldier_t *s)
{
	int		i;

	for (i = GEAR_KINDS; i < GEAR_PLACES; i++)
		if (!s->gear[i].quality)
			return i;
	return -1;
}

// a piece of the backpack goes on, in the place of the one that he wears; one that he wears goes to the backpack
qboolean Gear_Use (edict_t *ent, int place, char *why, int size)
{
	soldier_t	*s = Soldier_Get (ent);
	gear_t		moved;
	int			other;

	why[0] = 0;
	if (!Soldier_Class (ent) || place < 0 || place >= GEAR_PLACES || !s->gear[place].quality)
		return false;

	other = (place < GEAR_KINDS) ? Pack_Free (s) : s->gear[place].kind;
	if (other < 0)
	{
		Com_sprintf (why, size, "Your backpack is full.");
		return false;
	}
	moved = s->gear[place];
	s->gear[place] = s->gear[other];
	s->gear[other] = moved;
	s->sell_end = 0;

	Soldier_Refit (ent, Soldier_Skill (ent, SKILL_AID));
	if (other == GEAR_WEAPON && Gear_Mags (ent) && Soldier_MoreMags (ent) > s->mags_given && Soldier_InPlay (ent))
		Com_sprintf (why, size, "The magazines, from your next life.");
	Soldier_Save (ent);
	return true;
}

// only from the backpack, and it has to be asked twice
qboolean Gear_Sell (edict_t *ent, int place, char *why, int size)
{
	soldier_t	*s = Soldier_Get (ent);
	int			price;
	char		name[32];

	why[0] = 0;
	if (!Soldier_Class (ent) || place < GEAR_KINDS || place >= GEAR_PLACES || !s->gear[place].quality)
		return false;

	price = Gear_Price (&s->gear[place]);
	Gear_Name (&s->gear[place], name, sizeof(name));
	if (s->sell_place != place || level.time > s->sell_end || s->sell_end > level.time + SELL_TIME)
	{
		s->sell_place = place;
		s->sell_end = level.time + SELL_TIME;
		Com_sprintf (why, size, "Again to sell it: %i credits.", price);
		return false;
	}

	s->sell_end = 0;
	memset (&s->gear[place], 0, sizeof(s->gear[place]));
	ent->client->pers.credits += price;
	if (ent->client->pers.credits > MAX_CREDITS)
		ent->client->pers.credits = MAX_CREDITS;
	Com_sprintf (why, size, "%s sold: +%i credits.", name, price);
	Soldier_Save (ent);
	return true;
}

// false: he has no room for it
static qboolean Gear_Take (edict_t *ent, const gear_t *g)
{
	soldier_t	*s = Soldier_Get (ent);
	qboolean	wears = !s->gear[g->kind].quality;
	int			place = wears ? g->kind : Pack_Free (s);
	char		name[32], text[128];

	if (place < 0)
		return false;

	s->gear[place] = *g;
	if (wears)
		Soldier_Refit (ent, Soldier_Skill (ent, SKILL_AID));
	else
		s->gear_new = true;

	Gear_Name (g, name, sizeof(name));
	Gear_Text (ent, g, false, "\n", text, sizeof(text));
	if (Panel_HasClient (ent))
		safe_centerprintf (ent, "%s\n%s\n\n%s\n", name, text, wears ? "You are wearing it" : Gear_IsBetter (ent, g) ?
			"Better than yours: {gear}" : "In your backpack: {gear}");
	else
		safe_centerprintf (ent, "%s\n%s\n\n%s\n", name, text, wears ? "You are wearing it" : "In your backpack: type \"gear\"");
	safe_cprintf (ent, PRINT_HIGH, "You take: %s\n", name);
	Soldier_Save (ent);
	return true;
}

/*
======================================================================
ON THE GROUND
======================================================================
*/

static void gear_touch (edict_t *ent, edict_t *other, cplane_t *plane, csurface_t *surf)
{
	soldier_t	*s;

	if (!other->client || other->ai || other == ent->owner || level.time < ent->timestamp + 0.6f)
		return;
	if (!Soldier_InPlay (other) || !Soldier_Class (other))		// bots have no use for it
		return;
	// as the bags: with teams, only the enemies of who died. The team that he had then
	if (Mode_Teams () && ent->obj_owner >= 0 && other->client->resp.team_on->index == ent->obj_owner)
		return;

	if (!Gear_Take (other, &ground[ent - g_edicts]))
	{
		s = Soldier_Get (other);
		if (level.time > s->full_told)
		{
			s->full_told = level.time + 3;
			safe_centerprintf (other, "Your backpack is full\n%s\n", Panel_HasClient (other) ? "{gear}: sell something" : "type \"gear\"");
		}
		return;
	}
	if (death_msg->value == 3)	// as the obituaries: log to the server console
		gi.dprintf ("%s took gear: %s %i\n", other->client->pers.netname, gear_info[ground[ent - g_edicts].kind].id, ground[ent - g_edicts].quality);
	gi.sound (other, CHAN_ITEM, gi.soundindex (GEAR_SOUND), 1, ATTN_NORM, 0);
	G_FreeEdict (ent);
}

static void Gear_Spawn (edict_t *from, const gear_t *g, qboolean his)
{
	edict_t	*ent = G_Spawn ();
	float	yaw = random () * 2 * M_PI;

	ent->classname = "gear";
	ent->owner = his ? NULL : from;
	ent->obj_owner = (!his && from->client->resp.team_on) ? from->client->resp.team_on->index : -1;
	ent->timestamp = level.time;
	ground[ent - g_edicts] = *g;
	ent->movetype = MOVETYPE_TOSS;
	ent->solid = SOLID_TRIGGER;
	// never bigger than the space that he was using, as the bag
	VectorSet (ent->mins, -14, -14, -8);
	VectorSet (ent->maxs, 14, 14, 12);
	gi.setmodel (ent, gear_info[g->kind].model);

	VectorCopy (from->s.origin, ent->s.origin);
	ent->s.origin[2] -= 14;
	ent->s.angles[YAW] = random () * 360;
	ent->s.effects |= EF_ROTATE;
	ent->s.renderfx |= RF_GLOW;
	VectorSet (ent->velocity, 110 * cos (yaw), 110 * sin (yaw), 210);		// away from the bag

	ent->touch = gear_touch;
	ent->think = G_FreeEdict;
	ent->nextthink = level.time + (gear_time->value > 1 ? gear_time->value : 1);
	gi.linkentity (ent);
}

// once per death, from player_die: at times he leaves a piece. Not one of his: nobody loses what he wears
void Gear_Drop (edict_t *self, edict_t *attacker)
{
	gear_t	g;
	float	chance;

	if (!deathmatch->value || !Mode_Classes () || !Mode_Counts () || !gear_drop)
		return;
	if (meansOfDeath == MOD_CHANGETEAM || meansOfDeath == MOD_CHANGETEAM_WOUNDED)
		return;
	if (!attacker || !attacker->client || attacker == self)
		attacker = self->client->last_wound_inflictor;		// he bled out
	if (!attacker || !attacker->client || attacker == self || attacker->ai)
		return;

	chance = self->ai ? gear_drop_bot->value : gear_drop->value;
	if (!self->ai)		// a friend who lets himself be killed is not worth more than a bot
	{
		chance *= Soldier_Worth (attacker, self);
		if (chance < gear_drop_bot->value && gear_drop->value > 0)
			chance = gear_drop_bot->value;
	}
	if (random () * 100 >= chance)
		return;

	Gear_Make (&g, rand () % GEAR_KINDS, Gear_Quality ());
	Gear_Spawn (self, &g, false);
}

// his soldier goes on in another slot
void Gear_NewOwner (edict_t *old, edict_t *ent)
{
	int		i;

	for (i = game.maxclients + 1; i < globals.num_edicts; i++)
		if (g_edicts[i].inuse && g_edicts[i].owner == old && g_edicts[i].touch == gear_touch)
			g_edicts[i].owner = ent;
}

/*
======================================================================
MENU OF TEXT, for the clients that are not ours
======================================================================
*/

#define ROW_WORN	2
#define ROW_PACK	(ROW_WORN + GEAR_KINDS + 1)
#define ROW_CLOSE	(ROW_PACK + GEAR_PACK + 1)

static void Gear_Menu (edict_t *ent, int cur);

static int Row_Place (int row)
{
	return (row >= ROW_PACK) ? row - ROW_PACK + GEAR_KINDS : row - ROW_WORN;
}

static void Gear_MenuUse (edict_t *ent, pmenu_t *p, int row)
{
	char	why[96];

	Gear_Use (ent, Row_Place (row), why, sizeof(why));
	if (why[0])
		safe_cprintf (ent, PRINT_HIGH, "%s\n", why);
	Gear_Menu (ent, row);
}

static void Gear_MenuSell (edict_t *ent, pmenu_t *p, int row)
{
	char	why[96];

	Gear_Sell (ent, Row_Place (row), why, sizeof(why));
	if (why[0])
		safe_cprintf (ent, PRINT_HIGH, "%s\n", why);
	Gear_Menu (ent, row);
}

static void Gear_MenuClose (edict_t *ent, pmenu_t *p, int row)
{
	PMenu_Close (ent);
}

static void Gear_Menu (edict_t *ent, int cur)
{
	soldier_t	*s = Soldier_Get (ent);
	char		text[64];
	int			i, row, used = 0;

	PMenu_Close (ent);
	if (!Soldier_Class (ent))
		return;
	memset (ent->client->menu_cur, 0, sizeof(ent->client->menu_cur));

	client_menu (ent, 0, "*GEAR", PMENU_ALIGN_CENTER, NULL, NULL);
	for (i = 0; i < GEAR_PLACES; i++)
	{
		gear_t	*g = &s->gear[i];

		row = (i < GEAR_KINDS) ? ROW_WORN + i : ROW_PACK + i - GEAR_KINDS;
		if (g->quality)
		{
			used += (i >= GEAR_KINDS);
			Gear_Text (ent, g, true, " ", text, sizeof(text));
			Com_sprintf (s->menu_text[row], 32, "%c%-6.6s %.18s", quality_name[g->quality][0], gear_info[g->kind].id, text);
			client_menu (ent, row, s->menu_text[row], PMENU_ALIGN_LEFT, NULL, Gear_MenuUse);
			ent->client->menu_cur[row].DropFunc = Gear_MenuSell;
		}
		else if (i < GEAR_KINDS)
		{
			Com_sprintf (s->menu_text[row], 32, " %-6.6s -", gear_info[i].id);
			client_menu (ent, row, s->menu_text[row], PMENU_ALIGN_LEFT, NULL, NULL);
		}
	}
	Com_sprintf (s->menu_text[ROW_PACK - 1], 32, "*Backpack %i/%i", used, GEAR_PACK);
	client_menu (ent, ROW_PACK - 1, s->menu_text[ROW_PACK - 1], PMENU_ALIGN_LEFT, NULL, NULL);
	client_menu (ent, ROW_CLOSE, "Close", PMENU_ALIGN_RIGHT, NULL, Gear_MenuClose);
	while (cur < ROW_CLOSE && !ent->client->menu_cur[cur].SelectFunc)		// he has just sold that one
		cur++;

	PMenu_Open (ent, ent->client->menu_cur, cur, MENU_MAX);
}

// "gear": what he wears and his backpack
void Cmd_Gear_f (edict_t *ent)
{
	if (!Soldier_Class (ent))
	{
		safe_cprintf (ent, PRINT_HIGH, "Choose a class first.\n");
		return;
	}
	if (Panel_Toggle (ent, PANEL_GEAR) || Panel_Open (ent, PANEL_GEAR))
		return;
	safe_cprintf (ent, PRINT_HIGH, "ENTER: wear it or take it off. invdrop: sell it, 2 times.\n");
	gi.centerprintf (ent, " ");
	Gear_Menu (ent, ROW_WORN);
}

/*
======================================================================
THE CONSOLE OF THE SERVER

  sv gear <id>										what he has
  sv gear <id> <kind> <1-3 | affix value ...>		gives him one; with "ground" at the end it falls beside him
  sv gear <id> drops <n>							of n players killed, how many leave one, and of which quality
======================================================================
*/

void SVCmd_Gear_f (void)
{
	int			id = atoi (gi.argv(2)), i, n, count[GEAR_QUALITIES + 1] = { 0 };
	edict_t		*ent = &g_edicts[id + 1];
	soldier_t	*s;
	gear_t		g;
	char		text[128];

	if (gi.argc () < 3 || id < 0 || id >= maxclients->value || !ent->inuse || !ent->client || !Soldier_Class (ent))
	{
		gi.dprintf ("Usage: sv gear <player_id> [<helmet|armor|weapon|belt|boots> <1-3 | affix value ...> [ground]]\n");
		return;
	}
	s = Soldier_Get (ent);

	if (!strcmp (gi.argv(3), "clear"))
	{
		memset (s->gear, 0, sizeof(s->gear));
		Soldier_Refit (ent, Soldier_Skill (ent, SKILL_AID));
		Soldier_Save (ent);
	}
	else if (!strcmp (gi.argv(3), "drops"))
	{
		n = atoi (gi.argv(4));
		for (i = 0; i < n && i < 1000000; i++)
			count[(random () * 100 < gear_drop->value) ? Gear_Quality () : 0]++;
		gi.dprintf ("drops: none %i standard %i veteran %i elite %i\n", count[0], count[1], count[2], count[3]);
		return;
	}
	else if (gi.argc () > 3)
	{
		text[0] = 0;
		for (i = 4; i < gi.argc () && strcmp (gi.argv(i), "ground"); i++)
			Com_sprintf (text + strlen (text), sizeof(text) - strlen (text), "%s ", gi.argv(i));
		n = atoi (gi.argv(4));
		if (!Gear_Read (&g, gi.argv(3), (n >= 1 && n <= GEAR_QUALITIES) ? n : 2, n ? "" : text))
		{
			gi.dprintf ("There is no gear of that kind\n");
			return;
		}
		if (n)
			Gear_Make (&g, g.kind, g.quality);
		if (i < gi.argc ())
			Gear_Spawn (ent, &g, true);
		else if (!Gear_Take (ent, &g))
			gi.dprintf ("His backpack is full\n");
	}

	for (i = 0; i < GEAR_PLACES; i++)
	{
		if (!s->gear[i].quality)
			continue;
		Gear_Write (&s->gear[i], text, sizeof(text));
		gi.dprintf ("gear %i %s %i %s\n", i, gear_info[s->gear[i].kind].id, s->gear[i].quality, text);
	}
	for (i = game.maxclients + 1; i < globals.num_edicts; i++)
	{
		edict_t	*e = &g_edicts[i];

		if (e->inuse && e->touch == gear_touch)
			gi.dprintf ("ground %s %i at %i %i %i\n", gear_info[ground[i].kind].id, ground[i].quality, (int)e->s.origin[0],
				(int)e->s.origin[1], (int)e->s.origin[2]);
	}
}
