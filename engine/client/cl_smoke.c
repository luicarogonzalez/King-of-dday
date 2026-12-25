/*
======================================================================

SMOKE

The cloud of a smoke grenade. For the server it is one entity with the model SMOKE_CLOUD, whose frame says how far it has got: 0
to 9 it grows, there it stays, 10 to 19 it goes. The other clients draw that model, a closed lump; here it is made of soft
puffs turned to the eyes. It hides who is behind, so there is no option to have less of it, and its puffs come from the number of
the entity: everybody sees the same cloud.

The puff is a flat square with a frame of half a side of 1 and another one of 96 (tools/gen_smoke.py), as in cl_blood.c.

======================================================================
*/

#include "client.h"

#define SMOKE_CLOUD		"models/objects/smokecloud/tris.md2"
#define SMOKE_MODEL		"models/fx/smoke/tris.md2"
#define MAX_CLOUDS		8			// as many as the game has
#define PUFFS			42
#define PUFF_SKINS		3
#define SMALLEST		1.0f
#define BIGGEST			96.0f
#define CLOUD_RADIUS	92.0f		// where the middle of the puffs is, at most
#define CLOUD_FULL		9
#define CLOUD_LAST		19

typedef struct
{
	int		number;						// of the entity; 0 = free
	int		seen;						// cl.time
	vec3_t	origin;
	float	frame;
	vec3_t	puff[PUFFS];				// where each one ends, without going through the walls
	float	size[PUFFS];
} cloud_t;

typedef struct
{
	vec3_t	origin;
	float	size, alpha, turn, dist;
	int		skin;
} puff_t;

static cloud_t			clouds[MAX_CLOUDS];
static struct model_s	*smoke_model;
static int				cloud_index;	// in the models of this server

void CL_ClearSmoke (void)
{
	memset (clouds, 0, sizeof(clouds));
}

void CL_RegisterSmoke (void)
{
	int		i;

	smoke_model = re.RegisterModel (SMOKE_MODEL);
	cloud_index = 0;
	for (i = 1; i < MAX_MODELS && cl.configstrings[CS_MODELS + i][0]; i++)
	{
		if (!strcmp (cl.configstrings[CS_MODELS + i], SMOKE_CLOUD))
			cloud_index = i;
	}
}

// always the same number between 0 and 1 for the same two
static float Smoke_Random (int a, int b)
{
	unsigned	n = (unsigned)a * 374761393u + (unsigned)b * 668265263u;

	n = (n ^ (n >> 13)) * 1274126177u;
	return ((n ^ (n >> 16)) & 0xffff) / 65535.0f;
}

static void Cloud_Make (cloud_t *c)
{
	vec3_t	middle, d;
	trace_t	tr;
	float	turn, up, r, len;
	int		i;

	VectorSet (middle, c->origin[0], c->origin[1], c->origin[2] + 30);
	for (i = 0; i < PUFFS; i++)
	{
		// spread evenly over half a ball, more of them near the edge
		up = (i + 0.5f) / PUFFS;
		turn = i * 2.39996f + c->number;
		r = CLOUD_RADIUS * (float)sqrt (0.12f + 0.88f * Smoke_Random (c->number, i));
		len = (float)sqrt (1 - up * up) * r;
		VectorSet (d, c->origin[0] + (float)cos (turn) * len, c->origin[1] + (float)sin (turn) * len, c->origin[2] + 12 + up * r * 0.85f);
		c->size[i] = 50 + 22 * Smoke_Random (c->number, i + 100);

		tr = CM_BoxTrace (middle, d, vec3_origin, vec3_origin, 0, MASK_SOLID);
		if (tr.startsolid)
			VectorCopy (c->origin, c->puff[i]);
		else if (tr.fraction < 1)		// back from the wall, or half of the puff would be on the other side
			VectorMA (tr.endpos, 22, tr.plane.normal, c->puff[i]);
		else
			VectorCopy (d, c->puff[i]);
	}
}

// from the entities of the frame. true: it was a cloud, and it is drawn later
qboolean CL_SmokeCloud (int number, int modelindex, vec3_t origin, float frame)
{
	cloud_t	*c = NULL;
	int		i;

	if (!cloud_index || modelindex != cloud_index || !smoke_model)
		return false;

	for (i = 0; i < MAX_CLOUDS; i++)
	{
		if (clouds[i].number == number && cl.time - clouds[i].seen < 1000 && VectorCompare (clouds[i].origin, origin))
		{
			c = &clouds[i];
			break;
		}
		if (!c || clouds[i].seen < c->seen)
			c = &clouds[i];
	}
	if (i == MAX_CLOUDS)
	{
		c->number = number;
		VectorCopy (origin, c->origin);
		Cloud_Make (c);
	}
	c->seen = cl.time;
	c->frame = frame;
	return true;
}

static int Puff_Compare (const void *a, const void *b)
{
	float	d = ((const puff_t *)b)->dist - ((const puff_t *)a)->dist;

	return (d > 0) ? 1 : (d < 0) ? -1 : 0;
}

void CL_AddSmoke (void)
{
	static puff_t	list[MAX_CLOUDS * PUFFS];
	vec3_t			d, back;
	entity_t		ent;
	int				i, j, n = 0;

	for (i = 0; i < MAX_CLOUDS; i++)
	{
		cloud_t	*c = &clouds[i];
		float	grow, gone, t = cl.time * 0.001f;

		if (!c->number || c->seen != cl.time)
			continue;
		grow = c->frame / CLOUD_FULL;
		grow = (grow > 1) ? 1 : grow;
		grow = 1 - (1 - grow) * (1 - grow);
		gone = (c->frame - CLOUD_FULL) / (CLOUD_LAST - CLOUD_FULL);
		gone = (gone < 0) ? 0 : (gone > 1) ? 1 : gone;

		for (j = 0; j < PUFFS; j++)
		{
			puff_t	*p = &list[n];
			float	phase = j * 1.7f;

			VectorSubtract (c->puff[j], c->origin, d);
			VectorMA (c->origin, 0.15f + 0.85f * grow, d, p->origin);
			p->origin[0] += 5 * (float)sin (t * 0.7f + phase);
			p->origin[1] += 5 * (float)cos (t * 0.6f + phase);
			p->origin[2] += 3 * (float)sin (t * 0.9f + phase) + 20 * gone;
			VectorSubtract (p->origin, cl.refdef.vieworg, d);
			p->dist = DotProduct (d, cl.v_forward);
			p->size = c->size[j] * (0.25f + 0.75f * grow) * (1 + 0.35f * gone);
			if (p->dist < 4)		// behind the eyes
				continue;
			p->alpha = 0.97f * (1 - gone) * (1 - gone * 0.5f);
			p->turn = j * 47 + ((j & 1) ? 7 : -7) * t;
			p->skin = j % PUFF_SKINS;
			n++;
		}
	}
	if (!n)
		return;

	qsort (list, n, sizeof(list[0]), Puff_Compare);
	VectorNegate (cl.v_forward, back);
	for (i = 0; i < n; i++)
	{
		memset (&ent, 0, sizeof(ent));
		ent.model = smoke_model;
		VectorCopy (list[i].origin, ent.origin);
		VectorCopy (list[i].origin, ent.oldorigin);
		CL_NormalAngles (back, list[i].turn, ent.angles);
		ent.frame = 1;
		ent.backlerp = 1 - (list[i].size - SMALLEST) / (BIGGEST - SMALLEST);
		ent.skinnum = list[i].skin;
		ent.flags = RF_TRANSLUCENT | RF_MINLIGHT;
		ent.alpha = list[i].alpha;
		V_AddEntity (&ent);
	}
}
