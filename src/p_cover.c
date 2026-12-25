/*
======================================================================

COVER: sandbags, crates, drums, hay, rocks, ruins, a burnt tank... on the open parts of a map, others in each match

The maps of D-Day were made for two sides that advance: for everybody against everybody they are too open, and who has a
corner wins. It is the idea of the structures of Vortex (map_structures.c), with the things of this war and another way to
choose the places: the more open a spot is, the sooner it gets one.

A compiled map takes no new brushes, so a piece is entities: square boxes (SOLID_BBOX) for the collision and the models of
tools/gen_cover.py for the look. The protocol sends a box as square and centered, and the clients predict with that, so
every box is one: a long piece is a row of them, the ones without a look with a model that has nothing to see. All sizes
are multiples of 8. Traces for MASK_SOLID go through them (a box is CONTENTS_MONSTER): that is what Cover_Blocks is for.

Where: the floor that a player walks to from the places where players come in is flooded on each load. How open a spot is:
how far he sees from it, on average, and never more than what he has to run to the nearest piece. The most open ones first,
until none is over cover_gap or there are cover_count.

Nobody can be shut in, and nothing floats: a piece only goes where its footprint and CLEARANCE around it are open floor of
the world, flat under it, with nothing of the map in there (doors, lifts, triggers, places to come in, objectives, water);
the rings of two pieces do not touch the boxes of the other one. So any way through a piece can go around it. Against a wall
the ring is open on the other sides. The bots walk on routes that were made without them: a piece never cuts the only way
between two points (AI_CoverFits), and the links that it does cut are taken out.

  sv cover					what there is
  sv cover reroll|clear|verify	others; none until the next map; is every spot still reached?
  sv cover measure			how open the map is, with and without them
  sv cover ban|pin <n>		never there again; always there. In cover/<map>.txt
  cover 0					none, from the next map on

In a free for all it also adds places to come in where a map has few (ffa_spots).

======================================================================
*/

#include "g_local.h"
#include <ctype.h>
#include <time.h>

#define COVER_CLASS			"cover"
#define COVER_MAX			48		// pieces on a map
#define MAX_PARTS			8
#define MAX_KEEP			768
#define MAX_BANS			64

#define CLEARANCE			56		// open floor around a piece
#define HEADROOM			96
#define FLAT				10		// what the floor under a piece may go up and down: it stands on the lowest, a bit into the rest
#define FLOOR_STEP			18		// over the floor the open box starts: lower bumps are steps
#define FLOOR_PROBE			28
#define RING_DOWN			24
#define RING_UP				18
#define RING_SLOPE			0.7f
#define FLAT_SLOPE			0.95f
#define LIFT				16		// from the bottom of a model to its origin, which is where its light is taken: never under the ground
#define WALL_GAP			2
#define WALL_DEPTH			24		// a wall is this near all along the side of a piece: no player fits in less
#define WALL_SEARCH			96
#define TRACE_BUDGET		400000	// ~50 ms

enum { CM_NULL, CM_CRATE, CM_SUPPLY, CM_DRUMS, CM_BAGS, CM_RUIN, CM_HAY, CM_ROCK, CM_TANK, CM_TREE, CM_TOTAL };
static char	*cover_models[CM_TOTAL] =
{
	"models/objects/cover/null/tris.md2",
	"models/objects/cover/crate/tris.md2",		// frames: cubes of 32, 48, 64
	"models/objects/cover/supply/tris.md2",		// 64 x 64 x 56
	"models/objects/cover/drums/tris.md2",		// 64 x 64 x 40
	"models/objects/cover/bags/tris.md2",		// 96 x 32 x 40
	"models/objects/cover/ruin/tris.md2",		// 96 x 32, 80 high at -x and 40 at +x
	"models/objects/cover/hay/tris.md2",		// 64 x 64 x 64
	"models/objects/cover/rock/tris.md2",		// 96 x 96 x 56
	"models/objects/cover/tank/tris.md2",		// 192 x 96 x 56, the turret 88
	"models/objects/cover/tree/tris.md2"		// a dead one, 105 high
};
#define COVER_SKINS			3		// of the picture that most of them share

#define SW_PX				1		// the sides of a footprint against a wall: side n (+x, -x, +y, -y) is bit 1 << n
#define SW_NX				2
#define SW_PY				4
#define SW_NY				8

typedef struct
{
	int		model, frame;
	float	x, y, z;		// its bottom center, in the frame of the piece
	int		yaw;			// quarter turns
	int		half;			// half the side of its box, 0: only the look
	int		height;
} part_t;

#define PF_OPEN				1		// away from the walls
#define PF_WALL				2		// against one, or in a corner
#define PF_SKY				4		// only out of the houses...
#define PF_SOIL				8		// ...and on grass, earth, sand...
#define PF_BIG				16		// one on a map

typedef struct
{
	char	*name;
	int		weight, flags, numparts;
	part_t	parts[MAX_PARTS];
} piece_t;

// boxes touch, or leave gaps where no player fits (< 32)
static piece_t	pieces[] =
{
	{ "crate", 1, PF_OPEN | PF_WALL, 1, {
		{ CM_CRATE, 1, 0, 0, 0, 0, 24, 48 } } },
	{ "crates", 3, PF_OPEN | PF_WALL, 3, {
		{ CM_CRATE, 1, 0, 0, 0, 0, 24, 48 },
		{ CM_CRATE, 0, 4, -4, 48, 1, 16, 32 },
		{ CM_CRATE, 0, 42, 6, 0, 0, 16, 32 } } },
	{ "crate pile", 4, PF_OPEN | PF_WALL, 4, {
		{ CM_CRATE, 2, 0, 0, 0, 0, 32, 64 },
		{ CM_CRATE, 1, 6, -4, 64, 1, 24, 48 },
		{ CM_CRATE, 0, 50, 10, 0, 0, 16, 32 },
		{ CM_CRATE, 1, -6, -58, 0, 3, 24, 48 } } },
	{ "supplies", 3, PF_OPEN | PF_WALL, 1, {
		{ CM_SUPPLY, 0, 0, 0, 0, 0, 32, 56 } } },
	{ "supplies and drums", 2, PF_OPEN | PF_WALL, 2, {
		{ CM_SUPPLY, 0, 0, 0, 0, 0, 32, 56 },
		{ CM_DRUMS, 0, 66, -10, 0, 0, 32, 40 } } },
	{ "drums", 2, PF_OPEN | PF_WALL, 1, {
		{ CM_DRUMS, 0, 0, 0, 0, 0, 32, 40 } } },
	{ "sandbags", 4, PF_OPEN, 3, {
		{ CM_BAGS, 0, 0, 0, 0, 0, 16, 40 },
		{ CM_NULL, 0, -32, 0, 0, 0, 16, 40 },
		{ CM_NULL, 0, 32, 0, 0, 0, 16, 40 } } },
	{ "sandbag corner", 4, PF_OPEN, 6, {
		{ CM_BAGS, 0, 0, 0, 0, 0, 16, 40 },
		{ CM_NULL, 0, -32, 0, 0, 0, 16, 40 },
		{ CM_NULL, 0, 32, 0, 0, 0, 16, 40 },
		{ CM_BAGS, 0, 32, 64, 0, 1, 16, 40 },
		{ CM_NULL, 0, 32, 32, 0, 0, 16, 40 },
		{ CM_NULL, 0, 32, 96, 0, 0, 16, 40 } } },
	{ "sandbag wall", 5, PF_OPEN, 4, {				// two, one on the other
		{ CM_BAGS, 0, 0, 0, 0, 0, 16, 80 },
		{ CM_NULL, 0, -32, 0, 0, 0, 16, 80 },
		{ CM_NULL, 0, 32, 0, 0, 0, 16, 80 },
		{ CM_BAGS, 0, 0, 0, 39, 2, 0, 0 } } },
	{ "ruin", 6, PF_OPEN | PF_SKY, 3, {
		{ CM_RUIN, 0, 0, 0, 0, 0, 16, 64 },
		{ CM_NULL, 0, -32, 0, 0, 0, 16, 80 },
		{ CM_NULL, 0, 32, 0, 0, 0, 16, 40 } } },
	{ "ruin corner", 4, PF_OPEN | PF_SKY, 6, {		// the high ends together
		{ CM_RUIN, 0, 0, 0, 0, 2, 16, 64 },
		{ CM_NULL, 0, 32, 0, 0, 0, 16, 80 },
		{ CM_NULL, 0, -32, 0, 0, 0, 16, 40 },
		{ CM_RUIN, 0, 32, 64, 0, 1, 16, 64 },
		{ CM_NULL, 0, 32, 32, 0, 0, 16, 80 },
		{ CM_NULL, 0, 32, 96, 0, 0, 16, 40 } } },
	{ "hay", 3, PF_OPEN | PF_WALL | PF_SKY | PF_SOIL, 1, {
		{ CM_HAY, 0, 0, 0, 0, 0, 32, 64 } } },
	{ "hay pile", 2, PF_OPEN | PF_SKY | PF_SOIL, 2, {
		{ CM_HAY, 0, 0, 0, 0, 0, 32, 64 },
		{ CM_HAY, 0, 66, 22, 0, 1, 32, 64 } } },
	{ "rock", 4, PF_OPEN | PF_SKY | PF_SOIL, 1, {
		{ CM_ROCK, 0, 0, 0, 0, 0, 48, 56 } } },
	{ "tree", 2, PF_OPEN | PF_SKY | PF_SOIL, 1, {
		{ CM_TREE, 0, 0, 0, 0, 0, 8, 104 } } },
	{ "tank", 5, PF_OPEN | PF_SKY | PF_BIG, 4, {
		{ CM_TANK, 0, 0, 0, 0, 0, 0, 0 },
		{ CM_NULL, 0, -48, 0, 0, 0, 48, 56 },
		{ CM_NULL, 0, 48, 0, 0, 0, 48, 56 },
		{ CM_NULL, 0, -8, 0, 56, 0, 32, 32 } } },
};
#define NUM_PIECES		((int)(sizeof(pieces) / sizeof(pieces[0])))

typedef struct
{
	int			piece, yaw, skin, walls;
	qboolean	pinned;
	vec3_t		origin;				// on the floor
	vec3_t		fp_mins, fp_maxs;	// the boxes, from the floor to the top
	vec3_t		rg_mins, rg_maxs;	// and the open ring around them
	edict_t		*ents[MAX_PARTS];
	int			numents;
} placed_t;

static placed_t	placed[COVER_MAX];
static int		numplaced;

static struct { vec3_t mins, maxs; qboolean ring; }		keep[MAX_KEEP];		// ring: not even in the ring of a piece
static int		numkeep;
static struct { vec3_t org; float radius; }				bans[MAX_BANS];
static int		numbans;
static struct { char piece[32]; vec3_t org; int yaw, skin, walls; }	pins[COVER_MAX];
static int		numpins;

static cvar_t	*cover, *cover_count, *cover_gap, *cover_ents;

// why a place was not good
enum { NO_WALL, NO_FLOOR, NO_FLAT, NO_OPEN, NO_RING, NO_KEEP, NO_NEAR, NO_BAN, NO_POCKET, NO_KIND, NO_BOTS, NO_GROUND, NO_TOTAL };
static char		*no_names[NO_TOTAL] = { "wall", "floor", "not flat", "not open", "ring", "things of the map", "other cover", "banned", "pocket",
					"kind of floor", "way of the bots", "ground" };
static int		no_count[NO_TOTAL], no_last;

static int		traces;

#define Lowest(a, b)	((a) < (b) ? (a) : (b))
#define Highest(a, b)	((a) > (b) ? (a) : (b))

static trace_t Cover_Trace (vec3_t start, vec3_t mins, vec3_t maxs, vec3_t end, int mask)
{
	traces++;
	return gi.trace (start, mins, maxs, end, NULL, mask);
}

/*
r1q2 answers what goes over sv_max_traces_per_frame with an empty trace, as if nothing were there: the limit is lifted
while this works. It is put back when the engine has begun to count again, which it does at the start of a frame but not
for the two that it runs right after a map loads
*/
static char		trace_limit[32];
static int		limit_frames;

static void Trace_Limit (qboolean lift)
{
	if (lift)
	{
		if (!trace_limit[0])
			Com_sprintf (trace_limit, sizeof(trace_limit), "%s", gi.cvar ("sv_max_traces_per_frame", "50000", 0)->string);
		gi.cvar_set ("sv_max_traces_per_frame", "100000000");
		limit_frames = 0;
	}
	else if (trace_limit[0])
		limit_frames = 3;
}

void Cover_RunFrame (void)
{
	if (limit_frames > 0 && --limit_frames == 0)
	{
		gi.cvar_set ("sv_max_traces_per_frame", trace_limit);
		trace_limit[0] = 0;
	}
}

/*
======================================================================
WHAT IT STOPS
======================================================================
*/

// the line from a to b goes through a box of the cover. The traces that look for walls do not see them
qboolean Cover_Blocks (vec3_t a, vec3_t b)
{
	int		i, j, k;

	for (i = 0; i < numplaced; i++)
	{
		for (j = 0; j < placed[i].numents; j++)
		{
			edict_t	*e = placed[i].ents[j];
			float	t0 = 0, t1 = 1;

			if (e->solid != SOLID_BBOX)
				continue;
			for (k = 0; k < 3 && t0 < t1; k++)
			{
				float	lo = e->s.origin[k] + e->mins[k], hi = e->s.origin[k] + e->maxs[k], d = b[k] - a[k], u, v;

				if (fabs (d) < 0.001f)
				{
					if (a[k] <= lo || a[k] >= hi)
						t1 = -1;
					continue;
				}
				u = (lo - a[k]) / d;
				v = (hi - a[k]) / d;
				t0 = Highest (t0, Lowest (u, v));
				t1 = Lowest (t1, Highest (u, v));
			}
			if (t1 - t0 > 0.0001f)
				return true;
		}
	}
	return false;
}

/*
======================================================================
SHAPES
======================================================================
*/

static void Turn (float x, float y, int yaw, float *ox, float *oy)
{
	switch (yaw & 3)
	{
	case 0:		*ox = x;	*oy = y;	break;
	case 1:		*ox = -y;	*oy = x;	break;
	case 2:		*ox = -x;	*oy = -y;	break;
	default:	*ox = y;	*oy = -x;	break;
	}
}

// the boxes of a piece turned yaw, around its origin; returns its height
static float Piece_Bounds (int p, int yaw, vec3_t mins, vec3_t maxs)
{
	int		i;
	float	x, y;

	VectorSet (mins, 99999, 99999, 0);
	VectorSet (maxs, -99999, -99999, 0);
	for (i = 0; i < pieces[p].numparts; i++)
	{
		part_t	*part = &pieces[p].parts[i];

		if (!part->half)
			continue;
		Turn (part->x, part->y, yaw, &x, &y);
		mins[0] = Lowest (mins[0], x - part->half);
		mins[1] = Lowest (mins[1], y - part->half);
		maxs[0] = Highest (maxs[0], x + part->half);
		maxs[1] = Highest (maxs[1], y + part->half);
		maxs[2] = Highest (maxs[2], part->z + part->height);
	}
	return maxs[2];
}

static qboolean Overlap (vec3_t amins, vec3_t amaxs, vec3_t bmins, vec3_t bmaxs)
{
	return (amins[0] < bmaxs[0] && amaxs[0] > bmins[0] && amins[1] < bmaxs[1] && amaxs[1] > bmins[1] &&
		amins[2] < bmaxs[2] && amaxs[2] > bmins[2]);
}

static float Dist2D (vec3_t a, vec3_t b)
{
	return sqrt ((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]));
}

// a gap among the boxes where a player fits has to open to the ring, and not end against a wall. On the grid of the edges
// of where the boxes do not let his center be; no traces
#define PK_MAX		(2 * MAX_PARTS + 6)

static void Sort_Unique (float *v, int *n)
{
	int		i, j;
	float	t;

	for (i = 1; i < *n; i++)
	{
		for (j = i; j > 0 && v[j - 1] > v[j]; j--)
		{
			t = v[j];
			v[j] = v[j - 1];
			v[j - 1] = t;
		}
	}
	for (i = j = 0; i < *n; i++)
	{
		if (!j || v[i] - v[j - 1] > 0.01f)
			v[j++] = v[i];
	}
	*n = j;
}

static qboolean Pockets_Open (int p, int yaw, int walls)
{
	piece_t		*pc = &pieces[p];
	float		b[MAX_PARTS][4], xs[PK_MAX], ys[PK_MAX], lim[4], out[4], x, y;
	byte		cell[PK_MAX][PK_MAX];		// 0 free, 1 a box, 2 reached from the ring
	int			queue[PK_MAX * PK_MAX], head = 0, tail = 0, nb = 0, nx = 0, ny = 0, i, j, k, ci, cj;
	vec3_t		mins, maxs;
	static const int	steps[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };

	Piece_Bounds (p, yaw, mins, maxs);
	for (i = 0; i < 4; i++)
	{
		float	sign = (i & 1) ? -1 : 1, edge = (i & 1) ? mins[i >> 1] : maxs[i >> 1];

		lim[i] = edge + sign * ((walls & (1 << i)) ? WALL_GAP - 16 : 17);		// as far as his center goes
		out[i] = edge + sign * 16;												// over it, he is in the ring
		if (i < 2)
		{
			xs[nx++] = lim[i];
			xs[nx++] = out[i];
		}
		else
		{
			ys[ny++] = lim[i];
			ys[ny++] = out[i];
		}
	}
	if (lim[1] >= lim[0] || lim[3] >= lim[2])
		return true;
	for (i = 0; i < pc->numparts; i++)
	{
		if (!pc->parts[i].half || pc->parts[i].z >= 28)
			continue;		// on another box
		Turn (pc->parts[i].x, pc->parts[i].y, yaw, &x, &y);
		xs[nx++] = b[nb][0] = x - pc->parts[i].half - 15.9f;
		xs[nx++] = b[nb][1] = x + pc->parts[i].half + 15.9f;
		ys[ny++] = b[nb][2] = y - pc->parts[i].half - 15.9f;
		ys[ny++] = b[nb][3] = y + pc->parts[i].half + 15.9f;
		nb++;
	}
	for (i = j = 0; i < nx; i++)
		if (xs[i] >= lim[1] && xs[i] <= lim[0])
			xs[j++] = xs[i];
	nx = j;
	for (i = j = 0; i < ny; i++)
		if (ys[i] >= lim[3] && ys[i] <= lim[2])
			ys[j++] = ys[i];
	ny = j;
	Sort_Unique (xs, &nx);
	Sort_Unique (ys, &ny);

	for (i = 0; i < nx - 1; i++)
	{
		for (j = 0; j < ny - 1; j++)
		{
			x = (xs[i] + xs[i + 1]) / 2;
			y = (ys[j] + ys[j + 1]) / 2;
			cell[i][j] = 0;
			for (k = 0; k < nb; k++)
				if (x > b[k][0] && x < b[k][1] && y > b[k][2] && y < b[k][3])
					cell[i][j] = 1;
			if (!cell[i][j] && ((x > out[0] && !(walls & SW_PX)) || (x < out[1] && !(walls & SW_NX)) ||
				(y > out[2] && !(walls & SW_PY)) || (y < out[3] && !(walls & SW_NY))))
			{
				cell[i][j] = 2;
				queue[tail++] = i * PK_MAX + j;
			}
		}
	}
	while (head < tail)
	{
		i = queue[head] / PK_MAX;
		j = queue[head++] % PK_MAX;
		for (k = 0; k < 4; k++)
		{
			ci = i + steps[k][0];
			cj = j + steps[k][1];
			if (ci < 0 || cj < 0 || ci >= nx - 1 || cj >= ny - 1 || cell[ci][cj])
				continue;
			cell[ci][cj] = 2;
			queue[tail++] = ci * PK_MAX + cj;
		}
	}
	for (i = 0; i < nx - 1; i++)
		for (j = 0; j < ny - 1; j++)
			if (!cell[i][j])
				return false;
	return true;
}

/*
======================================================================
A PLACE FOR A PIECE
======================================================================
*/

static char		floor_name[32];		// texture of the last floor

// the floor under x, y: of the world, not sky nor clip, not under water, at least that flat
static qboolean Floor_Under (float x, float y, float z, float min_slope, float *floor_z)
{
	vec3_t	start, end;
	trace_t	tr;

	VectorSet (start, x, y, z + FLOOR_PROBE);
	VectorSet (end, x, y, z - FLOOR_PROBE);
	tr = Cover_Trace (start, NULL, NULL, end, MASK_SOLID | CONTENTS_PLAYERCLIP | CONTENTS_MONSTERCLIP);
	if (tr.startsolid || tr.allsolid || tr.fraction == 1 || tr.ent != world || tr.plane.normal[2] < min_slope)
		return false;
	if ((tr.contents & (CONTENTS_PLAYERCLIP | CONTENTS_MONSTERCLIP)) || (tr.surface && (tr.surface->flags & (SURF_SKY | SURF_NODRAW))))
		return false;
	VectorCopy (tr.endpos, start);
	start[2] += 4;
	if (gi.pointcontents (start) & (MASK_WATER | CONTENTS_SOLID))
		return false;
	Com_sprintf (floor_name, sizeof(floor_name), "%s", tr.surface ? tr.surface->name : "");
	*floor_z = tr.endpos[2];
	return true;
}

static qboolean Is_Soil (const char *texture)
{
	static const char	*soil[] = { "grass", "gras", "dirt", "mud", "sand", "ground", "grnd", "snow", "earth", "soil", "field", "beach", "gravel", "mulch",
							"leaves", "terr", "desert", "hay", "mossy", "dune", NULL };
	const char	*name = strrchr (texture, '/');
	char		low[32];
	int			i;

	Com_sprintf (low, sizeof(low), "%s", name ? name + 1 : texture);
	for (i = 0; low[i]; i++)
		low[i] = tolower (low[i]);
	if (strstr (low, "sandb") || strstr (low, "wall") || strstr (low, "stone") || strstr (low, "floor"))
		return false;
	for (i = 0; soil[i]; i++)
		if (strstr (low, soil[i]))
			return true;
	return false;
}

static qboolean Under_Sky (vec3_t p)
{
	vec3_t	start, end;
	trace_t	tr;

	VectorCopy (p, start);
	start[2] += 32;
	VectorCopy (start, end);
	end[2] += 8192;
	tr = Cover_Trace (start, NULL, NULL, end, MASK_SOLID);
	return (tr.fraction < 1 && tr.surface && (tr.surface->flags & SURF_SKY));
}

// is the side of a footprint against the wall of the map all along it, up to its top? A door or a window there would be shut
static qboolean Wall_Behind (vec3_t mins, vec3_t maxs, float floor_z, float height, int side)
{
	int		axis = side >> 1, along = !axis;
	float	sign = (side & 1) ? -1 : 1, edge = (side & 1) ? mins[axis] : maxs[axis], a, z;
	vec3_t	start, end, bmins, bmaxs;
	trace_t	tr;

	bmins[axis] = -1;
	bmaxs[axis] = 1;
	bmins[along] = -8;
	bmaxs[along] = 8;
	bmins[2] = 0;
	bmaxs[2] = height - FLOOR_STEP;
	for (a = mins[along] + 8; ; a += 16)
	{
		a = Lowest (a, maxs[along] - 8);
		start[axis] = edge - sign;
		start[along] = a;
		start[2] = floor_z + FLOOR_STEP;
		VectorCopy (start, end);
		end[axis] += sign * WALL_DEPTH;
		tr = Cover_Trace (start, bmins, bmaxs, end, MASK_SOLID);
		if (tr.startsolid || tr.allsolid || tr.fraction == 1 || tr.ent != world)
			return false;
		if (a >= maxs[along] - 8)
			break;
	}
	for (a = mins[along] + 1; ; a += 16)
	{
		a = Lowest (a, maxs[along] - 1);
		for (z = floor_z + FLOOR_STEP; ; z += 16)
		{
			z = Lowest (z, floor_z + height - 1);
			start[axis] = edge - sign;
			start[along] = a;
			start[2] = z;
			VectorCopy (start, end);
			end[axis] += sign * (1 + WALL_DEPTH);
			tr = Cover_Trace (start, NULL, NULL, end, MASK_SOLID);
			if (tr.startsolid || tr.fraction == 1 || tr.ent != world)
				return false;
			if (z >= floor_z + height - 1)
				break;
		}
		if (a >= maxs[along] - 1)
			break;
	}
	return true;
}

static void Ring_Of (vec3_t mins, vec3_t maxs, float floor_z, float top, int walls, vec3_t rmins, vec3_t rmaxs)
{
	VectorSet (rmins, mins[0] - ((walls & SW_NX) ? 0 : CLEARANCE), mins[1] - ((walls & SW_NY) ? 0 : CLEARANCE), floor_z - RING_DOWN);
	VectorSet (rmaxs, maxs[0] + ((walls & SW_PX) ? 0 : CLEARANCE), maxs[1] + ((walls & SW_PY) ? 0 : CLEARANCE), floor_z + top);
}

static qboolean Ring_Empty (vec3_t rmins, vec3_t rmaxs, float floor_z)
{
	vec3_t	center, bmins, bmaxs;
	trace_t	tr;

	VectorSet (center, (rmins[0] + rmaxs[0]) / 2, (rmins[1] + rmaxs[1]) / 2, floor_z + FLOOR_STEP);
	VectorSet (bmins, rmins[0] - center[0], rmins[1] - center[1], 0);
	VectorSet (bmaxs, rmaxs[0] - center[0], rmaxs[1] - center[1], rmaxs[2] - center[2]);
	tr = Cover_Trace (center, bmins, bmaxs, center, MASK_PLAYERSOLID | CONTENTS_MONSTERCLIP | CONTENTS_DEADMONSTER | MASK_WATER);
	return (!tr.startsolid && !tr.allsolid);
}

static qboolean Not (int why)
{
	no_last = why;
	return false;
}

// can piece p, turned yaw, stand on the floor at spot, with walls (SW_*) behind it? Fills out
static qboolean Piece_Fits (int p, int yaw, vec3_t spot, int walls, placed_t *out)
{
	vec3_t	lmins, lmaxs, fmins, fmaxs, rmins, rmaxs, center;
	float	x, y, z, zlo = 99999, zhi = -99999, height, top;
	int		i;

	if (((walls & SW_PX) && (walls & SW_NX)) || ((walls & SW_PY) && (walls & SW_NY)))
		return Not (NO_WALL);		// the ring would be in two halves
	if (!Pockets_Open (p, yaw, walls))
		return Not (NO_POCKET);

	height = Piece_Bounds (p, yaw, lmins, lmaxs);
	top = Highest (HEADROOM, height + 24);
	VectorSet (fmins, spot[0] + lmins[0], spot[1] + lmins[1], 0);
	VectorSet (fmaxs, spot[0] + lmaxs[0], spot[1] + lmaxs[1], 0);

	// a first look: most places fail here, with two traces and not a hundred
	if (!Floor_Under (spot[0], spot[1], spot[2], FLAT_SLOPE, &z))
		return Not (NO_FLOOR);
	VectorSet (center, spot[0], spot[1], z);
	if (((pieces[p].flags & PF_SOIL) && !Is_Soil (floor_name)) || ((pieces[p].flags & PF_SKY) && !Under_Sky (center)))
		return Not (NO_KIND);
	Ring_Of (fmins, fmaxs, z, top, walls, rmins, rmaxs);
	if (!Ring_Empty (rmins, rmaxs, z))
		return Not (NO_OPEN);

	// flat floor under all of it
	for (x = fmins[0]; ; x += 16)
	{
		x = Lowest (x, fmaxs[0]);
		for (y = fmins[1]; ; y += 16)
		{
			y = Lowest (y, fmaxs[1]);
			if (!Floor_Under (x, y, spot[2], FLAT_SLOPE, &z))
				return Not (NO_FLOOR);
			zlo = Lowest (zlo, z);
			zhi = Highest (zhi, z);
			if (zhi - zlo > FLAT)
				return Not (NO_FLAT);
			if (y >= fmaxs[1])
				break;
		}
		if (x >= fmaxs[0])
			break;
	}
	fmins[2] = zlo;
	fmaxs[2] = zlo + height;

	// nothing around it, up to over a head, and floor to walk on: no holes
	Ring_Of (fmins, fmaxs, zhi, top, walls, rmins, rmaxs);
	if (!Ring_Empty (rmins, rmaxs, zhi))
		return Not (NO_OPEN);
	for (x = rmins[0]; ; x += 28)
	{
		x = Lowest (x, rmaxs[0]);
		for (y = rmins[1]; ; y += 28)
		{
			y = Lowest (y, rmaxs[1]);
			if ((x < fmins[0] || x > fmaxs[0] || y < fmins[1] || y > fmaxs[1]) &&
				(!Floor_Under (x, y, zlo, RING_SLOPE, &z) || z < zlo - RING_DOWN || z > zhi + RING_UP))
				return Not (NO_RING);
			if (y >= rmaxs[1])
				break;
		}
		if (x >= rmaxs[0])
			break;
	}
	for (i = 0; i < 4; i++)
		if ((walls & (1 << i)) && !Wall_Behind (fmins, fmaxs, zlo, height, i))
			return Not (NO_WALL);

	for (i = 0; i < numkeep; i++)
		if (Overlap (keep[i].ring ? rmins : fmins, keep[i].ring ? rmaxs : fmaxs, keep[i].mins, keep[i].maxs))
			return Not (NO_KEEP);
	for (i = 0; i < numplaced; i++)
		if (Overlap (rmins, rmaxs, placed[i].fp_mins, placed[i].fp_maxs) || Overlap (placed[i].rg_mins, placed[i].rg_maxs, fmins, fmaxs))
			return Not (NO_NEAR);
	VectorSet (center, spot[0], spot[1], zlo);
	for (i = 0; i < numbans; i++)
		if (Dist2D (center, bans[i].org) < bans[i].radius && fabs (center[2] - bans[i].org[2]) < 128)
			return Not (NO_BAN);
	if (!AI_CoverFits (fmins, fmaxs))
		return Not (NO_BOTS);

	memset (out, 0, sizeof(*out));
	out->piece = p;
	out->yaw = yaw & 3;
	out->walls = walls;
	VectorCopy (center, out->origin);
	VectorCopy (fmins, out->fp_mins);
	VectorCopy (fmaxs, out->fp_maxs);
	VectorCopy (rmins, out->rg_mins);
	VectorCopy (rmaxs, out->rg_maxs);
	return true;
}

static void Piece_Remove (int n)
{
	int		i;

	for (i = 0; i < placed[n].numents; i++)
		if (placed[n].ents[i]->inuse && placed[n].ents[i]->classname && !strcmp (placed[n].ents[i]->classname, COVER_CLASS))
			G_FreeEdict (placed[n].ents[i]);
	for (i = n; i < numplaced - 1; i++)
		placed[i] = placed[i + 1];
	numplaced--;
}

static int Cover_Ents (void)
{
	int		i, n = 0;

	for (i = 0; i < numplaced; i++)
		n += placed[i].numents;
	return n;
}

static qboolean Piece_Spawn (placed_t *s)
{
	piece_t	*pc = &pieces[s->piece];
	int		i, c;
	float	x, y;

	if (numplaced >= COVER_MAX)
		return false;
	for (i = 0; i < pc->numparts; i++)
	{
		part_t	*part = &pc->parts[i];
		edict_t	*e = G_Spawn ();

		e->classname = COVER_CLASS;
		e->movetype = MOVETYPE_NONE;
		e->takedamage = DAMAGE_NO;
		Turn (part->x, part->y, s->yaw, &x, &y);
		VectorSet (e->s.origin, s->origin[0] + x, s->origin[1] + y, s->origin[2] + part->z + LIFT);
		VectorCopy (e->s.origin, e->s.old_origin);
		e->s.angles[YAW] = ((s->yaw + part->yaw) & 3) * 90;
		if (part->half)
		{
			e->solid = SOLID_BBOX;
			e->clipmask = MASK_SOLID;
			VectorSet (e->mins, -part->half, -part->half, -LIFT);
			VectorSet (e->maxs, part->half, part->half, part->height - LIFT);
		}
		else
			e->solid = SOLID_NOT;
		// the boxes without a look have a model too: what has none is not sent, and the clients would not count on it
		e->s.modelindex = gi.modelindex (cover_models[part->model]);
		e->s.frame = part->frame;
		if (part->model >= CM_CRATE && part->model <= CM_HAY)
			e->s.skinnum = (part->model == CM_CRATE && pc->numparts > 1) ? rand () % COVER_SKINS : s->skin;
		gi.linkentity (e);
		s->ents[s->numents++] = e;
	}
	placed[numplaced++] = *s;

	// each box on the ground has it right under its corners
	for (i = 0; i < s->numents; i++)
	{
		edict_t	*e = s->ents[i];

		if (e->solid != SOLID_BBOX || pc->parts[i].z)
			continue;
		for (c = 0; c < 4; c++)
		{
			vec3_t	start, end;

			VectorSet (start, e->s.origin[0] + ((c & 1) ? e->maxs[0] - 2 : e->mins[0] + 2),
				e->s.origin[1] + ((c & 2) ? e->maxs[1] - 2 : e->mins[1] + 2), s->origin[2] + 1);
			start[2] += FLAT;
			VectorCopy (start, end);
			end[2] -= FLAT + 4;
			if (Cover_Trace (start, NULL, NULL, end, MASK_SOLID).fraction == 1)
			{
				Piece_Remove (numplaced - 1);
				no_count[NO_GROUND]++;
				return false;
			}
		}
	}
	AI_CoverCut (s->fp_mins, s->fp_maxs);
	return true;
}

/*
======================================================================
THINGS OF THE MAP THAT IT KEEPS AWAY FROM
======================================================================
*/

static void Keep_Box (vec3_t mins, vec3_t maxs, float margin, qboolean ring)
{
	int		k;

	if (numkeep >= MAX_KEEP)
		return;
	for (k = 0; k < 3; k++)
	{
		keep[numkeep].mins[k] = mins[k] - margin;
		keep[numkeep].maxs[k] = maxs[k] + margin;
	}
	keep[numkeep++].ring = ring;
}

// where players come in
static qboolean Is_Spot (edict_t *e)
{
	return (!strcmp (e->classname, "info_player_deathmatch") || !strcmp (e->classname, "info_player_start") ||
		!strncmp (e->classname, "info_reinforcement", 18) || !strcmp (e->classname, "misc_teleporter_dest") ||
		!strcmp (e->classname, "info_teleport_destination"));
}

static void Keep_Build (void)
{
	int		i, k;
	vec3_t	mins, maxs;

	numkeep = 0;
	for (i = game.maxclients + 1; i < globals.num_edicts; i++)
	{
		edict_t	*e = &g_edicts[i];

		if (!e->inuse || !e->classname || !strcmp (e->classname, COVER_CLASS))
			continue;
		VectorCopy (e->absmin, mins);
		VectorCopy (e->absmax, maxs);

		if (e->movetype == MOVETYPE_PUSH || e->solid == SOLID_BSP)
		{
			if (strstr (e->classname, "rotating"))
			{
				float	r = 0;

				for (k = 0; k < 8; k++)
				{
					vec3_t	d;

					VectorSet (d, ((k & 1) ? maxs[0] : mins[0]) - e->s.origin[0], ((k & 2) ? maxs[1] : mins[1]) - e->s.origin[1],
						((k & 4) ? maxs[2] : mins[2]) - e->s.origin[2]);
					r = Highest (r, VectorLength (d));
				}
				for (k = 0; k < 3; k++)
				{
					mins[k] = e->s.origin[k] - r;
					maxs[k] = e->s.origin[k] + r;
				}
			}
			else if (!strcmp (e->classname, "func_train"))
			{
				edict_t	*first = e->target ? G_Find (NULL, FOFS(targetname), e->target) : NULL, *corner = first;
				int		n;

				for (n = 0; corner && n < 64; n++)
				{
					for (k = 0; k < 3; k++)
					{
						mins[k] = Lowest (mins[k], corner->s.origin[k]);
						maxs[k] = Highest (maxs[k], corner->s.origin[k] + e->maxs[k] - e->mins[k]);
					}
					corner = corner->target ? G_Find (NULL, FOFS(targetname), corner->target) : NULL;
					if (corner == first)
						break;
				}
			}
			else if (!VectorCompare (e->pos1, vec3_origin) || !VectorCompare (e->pos2, vec3_origin))
			{
				for (k = 0; k < 3; k++)		// doors, lifts: at both ends
				{
					float	a = e->pos1[k] - e->s.origin[k], b = e->pos2[k] - e->s.origin[k];

					mins[k] = Lowest (mins[k], e->absmin[k] + Lowest (a, b));
					maxs[k] = Highest (maxs[k], e->absmax[k] + Highest (a, b));
				}
			}
			Keep_Box (mins, maxs, 48, true);
		}
		else if (Is_Spot (e))
		{
			VectorSet (mins, e->s.origin[0] - 64, e->s.origin[1] - 64, e->s.origin[2] - 48);
			VectorSet (maxs, e->s.origin[0] + 64, e->s.origin[1] + 64, e->s.origin[2] + 64);
			Keep_Box (mins, maxs, 0, true);
		}
		else if (e->solid == SOLID_TRIGGER || e->solid == SOLID_BBOX)
			Keep_Box (mins, maxs, 32, true);
		else
		{
			// models that only decorate, corners of a path...
			float	r = e->s.modelindex ? 40 : 16;

			VectorSet (mins, e->s.origin[0] - r, e->s.origin[1] - r, e->s.origin[2] - 64);
			VectorSet (maxs, e->s.origin[0] + r, e->s.origin[1] + r, e->s.origin[2] + 64);
			Keep_Box (mins, maxs, 0, false);
		}
	}
}

/*
======================================================================
THE FLOOR: where a player walks to, on a grid of STEP
======================================================================
*/

#define STEP			32
#define HASH			(1 << 17)
#define SPOTS			60000
#define STEP_UP			18
#define JUMP_UP			36		// to verify: a ledge that lost its step is still reached with a jump, which is 45 high

typedef struct
{
	int		key;			// 0 = empty
	vec3_t	pos;			// origin of a player there
	byte	seen[2];		// without the cover, with it
	float	open;			// how far he sees, on average
} spot_t;

static spot_t	*spots;
static int		*queue, *list, numspots, numlist;
static float	step = STEP;		// for the routes of the bots a third of it: with 32, a door of 60 can be missed

static int Spot_Key (vec3_t p)
{
	int		x = (int)floor ((p[0] + 8192) / step + 0.5), y = (int)floor ((p[1] + 8192) / step + 0.5), z = (int)floor ((p[2] + 8192) / 24);

	return ((x & 1023) | ((y & 1023) << 10) | ((z & 1023) << 20)) + 1;
}

static int Spot_At (vec3_t p, qboolean make)
{
	int		key = Spot_Key (p), h = ((unsigned)key * 2654435761u) & (HASH - 1), n;

	for (n = 0; n < HASH; n++, h = (h + 1) & (HASH - 1))
	{
		if (spots[h].key == key)
			return h;
		if (!spots[h].key)
		{
			if (!make || numspots >= SPOTS)
				return -1;
			spots[h].key = key;
			VectorCopy (p, spots[h].pos);
			numspots++;
			return h;
		}
	}
	return -1;
}

static qboolean Land (vec3_t p, vec3_t out)
{
	vec3_t	mins = { -16, -16, -24 }, maxs = { 16, 16, 32 }, end;
	trace_t	tr;

	VectorCopy (p, end);
	end[2] -= 256;
	tr = gi.trace (p, mins, maxs, end, NULL, MASK_PLAYERSOLID);
	if (tr.startsolid || tr.allsolid || tr.fraction == 1 || tr.plane.normal[2] < 0.7f || (gi.pointcontents (tr.endpos) & (CONTENTS_LAVA | CONTENTS_SLIME)) ||
		(tr.surface && (tr.surface->flags & SURF_SKY)))		// out of the map
		return false;
	VectorCopy (tr.endpos, out);
	return true;
}

static void Flood (int pass)
{
	vec3_t	mins = { -16, -16, -24 }, maxs = { 16, 16, 32 }, from, to, land;
	trace_t	tr;
	int		head = 0, tail = 0, i, d, n, dx, dy, dz, up = pass ? JUMP_UP : STEP_UP;
	static const int	dirs[8][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { 1, -1 }, { -1, 1 }, { -1, -1 } };

	for (i = game.maxclients + 1; i < globals.num_edicts; i++)
	{
		edict_t	*e = &g_edicts[i];

		if (!e->inuse || !e->classname || !Is_Spot (e))
			continue;
		VectorCopy (e->s.origin, from);
		from[2] += 9;
		if (!Land (from, land) || (n = Spot_At (land, true)) < 0 || spots[n].seen[pass])
			continue;
		spots[n].seen[pass] = 1;
		queue[tail++] = n;
	}
	while (head < tail)
	{
		n = queue[head++];
		for (d = 0; d < 8; d++)
		{
			VectorCopy (spots[n].pos, from);
			from[2] += up;
			VectorSet (to, from[0] + dirs[d][0] * step, from[1] + dirs[d][1] * step, from[2]);
			tr = gi.trace (from, mins, maxs, to, NULL, MASK_PLAYERSOLID);
			if (tr.startsolid || tr.fraction < 1 || !Land (to, land) || (i = Spot_At (land, true)) < 0 || spots[i].seen[pass])
				continue;
			spots[i].seen[pass] = 1;
			if (tail < SPOTS)
				queue[tail++] = i;
		}
		// and straight to the ones of the first pass around it: from another start the grid may be some units away, and a
		// step can end in a wall next to a spot that is reached
		for (dx = pass ? -1 : 2; dx <= 1; dx++)
			for (dy = -1; dy <= 1; dy++)
				for (dz = -1; dz <= 1; dz++)
				{
					VectorSet (to, spots[n].pos[0] + dx * step, spots[n].pos[1] + dy * step, spots[n].pos[2] + dz * 24);
					if ((i = Spot_At (to, false)) < 0 || spots[i].seen[1])
						continue;
					VectorCopy (spots[n].pos, from);
					from[2] += STEP_UP;
					VectorSet (to, spots[i].pos[0], spots[i].pos[1], from[2]);
					tr = gi.trace (from, mins, maxs, to, NULL, MASK_PLAYERSOLID);
					if (tr.startsolid || tr.fraction < 1 || !Land (to, land) || Spot_Key (land) != spots[i].key)
						continue;
					spots[i].seen[1] = 1;
					if (tail < SPOTS)
						queue[tail++] = i;
				}
	}
}

static void Floor_Free (void)
{
	if (spots)
		gi.TagFree (spots);
	if (queue)
		gi.TagFree (queue);
	if (list)
		gi.TagFree (list);
	spots = NULL;
	queue = list = NULL;
}

static void Floor_Flood (void)
{
	int		i;

	Floor_Free ();
	spots = gi.TagMalloc (sizeof(spot_t) * HASH, TAG_GAME);
	queue = gi.TagMalloc (sizeof(int) * SPOTS, TAG_GAME);
	list = gi.TagMalloc (sizeof(int) * SPOTS, TAG_GAME);
	memset (spots, 0, sizeof(spot_t) * HASH);
	numspots = numlist = 0;
	Flood (0);
	for (i = 0; i < HASH; i++)
		if (spots[i].key && spots[i].seen[0])
			list[numlist++] = i;
}

/*
======================================================================
MORE PLACES TO COME IN

The maps for two sides have three or four: in a free for all somebody waits for the others there. With fewer than ffa_spots,
some more on the floor where the bots walk, each time where the others are farthest
======================================================================
*/

#define SPOT_CLASS		"info_reinforcements_start"
#define SPOT_APART		320

static void Spots_Add (void)
{
	vec3_t	have[64];
	int		i, k, t, n = 0, made = 0, want = Lowest ((int)gi.cvar ("ffa_spots", "14", 0)->value, 64);

	if (!G_IsFFA () || !numlist)
		return;
	for (i = game.maxclients + 1; i < globals.num_edicts && n < 64; i++)
		if (g_edicts[i].inuse && g_edicts[i].classname && Is_Spot (&g_edicts[i]))
			VectorCopy (g_edicts[i].s.origin, have[n]), n++;

	while (n < want)
	{
		int		best = -1;
		float	far = SPOT_APART;
		edict_t	*e;

		for (t = 0; t < 300; t++)
		{
			spot_t	*s = &spots[list[rand () % numlist]];
			vec3_t	mins, maxs, d;
			float	near = 99999;

			for (k = 0; k < n; k++)
			{
				VectorSubtract (s->pos, have[k], d);
				near = Lowest (near, VectorLength (d));
			}
			if (near <= far || !AI_NearNode (s->pos, 80) || (gi.pointcontents (s->pos) & MASK_WATER))
				continue;
			VectorSet (mins, s->pos[0] - 32, s->pos[1] - 32, s->pos[2] - 24);
			VectorSet (maxs, s->pos[0] + 32, s->pos[1] + 32, s->pos[2] + 40);
			for (k = 0; k < numkeep; k++)
				if (keep[k].ring && Overlap (mins, maxs, keep[k].mins, keep[k].maxs))
					break;
			if (k < numkeep)
				continue;
			far = near;
			best = s - spots;
		}
		if (best < 0)
			break;

		e = G_Spawn ();
		e->classname = SPOT_CLASS;
		e->svflags |= SVF_NOCLIENT;
		VectorCopy (spots[best].pos, e->s.origin);
		for (far = 0, k = 0; k < 8; k++)		// looking to where there is more to see
		{
			vec3_t	end;
			trace_t	tr;

			VectorSet (end, e->s.origin[0] + 2048 * cos (k * M_PI / 4), e->s.origin[1] + 2048 * sin (k * M_PI / 4), e->s.origin[2]);
			tr = Cover_Trace (e->s.origin, NULL, NULL, end, MASK_SOLID);
			if (tr.fraction > far)
			{
				far = tr.fraction;
				e->s.angles[YAW] = k * 45;
			}
		}
		VectorCopy (e->s.origin, have[n]);
		n++;
		made++;
	}
	if (made)
		gi.dprintf ("Cover: %i more places to come in, %i in all\n", made, n);
}

/*
======================================================================
PLACES: the most open first
======================================================================
*/

#define LOOK_DIRS		12
#define LOOK_FAR		1600
#define SAMPLE			900		// spots that are looked at to choose from

// how far somebody crouched there sees, on average (eyes at the height of a wall of sandbags)
static float Look_Around (vec3_t pos, qboolean with_cover)
{
	vec3_t	start, end, stop;
	float	sum = 0;
	int		i;

	VectorCopy (pos, start);
	start[2] += 8;
	for (i = 0; i < LOOK_DIRS; i++)
	{
		float	a = i * 2 * M_PI / LOOK_DIRS, near = 0, far;
		trace_t	tr;

		VectorSet (end, start[0] + LOOK_FAR * cos (a), start[1] + LOOK_FAR * sin (a), start[2]);
		tr = Cover_Trace (start, NULL, NULL, end, MASK_SOLID);
		far = tr.fraction * LOOK_FAR;
		if (with_cover)
		{
			// Cover_Blocks only says if there is something: by halves until where
			VectorCopy (tr.endpos, stop);
			if (Cover_Blocks (start, stop))
			{
				while (far - near > 16)
				{
					float	mid = (near + far) / 2;

					VectorSet (stop, start[0] + mid * cos (a), start[1] + mid * sin (a), start[2]);
					if (Cover_Blocks (start, stop))
						far = mid;
					else
						near = mid;
				}
			}
		}
		sum += far;
	}
	return sum / LOOK_DIRS;
}

// what is still open there with the pieces of now
static float Need (spot_t *s)
{
	float	need = s->open, d;
	int		i, k;

	for (i = 0; i < numplaced && need > 0; i++)
	{
		vec3_t	v;

		if (fabs (s->pos[2] - 24 - placed[i].origin[2]) > 128)
			continue;
		for (k = 0; k < 2; k++)
			v[k] = Highest (0, Highest (placed[i].fp_mins[k] - s->pos[k], s->pos[k] - placed[i].fp_maxs[k]));
		d = sqrt (v[0] * v[0] + v[1] * v[1]);
		need = Lowest (need, d);
	}
	return need;
}

static int Pick_Piece (void)
{
	int		i, j, r, total = 0, w[NUM_PIECES];

	for (i = 0; i < NUM_PIECES; i++)
	{
		w[i] = pieces[i].weight;
		for (j = 0; j < numplaced; j++)		// not the same all the time
			if (placed[j].piece == i)
				w[i] = (pieces[i].flags & PF_BIG) ? 0 : w[i] * 0.75f + 0.25f;
		total += w[i];
	}
	r = rand () % total;
	for (i = 0; i < NUM_PIECES; i++)
	{
		r -= w[i];
		if (r < 0)
			return i;
	}
	return 0;
}

// against the wall that is near the floor at f, its long side along it, and in the corner if there is one
static qboolean Wall_Spot (int p, vec3_t f, int *yaw, vec3_t spot, int *walls)
{
	vec3_t	start, end, mins = { -1, -1, 0 }, maxs = { 1, 1, 0 }, lmins, lmaxs;
	float	wall[4], sign;
	int		hits[4], num = 0, side, axis, i, first, second = -1;
	trace_t	tr;

	maxs[2] = Highest (Piece_Bounds (p, 0, lmins, lmaxs) - FLOOR_STEP - 1, 8);
	VectorSet (start, f[0], f[1], f[2] + FLOOR_STEP + 1);
	for (side = 0; side < 4; side++)
	{
		axis = side >> 1;
		sign = (side & 1) ? -1 : 1;
		VectorCopy (start, end);
		end[axis] += sign * WALL_SEARCH;
		tr = Cover_Trace (start, mins, maxs, end, MASK_SOLID);
		if (tr.startsolid || tr.allsolid || tr.fraction == 1 || tr.ent != world || -sign * tr.plane.normal[axis] < 0.99f)
			continue;
		wall[side] = tr.endpos[axis] + sign;
		hits[num++] = side;
	}
	if (!num)
		return Not (NO_WALL);
	first = hits[rand () % num];
	for (i = 0; i < num; i++)
		if ((hits[i] >> 1) != (first >> 1) && random () < 0.6f)
			second = hits[i];

	*yaw = rand () & 3;
	Piece_Bounds (p, *yaw, lmins, lmaxs);
	axis = first >> 1;
	if (lmaxs[axis] - lmins[axis] > lmaxs[!axis] - lmins[!axis])
	{
		*yaw = (*yaw + 1) & 3;
		Piece_Bounds (p, *yaw, lmins, lmaxs);
	}
	VectorCopy (f, spot);
	*walls = 0;
	for (i = 0; i < 2; i++)
	{
		side = i ? second : first;
		if (side < 0)
			continue;
		axis = side >> 1;
		spot[axis] = (side & 1) ? wall[side] + WALL_GAP - lmins[axis] : wall[side] - WALL_GAP - lmaxs[axis];
		*walls |= 1 << side;
	}
	return true;
}

static qboolean Try_Near (spot_t *s, int tries)
{
	int			t, p, yaw, walls;
	vec3_t		f, spot;
	placed_t	n;

	for (t = 0; t < tries && traces < TRACE_BUDGET; t++)
	{
		p = Pick_Piece ();
		if (Cover_Ents () + pieces[p].numparts > (int)cover_ents->value)
			continue;
		VectorSet (f, s->pos[0] + crandom () * step * 1.5f, s->pos[1] + crandom () * step * 1.5f, s->pos[2] - 24);
		yaw = rand () & 3;
		walls = 0;
		VectorCopy (f, spot);
		if ((pieces[p].flags & PF_WALL) && random () < 0.3f && !Wall_Spot (p, f, &yaw, spot, &walls))
		{
			no_count[no_last]++;
			continue;
		}
		if (!Piece_Fits (p, yaw, spot, walls, &n))
		{
			no_count[no_last]++;
			continue;
		}
		n.skin = rand () % COVER_SKINS;
		if (Piece_Spawn (&n))
			return true;
	}
	return false;
}

static void Place_Open (void)
{
	int		i, num, *pick, best;
	float	need, most;

	num = Lowest (SAMPLE, numlist);
	pick = gi.TagMalloc (sizeof(int) * (num + 1), TAG_GAME);
	for (i = 0; i < num; i++)
	{
		pick[i] = list[(num == numlist) ? i : rand () % numlist];
		spots[pick[i]].open = Look_Around (spots[pick[i]].pos, false);
	}
	while (numplaced < (int)cover_count->value && numplaced < COVER_MAX && traces < TRACE_BUDGET)
	{
		most = cover_gap->value;
		best = -1;
		for (i = 0; i < num; i++)
		{
			if (pick[i] < 0)
				continue;
			need = Need (&spots[pick[i]]);
			if (need < cover_gap->value)
			{
				pick[i] = -1;		// it only gets less
				continue;
			}
			need *= 0.6f + 0.4f * random ();		// not always the same places
			if (best < 0 || need > most)
			{
				most = need;
				best = i;
			}
		}
		if (best < 0)
			break;
		if (!Try_Near (&spots[pick[best]], 10))
			pick[best] = -1;
	}
	gi.TagFree (pick);
}

/*
======================================================================
FILE: cover/<map>.txt, where never and where always
======================================================================
*/

static char *Cover_File (void)
{
	static char	name[MAX_OSPATH];
	cvar_t		*game_dir = gi.cvar ("game", "", 0);

	Com_sprintf (name, sizeof(name), "%s/cover/%s.txt", game_dir->string[0] ? game_dir->string : "dday", level.mapname);
	return name;
}

static void File_Load (void)
{
	FILE	*f = fopen (Cover_File (), "r");
	char	line[256];

	numbans = numpins = 0;
	if (!f)
		return;
	while (fgets (line, sizeof(line), f))
	{
		if (numbans < MAX_BANS && sscanf (line, "ban %f %f %f %f", &bans[numbans].org[0], &bans[numbans].org[1], &bans[numbans].org[2],
			&bans[numbans].radius) == 4)
			numbans++;
		else if (numpins < COVER_MAX && sscanf (line, "pin %f %f %f %d %d %d %31[^\n\r]", &pins[numpins].org[0], &pins[numpins].org[1],
			&pins[numpins].org[2], &pins[numpins].yaw, &pins[numpins].skin, &pins[numpins].walls, pins[numpins].piece) == 7)
			numpins++;
	}
	fclose (f);
}

static void File_Save (void)
{
	FILE	*f = fopen (Cover_File (), "w");
	int		i;

	if (!f)
	{
		gi.dprintf ("Cover: %s cannot be written (is there a folder \"cover\"?)\n", Cover_File ());
		return;
	}
	for (i = 0; i < numbans; i++)
		fprintf (f, "ban %.0f %.0f %.0f %.0f\n", bans[i].org[0], bans[i].org[1], bans[i].org[2], bans[i].radius);
	for (i = 0; i < numpins; i++)
		fprintf (f, "pin %.0f %.0f %.0f %d %d %d %s\n", pins[i].org[0], pins[i].org[1], pins[i].org[2], pins[i].yaw, pins[i].skin,
			pins[i].walls, pins[i].piece);
	fclose (f);
}

/*
======================================================================
ALL TOGETHER
======================================================================
*/

static int Piece_Named (char *name)
{
	int		i;

	for (i = 0; i < NUM_PIECES; i++)
		if (!Q_stricmp (pieces[i].name, name))
			return i;
	return -1;
}

static void Cover_Place (void)
{
	clock_t		t0 = clock ();
	int			i, p, n;
	char		why[256] = "";
	placed_t	s;

	memset (no_count, 0, sizeof(no_count));
	traces = 0;
	Trace_Limit (true);
	Keep_Build ();
	Floor_Flood ();
	Spots_Add ();
	Keep_Build ();			// with them
	for (i = 0; i < numpins; i++)
	{
		p = Piece_Named (pins[i].piece);
		if (p >= 0 && Piece_Fits (p, pins[i].yaw, pins[i].org, pins[i].walls, &s))
		{
			s.skin = pins[i].skin % COVER_SKINS;
			s.pinned = true;
			Piece_Spawn (&s);
		}
		else
			gi.dprintf ("Cover: the pinned %s at %.0f %.0f %.0f does not fit any more\n", pins[i].piece, pins[i].org[0], pins[i].org[1], pins[i].org[2]);
	}
	if (numlist && cover->value)
		Place_Open ();
	n = numlist;
	Floor_Free ();
	Trace_Limit (false);

	for (i = 0; i < NO_TOTAL; i++)
		if (no_count[i])
			Com_sprintf (why + strlen (why), sizeof(why) - strlen (why), " %s %i,", no_names[i], no_count[i]);
	gi.dprintf ("Cover: %i pieces (%i entities) on %s, %i spots of floor, %i traces, %.0f ms. No:%s\n", numplaced, Cover_Ents (), level.mapname, n,
		traces, (clock () - t0) * 1000.0 / CLOCKS_PER_SEC, why[0] ? why : " none");
}

void Cover_Precache (void)
{
	int		i;

	for (i = 0; i < CM_TOTAL; i++)
		gi.modelindex (cover_models[i]);
}

// after the entities of the map and the routes of the bots
void Cover_Spawn (void)
{
	numplaced = 0;			// the entities went with the other map
	Floor_Free ();
	cover = gi.cvar ("cover", "1", 0);
	cover_count = gi.cvar ("cover_count", "40", 0);		// at most
	cover_gap = gi.cvar ("cover_gap", "240", 0);		// nobody in the open has to run more than this, if it fits
	cover_ents = gi.cvar ("cover_ents", "110", 0);		// entities: in the open everybody sees all of them
	if (!Mode_Classes ())
		return;
	Cover_Precache ();
	numbans = numpins = 0;
	if (cover->value)
		File_Load ();
	Cover_Place ();
}

/*
======================================================================
ROUTES FOR THE BOTS

For a map of our own, or any that has none: the floor that a player reaches from the places to come in, and nodes on it. First
in the middle of what is narrow (doors, stairs, holes in a wall), where a link has to go straight through, and then the rest
======================================================================
*/
#define ROUTE_NARROW	44		// free to both sides together, beyond the player: a door
#define ROUTE_NEAR		44		// between two nodes of a narrow place
#define ROUTE_APART		76		// and of an open one

typedef struct { int spot; float order; qboolean narrow; } route_t;

static int Route_Sort (const void *a, const void *b)
{
	float	d = ((route_t *)a)->order - ((route_t *)b)->order;

	return d < 0 ? -1 : d > 0;
}

static void Routes_Make (void)
{
	vec3_t	mins = { -16, -16, -6 }, maxs = { 16, 16, 32 }, end, d;
	static vec3_t	lone[256];
	vec3_t	*place;
	route_t	*r;
	clock_t	t0 = clock ();
	int		i, j, k, n = 0;

	while (numplaced)
		Piece_Remove (numplaced - 1);
	Trace_Limit (true);
	step = STEP / 3.0f;
	Floor_Flood ();
	r = gi.TagMalloc (sizeof(route_t) * (numlist + 1), TAG_GAME);
	place = gi.TagMalloc (sizeof(vec3_t) * 2048, TAG_GAME);
	for (i = 0; i < numlist; i++)
	{
		spot_t	*s = &spots[list[i]];
		float	side[4], w[2];

		for (k = 0; k < 4; k++)
		{
			VectorCopy (s->pos, end);
			end[k / 2] += k % 2 ? -64 : 64;
			side[k] = 64 * gi.trace (s->pos, mins, maxs, end, NULL, MASK_PLAYERSOLID).fraction;
		}
		w[0] = side[0] + side[1];
		w[1] = side[2] + side[3];
		k = w[1] < w[0];
		r[i].spot = list[i];
		r[i].narrow = w[k] < ROUTE_NARROW && w[!k] > ROUTE_NARROW;		// a way through, not a corner
		r[i].order = r[i].narrow ? fabs (side[k * 2] - side[k * 2 + 1]) - 1000 : -w[k];
	}
	qsort (r, numlist, sizeof(route_t), Route_Sort);
	for (i = 0; i < numlist && n < 2048; i++)
	{
		float	apart = r[i].narrow ? ROUTE_NEAR : ROUTE_APART;

		for (j = 0; j < n; j++)
		{
			VectorSubtract (place[j], spots[r[i].spot].pos, d);
			if (fabs (d[2]) < 48 && VectorLength (d) < apart)
				break;
		}
		if (j == n)
			VectorCopy (spots[r[i].spot].pos, place[n]), n++;
	}
	gi.dprintf ("%i spots of floor, %i places\n", numlist, n);
	for (i = game.maxclients + 1; i < globals.num_edicts; i++)
		if (g_edicts[i].inuse && g_edicts[i].classname && Is_Spot (&g_edicts[i]))
		{
			VectorCopy (g_edicts[i].s.origin, end);
			end[2] += 9;
			if (!Land (end, d))
				gi.dprintf ("  %s in a wall: %.0f %.0f %.0f\n", g_edicts[i].classname, g_edicts[i].s.origin[0], g_edicts[i].s.origin[1], g_edicts[i].s.origin[2]);
		}
	for (k = 0; n && k < 4; k++)		// closer together where some are not joined to the rest: a corner, the foot of a stair
	{
		int		apart = AI_RoutesMake (place, n, lone, 256), before = n;

		for (i = 0; i < numlist && apart && n < 1900; i++)
		{
			float	*p = spots[r[i].spot].pos;
			qboolean	near = false;

			for (j = 0; j < apart && !near; j++)
			{
				VectorSubtract (lone[j], p, d);
				near = fabs (d[2]) < 64 && VectorLength (d) < 110;
			}
			for (j = 0; j < n && near; j++)
			{
				VectorSubtract (place[j], p, d);
				if (fabs (d[2]) < 40 && VectorLength (d) < (k ? 26 : 38))
					near = false;
			}
			if (near)
				VectorCopy (p, place[n]), n++;
		}
		if (n == before)
			break;
	}
	gi.dprintf ("%i places at last, %.0f s\n", n, (clock () - t0) / (float)CLOCKS_PER_SEC);
	if (n)
		AI_RoutesMake (place, n, NULL, 0);
	gi.TagFree (place);
	gi.TagFree (r);
	Floor_Free ();
	step = STEP;
	Trace_Limit (false);
}

/*
======================================================================
COMMAND
======================================================================
*/

static void Link_All (qboolean link)
{
	int		i, j;

	for (i = 0; i < numplaced; i++)
		for (j = 0; j < placed[i].numents; j++)
		{
			if (link)
				gi.linkentity (placed[i].ents[j]);
			else
				gi.unlinkentity (placed[i].ents[j]);
		}
}

// is every spot that a player reaches without them still reached with them?
static void Cover_Verify (void)
{
	int		i, j, before = 0, after = 0, lost = 0;

	Trace_Limit (true);
	Link_All (false);
	Floor_Flood ();
	Link_All (true);
	Flood (1);
	for (i = 0; i < HASH; i++)
	{
		spot_t		*s = &spots[i];
		qboolean	on = false;

		if (!s->key)
			continue;
		before += s->seen[0];
		after += s->seen[1];
		if (!s->seen[0] || s->seen[1])
			continue;
		for (j = 0; j < numplaced; j++)		// one stands there, or touches it
			if (s->pos[0] + 17 > placed[j].fp_mins[0] && s->pos[0] - 17 < placed[j].fp_maxs[0] && s->pos[1] + 17 > placed[j].fp_mins[1] &&
				s->pos[1] - 17 < placed[j].fp_maxs[1] && s->pos[2] - 24 < placed[j].fp_maxs[2] + STEP_UP && s->pos[2] + 32 > placed[j].fp_mins[2])
				on = true;
		if (!on && ++lost <= 5)
			gi.dprintf ("  lost: %.0f %.0f %.0f\n", s->pos[0], s->pos[1], s->pos[2]);
	}
	Floor_Free ();
	Trace_Limit (false);
	gi.dprintf ("verify %s: %i spots without them, %i with them, %i cut off\n", level.mapname, before, after, lost);
}

// how open the map is: how far one sees crouched, how many spots have something to hide behind near, and how often two
// spots taken at random see each other standing
static void Cover_Measure (void)
{
	int		pass, i, j, n, num, near, pairs, see, picks[400];
	float	look;

	Trace_Limit (true);
	Floor_Flood ();
	num = Lowest (400, numlist);
	for (i = 0; i < num; i++)
		picks[i] = list[rand () % numlist];
	for (pass = 0; pass < 2 && num; pass++)
	{
		look = 0;
		near = pairs = see = 0;
		for (i = 0; i < num; i++)
		{
			vec3_t	a, b;

			look += Look_Around (spots[picks[i]].pos, pass);
			VectorCopy (spots[picks[i]].pos, a);
			for (n = 0; n < 16; n++)
			{
				VectorSet (b, a[0] + 200 * cos (n * M_PI / 8), a[1] + 200 * sin (n * M_PI / 8), a[2]);
				if (Cover_Trace (a, NULL, NULL, b, MASK_SOLID).fraction < 1 || (pass && Cover_Blocks (a, b)))
					break;
			}
			near += (n < 16);
			a[2] += 20;
			for (j = i + 1; j < num; j += 7)
			{
				VectorCopy (spots[picks[j]].pos, b);
				b[2] += 20;
				pairs++;
				see += (Cover_Trace (a, NULL, NULL, b, MASK_SOLID).fraction == 1 && !(pass && Cover_Blocks (a, b)));
			}
		}
		gi.dprintf ("measure %s %s: floor %i, sees %.0f, cover near %i%%, seen by %.1f%%\n", level.mapname, pass ? "with" : "without", numlist,
			look / num, 100 * near / num, pairs ? 100.0 * see / pairs : 0.0);
	}
	Floor_Free ();
	Trace_Limit (false);
}

static void Unpin (int n)
{
	int		i;

	for (i = numpins - 1; i >= 0; i--)
		if (Dist2D (pins[i].org, placed[n].origin) < 2)
			pins[i] = pins[--numpins];
}

void Svcmd_Cover_f (void)
{
	char	*what = gi.argv (2);
	int		i, n = atoi (gi.argv (3));

	if (!Mode_Classes ())
		return;
	if (!strcmp (what, "verify"))
		Cover_Verify ();
	else if (!strcmp (what, "measure"))
		Cover_Measure ();
	else if (!strcmp (what, "routes"))
		Routes_Make ();
	else if (!strcmp (what, "reroll") || !strcmp (what, "clear"))
	{
		while (numplaced)
			Piece_Remove (numplaced - 1);
		AI_NewMap ();		// the links that they had cut
		File_Load ();
		if (!strcmp (what, "reroll"))
			Cover_Place ();
	}
	else if ((!strcmp (what, "ban") || !strcmp (what, "pin")) && gi.argc () > 3 && n >= 0 && n < numplaced)
	{
		placed_t	*s = &placed[n];

		Unpin (n);
		if (!strcmp (what, "pin") && numpins < COVER_MAX)
		{
			Com_sprintf (pins[numpins].piece, sizeof(pins[0].piece), "%s", pieces[s->piece].name);
			VectorCopy (s->origin, pins[numpins].org);
			pins[numpins].yaw = s->yaw;
			pins[numpins].skin = s->skin;
			pins[numpins++].walls = s->walls;
			s->pinned = true;
		}
		else if (!strcmp (what, "ban") && numbans < MAX_BANS)
		{
			VectorCopy (s->origin, bans[numbans].org);
			bans[numbans++].radius = Highest (s->fp_maxs[0] - s->fp_mins[0], s->fp_maxs[1] - s->fp_mins[1]) / 2 + CLEARANCE;
			Piece_Remove (n);
		}
		File_Save ();
	}
	else
	{
		for (i = 0; i < numplaced; i++)
			gi.dprintf ("%2i %-18s %5.0f %5.0f %5.0f yaw %3i%s%s\n", i, pieces[placed[i].piece].name, placed[i].origin[0], placed[i].origin[1],
				placed[i].origin[2], placed[i].yaw * 90, placed[i].walls ? " wall" : "", placed[i].pinned ? " pinned" : "");
		gi.dprintf ("%i pieces. sv cover reroll | clear | verify | measure | routes | ban <n> | pin <n>\n", numplaced);
	}
}
