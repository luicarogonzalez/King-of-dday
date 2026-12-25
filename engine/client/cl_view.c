/*
Copyright (C) 1997-2001 Id Software, Inc.

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  

See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

*/
// cl_view.c -- player rendering positioning

#include "client.h"
#include "cl_panel.h"
#include "localent.h"

extern int deferred_model_index;

//=============
//
// development tools for weapons
//
int			gun_frame;
struct model_s	*gun_model;

//=============

cvar_t		*crosshair;
cvar_t		*cl_testparticles;
cvar_t		*cl_testentities;
cvar_t		*cl_testlights;
cvar_t		*cl_testblend;

cvar_t		*cl_stats;

cvar_t		*cl_drawfps;
cvar_t		*cl_drawfps_x;
cvar_t		*cl_drawfps_y;

cvar_t		*cl_thirdperson;
cvar_t		*cl_thirdperson_distance;
cvar_t		*cl_thirdperson_angle;
cvar_t		*cl_thirdperson_side;

cvar_t		*cl_stfu_ilkhan;
cvar_t		*cl_drawmaptime_x;
cvar_t		*cl_drawmaptime_y;

cvar_t		*cl_defermodels;
cvar_t		*cl_particlecount;

cvar_t		*scr_crosshair_x;
cvar_t		*scr_crosshair_y;

extern cvar_t		*scr_showturtle;

int			r_numdlights;
dlight_t	r_dlights[MAX_DLIGHTS];

int			r_numentities;
entity_t	r_entities[MAX_ENTITIES];

int			r_numparticles;
particle_t	*r_particles;//[MAX_PARTICLES];

lightstyle_t	r_lightstyles[MAX_LIGHTSTYLES];

char cl_weaponmodels[MAX_CLIENTWEAPONMODELS][MAX_QPATH];
int num_cl_weaponmodels;


/*
====================
V_ClearScene

Specifies the model that will be used as the world
====================
*/
void V_ClearScene (void)
{
	r_numdlights = 0;
	r_numentities = 0;
	r_numparticles = 0;
}

/*
=====================
V_AddEntity

=====================
*/
void V_AddEntity (entity_t *ent)
{
	if (r_numentities >= MAX_ENTITIES)
		return;

	r_entities[r_numentities++] = *ent;
}


/*
=====================
V_AddParticle

=====================
*/
void V_AddParticle (vec3_t org, unsigned color, float alpha)
{
	particle_t	*p;

	if (r_numparticles >= cl_particlecount->intvalue)
		return;

	if (color > 0xFF)
		Com_Error (ERR_DROP, "V_AddParticle: bad color %d", color);

	p = &r_particles[r_numparticles++];
	FastVectorCopy (*org, p->origin);
	p->color = color;
	p->alpha = alpha;
}

/*
=====================
V_AddLight

=====================
*/
void V_AddLight (vec3_t org, float intensity, float r, float g, float b)
{
	dlight_t	*dl;
	float		scale;

	if (r_numdlights >= MAX_DLIGHTS)
		return;

	// Vortex: dimmer, not smaller, so a light still shows where it comes from
	scale = cl_dlight_scale->value;
	if (scale <= 0)
		return;
	if (scale < 1)
	{
		r *= scale;
		g *= scale;
		b *= scale;
	}

	dl = &r_dlights[r_numdlights++];
	FastVectorCopy (*org, dl->origin);
	dl->intensity = intensity;
	dl->color[0] = r;
	dl->color[1] = g;
	dl->color[2] = b;
}


/*
=====================
V_AddLightStyle

=====================
*/
void V_AddLightStyle (int style, float r, float g, float b)
{
	lightstyle_t	*ls;

	if (style < 0 || style > MAX_LIGHTSTYLES)
		Com_Error (ERR_DROP, "Bad light style %i", style);

	ls = &r_lightstyles[style];

	ls->white = r+g+b;
	ls->rgb[0] = r;
	ls->rgb[1] = g;
	ls->rgb[2] = b;
}

/*
================
V_TestParticles

If cl_testparticles is set, create 4096 particles in the view
================
*/
void V_TestParticles (void)
{
	particle_t	*p;
	int			i, j;
	float		d, r, u;

	r_numparticles = cl_particlecount->intvalue;
	for (i=0 ; i<r_numparticles ; i++)
	{
		d = i*0.25f;
		r = 4*((i&7)-3.5f);
		u = 4*(((i>>3)&7)-3.5f);
		p = &r_particles[i];

		for (j=0 ; j<3 ; j++)
			p->origin[j] = cl.refdef.vieworg[j] + cl.v_forward[j]*d +
			cl.v_right[j]*r + cl.v_up[j]*u;

		p->color = 8;
		p->alpha = cl_testparticles->value;
	}
}

/*
================
V_TestEntities

If cl_testentities is set, create 32 player models
================
*/
void V_TestEntities (void)
{
	int			i, j;
	float		f, r;
	entity_t	*ent;

	r_numentities = 32;
	memset (r_entities, 0, sizeof(r_entities));

	for (i=0 ; i<r_numentities ; i++)
	{
		ent = &r_entities[i];

		r = 64 * ( (i%4) - 1.5f );
		f = (float)(64 * (i/4) + 128);

		for (j=0 ; j<3 ; j++)
			ent->origin[j] = cl.refdef.vieworg[j] + cl.v_forward[j]*f +
			cl.v_right[j]*r;

		ent->model = cl.baseclientinfo.model;
		ent->skin = cl.baseclientinfo.skin;
	}
}

/*
================
V_TestLights

If cl_testlights is set, create 32 lights models
================
*/
/*
================
V_TestLights

If cl_testlights is set, create 32 lights models
================
*/
void V_TestLights (void)
{
	int			i, j;
	float		f, r;
	dlight_t	*dl;

	r_numdlights = 32;
	memset (r_dlights, 0, sizeof(r_dlights));

	for (i=0 ; i<r_numdlights ; i++)
	{
		dl = &r_dlights[i];

		r = 64 * ( (i%4) - 1.5f );
		f = 64 * (i/4.0f) + 128;

		for (j=0 ; j<3 ; j++)
			dl->origin[j] = cl.refdef.vieworg[j] + cl.v_forward[j]*f +
			cl.v_right[j]*r;
		dl->color[0] = (float)(((i%6)+1) & 1);
		dl->color[1] = (float)((((i%6)+1) & 2)>>1);
		dl->color[2] = (float)((((i%6)+1) & 4)>>2);
		dl->intensity = 200;
	}
}

//===================================================================

/*
=================
CL_PrepRefresh

Call before entering a new level, or after changing dlls
=================
*/
void CL_PrepRefresh (void)
{
	char		mapname[MAX_QPATH];
	
	int			i;
	int			maxclients;

	float		rotate;
	vec3_t		axis;

	if (!cl.configstrings[CS_MODELS+1][0])
		return;		// no map loaded

	SCR_AddDirtyPoint (0, 0);
	SCR_AddDirtyPoint (viddef.width-1, viddef.height-1);

	// let the render dll load the map
	Q_strncpy (mapname, cl.configstrings[CS_MODELS+1] + 5, sizeof(mapname)-1);	// skip "maps/"
	mapname[strlen(mapname)-4] = 0;		// cut off ".bsp"

	Cvar_ForceSet ("$mapname", mapname);

	// register models, pics, and skins
	Com_Printf ("Map: %s\r", LOG_CLIENT, mapname); 
	SCR_UpdateScreen ();

	// clear tents - dangling model pointers
	CL_ClearTEnts ();

	re.BeginRegistration (mapname);

	Com_Printf ("                                     \r", LOG_CLIENT);

	Sys_SendKeyEvents ();

	Netchan_Transmit (&cls.netchan, 0, NULL);

	// precache status bar pics
	Com_Printf ("pics\r", LOG_CLIENT); 
	SCR_UpdateScreen ();
	SCR_TouchPics ();
	//Com_Printf ("                                     \r", LOG_CLIENT);

	Com_Printf ("models\r", LOG_CLIENT); 
	SCR_UpdateScreen ();
	CL_RegisterTEntModels ();

	num_cl_weaponmodels = 1;
	strcpy(cl_weaponmodels[0], "weapon.md2");

	for (i=1 ; i<MAX_MODELS && cl.configstrings[CS_MODELS+i][0] ; i++)
	{
		if (cl.configstrings[CS_MODELS+i][0] == '#')
		{
			// special player weapon model
			if (num_cl_weaponmodels < MAX_CLIENTWEAPONMODELS)
			{
				strncpy(cl_weaponmodels[num_cl_weaponmodels], cl.configstrings[CS_MODELS+i]+1,
					sizeof(cl_weaponmodels[num_cl_weaponmodels]) - 1);
				num_cl_weaponmodels++;
			}
		}
	}

	Netchan_Transmit (&cls.netchan, 0, NULL);

	//modelindex 1 is always world.
	//is 0 ever used?

	cl.model_clip[0] = NULL;
	cl.model_draw[0] = NULL;

	cl.model_draw[1] = re.RegisterModel (cl.configstrings[CS_MODELS+1]);

	if (cl.configstrings[CS_MODELS+1][0] == '*')
		cl.model_clip[1] = CM_InlineModel (cl.configstrings[CS_MODELS+1]);
	else
		cl.model_clip[1] = NULL;

	if (cl_defermodels->intvalue && !cl_timedemo->intvalue)
	{
		deferred_model_index = 1;
		for (i = 2; i < MAX_MODELS; i++)
		{
			cl.model_clip[i] = NULL;
			cl.model_draw[i] = NULL;
		}
	}
	else
	{
		deferred_model_index = MAX_MODELS;
		for (i = 2; i < MAX_MODELS; i++)
		{
			if (!cl.configstrings[CS_MODELS+i][0])
				continue;

			if (cl.configstrings[CS_MODELS+i][0] != '#')
			{
				cl.model_draw[i] = re.RegisterModel (cl.configstrings[CS_MODELS+i]);
				if (cl.configstrings[CS_MODELS+i][0] == '*')
					cl.model_clip[i] = CM_InlineModel (cl.configstrings[CS_MODELS+i]);
				else
					cl.model_clip[i] = NULL;
			}

			Com_Printf ("%s                         \r", LOG_CLIENT, cl.configstrings[CS_MODELS+i]); 
			//SCR_UpdateScreen ();
			Sys_SendKeyEvents ();
		}
	}

	Com_Printf ("images\r                             ", LOG_CLIENT); 
	SCR_UpdateScreen ();
	for (i=1 ; i<MAX_IMAGES && cl.configstrings[CS_IMAGES+i][0] ; i++)
	{
		re.RegisterPic (cl.configstrings[CS_IMAGES+i]);
		Sys_SendKeyEvents ();	// pump message loop
	}
	
	Com_Printf ("                                     \r", LOG_CLIENT);

	maxclients = cl.maxclients;

	Com_Printf ("clients\r", LOG_CLIENT);
	SCR_UpdateScreen ();

	//must be zeroed to flush out old model pointers
	memset (&cl.clientinfo, 0, sizeof(cl.clientinfo));

	for (i=0 ; i<maxclients ; i++)
	{
		if (!cl.configstrings[CS_PLAYERSKINS+i][0])
			continue;

		SCR_UpdateScreen ();
		Sys_SendKeyEvents ();
		CL_ParseClientinfo (i);
	}

	Netchan_Transmit (&cls.netchan, 0, NULL);

	CL_LoadClientinfo (&cl.baseclientinfo, "");

	// set sky textures and speed
	Com_Printf ("sky             \r", LOG_CLIENT); 
	SCR_UpdateScreen ();

	rotate = (float)atof (cl.configstrings[CS_SKYROTATE]);

	if (sscanf (cl.configstrings[CS_SKYAXIS], "%f %f %f", 
		&axis[0], &axis[1], &axis[2]) != 3)
	{
		VectorClear (axis);
	}

	re.SetSky (cl.configstrings[CS_SKY], rotate, axis);
	Com_Printf ("   \r", LOG_CLIENT);

	// the renderer can now free unneeded stuff
	if (deferred_model_index == MAX_MODELS)
		re.EndRegistration ();

	// clear any lines of console text
	Con_ClearNotify ();

	SCR_UpdateScreen ();

	cl.refresh_prepped = true;
	cl.force_refdef = true;	// make sure we have a valid refdef

	//probably out of date
	cl.frame.valid = false;

	//reset current list
	cl.refdef.num_entities = 0;
	cl.refdef.entities = NULL;

	cl.refdef.num_particles = 0;
	cl.refdef.particles = NULL;

	cl.refdef.num_dlights = 0;
	cl.refdef.dlights = NULL;
	//cl.refdef.lightstyles = 0;

	S_StopAllSounds ();

	//can't use cls.realtime - could be out of date :)
	//if (!cl_timedemo->intvalue)
		//cl.defer_rendering = (int)(Sys_Milliseconds() + (cl_defertimer->value * 1000));
	//else
		cl.defer_rendering = 0;

	// start the cd track
#ifdef CD_AUDIO
	CDAudio_Play (atoi(cl.configstrings[CS_CDTRACK]), true);
#endif
}

/*
====================
CalcFov
====================
*/
float CalcFov (float fov_x, int width, int height)
{
	static float	a;
	static float	last_fov;
	static int		lw, lh;

	//r1: only calculate if needed
	if (width != lw || height != lh || *(int*)&fov_x != *(int*)&last_fov)
	{
		float			x;

		if (fov_x < 1 || fov_x > 179)
			Com_Error (ERR_DROP, "Bad fov: %f", fov_x);

		x = width / (float)tan(fov_x/360*M_PI);

		a = (float)atan (height/x);
		a = a*360/M_PI;

		last_fov = fov_x;
		lw = width;
		lh = height;
	}

	return a;
}

//============================================================================

// gun frame debugging functions
void V_Gun_Next_f (void)
{
	gun_frame++;
	Com_Printf ("frame %i\n", LOG_CLIENT, gun_frame);
}

void V_Gun_Prev_f (void)
{
	gun_frame--;
	if (gun_frame < 0)
		gun_frame = 0;
	Com_Printf ("frame %i\n", LOG_CLIENT, gun_frame);
}

void V_Gun_Model_f (void)
{
	char	name[MAX_QPATH];

	if (Cmd_Argc() != 2)
	{
		gun_model = NULL;
		return;
	}
	Com_sprintf (name, sizeof(name), "models/%s/tris.md2", Cmd_Argv(1));
	gun_model = re.RegisterModel (name);
}

//============================================================================


/*
=================
SCR_DrawCrosshair
=================
*/
__inline void SCR_DrawCrosshair (void)
{
	if (!crosshair->intvalue || CL_PanelUp ())
		return;

	/*if (crosshair->modified)
	{
		crosshair->modified = false;
		SCR_TouchPics ();
	}*/

	if (!crosshair_pic[0])
		return;

	// Vortex: in third person over the spot the shots land
	{
		int	dx, dy;

		V_CrosshairOffset (&dx, &dy);
		re.DrawPic (scr_vrect.x + scr_crosshair_x->intvalue + dx + ((scr_vrect.width - crosshair_width)>>1)
		, scr_vrect.y + scr_crosshair_y->intvalue + dy + ((scr_vrect.height - crosshair_height)>>1), crosshair_pic);
	}
}

int spc = 0;
int fps = 0;
int frames_this_second = 0;
uint32 frames_seconds = 0;

static const char rateMsg[] = "RATEDROP";
static const char frameMsg[] = "OLDFRAME";
static const char parseMsg[] = "OLDPARSE";
static const char overflowMsg[] = "OVERFLOW";

extern int EXPORT entitycmpfnc( const entity_t *, const entity_t * );
extern int			scr_draw_loading;

void vectoangles2 (vec3_t value1, vec3_t angles);

/*
==================
V_CameraTrace

Vortex: the third-person camera's trace, against the world and the brush
models (doors, lifts). Monsters and players don't block it, or the camera
would jump each time one walks behind the player.
==================
*/
static trace_t V_CameraTrace (vec3_t start, vec3_t mins, vec3_t maxs, vec3_t end)
{
	trace_t			tr, trace;
	entity_state_t	*ent;
	cmodel_t		*cmodel;
	int				i;

	tr = CM_BoxTrace (start, end, mins, maxs, 0, MASK_SOLID);

	for (i = 0; i < cl.frame.num_entities; i++)
	{
		ent = &cl_parse_entities[(cl.frame.parse_entities + i) & (MAX_PARSE_ENTITIES-1)];

		if (ent->solid != 31)	// special value for bmodel
			continue;

		cmodel = cl.model_clip[ent->modelindex];
		if (!cmodel)
			continue;

		trace = CM_TransformedBoxTrace (start, end, mins, maxs, cmodel->headnode, MASK_SOLID, ent->origin, ent->angles);
		if (trace.fraction < tr.fraction)
		{
			trace.startsolid |= tr.startsolid;
			tr = trace;
		}
		else if (trace.startsolid)
			tr.startsolid = true;
	}

	return tr;
}

/*
==================
V_ThirdPersonView

Vortex: puts the view behind the player. The camera orbits the eye with the
view angles before the kick, so weapon, damage and fall kicks don't swing it
around the player. A wall pulls it in at once, and it eases back out.

It turns exactly as the mouse does: it used to turn to the spot under the
crosshair, so each time the crosshair went from something near to something
far the view swung by itself (up to ~10 degrees off the shoulder), which felt
like mouse smoothing or input lag. Then it looked at a spot 512 ahead of the
eye and the crosshair was drawn over the spot the shots land, so the
crosshair jumped up and down (up to ~40 pixels) each time a monster or a wall
crossed its line. Now the camera looks the very way the player does and the
crosshair stays in the middle of the screen: the camera sits a little above
the eye's line (distance * sin(angle), 14 units with 80 and 10), and the game,
which gets these cvars in the userinfo, turns the shots to the spot under it
(P_AimShot). Only a
shoulder offset (cl_thirdperson_side) still turns it in, sideways, to the
spot THIRDPERSON_CONVERGE ahead, and moves the crosshair sideways over the
shot spot (V_CrosshairOffset).

Its easing goes by the time between drawn frames: cls.frametime is the time
since the last packet with cl_async 1 (it adds up over the frames between
packets), which made every ease run in bursts.

It sits straight behind the player: client 1.1.16 put it over the right
shoulder by default (cl_thirdperson_shoulder 28), and moving the player off
the middle of the screen felt wrong, so that cvar is gone and the offset is
only cl_thirdperson_side again (0 in everyone's config.cfg; negative = left).
thirdperson_swap flips it. Straight behind, the side traces below are
skipped: 2 camera traces a frame instead of 10.

Going through a door, a camera off to the side hits the wall beside the door
where a centered one goes through the gap, and was pulled in at once (the
model jumped on screen and faded). So the offset slides toward the middle
before that happens: the room to the side is checked where the player will be
in a moment, and of a few offsets between full and none the widest one that
still sees about as far back as the best is taken. The hard pull-in is left
for what that misses.
==================
*/
#define	THIRDPERSON_RANGE		8192
#define	THIRDPERSON_EASE_OUT	3.0f	// fraction of the distance per second
#define	THIRDPERSON_SIDE_IN		240.0f	// units per second the shoulder offset moves toward the middle
#define	THIRDPERSON_SIDE_OUT	100.0f	// and back out (a swap: ~0.4 s)
#define	THIRDPERSON_LOOKAHEAD	0.25f	// seconds of the player's movement the side room is checked ahead
#define	THIRDPERSON_LOOKAHEAD_MAX	64
#define	THIRDPERSON_SIDE_STEPS	4		// offsets tried: full, 3/4, 1/2, 1/4, none
#define	THIRDPERSON_SIDE_GIVE	0.12f	// of the distance a wider offset may lose to the best and still win
#define	THIRDPERSON_NEAR		4		// the renderer's near plane
#define	THIRDPERSON_MAX_BOX		12
#define	THIRDPERSON_CONVERGE	512		// with a shoulder offset the camera turns in to this far ahead of the eye

// the player's own model fades when the crosshair line crosses it or the camera is pressed against it
#define	THIRDPERSON_FADE_BLOCKED	0.35f	// how solid it stays while it is in the crosshair's way
#define	THIRDPERSON_FADE_FAR		56		// camera this far from the eye or more: solid
#define	THIRDPERSON_FADE_NEAR		16		// this close: not drawn (inside the head)
#define	THIRDPERSON_FADE_SPEED		5.0f	// alpha per second

static void V_ThirdPersonSwap_f (void)
{
	Cvar_SetValue ("cl_thirdperson_side", -cl_thirdperson_side->value);
}

// does the line from start to end go through the box (origin + mins..maxs)?
static qboolean V_LineHitsBox (const vec3_t start, const vec3_t end, const vec3_t origin, const vec3_t mins, const vec3_t maxs)
{
	float	enter = 0, leave = 1, d, lo, hi, t0, t1, tmp;
	int		i;

	for (i = 0; i < 3; i++)
	{
		d = end[i] - start[i];
		lo = origin[i] + mins[i];
		hi = origin[i] + maxs[i];
		if (d > -0.001f && d < 0.001f)
		{
			if (start[i] < lo || start[i] > hi)
				return false;
			continue;
		}
		t0 = (lo - start[i]) / d;
		t1 = (hi - start[i]) / d;
		if (t0 > t1)
		{
			tmp = t0;
			t0 = t1;
			t1 = tmp;
		}
		if (t0 > enter)
			enter = t0;
		if (t1 < leave)
			leave = t1;
		if (enter > leave)
			return false;
	}
	return true;
}

/*
==================
V_CrosshairOffset

Vortex: how far from the middle of the view the crosshair goes, in pixels.
Only sideways, with a third-person shoulder offset: over the spot the shots
land (the eye's line), which a camera off to the side sees off the middle for
things nearer or farther than THIRDPERSON_CONVERGE. Never up or down (the
camera looks the way the player does), and figured with the camera angles
before the kick, so firing doesn't shake it. Also where the bow charge ring
goes.
==================
*/
void V_CrosshairOffset (int *dx, int *dy)
{
	vec3_t	delta, forward, right;
	float	z, x, tan_x;

	*dx = *dy = 0;
	if (!cl.thirdperson_aiming || scr_vrect.width <= 0 || scr_vrect.height <= 0)
		return;

	AngleVectors (cl.thirdperson_angles, forward, right, NULL);
	VectorSubtract (cl.thirdperson_aim, cl.refdef.vieworg, delta);
	z = DotProduct (delta, forward);
	if (z < 1)
		return;

	tan_x = (float)tan (cl.refdef.fov_x * M_PI / 360.0);
	if (tan_x <= 0)
		return;

	x = DotProduct (delta, right) / (z * tan_x);
	if (x < -1 || x > 1)
		return;		// off the screen: never with sane settings

	*dx = (int)(x * scr_vrect.width * 0.5f);
}

static void V_ThirdPersonView (void)
{
	// a bit inside the player's box, the model is thinner than it
	static const vec3_t	body_mins = {-12, -12, -24};
	static const vec3_t	body_maxs = {12, 12, 30};
	static int		last_time;
	vec3_t			mins, maxs;
	vec3_t			eye, shoulder, angles, forward, right, aim, dest, dir, look, ahead, view_forward, cam_forward;
	trace_t			tr;
	float			pitch, delta, tan_x, tan_y, box, side, target, step, dist, alpha, room, len, s, best, dt;
	float			back[THIRDPERSON_SIDE_STEPS + 1];
	int				i;

	// the time since the last drawn frame (see above)
	dt = (cls.realtime - last_time) * 0.001f;
	last_time = cls.realtime;
	if (dt < 0 || dt > 0.1f)
		dt = 0.1f;

	FastVectorCopy (cl.refdef.vieworg, eye);
	AngleVectors (cl.base_viewangles, view_forward, NULL, NULL);

	// the camera spot: behind the eye, raised by the angle, never past straight up or down
	FastVectorCopy (cl.base_viewangles, angles);
	pitch = anglemod (angles[PITCH]);
	if (pitch > 180)
		pitch -= 360;
	pitch += cl_thirdperson_angle->value;
	angles[PITCH] = (pitch > 89) ? 89 : (pitch < -89) ? -89 : pitch;

	// right has no pitch in it (no roll), so the shoulder offset stays level
	AngleVectors (angles, forward, right, NULL);
	side = cl_thirdperson_side->value;

	// keep the whole near plane off the walls: its corners reach farther than
	// the plane itself at wide fovs (7.7 units at fov 105), and a box of only
	// the near distance let the screen edges cut into walls and low ceilings
	tan_x = (float)tan (cl.refdef.fov_x * M_PI / 360.0);
	tan_y = scr_vrect.width > 0 ? tan_x * scr_vrect.height / scr_vrect.width : tan_x;
	box = THIRDPERSON_NEAR * (float)sqrt (1 + tan_x * tan_x + tan_y * tan_y) + 0.5f;
	if (box > THIRDPERSON_MAX_BOX)
		box = THIRDPERSON_MAX_BOX;

	// how far out to the side there is room; no room for the box around the
	// eye (low ceiling): a smaller one, then none
	VectorMA (eye, side, right, dest);
	for (;;)
	{
		VectorSet (mins, -box, -box, -box);
		VectorSet (maxs, box, box, box);
		tr = V_CameraTrace (eye, mins, maxs, dest);
		if (!tr.startsolid || !box)
			break;
		box = (box > THIRDPERSON_NEAR) ? THIRDPERSON_NEAR : 0;
	}

	room = tr.fraction;

	// and where the player will be in a moment (walking into a doorway, strafing
	// to a wall), so the offset starts sliding in before the wall gets to it
	VectorClear (ahead);
	for (i = 0; i < 2; i++)
		ahead[i] = cl.frame.playerstate.pmove.velocity[i] * 0.125f * THIRDPERSON_LOOKAHEAD;
	len = VectorLength (ahead);
	if (side && room > 0 && len > 1)
	{
		if (len > THIRDPERSON_LOOKAHEAD_MAX)
			VectorScale (ahead, THIRDPERSON_LOOKAHEAD_MAX / len, ahead);
		VectorAdd (eye, ahead, dest);
		tr = V_CameraTrace (eye, mins, maxs, dest);
		FastVectorCopy (tr.endpos, ahead);
		VectorMA (ahead, side, right, dest);
		tr = V_CameraTrace (ahead, mins, maxs, dest);
		if (!tr.startsolid && tr.fraction < room)
			room = tr.fraction;
	}

	// how far back the camera gets from each offset; the widest one that
	// loses little to the best is the one to go to (past a door: the middle)
	target = 0;
	if (side && room > 0)
	{
		best = 0;
		for (i = 0; i <= THIRDPERSON_SIDE_STEPS; i++)
		{
			// inside the room traced from the eye, so the shoulder spot is clear
			s = side * room * i / THIRDPERSON_SIDE_STEPS;
			VectorMA (eye, s, right, shoulder);
			VectorMA (shoulder, -cl_thirdperson_distance->value, forward, dest);
			tr = V_CameraTrace (shoulder, mins, maxs, dest);
			back[i] = tr.startsolid ? 0 : tr.fraction;
			if (back[i] > best)
				best = back[i];
		}
		for (i = THIRDPERSON_SIDE_STEPS; i > 0; i--)
			if (back[i] >= best - THIRDPERSON_SIDE_GIVE)
				break;
		target = side * room * i / THIRDPERSON_SIDE_STEPS;
	}

	// the offset slides there, faster toward the middle than back out (a swap
	// goes across smoothly)...
	if ((cl.thirdperson_side > 0 && target < cl.thirdperson_side) || (cl.thirdperson_side < 0 && target > cl.thirdperson_side))
		step = dt * THIRDPERSON_SIDE_IN;
	else
		step = dt * THIRDPERSON_SIDE_OUT;
	if (cl.thirdperson_side < target)
		cl.thirdperson_side = (cl.thirdperson_side + step > target) ? target : cl.thirdperson_side + step;
	else
		cl.thirdperson_side = (cl.thirdperson_side - step < target) ? target : cl.thirdperson_side - step;

	// ...but a wall where it is now pulls it in at once
	if (cl.thirdperson_side)
	{
		VectorMA (eye, cl.thirdperson_side, right, dest);
		tr = V_CameraTrace (eye, mins, maxs, dest);
		cl.thirdperson_side *= tr.fraction;
		FastVectorCopy (tr.endpos, shoulder);
	}
	else
		FastVectorCopy (eye, shoulder);

	// then back from the shoulder
	VectorMA (shoulder, -cl_thirdperson_distance->value, forward, dest);
	tr = V_CameraTrace (shoulder, mins, maxs, dest);

	if (tr.fraction < cl.thirdperson_frac)
		cl.thirdperson_frac = tr.fraction;
	else
	{
		cl.thirdperson_frac += dt * THIRDPERSON_EASE_OUT;
		if (cl.thirdperson_frac > tr.fraction)
			cl.thirdperson_frac = tr.fraction;
	}

	VectorSubtract (dest, shoulder, dir);
	VectorMA (shoulder, cl.thirdperson_frac, dir, cl.refdef.vieworg);

	// the camera looks the way the player does (the view turns 1:1 with the
	// mouse, the crosshair stays in the middle); off to the side it turns in to
	// the spot THIRDPERSON_CONVERGE ahead of the eye, from where the camera
	// would be with no walls, so it doesn't jump when a wall pulls it in
	FastVectorCopy (cl.base_viewangles, cl.thirdperson_angles);
	if (cl.thirdperson_side)
	{
		VectorMA (eye, cl.thirdperson_side, right, dest);
		VectorMA (dest, -cl_thirdperson_distance->value, forward, dest);
		VectorMA (eye, THIRDPERSON_CONVERGE, view_forward, dir);
		VectorSubtract (dir, dest, dir);
		if (DotProduct (dir, view_forward) > 1)
		{
			vectoangles2 (dir, look);
			delta = anglemod (look[YAW] - cl.base_viewangles[YAW]);
			cl.thirdperson_angles[YAW] += (delta > 180) ? delta - 360 : delta;
		}
	}

	// off to the side the crosshair goes sideways over the spot the shots
	// land: the eye's line, stopped by the world, doors and whatever stands in
	// the way (the server shoots from the eye with the view angles)
	cl.thirdperson_aiming = false;
	if (cl.thirdperson_side)
	{
		VectorMA (eye, THIRDPERSON_RANGE, view_forward, aim);
		tr = CM_BoxTrace (eye, aim, vec3_origin, vec3_origin, 0, MASK_SHOT);
		CL_ClipMoveToEntities (eye, vec3_origin, vec3_origin, aim, &tr);
		if (tr.startsolid)	// the eye inside something's box: the world alone
			tr = CM_BoxTrace (eye, aim, vec3_origin, vec3_origin, 0, MASK_SHOT);
		FastVectorCopy (tr.endpos, cl.thirdperson_aim);
		cl.thirdperson_aiming = true;
	}

	// the player's own model: see-through while it covers the crosshair (the
	// camera's middle line), and fading out as the camera gets pressed against
	// it (cl_ents.c draws it a frame later with this)
	AngleVectors (cl.thirdperson_angles, cam_forward, NULL, NULL);
	VectorMA (cl.refdef.vieworg, THIRDPERSON_RANGE, cam_forward, aim);
	VectorSubtract (cl.refdef.vieworg, eye, dir);
	dist = VectorLength (dir);
	if (dist >= THIRDPERSON_FADE_FAR)
		target = 1;
	else if (dist <= THIRDPERSON_FADE_NEAR)
		target = 0;
	else
		target = THIRDPERSON_FADE_BLOCKED + (1 - THIRDPERSON_FADE_BLOCKED) * (dist - THIRDPERSON_FADE_NEAR) / (THIRDPERSON_FADE_FAR - THIRDPERSON_FADE_NEAR);
	if (target > THIRDPERSON_FADE_BLOCKED && V_LineHitsBox (cl.refdef.vieworg, aim, cl.smoothed_origin, body_mins, body_maxs))
		target = THIRDPERSON_FADE_BLOCKED;

	// pressed into the head: gone at once, the rest eases
	alpha = cl.thirdperson_alpha;
	step = dt * THIRDPERSON_FADE_SPEED;
	if (!target)
		alpha = 0;
	else if (alpha < target)
		alpha = (alpha + step > target) ? target : alpha + step;
	else
		alpha = (alpha - step < target) ? target : alpha - step;
	cl.thirdperson_alpha = alpha;

	// the kick goes on top like in first person
	cl.refdef.viewangles[YAW] += cl.thirdperson_angles[YAW] - cl.base_viewangles[YAW];

	// particles, sounds and the damage numbers go by the camera
	AngleVectors (cl.refdef.viewangles, cl.v_forward, cl.v_right, cl.v_up);
}

/*
==================
V_RenderView

==================
*/
#ifdef CL_STEREO_SUPPORT
void V_RenderView( float stereo_separation )
#else
void V_RenderView(void)
#endif
{
	if (cls.state != ca_active)
		return;

	if (!cl.refresh_prepped)
		return;			// still loading

	if (cl_timedemo->intvalue)
	{
		if (!cl.timedemo_start)
			cl.timedemo_start = Sys_Milliseconds ();
		cl.timedemo_frames++;
	}

	// an invalid frame will just use the exact previous refdef
	// we can't use the old frame if the video mode has changed, though...
	if ( cl.frame.valid && (cl.force_refdef || !cl_paused->intvalue) )
	{
		cl.force_refdef = false;

		V_ClearScene ();

		// build a refresh entity list and calc cl.sim*
		// this also calls CL_CalcViewValues which loads
		// v_forward, etc.
		CL_AddEntities ();

		if (cl_testparticles->intvalue)
			V_TestParticles ();

		if (cl_testentities->intvalue)
			V_TestEntities ();
		
		if (cl_testlights->intvalue)
			V_TestLights ();

		if (cl_testblend->value)
		{
			cl.refdef.blend[0] = 1;
			cl.refdef.blend[1] = 0.5;
			cl.refdef.blend[2] = 0.25;
			cl.refdef.blend[3] = 0.5;
		}

		// offset vieworg appropriately if we're doing stereo separation
#ifdef CL_STEREO_SUPPORT
		if ( stereo_separation != 0 )
		{
			vec3_t tmp;

			VectorScale( cl.v_right, stereo_separation, tmp );
			VectorAdd( cl.refdef.vieworg, tmp, cl.refdef.vieworg );
		}
#endif

		// after CL_AddEntities: the player's own beams still start at the eye
		if (cl_thirdperson->intvalue)
			V_ThirdPersonView ();
		else
		{
			// eases out from the eye when turned on, the model fading in
			cl.thirdperson_frac = 0;
			cl.thirdperson_side = 0;
			cl.thirdperson_alpha = 0;
			cl.thirdperson_aiming = false;
		}

		// never let it sit exactly on a node line, because a water plane can
		// dissapear when viewed with the eye exactly on it.
		// the server protocol only specifies to 1/8 pixel, so add 1/16 in each axis
		cl.refdef.vieworg[0] += 1.0f/16;
		cl.refdef.vieworg[1] += 1.0f/16;
		cl.refdef.vieworg[2] += 1.0f/16;

		cl.refdef.x = scr_vrect.x;
		cl.refdef.y = scr_vrect.y;
		cl.refdef.width = scr_vrect.width;
		cl.refdef.height = scr_vrect.height;
		cl.refdef.fov_y = CalcFov (cl.refdef.fov_x, cl.refdef.width, cl.refdef.height);
		cl.refdef.time = cl.time * 0.001f;

		cl.refdef.areabits = cl.frame.areabits;

		if (!cl_add_entities->intvalue)
			r_numentities = 0;
		if (!cl_add_particles->intvalue)
			r_numparticles = 0;
		if (!cl_add_lights->intvalue)
			r_numdlights = 0;
		if (!cl_add_blend->intvalue)
		{
			VectorClear (cl.refdef.blend);
		}
		else if (cl_blend_scale->value < 1)
		{
			// Vortex: fainter damage / pickup flashes and water tint
			cl.refdef.blend[3] *= cl_blend_scale->value > 0 ? cl_blend_scale->value : 0;
		}

		if (cl.defer_rendering > cls.realtime)
			r_numentities = 0;

		cl.refdef.num_entities = r_numentities;
		cl.refdef.entities = r_entities;
		cl.refdef.num_particles = r_numparticles;
		cl.refdef.particles = r_particles;
		cl.refdef.num_dlights = r_numdlights;
		cl.refdef.dlights = r_dlights;
		cl.refdef.lightstyles = r_lightstyles;

		cl.refdef.rdflags = cl.frame.playerstate.rdflags;

		// sort entities for better cache locality
        qsort( cl.refdef.entities, cl.refdef.num_entities, sizeof( cl.refdef.entities[0] ), (int (EXPORT *)(const void *, const void *))entitycmpfnc );
	}

	if (!cl.force_refdef)
		re.RenderFrame (&cl.refdef);

	if (cl_stats->intvalue)
		Com_Printf ("ent:%i  lt:%i  part:%i\n", LOG_CLIENT, r_numentities, r_numdlights, r_numparticles);
	//if ( log_stats->value && ( log_stats_file != 0 ) )
	//	fprintf( log_stats_file, "%i,%i,%i,",r_numentities, r_numdlights, r_numparticles);

	if ((unsigned)(curtime - frames_seconds) >= 1000)
	{
		spc = serverPacketCount;
		fps = frames_this_second;
		frames_this_second = 0;
		serverPacketCount = 0;
		frames_seconds = curtime;
	}

	if (cl_shownet->intvalue == -1)
	{
		char buff[16];
		int x;
		Com_sprintf (buff, sizeof(buff), "%d", spc);
		for (x = 0; x < strlen(buff); x++) {
			re.DrawChar (viddef.width-26+x*8, viddef.height / 2, 128 + buff[x]);
		}
	}

	//r1: fps display
	if (cl_drawfps->intvalue)
	{
		int		x, len;
		char	buff[16];

		frames_this_second++;

		if (cl_drawfps->intvalue == 2)
		{
			fps = (int)(1.0f / cls.frametime);
		}

		len = Com_sprintf (buff, sizeof(buff), "%d", fps);
		for (x = 0; x < len; x++)
		{
			re.DrawChar (viddef.width-26+x*8+cl_drawfps_x->intvalue, viddef.height - 16 + cl_drawfps_y->intvalue, 128 + buff[x]);
		}
	}

	//r1: map timer (don't ask)
	if (cl_stfu_ilkhan->intvalue)
	{
		char buff[16];
		int x, len;
		int secs = (cl.frame.serverframe % 600) / 10;
		int mins = cl.frame.serverframe / 600;
		
		len = Com_sprintf (buff, sizeof(buff), "%d:%.2d", mins, secs);
		for (x = 0; x < len; x++)
		{
			re.DrawChar (x * 8 + cl_drawmaptime_x->intvalue, viddef.height - 8 + cl_drawmaptime_y->intvalue, 128 + buff[x]);
		}
	}

	//FIXME: incorrect use of scr_ prefix
	if (scr_showturtle->intvalue && !scr_draw_loading && cls.state == ca_active)
	{
		frame_t *old;

		if (cl.surpressCount)
		{
			int x;
			for (x=0 ; x<sizeof(rateMsg)-1; x++)
				re.DrawChar (1+(x*8), 250, 128 + rateMsg[x] );
		}

		old = &cl.frames[cl.frame.deltaframe & UPDATE_MASK];
		if (old->serverframe != cl.frame.deltaframe)
		{	
			// The frame that the server did the delta from
			// is too old, so we can't reconstruct it properly.
			int x;
			for (x=0 ; x<sizeof(frameMsg)-1; x++)
				re.DrawChar (1+(x*8), 266, 128 + frameMsg[x] );
		}
		
		if (cl.parse_entities - old->parse_entities > MAX_PARSE_ENTITIES-128)
		{
			int x;
			for (x=0 ; x<sizeof(parseMsg)-1; x++)
				re.DrawChar (1+(x*8), 282, 128 + parseMsg[x] );
		}

		if (noFrameFromServerPacket > 2)
		{
			int x;
			for (x=0 ; x<sizeof(overflowMsg)-1; x++)
				re.DrawChar (1+(x*8), 298, 128 + overflowMsg[x] );
		}
	}

	SCR_AddDirtyPoint (scr_vrect.x, scr_vrect.y);
	SCR_AddDirtyPoint (scr_vrect.x+scr_vrect.width-1,
		scr_vrect.y+scr_vrect.height-1);

	SCR_DrawCrosshair ();
}


/*
=============
V_Viewpos_f
=============
*/
void V_Viewpos_f (void)
{
	Com_Printf ("(%i %i %i) : %i\n", LOG_CLIENT, (int)cl.refdef.vieworg[0],
		(int)cl.refdef.vieworg[1], (int)cl.refdef.vieworg[2], 
		(int)cl.refdef.viewangles[YAW]);
}

void OnCrossHairChange (cvar_t *self, char *old, char *newValue)
{
	self->modified = false;
	SCR_TouchPics();
}

//ick
extern cparticle_t	*particles;
void CL_ClearParticles (int num);
static int num_particles;
void _particlecount_changed (cvar_t *self, char *old, char *newValue)
{
	int		count;

	//update cvar if we had to cap
	if (self->intvalue < 1024)
	{
		Cvar_Set (self->name, "1024");
		return;
	}
	else if (self->intvalue > 1048576)
	{
		Cvar_Set (self->name, "1048576");
		return;
	}

	if (particles)
	{
		CL_ClearParticles (num_particles);
		Z_Free (particles);
	}

	if (r_particles)
	{
		r_numparticles = 0;
		Z_Free (r_particles);
	}

	count = self->intvalue;

	particles = Z_TagMalloc (count * sizeof(*particles), TAGMALLOC_CL_PARTICLES);
	r_particles = Z_TagMalloc (count * sizeof(*r_particles), TAGMALLOC_CL_PARTICLES);

	//allocated uninit
	CL_ClearParticles (count);

	num_particles = count;
}

/*
=============
V_Init
=============
*/
void V_Init (void)
{
	Cmd_AddCommand ("gun_next", V_Gun_Next_f);
	Cmd_AddCommand ("gun_prev", V_Gun_Prev_f);
	Cmd_AddCommand ("gun_model", V_Gun_Model_f);

	Cmd_AddCommand ("viewpos", V_Viewpos_f);

	crosshair = Cvar_Get ("crosshair", "0", CVAR_ARCHIVE);
	crosshair->changed = OnCrossHairChange;

	cl_particlecount = Cvar_Get ("cl_particlecount", "16384", 0);
	cl_particlecount->changed = _particlecount_changed;
	_particlecount_changed (cl_particlecount, cl_particlecount->string, cl_particlecount->string);

	cl_testblend = Cvar_Get ("cl_testblend", "0", 0);
	cl_testparticles = Cvar_Get ("cl_testparticles", "0", 0);
	cl_testentities = Cvar_Get ("cl_testentities", "0", 0);
	cl_testlights = Cvar_Get ("cl_testlights", "0", 0);

	cl_stats = Cvar_Get ("cl_stats", "0", 0);

	cl_drawfps = Cvar_Get ("cl_drawfps", "0", 0);
	cl_drawfps_x = Cvar_Get ("cl_drawfps_x", "0", 0);
	cl_drawfps_y = Cvar_Get ("cl_drawfps_y", "0", 0);

	cl_stfu_ilkhan = Cvar_Get ("cl_drawmaptime", "0", 0);
	cl_drawmaptime_x = Cvar_Get ("cl_drawmaptime_x", "0", 0);
	cl_drawmaptime_y = Cvar_Get ("cl_drawmaptime_y", "0", 0);

	cl_defermodels = Cvar_Get ("cl_defermodels", "1", CVAR_ARCHIVE);

	scr_crosshair_x = Cvar_Get ("scr_crosshair_x", "0", 0);
	scr_crosshair_y = Cvar_Get ("scr_crosshair_y", "0", 0);

	// Vortex's camera behind the player looks over walls: not in a PvP game, nobody can turn it on
	cl_thirdperson = Cvar_FullSet ("cl_thirdperson", "0", CVAR_NOSET);
	cl_thirdperson_distance = Cvar_Get ("cl_thirdperson_distance", "80", CVAR_NOSET);
	cl_thirdperson_angle = Cvar_Get ("cl_thirdperson_angle", "10", CVAR_NOSET);
	cl_thirdperson_side = Cvar_Get ("cl_thirdperson_side", "0", CVAR_NOSET);
	// client 1.1.16's cl_thirdperson_shoulder is no longer read: the "28" it left
	// in config.cfg comes back as a plain cvar and isn't written again
	Cmd_AddCommand ("thirdperson_swap", V_ThirdPersonSwap_f);
}
