/*
======================================================================

BLOOD

What the server says with TE_BLOOD and TE_MOREBLOOD: where, and which way the shot came from. Any client draws some red
dots with that; this one also a mist where the bullet goes in and out, drops that fall, and the stains that they leave on the
wall behind and on the floor. A TE_BLOOD that points straight down is somebody who is bleeding, or a dead body: it only drips.

  cl_blood			0 none, 1 only the dots of always, 2 all of it
  cl_blood_time		seconds that a stain stays

The model is a flat square that looks up, with a frame of half a side of 1 and another one of 32: what is between the two is
the size (tools/gen_blood.py).

======================================================================
*/

#include "client.h"

#define BLOOD_MODEL		"models/fx/blood/tris.md2"
#define MAX_STAINS		64
#define MAX_MISTS		32
#define SPLATS			4			// skins of the stains; the one of the mist comes after them
#define SMALLEST		1.0f		// half a side of the two frames
#define BIGGEST			32.0f
#define STAIN_GROW		450			// ms that a stain takes to get to its size
#define STAIN_FADE		3000
#define STAIN_LIFT		0.35f		// over the surface

typedef struct
{
	int			born, die;			// cl.time; die 0 = free
	int			grow;				// when it began to grow
	vec3_t		origin, normal, angles;
	float		from, to;			// half a side
	int			skin;
} stain_t;

typedef struct
{
	int			born, life;			// life 0 = free
	vec3_t		origin, velocity;
	float		from, to, alpha, turn;
} mist_t;

static stain_t			stains[MAX_STAINS];
static mist_t			mists[MAX_MISTS];
static int				next_stain, next_mist;
static struct model_s	*blood_model;
static cvar_t			*cl_blood, *cl_blood_time;

extern cparticle_t		*active_particles, *free_particles;

void CL_InitBlood (void)
{
	cl_blood = Cvar_Get ("cl_blood", "2", CVAR_ARCHIVE);
	cl_blood_time = Cvar_Get ("cl_blood_time", "30", CVAR_ARCHIVE);
}

void CL_ClearBlood (void)
{
	memset (stains, 0, sizeof(stains));
	memset (mists, 0, sizeof(mists));
	next_stain = next_mist = 0;
}

void CL_RegisterBlood (void)
{
	blood_model = re.RegisterModel (BLOOD_MODEL);
}

/*
======================================================================
STAINS
======================================================================
*/

// turns the square so that it looks along normal, with yaw as the turn around it: the renderer turns the yaw first, then the
// pitch and then the roll, so the last two are the normal as seen from the square already turned
void CL_NormalAngles (vec3_t normal, float yaw, vec3_t angles)
{
	float	c = (float)cos (yaw * M_PI / 180), s = (float)sin (yaw * M_PI / 180);
	float	x = normal[0] * c + normal[1] * s, y = normal[1] * c - normal[0] * s;

	if (y > 1)
		y = 1;
	else if (y < -1)
		y = -1;
	angles[YAW] = anglemod (yaw);
	angles[PITCH] = (float)(atan2 (x, normal[2]) * 180 / M_PI);
	angles[ROLL] = (float)(asin (y) * 180 / M_PI);
}

static float Stain_Size (stain_t *s)
{
	float	f = (cl.time - s->grow) / (float)STAIN_GROW;

	return s->from + (s->to - s->from) * ((f < 0) ? 0 : (f > 1) ? 1 : f);
}

static int Stain_Time (void)
{
	float	t = cl_blood_time->value;

	return (int)(1000 * ((t < 1) ? 1 : (t > 300) ? 300 : t));
}

// is there wall under all of it? 1 yes, 0 no: it would hang in the air at a corner
static qboolean Stain_Fits (vec3_t origin, vec3_t normal, float size)
{
	vec3_t	u, v, a, b;
	trace_t	tr;
	int		i;

	if (fabs (normal[2]) > 0.7f)
		VectorSet (a, 1, 0, 0);
	else
		VectorSet (a, 0, 0, 1);
	CrossProduct (a, normal, u);
	VectorNormalize (u);
	CrossProduct (normal, u, v);

	for (i = 0; i < 4; i++)
	{
		VectorMA (origin, ((i & 1) ? size : -size), u, a);
		VectorMA (a, ((i & 2) ? size : -size), v, a);
		VectorMA (a, 2, normal, a);
		VectorMA (a, -4, normal, b);
		tr = CM_BoxTrace (a, b, vec3_origin, vec3_origin, 0, MASK_SOLID);
		if (tr.fraction == 1 || tr.startsolid)
			return false;
	}
	return true;
}

// a stain where something that goes from start to end hits the world; more: what it adds to the one that is there
static void Blood_Stain (vec3_t start, vec3_t end, float size, float more)
{
	stain_t	*s;
	trace_t	tr;
	vec3_t	d;
	int		i;

	tr = CM_BoxTrace (start, end, vec3_origin, vec3_origin, 0, MASK_SOLID);
	if (tr.fraction == 1 || tr.startsolid || (tr.surface && (tr.surface->flags & (SURF_SKY | SURF_NODRAW))))
		return;

	// on another one: that one grows
	for (i = 0, s = stains; i < MAX_STAINS; i++, s++)
	{
		if (!s->die || cl.time > s->die || DotProduct (s->normal, tr.plane.normal) < 0.95f)
			continue;
		VectorSubtract (s->origin, tr.endpos, d);
		if (VectorLength (d) > 5 + s->to * 0.3f)
			continue;
		s->from = Stain_Size (s);
		s->grow = cl.time;
		if (s->to < size)
			s->to = size;
		else if (s->to < 26 && Stain_Fits (s->origin, s->normal, (s->to + more) * 0.6f))
			s->to += more;
		s->die = cl.time + Stain_Time ();
		return;
	}

	for (i = 0; !Stain_Fits (tr.endpos, tr.plane.normal, size * 0.6f); i++)
	{
		size *= 0.6f;
		if (i == 2 || size < 2.5f)
			return;
	}

	s = &stains[next_stain++ % MAX_STAINS];
	s->born = s->grow = cl.time;
	s->die = cl.time + Stain_Time ();
	// not all of them at the same height: two that cross would flicker
	VectorMA (tr.endpos, STAIN_LIFT + 0.02f * (next_stain & 15), tr.plane.normal, s->origin);
	VectorCopy (tr.plane.normal, s->normal);
	CL_NormalAngles (s->normal, frand () * 360, s->angles);
	s->from = size * 0.35f;
	s->to = size;
	s->skin = randomMT () % SPLATS;
}

/*
======================================================================
MIST AND DROPS
======================================================================
*/

static void Blood_Mist (vec3_t origin, vec3_t dir, float speed, float from, float to, float alpha, int life)
{
	mist_t	*m = &mists[next_mist++ % MAX_MISTS];
	int		i;

	m->born = cl.time;
	m->life = life;
	for (i = 0; i < 3; i++)
	{
		m->origin[i] = origin[i] + crand () * 1.5f;
		m->velocity[i] = dir[i] * speed + crand () * 6;
	}
	m->from = from;
	m->to = to;
	m->alpha = alpha;
	m->turn = frand () * 360;
}

static void Blood_Drops (vec3_t origin, vec3_t dir, int count, float slow, float fast, float spread)
{
	cparticle_t	*p;
	float		speed;
	int			i, j;

	for (i = 0; i < count && free_particles; i++)
	{
		p = free_particles;
		free_particles = p->next;
		p->next = active_particles;
		active_particles = p;

		p->type = PT_NONE;
		p->time = (float)cl.time;
		p->color = 0xe8 + (randomMT () & 7);
		speed = slow + frand () * (fast - slow);
		for (j = 0; j < 3; j++)
		{
			p->org[j] = origin[j] + crand () * 2.5f;
			p->vel[j] = dir[j] * speed + crand () * spread;
		}
		p->vel[2] += 25;
		p->accel[0] = p->accel[1] = 0;
		p->accel[2] = -300;
		p->alpha = 1.0f;
		p->alphavel = -1.0f / (0.45f + frand () * 0.4f);
	}
}

// at the wound, dir towards whoever shot
void CL_Blood (vec3_t origin, vec3_t dir, qboolean heavy)
{
	vec3_t	out, from, to;
	float	size;
	int		i, n;

	if (!cl_blood->intvalue)
		return;
	if (cl_blood->intvalue == 1)
	{
		CL_ParticleEffect (origin, dir, 0xe8, heavy ? 120 : 60);
		return;
	}

	if (dir[2] < -0.99f)			// drips
	{
		Blood_Drops (origin, vec3_origin, 5, 0, 0, 8);
		VectorSet (to, origin[0] + crand () * 5, origin[1] + crand () * 5, origin[2] - 80);
		Blood_Stain (origin, to, 5 + frand () * 2, 5);
		return;
	}
	VectorNegate (dir, out);

	Blood_Drops (origin, dir, heavy ? 26 : 14, 20, 90, 30);
	Blood_Drops (origin, out, heavy ? 44 : 22, 50, 230, 40);

	// his own blood is over his eyes: only the drops
	VectorSubtract (origin, cl.refdef.vieworg, from);
	if (VectorLength (from) > 36)
	{
		Blood_Mist (origin, dir, 16, 3, heavy ? 17.0f : 13.0f, 1, heavy ? 480 : 380);
		if (heavy)
			Blood_Mist (origin, dir, 34, 2, 12, 0.85f, 380);
		VectorMA (origin, 16, out, from);
		Blood_Mist (from, out, 55, 3, heavy ? 20.0f : 14.0f, 0.8f, heavy ? 500 : 380);
	}

	// the wall behind him
	for (i = 0, n = heavy ? 3 : 1; i < n; i++)
	{
		float	reach = heavy ? 300.0f : 220.0f, spread = i ? 0.35f : 0.12f;

		VectorSet (to, out[0] + crand () * spread, out[1] + crand () * spread, out[2] + crand () * spread - 0.06f);
		VectorMA (origin, reach, to, to);
		size = heavy ? 13 + frand () * 8 : 7 + frand () * 5;
		Blood_Stain (origin, to, i ? size * 0.5f : size, 2);
	}
	// and the floor, a bit further than he is
	for (i = 0, n = heavy ? 3 : 1; i < n; i++)
	{
		VectorMA (origin, 6 + frand () * 46, out, to);
		VectorSet (to, to[0] + crand () * 16, to[1] + crand () * 16, origin[2] - 110);
		Blood_Stain (origin, to, heavy ? 6 + frand () * 7 : 4 + frand () * 4, 2);
	}
}

/*
======================================================================
DRAWING
======================================================================
*/

static void Blood_Draw (vec3_t origin, vec3_t angles, float size, int skin, float alpha, int flags)
{
	entity_t	ent;

	memset (&ent, 0, sizeof(ent));
	ent.model = blood_model;
	VectorCopy (origin, ent.origin);
	VectorCopy (origin, ent.oldorigin);
	VectorCopy (angles, ent.angles);
	ent.oldframe = 0;
	ent.frame = 1;
	ent.backlerp = 1 - (size - SMALLEST) / (BIGGEST - SMALLEST);
	ent.skinnum = skin;
	ent.flags = RF_TRANSLUCENT | flags;
	ent.alpha = alpha;
	V_AddEntity (&ent);
}

// after the rest of the entities: there is only room for some, and these are the ones that can be missing
void CL_AddBlood (void)
{
	stain_t	*s;
	mist_t	*m;
	vec3_t	d, back, angles, origin;
	float	f;
	int		i;

	if (!blood_model || cl_blood->intvalue < 2)
		return;

	for (i = 0, s = stains; i < MAX_STAINS; i++, s++)
	{
		if (!s->die)
			continue;
		if (cl.time > s->die)
		{
			s->die = 0;
			continue;
		}
		VectorSubtract (s->origin, cl.refdef.vieworg, d);
		// behind the eyes, seen from the back, or too far
		if (DotProduct (d, s->normal) > 0 || DotProduct (d, cl.v_forward) < -BIGGEST || VectorLength (d) > 1400)
			continue;
		f = (s->die - cl.time) / (float)STAIN_FADE;
		Blood_Draw (s->origin, s->angles, Stain_Size (s), s->skin, (f < 1) ? f : 1, 0);
	}

	VectorNegate (cl.v_forward, back);
	for (i = 0, m = mists; i < MAX_MISTS; i++, m++)
	{
		if (!m->life)
			continue;
		f = (cl.time - m->born) / (float)m->life;
		if (f >= 1 || f < 0)
		{
			m->life = 0;
			continue;
		}
		VectorMA (m->origin, f * m->life * 0.001f * (1 - f * 0.4f), m->velocity, origin);
		CL_NormalAngles (back, m->turn, angles);
		Blood_Draw (origin, angles, m->from + (m->to - m->from) * (float)sqrt (f), SPLATS, m->alpha * (1 - f) * ((f < 0.6f) ? 1 : (1 - f) / 0.4f), RF_FULLBRIGHT);		// in the dark he also has to see that he hit
	}
}
