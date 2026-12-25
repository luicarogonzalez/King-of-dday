/*
======================================================================

BLOOD

D-Day's own blood is an invisible thing that flies off behind the body and leaves a few dots far from it: nobody sees it. Here
each wound tells the clients where it is and where the shot came from, with the messages that Quake 2 has for that. Any client
draws a burst of red with them; ours also draws the mist, the drops and the stains on walls and floors (cl_blood.c).

  blood			0: as D-Day had it

======================================================================
*/

#include "g_local.h"
#include "p_soldier.h"

#define BLOOD_HEAVY		60		// health of one hit that makes the big one
#define BLOOD_HITS		3		// messages for one player in a frame: a shotgun has many pellets
#define BLOOD_DRIPS		5		// of a dead body...
#define BLOOD_DRIP_TIME	0.8f	// ...each so many seconds: the last ones fall on the first and make a pool

static cvar_t	*blood;

void Blood_Init (void)
{
	blood = gi.cvar ("blood", "1", 0);
}

qboolean Blood_On (void)
{
	return (blood && blood->value);
}

static void Blood_Send (int type, vec3_t origin, vec3_t dir)
{
	gi.WriteByte (svc_temp_entity);
	gi.WriteByte (type);
	gi.WritePosition (origin);
	gi.WriteDir (dir);
	gi.multicast (origin, MULTICAST_PVS);
}

// dir: the way the shot was going, or 0 0 0. point: where it hit the box of the player, that is wider than he is
void Blood_Hit (edict_t *targ, vec3_t point, vec3_t dir, int take, int mod)
{
	soldier_t	*s;
	vec3_t		origin, back, off;
	float		side;

	if (!Blood_On () || !targ->client || take < 1)
		return;

	VectorCopy (targ->s.origin, origin);
	VectorNegate (dir, back);
	switch (mod & ~MOD_FRIENDLY_FIRE)
	{
	case MOD_PISTOL:	case MOD_SHOTGUN:	case MOD_SHOTGUN2:	case MOD_RIFLE:		case MOD_LMG:	case MOD_HMG:
	case MOD_SUBMG:		case MOD_SNIPER:	case MOD_BROWNING:	case MOD_KNIFE:		case MOD_BAYONET:	case MOD_HELMET:
		if (VectorCompare (dir, vec3_origin))
			break;
		// where the shot gets to the middle of him, and from there out to the skin
		VectorSubtract (origin, point, off);
		VectorMA (point, DotProduct (off, dir) - 6, dir, origin);
		// at the edge of the box it would be in the air beside him
		VectorSubtract (origin, targ->s.origin, off);
		off[2] = 0;
		side = VectorLength (off);
		if (side > 9)
			VectorMA (origin, 9 / side - 1, off, origin);
		break;
	case MOD_WOUND:
		VectorSet (back, 0, 0, -1);
		break;
	case MOD_WIRE:			case MOD_BEARTRAP:
		origin[2] -= 10;
		VectorSet (back, 0, 0, 1);
		break;
	case MOD_GRENADE:		case MOD_G_SPLASH:		case MOD_ROCKET:		case MOD_R_SPLASH:		case MOD_HANDGRENADE:
	case MOD_HG_SPLASH:		case MOD_HELD_GRENADE:	case MOD_EXPLOSIVE:		case MOD_BARREL:		case MOD_BOMB:
	case MOD_TNT:			case MOD_TNT1:			case MOD_HELD_TNT:		case MOD_TNT_SPLASH:	case MOD_TNT1_SPLASH:
	case MOD_AIRSTRIKE:		case MOD_AIRSTRIKE_SPLASH:	case MOD_MINE:		case MOD_CHARGE:
	case MOD_FAKEBAG:
		if (VectorCompare (dir, vec3_origin))
			VectorSet (back, 0, 0, 1);
		break;
	default:
		return;		// fire, falls, fists
	}

	s = Soldier_Get (targ);
	if (s->blood_frame != level.framenum)
	{
		s->blood_frame = level.framenum;
		s->blood_hits = 0;
	}
	if (s->blood_hits++ >= BLOOD_HITS)
		return;
	Blood_Send ((take >= BLOOD_HEAVY && mod != MOD_WOUND) ? TE_MOREBLOOD : TE_BLOOD, origin, back);
}

// every server frame: a dead body leaves a pool
void Blood_Think (edict_t *ent)
{
	soldier_t	*s = Soldier_Get (ent);
	vec3_t		origin, down = {0, 0, -1};

	if (!ent->deadflag || !Blood_On ())
	{
		s->drips = 0;
		s->next_drip = level.time + BLOOD_DRIP_TIME;	// he has to fall first
		return;
	}
	// his head is what is left of him when an explosion kills him
	if (s->drips >= BLOOD_DRIPS || level.time < s->next_drip || ent->s.modelindex != 255 || (ent->svflags & SVF_NOCLIENT) ||
		ent->client->limbo_mode || !ent->groundentity)
		return;

	s->drips++;
	s->next_drip = level.time + BLOOD_DRIP_TIME;
	VectorCopy (ent->s.origin, origin);
	origin[2] -= 14;
	Blood_Send (TE_BLOOD, origin, down);
}
