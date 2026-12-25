/*
======================================================================

SMOKE GRENADE

  smoke				throws it: it bounces, opens after a moment and leaves a cloud that nobody sees through, the bots neither

The cloud is one entity that says with its frame how far it has got: 0 to 9 it grows, there it stays, 10 to 19 it goes. Our
client draws soft smoke with that (cl_smoke.c), the others the lump of the model, that also hides what is behind.

======================================================================
*/

#include "g_local.h"
#include "p_soldier.h"

#define CLOUD_MODEL		"models/objects/smokecloud/tris.md2"
#define NADE_MODEL		"models/objects/grenade2/tris.md2"
#define MAX_CLOUDS		8		// also what the client draws at once
#define CLOUD_FULL		9		// frames
#define CLOUD_LAST		19
#define CLOUD_RADIUS	95		// what hides for sure. What is seen is a bit bigger
#define CLOUD_CENTER	48		// over the floor
#define CLOUD_CLOSE		70		// so near they see each other inside it
#define NADE_FUSE		1.4f

static cvar_t	*smoke_time, *smoke_time_rank, *smoke_speed;
cvar_t			*smoke_delay;
static edict_t	*clouds[MAX_CLOUDS];

void Smoke_Init (void)
{
	smoke_time = gi.cvar ("smoke_time", "8", 0);			// seconds that the cloud lasts...
	smoke_time_rank = gi.cvar ("smoke_time_rank", "2", 0);	// ...and more for each rank
	smoke_delay = gi.cvar ("smoke_delay", "40", 0);
	smoke_speed = gi.cvar ("smoke_speed", "650", 0);
}

// at the start of each level
void Smoke_Precache (void)
{
	memset (clouds, 0, sizeof(clouds));
	gi.modelindex (CLOUD_MODEL);
	gi.modelindex (NADE_MODEL);
	gi.soundindex ("weapons/tnt/fizz.wav");
	gi.soundindex ("weapons/tnt/wall.wav");
}

float Smoke_Seconds (int rank)
{
	return smoke_time->value + smoke_time_rank->value * rank;
}

static qboolean Cloud_Is (edict_t *e)
{
	return (e && e->inuse && e->classname && !strcmp (e->classname, "smoke"));
}

// is there a cloud between these two places?
qboolean Smoke_Blocks (vec3_t a, vec3_t b)
{
	vec3_t	line, to, near;
	float	len, t;
	int		i;

	VectorSubtract (b, a, line);
	len = DotProduct (line, line);
	if (len < CLOUD_CLOSE * CLOUD_CLOSE)
		return false;

	for (i = 0; i < MAX_CLOUDS; i++)
	{
		edict_t	*e = clouds[i];

		if (!Cloud_Is (e) || e->s.frame < 5 || e->s.frame > CLOUD_FULL + 5)
			continue;
		VectorSubtract (e->s.origin, a, to);
		to[2] += CLOUD_CENTER;
		t = DotProduct (to, line) / len;
		t = (t < 0) ? 0 : (t > 1) ? 1 : t;
		VectorMA (a, t, line, near);
		VectorSubtract (near, e->s.origin, to);
		to[2] -= CLOUD_CENTER;
		if (VectorLength (to) < CLOUD_RADIUS)
			return true;
	}
	return false;
}

static void cloud_think (edict_t *ent)
{
	ent->nextthink = level.time + FRAMETIME;
	if (ent->s.frame < CLOUD_FULL)
		ent->s.frame++;
	else if (level.time < ent->delay)
		return;
	else if (ent->s.frame < CLOUD_LAST)
	{
		if (ent->count ^= 1)		// it goes at half the speed that it came
			ent->s.frame++;
	}
	else
		G_FreeEdict (ent);
}

static void nade_burst (edict_t *ent)
{
	vec3_t	down;
	trace_t	tr;
	int		i, slot = 0;

	// the oldest one leaves if there are too many
	for (i = 0; i < MAX_CLOUDS; i++)
	{
		if (!Cloud_Is (clouds[i]))
		{
			slot = i;
			break;
		}
		if (clouds[i]->timestamp < clouds[slot]->timestamp)
			slot = i;
	}
	if (Cloud_Is (clouds[slot]))
		G_FreeEdict (clouds[slot]);

	// on the floor under it: it could open in the air
	VectorCopy (ent->s.origin, down);
	down[2] -= 96;
	tr = gi.trace (ent->s.origin, vec3_origin, vec3_origin, down, ent, MASK_SOLID);
	VectorCopy (tr.endpos, ent->s.origin);

	ent->classname = "smoke";
	ent->movetype = MOVETYPE_NONE;
	ent->solid = SOLID_NOT;
	ent->owner = NULL;
	ent->touch = NULL;
	VectorClear (ent->velocity);
	VectorClear (ent->avelocity);
	VectorClear (ent->s.angles);
	VectorSet (ent->mins, -120, -120, -8);		// so it is sent to whoever can see a part of it
	VectorSet (ent->maxs, 120, 120, 110);
	gi.setmodel (ent, CLOUD_MODEL);
	ent->s.frame = 0;
	ent->timestamp = level.time;
	ent->delay = level.time + ent->wait;
	ent->think = cloud_think;
	ent->nextthink = level.time + FRAMETIME;
	clouds[slot] = ent;
	gi.linkentity (ent);
	gi.sound (ent, CHAN_VOICE, gi.soundindex ("weapons/tnt/fizz.wav"), 1, ATTN_NORM, 0);
}

static void nade_touch (edict_t *ent, edict_t *other, cplane_t *plane, csurface_t *surf)
{
	if (surf && (surf->flags & SURF_SKY))
	{
		G_FreeEdict (ent);
		return;
	}
	if (VectorLength (ent->velocity) > 60)
		gi.sound (ent, CHAN_VOICE, gi.soundindex ("weapons/tnt/wall.wav"), 0.6f, ATTN_IDLE, 0);
}

// from Cmd_Smoke_f of p_traps.c, that has looked at the skill and the wait
void Smoke_Throw (edict_t *ent, int rank)
{
	edict_t	*nade;
	vec3_t	start, end, forward, right, up;
	trace_t	tr;

	AngleVectors (ent->client->v_angle, forward, right, up);
	VectorCopy (ent->s.origin, start);
	start[2] += ent->viewheight - 4;
	VectorMA (start, 20, forward, end);
	tr = gi.trace (start, vec3_origin, vec3_origin, end, ent, MASK_SOLID);	// not into the wall that he has in front

	nade = G_Spawn ();
	nade->classname = "smokenade";
	nade->master = ent;
	nade->owner = ent;
	VectorMA (tr.endpos, -4, forward, nade->s.origin);
	VectorScale (forward, smoke_speed->value, nade->velocity);
	VectorMA (nade->velocity, 120, up, nade->velocity);
	VectorSet (nade->avelocity, 300, 300, 300);
	nade->movetype = MOVETYPE_BOUNCE;
	nade->clipmask = MASK_SHOT;
	nade->solid = SOLID_BBOX;
	gi.setmodel (nade, NADE_MODEL);
	VectorClear (nade->mins);
	VectorClear (nade->maxs);
	nade->touch = nade_touch;
	nade->wait = Smoke_Seconds (rank);
	nade->think = nade_burst;
	nade->nextthink = level.time + NADE_FUSE;
	gi.linkentity (nade);
	gi.sound (ent, CHAN_ITEM, gi.soundindex ("weapons/tnt/toss.wav"), 1, ATTN_NORM, 0);
}
