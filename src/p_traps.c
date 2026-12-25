/*
======================================================================

TRAPS, BLEEDING AND BANDAGES

Seven skills lay something on the ground, in front of the player. They last a while, each player has a few at once
(a new one replaces his oldest) and leave with him. Their owner and his team do not set them off.

  mine				explodes under whoever steps on it; crawling over it is safe
  wire				barbed wire: hurts, holds and leaves a wound that bleeds until it is bandaged
  mud				slows down
  hedgehog			the steel crosses of the beaches: blocks the way and the bullets, for everybody
  c4				a charge of TNT, on the wall that he is looking at or on the floor. It waits for him:
  detonate			sets off all of his that are near enough. A bullet of anybody also does
  beartrap			bites whoever steps on it, holds him where he is for some seconds and leaves him bleeding
  fakebag			looks as the bag of a dead player (p_moneybag.c) and blows up when somebody takes it, or with a shot
  smoke				throws a smoke grenade (p_smoke.c)
  bandage			stops the bleeding: everybody can, standing still (faster with First aid). The Medic also gets
					health with it, wounded or not, but only himself and once in a while

======================================================================
*/

#include "g_local.h"
#include "p_soldier.h"
#include "p_panel.h"

#define MINE_MODEL		"models/objects/landmine/tris.md2"
#define WIRE_MODEL		"models/objects/barbwire/tris.md2"
#define MUD_MODEL		"models/objects/mud/tris.md2"
#define HEDGEHOG_MODEL	"models/objects/hedgehog/tris.md2"
#define CHARGE_MODEL	"models/objects/tnt/tris.md2"
#define MINE_ARM_TIME	2.0f	// seconds before a new mine goes off
#define WIRE_HALF_LEN	36
#define WIRE_HALF_WIDTH	13
#define MUD_HALF		42
#define MUD_HALF_MIN	12		// the room that its middle needs
#define HEDGEHOG_HALF	24		// a multiple of 8: the engine sends the size of the solid things to the clients in steps of 8
#define BEARTRAP_MODEL	"models/objects/beartrap/tris.md2"
#define BAG_MODEL		"models/items/moneybag/tris.md2"	// the same one, turning as the real ones
#define BEARTRAP_ARM	1.0f
#define FAKEBAG_ARM		1.5f
#define CHARGE_HALF		8		// from its middle to the wall
#define CHARGE_REACH	72
#define CHARGE_STEP		0.1f	// between one and the next: they go off in a row
#define BLEED_TIME		2.0f	// seconds between two losses of health
#define TRAP_EDICT_MARGIN	128		// free entities that must be left to lay a trap
#define BOT_BANDAGE		10.0f	// the bots do not know the command: seconds they bleed

static cvar_t	*mine_damage, *mine_radius, *mine_time, *mine_delay;
static cvar_t	*wire_damage, *wire_bleed, *wire_speed, *wire_time, *wire_delay, *bandage_time;
static cvar_t	*mud_speed, *mud_time, *mud_delay;
static cvar_t	*hedgehog_health, *hedgehog_time, *hedgehog_delay;
static cvar_t	*c4_damage, *c4_radius, *c4_range, *c4_arm, *c4_time, *c4_delay;
static cvar_t	*beartrap_damage, *beartrap_hold, *beartrap_rest, *beartrap_time, *beartrap_delay;
static cvar_t	*fakebag_damage, *fakebag_radius, *fakebag_time, *fakebag_delay;
static cvar_t	*trap_spawn_dist;
static cvar_t	*medic_heal, *medic_heal_wait;

// by the number of their skill
static char		*trap_class[] = { "landmine", "barbwire", "mud", "hedgehog", "charge", "beartrap", "fakebag", "smokenade" };
static cvar_t	**trap_delay[] = { &mine_delay, &wire_delay, &mud_delay, &hedgehog_delay, &c4_delay, &beartrap_delay, &fakebag_delay, &smoke_delay };
#define TRAP_KINDS	(sizeof(trap_class) / sizeof(trap_class[0]))

void Traps_Init (void)
{
	mine_damage = gi.cvar ("mine_damage", "130", 0);
	mine_radius = gi.cvar ("mine_radius", "130", 0);
	mine_time = gi.cvar ("mine_time", "120", 0);		// seconds on the ground
	mine_delay = gi.cvar ("mine_delay", "30", 0);		// seconds between two, at rank 1

	wire_damage = gi.cvar ("wire_damage", "35", 0);
	wire_bleed = gi.cvar ("wire_bleed", "4", 0);
	wire_speed = gi.cvar ("wire_speed", "70", 0);		// maximum inside it. Under 65 the friction of the floor leaves only 25
	wire_time = gi.cvar ("wire_time", "90", 0);
	wire_delay = gi.cvar ("wire_delay", "25", 0);
	bandage_time = gi.cvar ("bandage_time", "4", 0);

	mud_speed = gi.cvar ("mud_speed", "90", 0);			// maximum speed inside it
	mud_time = gi.cvar ("mud_time", "60", 0);
	mud_delay = gi.cvar ("mud_delay", "20", 0);

	hedgehog_health = gi.cvar ("hedgehog_health", "400", 0);
	hedgehog_time = gi.cvar ("hedgehog_time", "90", 0);
	hedgehog_delay = gi.cvar ("hedgehog_delay", "30", 0);

	c4_damage = gi.cvar ("c4_damage", "170", 0);
	c4_radius = gi.cvar ("c4_radius", "190", 0);
	c4_range = gi.cvar ("c4_range", "1500", 0);			// farther than this from his charge the detonator does nothing. 0 = no limit
	c4_arm = gi.cvar ("c4_arm", "1", 0);				// seconds before a new one can go off: it is not a grenade
	c4_time = gi.cvar ("c4_time", "180", 0);
	c4_delay = gi.cvar ("c4_delay", "35", 0);

	beartrap_damage = gi.cvar ("beartrap_damage", "35", 0);
	beartrap_hold = gi.cvar ("beartrap_hold", "3", 0);		// seconds that he cannot move
	beartrap_rest = gi.cvar ("beartrap_rest", "3", 0);		// seconds after that without another one taking him
	beartrap_time = gi.cvar ("beartrap_time", "120", 0);
	beartrap_delay = gi.cvar ("beartrap_delay", "30", 0);

	fakebag_damage = gi.cvar ("fakebag_damage", "140", 0);
	fakebag_radius = gi.cvar ("fakebag_radius", "120", 0);
	fakebag_time = gi.cvar ("fakebag_time", "90", 0);
	fakebag_delay = gi.cvar ("fakebag_delay", "35", 0);

	trap_spawn_dist = gi.cvar ("trap_spawn_dist", "80", 0);	// no traps nearer than this to a spawn point

	medic_heal = gi.cvar ("medic_heal", "50", 0);			// health that the Medic gives himself with a bandage. 0 = none
	medic_heal_wait = gi.cvar ("medic_heal_wait", "20", 0);	// seconds between two
}

void Traps_Reset (edict_t *ent)
{
	soldier_t	*s = Soldier_Get (ent);

	memset (s->next_trap, 0, sizeof(s->next_trap));
	memset (s->laid, 0, sizeof(s->laid));
	s->next_heal = s->next_lay = s->bandage_end = s->next_bleed = s->bleed_since = s->slow_time = s->slow_max = 0;
	s->trap_rest = 0;
	s->bleed_by = NULL;
}

// at the start of each level
void Traps_Precache (void)
{
	int		i;

	// the time starts again from 0 and these are times of the level before
	for (i = 1; i <= game.maxclients; i++)
		Traps_Reset (&g_edicts[i]);

	gi.modelindex (MINE_MODEL);
	gi.modelindex (WIRE_MODEL);
	gi.modelindex (MUD_MODEL);
	gi.modelindex (HEDGEHOG_MODEL);
	gi.modelindex (CHARGE_MODEL);
	gi.modelindex (BEARTRAP_MODEL);
	gi.modelindex (BAG_MODEL);
	gi.soundindex ("weapons/tnt/toss.wav");
	gi.soundindex ("weapons/tnt/boom.wav");
	gi.soundindex ("misc/hitleg.wav");
	gi.soundindex ("misc/trigger1.wav");
	gi.soundindex ("bullet/metal1.wav");
	gi.soundindex ("weapons/tnt/wall.wav");
}

/*
======================================================================
TRAPS
======================================================================
*/

// the server stops when it runs out of entities
static qboolean Trap_EdictsLeft (void)
{
	int		i, left = game.maxentities - globals.num_edicts;

	for (i = game.maxclients + 1; i < globals.num_edicts; i++)
	{
		if (!g_edicts[i].inuse)
			left++;
	}
	return (left >= TRAP_EDICT_MARGIN);
}

static qboolean Trap_CanLay (edict_t *ent, int skill, char *what)
{
	float	next = Soldier_Get (ent)->next_trap[skill];

	if (ent->health < 1 || ent->deadflag || ent->flyingnun || ent->client->limbo_mode || level.intermissiontime)
		return false;

	if (!Soldier_Skill (ent, skill))
	{
		safe_cprintf (ent, PRINT_HIGH, "You need the skill %s: type \"skills\".\n", skill_info[skill].name);
		return false;
	}
	if (level.time < next)
	{
		safe_cprintf (ent, PRINT_HIGH, "Next %s in %i seconds.\n", what, (int)(next - level.time) + 1);
		return false;
	}
	if (level.time < Soldier_Get (ent)->next_lay)	// to look for a place takes many traces: not with every packet
		return false;
	Soldier_Get (ent)->next_lay = level.time + 0.3f;

	if (!ent->groundentity && skill != SKILL_SMOKE)
	{
		safe_cprintf (ent, PRINT_HIGH, "You have to be on the ground.\n");
		return false;
	}
	if (!Trap_EdictsLeft ())
	{
		safe_cprintf (ent, PRINT_HIGH, "There are too many things on the ground now.\n");
		return false;
	}

	return true;
}

static qboolean Trap_Is (edict_t *e)
{
	int		i;

	if (!e->inuse || !e->classname || !e->master || !e->master->client)
		return false;
	for (i = 0; i < TRAP_KINDS; i++)
	{
		if (!strcmp (e->classname, trap_class[i]))
			return true;
	}
	return !strcmp (e->classname, "smoke");		// the cloud of a grenade
}

static int Trap_Max (int rank)
{
	return 1 + rank / 2;		// 1 2 2 3 3
}

// the traps of a player, counting and optionally removing them; oldest is the one that is there for longer
static int Trap_Count (edict_t *owner, char *classname, qboolean remove, edict_t **oldest)
{
	edict_t	*e;
	int		i, n = 0;

	for (i = game.maxclients + 1; i < globals.num_edicts; i++)
	{
		e = &g_edicts[i];
		if (!e->inuse || e->master != owner || !e->classname || strcmp (e->classname, classname))
			continue;
		n++;
		if (remove)
			G_FreeEdict (e);
		else if (oldest && (!*oldest || e->timestamp < (*oldest)->timestamp))
			*oldest = e;
	}
	return n;
}

// somebody alive in this box: also who has just come in, whom the traces do not see (he is not solid yet)
static qboolean Trap_OnPlayer (vec3_t mins, vec3_t maxs)
{
	edict_t	*e;
	int		i;

	for (i = 1; i <= game.maxclients; i++)
	{
		e = &g_edicts[i];
		if (!e->inuse || !e->client || e->health < 1 || e->deadflag || e->flyingnun || e->client->limbo_mode ||
			e->movetype == MOVETYPE_NOCLIP)
			continue;
		// 1 unit less than the player: touching is not being inside
		if (e->s.origin[0] + 15 > mins[0] && e->s.origin[0] - 15 < maxs[0] && e->s.origin[1] + 15 > mins[1] &&
			e->s.origin[1] - 15 < maxs[1] && e->s.origin[2] + e->maxs[2] - 1 > mins[2] && e->s.origin[2] - 23 < maxs[2])
			return true;
	}
	return false;
}

// the places where the players come in have to be free
static qboolean Trap_NearSpawn (vec3_t origin)
{
	edict_t	*e;
	vec3_t	d;
	int		i, len;

	for (i = game.maxclients + 1; i < globals.num_edicts; i++)
	{
		e = &g_edicts[i];
		if (!e->inuse || !e->classname || strncmp (e->classname, "info_", 5) || !strcmp (e->classname, "info_team_start"))
			continue;
		len = strlen (e->classname);
		if (len < 6)
			continue;
		if (strcmp (e->classname, "info_player_deathmatch") && strcmp (e->classname, "info_reinforcements_nearest") &&
			strcmp (e->classname + len - 6, "_start"))
			continue;
		VectorSubtract (e->s.origin, origin, d);
		if (VectorLength (d) < trap_spawn_dist->value)
			return true;
	}
	return false;
}

// not a lift, a door or something that breaks: the trap would stay in the air
static qboolean Trap_Floor (edict_t *e)
{
	return (e == world || (e && e->classname && !strcmp (e->classname, "func_wall")));
}

// finds the floor in front of the player: in his line of view as far as dist, or nearer, or to one side, or a bit higher.
// The mines, the wire and the mud can end under his feet; what is solid needs a place without anybody
static qboolean Trap_Place (edict_t *ent, float dist, vec3_t mins, vec3_t maxs, qboolean solid, vec3_t out)
{
	static const int	sides[] = {0, 8, -8, 16, -16, 24, -24};
	vec3_t	small_mins = {-6, -6, 0}, small_maxs = {6, 6, 6};		// inside the box of the player, so it never starts in a wall
	vec3_t	angles, forward, right, from, start, end;
	trace_t	tr;
	float	d;
	int		up, i;

	VectorSet (angles, 0, ent->client->v_angle[YAW], 0);
	AngleVectors (angles, forward, right, NULL);

	for (up = 0; up <= 24; up += 24)
	{
		VectorCopy (ent->s.origin, from);
		from[2] += up;
		if (up)
		{
			tr = gi.trace (ent->s.origin, small_mins, small_maxs, from, ent, MASK_SOLID);
			if (tr.startsolid || tr.fraction < 1)
				break;
		}

		for (i = 0; i < sizeof(sides) / sizeof(sides[0]); i++)
		{
			for (d = dist; d >= 0; d -= 8)
			{
				VectorMA (from, d, forward, start);
				VectorMA (start, sides[i], right, start);

				// nothing between the player and the place
				tr = gi.trace (from, small_mins, small_maxs, start, ent, MASK_SOLID);
				if (tr.startsolid || tr.fraction < 1 || Cover_Blocks (from, start))
					continue;

				VectorCopy (start, end);
				end[2] -= 72 + up;
				tr = gi.trace (start, mins, maxs, end, ent, solid ? MASK_PLAYERSOLID : MASK_SOLID);
				if (tr.startsolid || tr.fraction == 1 || tr.plane.normal[2] < 0.7 || !Trap_Floor (tr.ent))
					continue;
				VectorCopy (tr.endpos, out);
				if (Cover_Blocks (start, out))
					continue;

				// and with its middle on it, not only a corner
				VectorCopy (out, start);
				start[2] += 1;
				VectorCopy (out, end);
				end[2] -= maxs[0] + 2;
				tr = gi.trace (start, vec3_origin, vec3_origin, end, ent, MASK_SOLID);
				if (tr.fraction == 1 || !Trap_Floor (tr.ent))
					continue;
				VectorCopy (tr.endpos, out);		// on a slope only the edge of the box touches: the model would float

				if (solid)
				{
					VectorAdd (out, mins, start);
					VectorAdd (out, maxs, end);
					if (Trap_OnPlayer (start, end))
						continue;
				}
				return true;
			}
		}
	}

	return false;
}

// how much it can grow from its middle in one direction before a wall; what is lower than a step does not count
static float Trap_Room (edict_t *ent, vec3_t origin, float half, int axis, float len)
{
	vec3_t	mins, maxs, end;
	trace_t	tr;

	VectorSet (mins, -half, -half, 18);
	VectorSet (maxs, half, half, 24);
	VectorCopy (origin, end);
	end[axis] += len;
	tr = gi.trace (origin, mins, maxs, end, ent, MASK_SOLID);

	return tr.startsolid ? 0 : fabs (len) * tr.fraction;
}

// the message when there is no place
static qboolean Trap_Find (edict_t *ent, char *what, float dist, vec3_t mins, vec3_t maxs, qboolean solid, vec3_t out)
{
	if (!Trap_Place (ent, dist, mins, maxs, solid, out))
	{
		safe_cprintf (ent, PRINT_HIGH, "There is no room for the %s here.\n", what);
		return false;
	}
	if (Trap_NearSpawn (out))
	{
		safe_cprintf (ent, PRINT_HIGH, "Too close to a place where the soldiers come in.\n");
		return false;
	}
	return true;
}

// seconds between two traps with that rank. Without any it is the one of the first, for the ones that are already waiting
static float Trap_Delay (edict_t *ent, int skill, int rank)
{
	return (*trap_delay[skill])->value * (1.0f - 0.1f * ((rank > 1 ? rank : 1) - 1)) * Talents_Factor (ent, GAIN_FIELDCRAFT);
}

// a new trap, with what all of them have in common. The oldest one leaves if the player already has his maximum
static edict_t *Trap_Spawn (edict_t *ent, int skill, char *model, vec3_t mins, vec3_t maxs, vec3_t origin, cvar_t *life)
{
	soldier_t	*s = Soldier_Get (ent);
	char		*classname = trap_class[skill];
	edict_t		*trap, *oldest = NULL;
	int			rank = Soldier_Skill (ent, skill);

	if (Trap_Count (ent, classname, false, &oldest) >= Trap_Max (rank))
		G_FreeEdict (oldest);

	trap = G_Spawn ();
	trap->classname = classname;
	trap->master = ent;		// not "owner": the engine lets a player through what he owns, and he could cross his own hedgehogs
	trap->movetype = MOVETYPE_NONE;
	trap->solid = SOLID_TRIGGER;
	VectorCopy (mins, trap->mins);
	VectorCopy (maxs, trap->maxs);
	gi.setmodel (trap, model);
	VectorCopy (origin, trap->s.origin);
	trap->timestamp = level.time;
	trap->think = G_FreeEdict;
	trap->delay = level.time + (life->value > 1 ? life->value : 1);
	trap->nextthink = trap->delay;

	s->laid[skill] = level.time;
	s->next_trap[skill] = level.time + Trap_Delay (ent, skill, rank);
	gi.sound (ent, CHAN_ITEM, gi.soundindex ("weapons/tnt/toss.wav"), 1, ATTN_IDLE, 0);
	return trap;
}

// turned to yaw, with its upper side looking along normal
static void Trap_Lean (edict_t *trap, float yaw, vec3_t normal)
{
	vec3_t	angles, forward, right;
	float	side;

	VectorSet (angles, 0, yaw, 0);
	AngleVectors (angles, forward, right, NULL);
	side = DotProduct (normal, right);
	VectorCopy (angles, trap->s.angles);
	trap->s.angles[PITCH] = atan2 (DotProduct (normal, forward), normal[2]) * 180 / M_PI;
	trap->s.angles[ROLL] = -asin ((side > 1) ? 1 : (side < -1) ? -1 : side) * 180 / M_PI;
}

// leaning as the floor under it: flat on a slope, half of the mud would be in the air
static void Trap_Turn (edict_t *trap, float yaw)
{
	vec3_t	start, end;
	trace_t	tr;

	VectorCopy (trap->s.origin, start);
	start[2] += 1;
	VectorCopy (trap->s.origin, end);
	end[2] -= 2;
	tr = gi.trace (start, vec3_origin, vec3_origin, end, trap, MASK_SOLID);

	VectorSet (trap->s.angles, 0, yaw, 0);
	if (tr.fraction < 1 && !tr.startsolid && tr.plane.normal[2] >= 0.7)
		Trap_Lean (trap, yaw, tr.plane.normal);
}

// he is inside a trap that slows: his speed now, and his commands until the next touch (Traps_Move). Only the first one
// would let him run between two packets, more the fewer packets he sends
static void Trap_Slow (edict_t *other, float max)
{
	soldier_t	*s = Soldier_Get (other);
	float		speed = sqrt (other->velocity[0] * other->velocity[0] + other->velocity[1] * other->velocity[1]);

	if (max < 1)
		max = 1;
	if (level.time > s->slow_time || max < s->slow_max)
		s->slow_max = max;
	s->slow_time = level.time + 0.15f;

	if (speed > max)
	{
		other->velocity[0] *= max / speed;
		other->velocity[1] *= max / speed;
	}
}

// before each movement of a player: no faster than the trap lets him, and without jumping out of it
void Traps_Move (edict_t *ent, usercmd_t *ucmd)
{
	soldier_t	*s = Soldier_Get (ent);
	float		speed;

	if (!s->slow_max || level.time > s->slow_time)
		return;

	speed = sqrt ((float)ucmd->forwardmove * ucmd->forwardmove + (float)ucmd->sidemove * ucmd->sidemove);
	if (speed > s->slow_max)
	{
		ucmd->forwardmove *= s->slow_max / speed;
		ucmd->sidemove *= s->slow_max / speed;
	}
	if (ent->groundentity && ucmd->upmove > 0)
		ucmd->upmove = 0;
}

// from ClientSetMaxSpeed, which tells the client his speeds: without it he would see himself running and jumping back
void Traps_SpeedMax (edict_t *ent, int *speed)
{
	soldier_t	*s = Soldier_Get (ent);
	int			i, max = (int)(s->slow_max / 2);		// they run: the client sends the double

	if (!s->slow_max || level.time > s->slow_time)
		return;

	for (i = 0; i < 2; i++)
	{
		if (speed[i] > max)
			speed[i] = max;
	}
}

// whoever can set off a trap: anybody in play but its owner, and not just after coming in
static qboolean Trap_Victim (edict_t *trap, edict_t *other)
{
	if (!other->client || other == trap->master || !trap->master || !trap->master->client)
		return false;
	if (other->health < 1 || other->deadflag || other->flyingnun || other->client->limbo_mode)
		return false;
	if (OnSameTeam (trap->master, other))
		return false;

	// not just after coming in, while nothing hurts him
	if (level.time < other->client->spawntime + invuln_spawn->value)
		return false;

	return (other->client->spawn_safe_time <= level.time - 0.3);
}

static void mine_explode (edict_t *ent)
{
	ent->takedamage = DAMAGE_NO;
	ent->s.origin[2] += 16;			// out of the floor, or it covers everybody

	T_RadiusDamage (ent, ent->master, mine_damage->value, ent, mine_radius->value, MOD_MINE);

	gi.WriteByte (svc_temp_entity);
	gi.WriteByte (TE_EXPLOSION1);
	gi.WritePosition (ent->s.origin);
	gi.multicast (ent->s.origin, MULTICAST_PHS);
	gi.positioned_sound (ent->s.origin, g_edicts, CHAN_AUTO, gi.soundindex ("weapons/tnt/boom.wav"), 1, ATTN_NORM, 0);

	G_FreeEdict (ent);
}

static void mine_touch (edict_t *ent, edict_t *other, cplane_t *plane, csurface_t *surf)
{
	if (level.time < ent->timestamp + MINE_ARM_TIME || !Trap_Victim (ent, other))
		return;

	if (other->stanceflags == STANCE_CRAWL)
		return;

	// not from here: a touch is called in the middle of the movement of the player
	ent->touch = NULL;
	ent->think = mine_explode;
	ent->nextthink = level.time + FRAMETIME;
	gi.sound (ent, CHAN_VOICE, gi.soundindex ("misc/trigger1.wav"), 1, ATTN_NORM, 0);
}

// another explosion sets it off
static void mine_die (edict_t *ent, edict_t *inflictor, edict_t *attacker, int damage, vec3_t point)
{
	ent->takedamage = DAMAGE_NO;
	ent->touch = NULL;
	ent->think = mine_explode;
	ent->nextthink = level.time + FRAMETIME;
}

static void wire_die (edict_t *ent, edict_t *inflictor, edict_t *attacker, int damage, vec3_t point)
{
	ent->takedamage = DAMAGE_NO;
	ent->touch = NULL;
	ent->think = G_FreeEdict;
	ent->nextthink = level.time + FRAMETIME;
}

// the wound of the wire, and of the talent Serrated rounds
void Traps_Bleed (edict_t *ent, edict_t *by)
{
	soldier_t	*s = Soldier_Get (ent);

	if (!(ent->wound_location & WIRE_WOUND) && Gear_StopsBleeding (ent))
		return;
	if (!(ent->wound_location & WIRE_WOUND))
	{
		s->bleed_since = level.time;
		s->next_bleed = level.time + BLEED_TIME;
		safe_centerprintf (ent, "You are bleeding!\n\nStand still and type \"bandage\"\n");
	}
	ent->wound_location |= WIRE_WOUND;
	ent->client->last_wound_inflictor = by;
	s->bleed_by = by;
}

// he leaves the server or his team: his slot is for somebody else, and nobody bleeds for him any more
void Traps_Forget (edict_t *gone)
{
	int		i;

	for (i = 1; i <= game.maxclients; i++)
	{
		if (Soldier_Get (&g_edicts[i])->bleed_by == gone)
			Soldier_Get (&g_edicts[i])->bleed_by = NULL;
	}
}

static void wire_touch (edict_t *ent, edict_t *other, cplane_t *plane, csurface_t *surf)
{
	if (!Trap_Victim (ent, other))
		return;

	// it holds him while he is inside
	Trap_Slow (other, Talents_Hold (other, wire_speed->value));

	// one hit per second for each player, whatever the number of coils
	if (other->client->wire_time > level.time)
		return;
	other->client->wire_time = level.time + 1;

	Traps_Bleed (other, ent->master);

	gi.sound (other, CHAN_BODY, gi.soundindex ("misc/hitleg.wav"), 1, ATTN_NORM, 0);
	T_Damage (other, ent, ent->master, vec3_origin, other->s.origin, vec3_origin, (int)wire_damage->value, 0,
		DAMAGE_NO_KNOCKBACK, MOD_WIRE);
}

/*
the jaws: frame 0 open, 1 closing, 2 closed. enemy is who is in them, until delay
*/
static void beartrap_hold_think (edict_t *ent)
{
	edict_t		*victim = ent->enemy;
	vec3_t		d;

	if (ent->s.frame < 2)
		ent->s.frame++;
	ent->nextthink = level.time + FRAMETIME;

	if (level.time >= ent->delay || !victim->inuse || victim->health < 1 || victim->deadflag || victim->client->limbo_mode ||
		victim->flyingnun)
	{
		G_FreeEdict (ent);
		return;
	}
	// an explosion, or a teleport, has taken him out of it
	VectorSubtract (victim->s.origin, ent->s.origin, d);
	d[2] = 0;
	if (VectorLength (d) > 48)
	{
		G_FreeEdict (ent);
		return;
	}
	Trap_Slow (victim, 1);
}

static void beartrap_touch (edict_t *ent, edict_t *other, cplane_t *plane, csurface_t *surf)
{
	soldier_t	*s;

	if (level.time < ent->timestamp + BEARTRAP_ARM || !Trap_Victim (ent, other))
		return;
	s = Soldier_Get (other);
	if (level.time < s->trap_rest && s->trap_rest < level.time + 60)	// the time of the map before
		return;

	ent->touch = NULL;
	ent->takedamage = DAMAGE_NO;
	ent->enemy = other;
	ent->delay = level.time + beartrap_hold->value * Talents_Factor (other, TALENT_BULLDOZER);
	ent->think = beartrap_hold_think;
	ent->nextthink = level.time + FRAMETIME;
	ent->s.frame = 1;
	s->trap_rest = ent->delay + beartrap_rest->value;
	gi.sound (ent, CHAN_VOICE, gi.soundindex ("bullet/metal1.wav"), 1, ATTN_NORM, 0);
	gi.sound (other, CHAN_BODY, gi.soundindex ("misc/hitleg.wav"), 1, ATTN_NORM, 0);

	Trap_Slow (other, 1);
	Traps_Bleed (other, ent->master);
	T_Damage (other, ent, ent->master, vec3_origin, other->s.origin, vec3_origin, (int)beartrap_damage->value, 0,
		DAMAGE_NO_KNOCKBACK, MOD_BEARTRAP);
}

static void mud_touch (edict_t *ent, edict_t *other, cplane_t *plane, csurface_t *surf)
{
	if (Trap_Victim (ent, other))
		Trap_Slow (other, Talents_Hold (other, mud_speed->value));
}

static void hedgehog_die (edict_t *ent, edict_t *inflictor, edict_t *attacker, int damage, vec3_t point)
{
	ent->takedamage = DAMAGE_NO;
	gi.WriteByte (svc_temp_entity);
	gi.WriteByte (TE_EXPLOSION1);
	gi.WritePosition (ent->s.origin);
	gi.multicast (ent->s.origin, MULTICAST_PVS);
	gi.positioned_sound (ent->s.origin, g_edicts, CHAN_AUTO, gi.soundindex ("bullet/metal1.wav"), 1, ATTN_NORM, 0);
	ent->solid = SOLID_NOT;
	ent->svflags |= SVF_NOCLIENT;
	gi.linkentity (ent);
	ent->think = G_FreeEdict;
	ent->nextthink = level.time + FRAMETIME;
}

// it breaks if somebody appears inside (a teleport, a parachute): he could not move
static void hedgehog_think (edict_t *ent)
{
	vec3_t	mins, maxs;		// absmin and absmax are 1 unit bigger

	VectorAdd (ent->s.origin, ent->mins, mins);
	VectorAdd (ent->s.origin, ent->maxs, maxs);

	if (level.time >= ent->delay)
		G_FreeEdict (ent);
	else if (Trap_OnPlayer (mins, maxs))
		hedgehog_die (ent, ent, ent, 0, ent->s.origin);
	else
		ent->nextthink = level.time + 0.2;
}

void Cmd_Mine_f (edict_t *ent)
{
	edict_t	*mine;
	vec3_t	mins = {-12, -12, 0}, maxs = {12, 12, 12}, origin;

	if (!Trap_CanLay (ent, SKILL_MINES, "mine"))
		return;
	if (!Trap_Find (ent, "mine", 36, mins, maxs, false, origin))
		return;

	mine = Trap_Spawn (ent, SKILL_MINES, MINE_MODEL, mins, maxs, origin, mine_time);
	Trap_Turn (mine, random() * 360);
	mine->touch = mine_touch;
	mine->takedamage = DAMAGE_YES;
	mine->health = 20;
	mine->die = mine_die;
	gi.linkentity (mine);
}

void Cmd_Wire_f (edict_t *ent)
{
	edict_t	*wire;
	vec3_t	mins, maxs, origin;
	int		yaw, axis;

	if (!Trap_CanLay (ent, SKILL_WIRE, "wire"))
		return;

	VectorSet (mins, -WIRE_HALF_WIDTH, -WIRE_HALF_WIDTH, 0);
	VectorSet (maxs, WIRE_HALF_WIDTH, WIRE_HALF_WIDTH, 26);
	if (!Trap_Find (ent, "wire", 52, mins, maxs, false, origin))
		return;

	// across the way he is looking. A box cannot be turned, so it goes to the nearest of the four directions. In a
	// narrow place it goes from wall to wall: what is left of the model stays inside them
	yaw = ((int)floor (ent->client->v_angle[YAW] / 90.0 + 0.5) * 90) % 360;
	axis = (yaw % 180) ? 0 : 1;
	mins[axis] -= Trap_Room (ent, origin, WIRE_HALF_WIDTH, axis, -(WIRE_HALF_LEN - WIRE_HALF_WIDTH));
	maxs[axis] += Trap_Room (ent, origin, WIRE_HALF_WIDTH, axis, WIRE_HALF_LEN - WIRE_HALF_WIDTH);

	wire = Trap_Spawn (ent, SKILL_WIRE, WIRE_MODEL, mins, maxs, origin, wire_time);
	Trap_Turn (wire, yaw);
	wire->touch = wire_touch;
	wire->takedamage = DAMAGE_YES;
	wire->health = 60;
	wire->die = wire_die;
	gi.linkentity (wire);
}

void Cmd_Mud_f (edict_t *ent)
{
	edict_t	*mud;
	vec3_t	mins = {-MUD_HALF_MIN, -MUD_HALF_MIN, 0}, maxs = {MUD_HALF_MIN, MUD_HALF_MIN, 4}, origin;
	int		axis;

	if (!Trap_CanLay (ent, SKILL_MUD, "mud"))
		return;
	if (!Trap_Find (ent, "mud", 64, mins, maxs, false, origin))
		return;

	// it only needs room for its middle; what slows is the whole puddle, without going through the walls
	for (axis = 0; axis < 2; axis++)
	{
		mins[axis] -= Trap_Room (ent, origin, MUD_HALF_MIN, axis, -(MUD_HALF - MUD_HALF_MIN));
		maxs[axis] += Trap_Room (ent, origin, MUD_HALF_MIN, axis, MUD_HALF - MUD_HALF_MIN);
	}
	mins[2] = -8;		// the ground is seldom flat
	maxs[2] = 16;
	mud = Trap_Spawn (ent, SKILL_MUD, MUD_MODEL, mins, maxs, origin, mud_time);
	Trap_Turn (mud, random() * 360);
	mud->touch = mud_touch;
	gi.linkentity (mud);
}

void Cmd_Hedgehog_f (edict_t *ent)
{
	edict_t	*hedgehog;
	vec3_t	mins = {-HEDGEHOG_HALF, -HEDGEHOG_HALF, 0}, maxs = {HEDGEHOG_HALF, HEDGEHOG_HALF, 40}, origin;

	if (!Trap_CanLay (ent, SKILL_HEDGEHOG, "hedgehog"))
		return;
	if (!Trap_Find (ent, "hedgehog", 64, mins, maxs, true, origin))
		return;

	hedgehog = Trap_Spawn (ent, SKILL_HEDGEHOG, HEDGEHOG_MODEL, mins, maxs, origin, hedgehog_time);
	hedgehog->solid = SOLID_BBOX;
	Trap_Turn (hedgehog, random() * 360);
	hedgehog->takedamage = DAMAGE_YES;
	hedgehog->health = hedgehog->max_health = (int)hedgehog_health->value;
	hedgehog->die = hedgehog_die;
	hedgehog->think = hedgehog_think;
	hedgehog->nextthink = level.time + 0.2;
	gi.linkentity (hedgehog);
}

// a bag of money that was not: whoever takes it, a shot or another explosion sets it off
static void fakebag_explode (edict_t *ent)
{
	ent->takedamage = DAMAGE_NO;
	ent->s.origin[2] += 12;

	T_RadiusDamage (ent, ent->master, fakebag_damage->value, ent, fakebag_radius->value, MOD_FAKEBAG);

	gi.WriteByte (svc_temp_entity);
	gi.WriteByte (TE_EXPLOSION1);
	gi.WritePosition (ent->s.origin);
	gi.multicast (ent->s.origin, MULTICAST_PHS);
	gi.positioned_sound (ent->s.origin, g_edicts, CHAN_AUTO, gi.soundindex ("weapons/tnt/boom.wav"), 1, ATTN_NORM, 0);

	G_FreeEdict (ent);
}

static void fakebag_die (edict_t *ent, edict_t *inflictor, edict_t *attacker, int damage, vec3_t point)
{
	if (ent->think == fakebag_explode)
		return;
	ent->takedamage = DAMAGE_NO;
	ent->think = fakebag_explode;
	ent->nextthink = level.time + FRAMETIME;
}

// the shots have to hit it and nobody can be stopped by it: it is as a dead body, that has no touch
static void fakebag_think (edict_t *ent)
{
	int		i;

	ent->nextthink = level.time + FRAMETIME;
	if (level.time >= ent->delay)
	{
		G_FreeEdict (ent);
		return;
	}
	if (level.time < ent->timestamp + FAKEBAG_ARM)
		return;

	for (i = 1; i <= game.maxclients; i++)
	{
		edict_t	*e = &g_edicts[i];

		if (!e->inuse || !e->client || !Trap_Victim (ent, e))
			continue;
		if (e->absmin[0] > ent->absmax[0] || e->absmax[0] < ent->absmin[0] || e->absmin[1] > ent->absmax[1] ||
			e->absmax[1] < ent->absmin[1] || e->absmin[2] > ent->absmax[2] || e->absmax[2] < ent->absmin[2])
			continue;
		fakebag_explode (ent);
		return;
	}
}

static void charge_explode (edict_t *ent)
{
	ent->takedamage = DAMAGE_NO;
	VectorMA (ent->s.origin, 10, ent->movedir, ent->s.origin);		// off the wall, or it covers everybody

	T_RadiusDamage (ent, ent->master, c4_damage->value, ent, c4_radius->value, MOD_CHARGE);

	gi.WriteByte (svc_temp_entity);
	gi.WriteByte (TE_EXPLOSION1);
	gi.WritePosition (ent->s.origin);
	gi.multicast (ent->s.origin, MULTICAST_PHS);
	gi.positioned_sound (ent->s.origin, g_edicts, CHAN_AUTO, gi.soundindex ("weapons/tnt/boom.wav"), 1, ATTN_NORM, 0);

	G_FreeEdict (ent);
}

static void charge_die (edict_t *ent, edict_t *inflictor, edict_t *attacker, int damage, vec3_t point)
{
	if (ent->think == charge_explode)
		return;
	ent->takedamage = DAMAGE_NO;
	ent->think = charge_explode;
	ent->nextthink = level.time + FRAMETIME;
}

// on what he is looking at, if it is a wall or a ceiling near him
static qboolean Charge_Wall (edict_t *ent, vec3_t out, vec3_t normal)
{
	vec3_t	start, end, forward;
	trace_t	tr;

	VectorCopy (ent->s.origin, start);
	start[2] += ent->viewheight;
	AngleVectors (ent->client->v_angle, forward, NULL, NULL);
	VectorMA (start, CHARGE_REACH, forward, end);
	tr = gi.trace (start, vec3_origin, vec3_origin, end, ent, MASK_SOLID);
	if (tr.fraction == 1 || tr.startsolid || tr.plane.normal[2] >= 0.7 || !Trap_Floor (tr.ent))
		return false;
	if ((tr.surface && (tr.surface->flags & SURF_SKY)) || Cover_Blocks (start, tr.endpos))
		return false;
	VectorCopy (tr.plane.normal, normal);
	VectorMA (tr.endpos, CHARGE_HALF, normal, out);
	return true;
}

void Cmd_Charge_f (edict_t *ent)
{
	edict_t	*charge;
	vec3_t	mins = {-CHARGE_HALF, -CHARGE_HALF, -CHARGE_HALF}, maxs = {CHARGE_HALF, CHARGE_HALF, CHARGE_HALF};
	vec3_t	floor_mins = {-10, -10, 0}, floor_maxs = {10, 10, 12}, origin, normal = {0, 0, 1};

	if (!Trap_CanLay (ent, SKILL_CHARGE, "charge"))
		return;
	if (!Charge_Wall (ent, origin, normal))
	{
		if (!Trap_Find (ent, "charge", 36, floor_mins, floor_maxs, false, origin))
			return;
		origin[2] += CHARGE_HALF;
	}
	else if (Trap_NearSpawn (origin))
	{
		safe_cprintf (ent, PRINT_HIGH, "Too close to a place where the soldiers come in.\n");
		return;
	}

	charge = Trap_Spawn (ent, SKILL_CHARGE, CHARGE_MODEL, mins, maxs, origin, c4_time);
	Trap_Lean (charge, (normal[2] > 0.7) ? random() * 360 : ent->client->v_angle[YAW], normal);
	VectorCopy (normal, charge->movedir);
	// the shots hit it and the players go through it, as with a dead body
	charge->solid = SOLID_BBOX;
	charge->svflags |= SVF_DEADMONSTER;
	charge->takedamage = DAMAGE_YES;
	charge->health = 20;
	charge->die = charge_die;
	gi.linkentity (charge);
	gi.sound (charge, CHAN_VOICE, gi.soundindex ("weapons/tnt/wall.wav"), 1, ATTN_IDLE, 0);

	safe_centerprintf (ent, Panel_HasClient (ent) ? "Charge planted: %i\n\n{detonate} sets them off\n" :
		"Charge planted: %i\n\nType \"detonate\" to set them off\n", Trap_Count (ent, "charge", false, NULL));
}

void Cmd_BearTrap_f (edict_t *ent)
{
	edict_t	*trap;
	vec3_t	mins = {-14, -14, 0}, maxs = {14, 14, 12}, origin;

	if (!Trap_CanLay (ent, SKILL_BEARTRAP, "bear trap"))
		return;
	if (!Trap_Find (ent, "bear trap", 40, mins, maxs, false, origin))
		return;

	trap = Trap_Spawn (ent, SKILL_BEARTRAP, BEARTRAP_MODEL, mins, maxs, origin, beartrap_time);
	Trap_Turn (trap, random() * 360);
	trap->touch = beartrap_touch;
	trap->takedamage = DAMAGE_YES;
	trap->health = 20;
	trap->die = wire_die;
	gi.linkentity (trap);
}

void Cmd_FakeBag_f (edict_t *ent)
{
	edict_t	*bag;
	vec3_t	floor_mins = {-15, -15, 0}, floor_maxs = {15, 15, 20}, mins = {-15, -15, -6}, maxs = {15, 15, 14}, origin;

	if (!Trap_CanLay (ent, SKILL_FAKEBAG, "trap bag"))
		return;
	if (!Trap_Find (ent, "trap bag", 48, floor_mins, floor_maxs, false, origin))
		return;

	origin[2] += 6;
	bag = Trap_Spawn (ent, SKILL_FAKEBAG, BAG_MODEL, mins, maxs, origin, fakebag_time);
	bag->s.effects |= EF_ROTATE;
	bag->solid = SOLID_BBOX;
	bag->svflags |= SVF_DEADMONSTER;
	bag->takedamage = DAMAGE_YES;
	bag->health = 10;
	bag->die = fakebag_die;
	bag->think = fakebag_think;
	bag->nextthink = level.time + FRAMETIME;
	gi.linkentity (bag);
}

void Cmd_Smoke_f (edict_t *ent)
{
	soldier_t	*s = Soldier_Get (ent);
	int			rank = Soldier_Skill (ent, SKILL_SMOKE);

	if (!Trap_CanLay (ent, SKILL_SMOKE, "smoke grenade"))
		return;
	s->laid[SKILL_SMOKE] = level.time;
	s->next_trap[SKILL_SMOKE] = level.time + Trap_Delay (ent, SKILL_SMOKE, rank);
	Smoke_Throw (ent, rank);
}

// all the ones that are near enough and have had time to be ready, one after the other
void Cmd_Detonate_f (edict_t *ent)
{
	edict_t	*e;
	vec3_t	d;
	int		i, n = 0, far = 0, fresh = 0;

	if (!Soldier_InPlay (ent) || level.intermissiontime)
		return;

	for (i = game.maxclients + 1; i < globals.num_edicts; i++)
	{
		e = &g_edicts[i];
		if (!e->inuse || e->master != ent || !e->classname || strcmp (e->classname, "charge") || e->think == charge_explode)
			continue;
		VectorSubtract (e->s.origin, ent->s.origin, d);
		if (level.time < e->timestamp + c4_arm->value)
			fresh++;
		else if (c4_range->value > 0 && VectorLength (d) > c4_range->value)
			far++;
		else
		{
			e->think = charge_explode;
			e->nextthink = level.time + FRAMETIME + CHARGE_STEP * n++;
		}
	}

	if (n)
		gi.sound (ent, CHAN_ITEM, gi.soundindex ("misc/trigger1.wav"), 1, ATTN_IDLE, 0);
	else if (fresh)
		safe_cprintf (ent, PRINT_HIGH, "The charge is not ready yet.\n");
	else if (!far)
		safe_cprintf (ent, PRINT_HIGH, "You have no charges planted.\n");
	if (far)
		safe_cprintf (ent, PRINT_HIGH, "%i charge%s too far away: get closer.\n", far, (far == 1) ? "" : "s");
}

// he leaves: his traps go with him, they point at a slot that somebody else will use
void Traps_Remove (edict_t *ent)
{
	int		i;

	for (i = 0; i < TRAP_KINDS; i++)
		Trap_Count (ent, trap_class[i], true, NULL);
	Trap_Count (ent, "smoke", true, NULL);
}

// he has put his points somewhere else: the traps that no longer fit leave, the oldest ones first, and the wait of the
// next one is at least the one of the ranks that he has now
void Traps_Refit (edict_t *ent)
{
	soldier_t	*s = Soldier_Get (ent);
	int			skill;

	for (skill = 0; skill < TRAP_KINDS; skill++)
	{
		int		rank = Soldier_Skill (ent, skill), max = rank ? Trap_Max (rank) : 0;
		edict_t	*oldest = NULL;
		float	next = s->laid[skill] + Trap_Delay (ent, skill, rank);

		while (Trap_Count (ent, trap_class[skill], false, &oldest) > max)
		{
			G_FreeEdict (oldest);
			oldest = NULL;
		}
		if (s->laid[skill] && next > s->next_trap[skill])
			s->next_trap[skill] = next;
	}
}

// sv traps [player_id]: for the tests
void Traps_Print (edict_t *owner)
{
	edict_t	*e;
	int		i, n = 0, used = 0;

	for (i = game.maxclients + 1; i < globals.num_edicts; i++)
	{
		e = &g_edicts[i];
		if (!e->inuse)
			continue;
		used++;
		if (!Trap_Is (e))
			continue;
		n++;
		if (!owner || e->master == owner)
			gi.dprintf ("%s %s at %i %i %i box %i %i health %i age %i\n", e->classname, e->master->client->pers.netname,
				(int)e->s.origin[0], (int)e->s.origin[1], (int)e->s.origin[2], (int)(e->maxs[0] - e->mins[0]),
				(int)(e->maxs[1] - e->mins[1]), e->health, (int)(level.time - e->timestamp));
	}
	gi.dprintf ("traps %i entities %i/%i time %i\n", n, used + game.maxclients + 1, game.maxentities, (int)level.time);
}

// sv traps clear, and when a match starts
void Traps_RemoveAll (void)
{
	int		i;

	for (i = game.maxclients + 1; i < globals.num_edicts; i++)
	{
		if (Trap_Is (&g_edicts[i]))
			G_FreeEdict (&g_edicts[i]);
	}
}

/*
======================================================================
BLEEDING AND BANDAGES
======================================================================
*/

static float Bandage_Time (int rank)
{
	return bandage_time->value * (1.0f - 0.12f * rank);
}

// what a rank of the traps or of First aid gives, in a few letters
void Traps_SkillText (edict_t *ent, int skill, int rank, char *text, int size)
{
	if (skill == SKILL_SMOKE)
	{
		if (rank)
			Com_sprintf (text, size, "%i s, each %i s", (int)Smoke_Seconds (rank), (int)(Trap_Delay (ent, skill, rank) + 0.5));
		else
			Com_sprintf (text, size, "-");
	}
	else if (skill < TRAP_KINDS)
	{
		if (rank)
			Com_sprintf (text, size, "%i at once, %i s", Trap_Max (rank), (int)(Trap_Delay (ent, skill, rank) + 0.5));
		else
			Com_sprintf (text, size, "-");
	}
	else if (rank)
		Com_sprintf (text, size, "%.1f s, +%i health", Bandage_Time (rank), 5 * rank);
	else
		Com_sprintf (text, size, "%.1f s", Bandage_Time (rank));
}

int Traps_HealAmount (edict_t *ent)
{
	return (medic_heal->value > 0) ? (int)medic_heal->value + (ent ? Talents_Bandage (ent) : 0) : 0;
}

qboolean Traps_CanHeal (edict_t *ent)
{
	return (Mode_Classes () && !ent->ai && ent->client->resp.mos == MEDIC && Traps_HealAmount (ent));
}

int Traps_HealWait (edict_t *ent)
{
	float	left = Soldier_Get (ent)->next_heal - level.time;

	return (left > 0) ? (int)ceil (left) : 0;
}

void Traps_StopBandage (edict_t *ent)
{
	if (Soldier_Get (ent)->bandage_end <= 0)
		return;
	Soldier_Get (ent)->bandage_end = 0;
	safe_cprintf (ent, PRINT_HIGH, "You stopped bandaging.\n");
}

// the Medic on the screen: the seconds that are left, and the icon when he needs it and can. The other timers go first
void Traps_HudStats (edict_t *ent)
{
	short	*stats = ent->client->ps.stats;
	int		wait = Traps_HealWait (ent);

	if (Panel_HasHud (ent))
		return;		// it says it over the bar of the health: Hud_Stats
	if (!Traps_CanHeal (ent) || !Soldier_InPlay (ent) || level.intermissiontime)
		return;

	if (wait && !stats[STAT_TIMER])
	{
		stats[STAT_TIMER_ICON] = gi.imageindex ("i_medic");
		stats[STAT_TIMER] = wait;
	}
	else if (!wait && !stats[STAT_HELPICON] && ent->health < Soldier_MaxHealth (ent))
		stats[STAT_HELPICON] = gi.imageindex ("i_medic");
}

static void Bandaged (edict_t *ent)
{
	ent->wound_location = 0;
	ent->die_time = 0;
	if (ent->health < Soldier_MaxHealth (ent))
	{
		ent->health += 5 * Soldier_Skill (ent, SKILL_AID);
		if (ent->health > Soldier_MaxHealth (ent))
			ent->health = Soldier_MaxHealth (ent);
	}
	if (Traps_CanHeal (ent) && !Traps_HealWait (ent) && ent->health < Soldier_MaxHealth (ent))
	{
		int		heal = Soldier_MaxHealth (ent) - ent->health;

		if (heal > Traps_HealAmount (ent))
			heal = Traps_HealAmount (ent);
		ent->health += heal;
		Soldier_Get (ent)->next_heal = level.time + medic_heal_wait->value;
	}
	Soldier_Healed (ent);
	WeighPlayer (ent);		// speed without the leg wound
}

void Cmd_Bandage_f (edict_t *ent)
{
	soldier_t	*s = Soldier_Get (ent);

	if (ent->health < 1 || ent->deadflag || ent->flyingnun || ent->client->limbo_mode || !Mode_Classes ())
		return;
	if (s->bandage_end > 0)
		return;
	if (!ent->wound_location && !ent->die_time)
	{
		if (!Traps_CanHeal (ent) || ent->health >= Soldier_MaxHealth (ent))
		{
			safe_cprintf (ent, PRINT_HIGH, "You are not wounded.\n");
			return;
		}
		if (Traps_HealWait (ent))
		{
			safe_cprintf (ent, PRINT_HIGH, "You can heal yourself again in %i seconds.\n", Traps_HealWait (ent));
			return;
		}
	}

	s->bandage_end = level.time + Bandage_Time (Soldier_Skill (ent, SKILL_AID));
	VectorCopy (ent->s.origin, s->bandage_origin);
	safe_cprintf (ent, PRINT_HIGH, "Bandaging, do not move...\n");
}

// every server frame, for players and bots
void Traps_Think (edict_t *ent)
{
	soldier_t	*s = Soldier_Get (ent);
	edict_t		*by;

	if (ent->health < 1 || ent->deadflag || ent->flyingnun || ent->client->limbo_mode)
	{
		s->bandage_end = 0;
		s->slow_max = 0;
		return;
	}

	if (s->slow_max && level.time > s->slow_time)
	{
		s->slow_max = 0;
		WeighPlayer (ent);		// out of the wire or the mud: his speed comes back
	}

	if (s->bandage_end > 0)
	{
		vec3_t	d;

		VectorSubtract (ent->s.origin, s->bandage_origin, d);
		if (VectorLength (d) > 8 || (ent->client->buttons & BUTTON_ATTACK))
			Traps_StopBandage (ent);
		else if (level.time >= s->bandage_end)
		{
			int		health = ent->health;

			s->bandage_end = 0;
			Bandaged (ent);
			if (ent->health > health)
				safe_cprintf (ent, PRINT_HIGH, "You bandaged your wounds: +%i health.\n", ent->health - health);
			else
				safe_cprintf (ent, PRINT_HIGH, "You bandaged your wounds.\n");
		}
	}

	// the wound of the wire, moving or not. Whatever cures the others (syringe, healthpack) also clears this one
	if (!(ent->wound_location & WIRE_WOUND))
		return;

	if (ent->ai && level.time > s->bleed_since + BOT_BANDAGE)
	{
		Bandaged (ent);
		return;
	}
	if (level.time < s->next_bleed)
		return;

	s->next_bleed = level.time + BLEED_TIME;
	by = s->bleed_by;
	if (!by || !by->inuse || !by->client)
		by = ent;		// a suicide, that goes to whoever hurt him the last (Killed)
	T_Damage (ent, by, by, vec3_origin, ent->s.origin, vec3_origin, (int)wire_bleed->value, 0,
		DAMAGE_NO_PROTECTION | DAMAGE_NO_KNOCKBACK, MOD_WOUND);
}
