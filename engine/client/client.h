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
// client.h -- primary header for client

//define	PARANOID			// speed sapping error checking

#ifndef _CLIENT_H

#define	BUILDING_CLIENT		1
#define	DECOUPLED_RENDERER	1

//shared by keys/console
#define	MAXCMDLINE	512

#include <math.h>
#include <string.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef USE_CURL
#ifdef _WIN32
#define CURL_STATICLIB
#define CURL_HIDDEN_SYMBOLS
#define CURL_EXTERN_SYMBOL
#define CURL_CALLING_CONVENTION __cdecl
#endif
#include <curl/curl.h>
#endif

#include "ref.h"

#include "vid.h"
#include "screen.h"
#include "sound.h"
#include "input.h"
#include "keys.h"
#include "console.h"
#include "cdaudio.h"

//=============================================================================

typedef struct
{
	qboolean		valid;			// cleared if delta parsing was invalid
	int				serverframe;
	int				servertime;		// server time the message is valid for (in msec)
	int				deltaframe;
	byte			areabits[MAX_MAP_AREAS/8];		// portalarea visibility bits
	player_state_t	playerstate;
	int				num_entities;
	int				parse_entities;	// non-masked index into cl_parse_entities array
} frame_t;

typedef struct
{
	entity_state_t	baseline;//[UPDATE_BACKUP];		// delta from this if not from a previous frame
	entity_state_t	current;
	entity_state_t	prev;			// will always be valid, but might just be a copy of current

	int			serverframe;		// if not current, this ent isn't in the frame

	int			trailcount;			// for diminishing grenade trails
	vec3_t		lerp_origin;		// for trails (variable hz)

	int			fly_stoptime;

	int			powerscreen_start;	// Vortex: cl.time the power screen shield came on
	int			powerscreen_last;	// Vortex: last cl.time it was on, to fade it out
	int			hurt_time;			// Vortex: last cl.time this player hurt it, for the red outline
	int			whirl_start;		// Vortex: cl.time it started spinning (Whirlwind, RF_SPIN)
	int			whirl_last;			// Vortex: last cl.time it spun, to fade the wind out

	int			frame_lerp_from;
	int			frame_lerp_to;
	int			lerp_time;
} centity_t;

#define MAX_CLIENTWEAPONMODELS		20		// PGM -- upped from 16 to fit the chainfist vwep

typedef struct
{
	char			name[MAX_QPATH];
	char			cinfo[MAX_QPATH];
	struct image_s	*skin;
	struct image_s	*icon;
	char			iconname[MAX_QPATH];
	struct model_s	*model;
	struct model_s	*weaponmodel[MAX_CLIENTWEAPONMODELS];
	qboolean		deferred;
} clientinfo_t;

extern char cl_weaponmodels[MAX_CLIENTWEAPONMODELS][MAX_QPATH];
extern int num_cl_weaponmodels;

#define	CMD_BACKUP		64	// allow a lot of command backups for very fast systems

//r1: localents
typedef struct localent_s localent_t;

struct localent_s
{
	//complete entity
	entity_t	ent;

	char		*classname;

	//in use?
	qboolean	inuse;

	int			movetype;
	
	vec3_t		mins;
	vec3_t		maxs;
	vec3_t		velocity;

	//we want local ents to be able to pseudo-think too (for freeing, effects, et al)
	//FIXME BIG HACK OF DOOM:
	//local ents run physics from gloom code for thinking, etc.
	float		nextthink;
	void		(*think)(localent_t *self);
	void		(*touch)(localent_t *self, cplane_t *plane, csurface_t *surf);
};

//yummmm splash gibs death blood
#define MAX_LOCAL_ENTS 1024

localent_t cl_localents[MAX_LOCAL_ENTS];

void Le_Reset (void);

#ifdef USE_CURL
void CL_CancelHTTPDownloads (qboolean permKill);
void CL_InitHTTPDownloads (void);
qboolean CL_QueueHTTPDownload (const char *quakePath);
void CL_RunHTTPDownloads (void);
qboolean CL_PendingHTTPDownloads (void);
void CL_SetHTTPServer (const char *URL);
void CL_HTTP_Cleanup (qboolean fullShutdown);

typedef enum
{
	DLQ_STATE_NOT_STARTED,
	DLQ_STATE_RUNNING,
	DLQ_STATE_DONE
} dlq_state;

typedef struct dlqueue_s
{
	struct dlqueue_s	*next;
	char				quakePath[MAX_QPATH];
	dlq_state			state;
} dlqueue_t;

typedef struct dlhandle_s
{
	CURL		*curl;
	char		filePath[MAX_OSPATH];
	FILE		*file;
	dlqueue_t	*queueEntry;
	size_t		fileSize;
	size_t		position;
	double		speed;
	char		URL[576];
	char		*tempBuffer;
} dlhandle_t;
#endif

/*typedef struct
{
	char		name[MAX_QPATH];
	int			download_attempted;
} configstring_t;*/

//
// the client_state_t structure is wiped completely at every
// server map change
//

typedef struct client_state_s
{
	int			timeoutcount;

	int			timedemo_frames;
	unsigned 	timedemo_start;

	qboolean	refresh_prepped;	// false if on new level or new ref dll
	qboolean	sound_prepped;		// ambient sounds can start
	qboolean	force_refdef;		// vid has changed, so we can't use a paused refdef

	int			parse_entities;		// index (not anded off) into cl_parse_entities[]

	usercmd_t	cmd;
	usercmd_t	cmds[CMD_BACKUP];	// each mesage will send several old cmds
	int			cmd_time[CMD_BACKUP];	// time sent, for calculating pings
	int16		predicted_origins[CMD_BACKUP][3];	// for debug comparing against server

	float		predicted_step;				// for stair up smoothing
	unsigned	predicted_step_time;

	vec3_t		predicted_origin;	// generated by CL_PredictMovement
	vec3_t		predicted_angles;
	vec3_t		prediction_error;

	vec3_t		smoothed_origin;	// Vortex: the origin the view is built from (error and step smoothed), third-person body goes there
	vec3_t		base_viewangles;	// Vortex: view angles before the kick, the third-person camera orbits with these
	float		thirdperson_frac;	// Vortex: how far out the third-person camera is, eases back out after a wall
	float		thirdperson_side;	// Vortex: the camera's shoulder offset now (units, + = right), eases to the wanted one
	float		thirdperson_alpha;	// Vortex: how solid the player's own model is drawn in third person (fades when in the way)
	qboolean	thirdperson_aiming;	// Vortex: third person with a shoulder offset this frame, the crosshair goes sideways over thirdperson_aim
	vec3_t		thirdperson_aim;	// Vortex: where the shots land (the eye's line)
	vec3_t		thirdperson_angles;	// Vortex: the third-person camera's angles before the kick

	frame_t		frame;				// received from server
	int			surpressCount;		// number of messages rate supressed
	frame_t		frames[UPDATE_BACKUP];

	// the client maintains its own idea of view angles, which are
	// sent to the server each frame.  It is cleared to 0 upon entering each level.
	// the server sends a delta each frame which is added to the locally
	// tracked view angles to account for standing on rotating objects,
	// and teleport direction changes
	vec3_t		viewangles;

	int			time;			// this is the time value that the client
	int			initial_server_frame;
								// is rendering at.  always <= cls.realtime
	float		lerpfrac;		// between oldframe and frame

	refdef_t	refdef;

	vec3_t		v_forward, v_right, v_up;	// set when refdef.angles is set

	//
	// transient data from server
	//
	char		layout[1536];		// general 2D overlay; Vortex menus up to VRX_LAYOUT_BIG (1280) from vrx_client 23
	int			inventory[MAX_ITEMS];

	//
	// non-gameserver infornamtion
	// FIXME: move this cinematic stuff into the cin_t structure
#ifdef CINEMATICS
	FILE		*cinematic_file;
	int			cinematictime;		// cls.realtime for first cinematic frame
	int			cinematicframe;
	char		cinematicpalette[768];
	qboolean	cinematicpalette_active;
#endif

	//
	// server state information
	//
	qboolean	attractloop;		// running the attract loop, any key will menu
	int			servercount;	// server identification for prespawns
	char		gamedir[MAX_QPATH];
	int			playernum;
	int			maxclients;

	char		configstrings[MAX_CONFIGSTRINGS][MAX_QPATH];

	//
	// locally derived information from server state
	//
	struct model_s	*model_draw[MAX_MODELS];
	struct cmodel_s	*model_clip[MAX_MODELS];

	struct sfx_s	*sound_precache[MAX_SOUNDS];
	//struct image_s	*image_precache[MAX_IMAGES];

	clientinfo_t	clientinfo[MAX_CLIENTS];
	clientinfo_t	baseclientinfo;

	qboolean		enhancedServer;
	qboolean		strafeHack;

	//r1: defer rendering when realtime < this
	uint32			defer_rendering;

	byte			demoFrame[1400];
	sizebuf_t		demoBuff;
	frame_t			*demoLastFrame;

	unsigned		settings[SVSET_MAX];
	int				player_update_time;
	float			playerlerp;
	float			modelfrac;
	
	//variable FPS support variables
	int				gunlerp_start, gunlerp_end, gunlerp_frame_from, gunlerp_frame_to;

	int				kicklerp_end;
	vec3_t			kicklerp_from, kicklerp_to;
} client_state_t;

extern	client_state_t	cl;

/*
==================================================================

the client_static_t structure is persistant through an arbitrary number
of server connections

==================================================================
*/

typedef enum {
	ca_uninitialized,
	ca_disconnected, 	// not talking to a server
	ca_connecting,		// sending request packets to the server
	ca_connected,		// netchan_t established, waiting for svc_serverdata
	ca_active			// game views should be displayed
} connstate_t;

/*typedef enum {
	dl_none,
	dl_model,
	dl_sound,
	dl_skin,
	dl_single
} dltype_t;		// download type*/

typedef enum {
	ps_none,
	ps_pending,
	ps_active
} proxystate_t;

typedef enum {key_game, key_console, key_message, key_menu} keydest_t;

typedef struct client_static_s
{
	connstate_t	state;
	keydest_t	key_dest;

	//unsigned int	framecount;
	uint32			lastSpamTime;
	uint32			spamTime;
	uint32			realtime;			// always increasing, no clamping, etc
	float			frametime;			// seconds since last frame

// screen rendering information
	uint32			disable_screen;		// showing loading plaque between levels
									// or changing rendering dlls
									// if time gets > 30 seconds ahead, break it
	int				disable_servercount;	// when we receive a frame and cl.servercount
									// > cls.disable_servercount, clear disable_screen

// connection information
	char			servername[MAX_OSPATH];	// name of server from original connect
	char			lastservername[MAX_OSPATH];	// name of server from original connect
	int				connect_time;		// for connection retransmits

	int			quakePort;			// a 16 bit value that allows quake servers
									// to work around address translating routers
	netchan_t	netchan;
	int			serverProtocol;		// in case we are doing some kind of version hack

	int			challenge;			// from the server to use for connecting

	FILE		*download;			// file transfer from server
	char		downloadtempname[MAX_OSPATH];
	char		downloadname[MAX_OSPATH];
	qboolean	downloadpending;
	qboolean	failed_download;
	//dltype_t	downloadtype;
	int			downloadsize;
	size_t		downloadposition;
	int			downloadpercent;

// demo recording info must be here, so it isn't cleared on level change
	qboolean	demorecording;
	qboolean	demowaiting;	// don't record until a non-delta message is received
	qboolean	passivemode;
	FILE		*demofile;

	int			protocolVersion;	// R1Q2 protocol version

#ifdef USE_CURL
	dlqueue_t		downloadQueue;			//queue of paths we need
	
	dlhandle_t		HTTPHandles[4];			//actual download handles
	//don't raise this!
	//i use a hardcoded maximum of 4 simultaneous connections to avoid
	//overloading the server. i'm all too familiar with assholes who set
	//their IE or Firefox max connections to 16 and rape my Apache processes
	//every time they load a page... i'd rather not have my q2 client also
	//have the ability to do so - especially since we're possibly downloading
	//large files.

	char			downloadServer[512];	//base url prefix to download from
	char			downloadReferer[32];	//libcurl requires a static string :(
#endif

	char			followHost[32];
	proxystate_t	proxyState;
	netadr_t		proxyAddr;
} client_static_t;

extern client_static_t	cls;

//=============================================================================

//
// cvars
//
#ifdef CL_STEREO_SUPPORT
extern	cvar_t	*cl_stereo_separation;
extern	cvar_t	*cl_stereo;
#endif

extern	cvar_t	*cl_gun;
extern	cvar_t	*cl_add_blend;
extern	cvar_t	*cl_add_lights;
extern	cvar_t	*cl_add_particles;
extern	cvar_t	*cl_add_entities;
extern	cvar_t	*cl_predict;
extern	cvar_t	*cl_backlerp;
extern	cvar_t	*cl_footsteps;
extern	cvar_t	*cl_smoothsteps;
extern	cvar_t	*cl_noskins;
//extern	cvar_t	*cl_autoskins;

extern	cvar_t	*cl_upspeed;
extern	cvar_t	*cl_forwardspeed;
extern	cvar_t	*cl_sidespeed;

extern	cvar_t	*cl_yawspeed;
extern	cvar_t	*cl_pitchspeed;

extern	cvar_t	*cl_run;

extern	cvar_t	*cl_anglespeedkey;

extern	cvar_t	*cl_shownet;
extern	cvar_t	*cl_showmiss;
extern	cvar_t	*cl_showclamp;

extern	cvar_t	*cl_filterchat;

extern	cvar_t	*lookspring;
extern	cvar_t	*lookstrafe;
extern	cvar_t	*sensitivity;

extern	cvar_t	*m_pitch;
extern	cvar_t	*m_yaw;
extern	cvar_t	*m_forward;
extern	cvar_t	*m_side;

extern	cvar_t	*freelook;

extern	cvar_t	*cl_lightlevel;	// FIXME HACK

extern	cvar_t	*cl_paused;
extern	cvar_t	*cl_timedemo;

extern	cvar_t	*cl_vwep;

//extern	cvar_t	*cl_defertimer;

extern	cvar_t	*scr_sizegraph;
extern	cvar_t	*fs_gamedirvar;

extern	cvar_t	*cl_nolerp;
//extern	cvar_t	*cl_snaps;

extern	cvar_t	*cl_railtrail;
extern	cvar_t	*cl_async;

extern	cvar_t	*cl_protocol;
extern	cvar_t	*cl_test;
extern	cvar_t	*cl_test2;
extern	cvar_t	*cl_test3;

#ifdef USE_CURL
extern	cvar_t	*cl_http_downloads;
extern	cvar_t	*cl_http_filelists;
extern	cvar_t	*cl_http_proxy;
extern	cvar_t	*cl_http_max_connections;
#endif

extern	cvar_t	*cl_original_dlights;
extern	cvar_t	*cl_powerscreen_fx;
extern	cvar_t	*cl_whirlwind_fx;
extern	cvar_t	*cl_outline;
extern	cvar_t	*cl_dlight_scale;
extern	cvar_t	*cl_shell_scale;
extern	cvar_t	*cl_blend_scale;
extern	cvar_t	*cl_bfglaser_scale;
extern	cvar_t	*cl_default_location;
extern	cvar_t	*cl_player_updates;

extern	cvar_t	*fov;

extern	cvar_t	*vid_fullscreen;

extern	cvar_t	*cl_quietstartup;

#ifndef DEDICATED_ONLY
extern	qboolean send_packet_now;
#endif

typedef struct
{
	int			entity;				// so entities can reuse same entry
	int			die;				// stop lighting after this time

	qboolean	follow;			// r1: follow entity

	vec3_t		color;
	vec3_t		origin;

	float		radius;
	//float	minlight;			// don't add when contributing less
} cdlight_t;

extern	centity_t	cl_entities[MAX_EDICTS];
extern	cdlight_t	cl_dlights[MAX_DLIGHTS];

// the cl_parse_entities must be large enough to hold UPDATE_BACKUP frames of
// entities, so that when a delta compressed message arives from the server
// it can be un-deltad from the original 
#define	MAX_PARSE_ENTITIES	1024
extern	entity_state_t	cl_parse_entities[MAX_PARSE_ENTITIES];

// Vortex: HUD portraits. The server puts entity numbers in these stats; their render
// entities are captured in CL_AddPacketEntities and redrawn by SCR_DrawCapturedModel
#define	STAT_ID_ENT				44		// ID target -> cl_targetmodel (target frame)
#define	STAT_PLAYER_ENT			48		// player's body -> cl_playermodel (player frame)
#define	STAT_ID_PART			53		// entity drawn with the ID target (sentry stand) -> cl_targetmodel
#define	MAX_CAPTURED_ENTS		8		// main model, shell, modelindex2-4, powerscreen, part

typedef struct
{
	entity_t	ents[MAX_CAPTURED_ENTS];
	int			num_ents;
	int			solid;					// encoded bbox, used to frame the model
	int			modelindex;				// main model: its own size frames it when solid is 0
	qboolean	has_part;				// ents include a part entity, drawn at its offset from
	qboolean	has_origin;				// the main entity's origin and yaw
	vec3_t		origin;
	float		yaw;
} capturedmodel_t;

extern	capturedmodel_t	cl_targetmodel;
extern	capturedmodel_t	cl_playermodel;

// Vortex: floating damage numbers (svc_vrx_damage flags)
#define	DMGNUM_CRIT		1		// critical hit
#define	DMGNUM_MINION	2		// dealt by one of the player's summons
#define	DMGNUM_KILL		4		// the target died (servers that know vrx_client 7)
#define	DMGNUM_TAKEN	8		// damage this player took, on its own character (servers that know vrx_client 13)
#define	DMGNUM_HEAL		16		// health it gained
#define	DMGNUM_ARMOR	32		// armor it gained
#define	DMGNUM_DODGE	64		// the hit missed entirely, "DODGE"; with DMGNUM_TAKEN the player dodged (servers that know vrx_client 16)
#define	DMGNUM_ON_SELF	(DMGNUM_TAKEN | DMGNUM_HEAL | DMGNUM_ARMOR)
#define	DMGNUM_HAS_ENTS	0x80	// on the count: each hit ends with the target's entity number
void SCR_AddDamageNumber (const vec3_t origin, int damage, int flags, int entnum);	// entnum 0 = not known
void SCR_AddDamageDealt (int damage, int flags);	// for the damage per second of the character plate
void SCR_ResetRates (void);	// the plate's experience per minute and damage per second start over (a new map)
// Vortex: the card of an item the player touched on the ground (svc_vrx_loot)
void SCR_LootCard (const char *status, const char *slot, const char *tip);
// Vortex: markers on the monsters to hunt, seen through walls (svc_vrx_marker flags)
#define	VRXMARK_CURSED		1	// a cursed monster (its aura drains the players around it)
#define	VRXMARK_INRANGE		2	// this player is inside its aura
#define	VRXMARK_VANGUARD	4	// the vanguard (killing it ends the wave)
#define	VRXMARK_BOSS		8	// a boss (vrx_client 15): its health in percent follows
void SCR_ClearMarkers (void);
void SCR_AddMarker (int entnum, const vec3_t point, int flags, int health);
// Vortex: the player's summons, drawn on the left of the screen (svc_vrx_summons flags)
#define	SUMMON_PART			1	// a second model under it (a sentry's stand, a minisentry's base)
#define	SUMMON_ARMOR		2	// it has armor: a blue bar
#define	SUMMON_AMMO			4	// it has ammo: an amber bar
#define	SUMMON_TEXT			8	// a line of text (spores, auras) instead of bars

typedef struct
{
	int		flags;
	int		entnum;					// none for a line of text
	int		modelindex, skinnum;	// modelindex 0: no model
	int		frame, oldframe;		// oldframe: its frame in the last list
	int		part_modelindex, part_height;
	int		health, armor, ammo;	// percent
	char	text[32];
} summoninfo_t;

void SCR_ClearSummons (void);
void SCR_AddSummon (const summoninfo_t *summon);

// Vortex: the action bar of the player's abilities, at the bottom of the screen (svc_vrx_actionbar)
#define	ACTIONBAR_LIST		0		// the squares
#define	ACTIONBAR_TIMES		1		// their cooldowns
#define	ACTIONBAR_TALENT	1000	// + a talent id: a talent's square
#define	ACTIONBAR_SILENCED	1		// on the cooldowns: no ability can be used (amnesia, frozen)
void SCR_ActionBarReset (void);	// no squares, no cooldowns (a new server or map)
void SCR_ActionBarClear (void);	// a new list of squares follows, their cooldowns carry on
void SCR_ActionBarAdd (int id, const char *keys);
void SCR_ActionBarTimes (int flags, int global, int from);
void SCR_ActionBarCooldown (int id, int tenths);
void SCR_ActionBarTimesDone (void);

//=============================================================================

extern	qboolean os_winxp;

extern	netadr_t	net_from;
extern	sizebuf_t	net_message;

void DrawString (int x, int y, const char *s);
void DrawAltString (int x, int y, const char *s);	// toggle high bit
qboolean	CL_CheckOrDownloadFile (const char *filename);

void CL_AddNetgraph (void);
void CL_AddSizegraph (void);

//ROGUE
typedef struct cl_sustain
{
	int			id;
	int			type;
	int			endtime;
	int			nextthink;
	int			thinkinterval;
	vec3_t		org;
	vec3_t		dir;
	int			color;
	int			count;
	int			magnitude;
	void		(*think)(struct cl_sustain *self);
} cl_sustain_t;

#define MAX_SUSTAINS		32
void CL_ParticleSteamEffect2(cl_sustain_t *self);

void CL_TeleporterParticles (entity_state_t *ent);
void CL_ParticleEffect (vec3_t org, vec3_t dir, int color, int count);
void CL_ParticleEffect2 (vec3_t org, vec3_t dir, int color, int count);

// RAFAEL
void CL_ParticleEffect3 (vec3_t org, vec3_t dir, int color, int count);


qboolean CL_IgnoreMatch (const char *string);

//=================================================

// ========
// PGM
typedef struct particle_s
{
	struct particle_s	*next;

	int			type;
	int			color;

	vec3_t		org;
	vec3_t		vel;
	vec3_t		accel;

	//float		colorvel;
	float		time;
	float		alpha;
	float		alphavel;
} cparticle_t;


#define	PARTICLE_GRAVITY	40
#define BLASTER_PARTICLE_COLOR		0xe0
// PMM
#define PT_NONE		0
#define PT_INSTANT	1
// PGM
// ========

void CL_ClearEffects (void);
void CL_ClearTEnts (void);
void CL_InitBlood (void);			// cl_blood.c
void CL_ClearBlood (void);
void CL_RegisterBlood (void);
void CL_Blood (vec3_t origin, vec3_t dir, qboolean heavy);
void CL_AddBlood (void);
void CL_NormalAngles (vec3_t normal, float yaw, vec3_t angles);
void CL_ClearSmoke (void);			// cl_smoke.c
void CL_RegisterSmoke (void);
qboolean CL_SmokeCloud (int number, int modelindex, vec3_t origin, float frame);
void CL_AddSmoke (void);
void CL_BlasterTrail (vec3_t start, vec3_t end);
void CL_QuadTrail (vec3_t start, vec3_t end);
void CL_RailTrail (vec3_t start, vec3_t end, byte clr);
void CL_BubbleTrail (vec3_t start, vec3_t end);
void CL_FlagTrail (vec3_t start, vec3_t end, int color);

// RAFAEL
void CL_IonripperTrail (vec3_t start, vec3_t end);

// ========
// PGM
void CL_BlasterParticles2 (vec3_t org, vec3_t dir, uint32 color);
void CL_BlasterTrail2 (vec3_t start, vec3_t end);
void CL_DebugTrail (vec3_t start, vec3_t end);
void CL_SmokeTrail (vec3_t start, vec3_t end, int colorStart, int colorRun, int spacing);
void CL_Flashlight (int ent, vec3_t pos);
void CL_ForceWall (vec3_t start, vec3_t end, int color);
//void CL_FlameEffects (vec3_t origin);
void CL_GenericParticleEffect (vec3_t org, vec3_t dir, int color, int count, int numcolors, int dirspread, float alphavel);
void CL_BubbleTrail2 (vec3_t start, vec3_t end, int dist);
void CL_Heatbeam (vec3_t start, vec3_t end);
void CL_ParticleSteamEffect (vec3_t org, vec3_t dir, int color, int count, int magnitude);
void CL_TrackerTrail (vec3_t start, vec3_t end, int particleColor);
void CL_Tracker_Explode(vec3_t origin);
void CL_TagTrail (vec3_t start, vec3_t end, int color);
void CL_ColorFlash (vec3_t pos, int ent, float intensity, float r, float g, float b);
void CL_Tracker_Shell(vec3_t origin);
void CL_MonsterPlasma_Shell(vec3_t origin);
void CL_ColorExplosionParticles (vec3_t org, int color, int run);
void CL_ParticleSmokeEffect (vec3_t org, vec3_t dir, int color, int count, int magnitude);
void CL_Widowbeamout (cl_sustain_t *self);
void CL_Nukeblast (cl_sustain_t *self);
void CL_WidowSplash (vec3_t org);
// PGM
// ========

//r1ch:localents
localent_t *Le_Alloc (void);
void Le_Free (localent_t *lent);

int CL_ParseEntityBits (uint32 *bits);
void CL_ParseDelta (const entity_state_t *from, entity_state_t *to, int number, int bits);
void CL_ParseFrame (int extrabits);

void CL_ParseTEnt (void);
void CL_ParseConfigString (void);
void CL_ParseMuzzleFlash (void);
void CL_ParseMuzzleFlash2 (void);
void SmokeAndFlash(vec3_t origin);

void CL_SetLightstyle (int i);

//void CL_RunParticles (void);
void CL_RunDLights (void);
void CL_RunLightStyles (void);

void CL_AddEntities (void);
void CL_AddDLights (void);
void CL_AddTEnts (void);
void CL_AddLightStyles (void);

//=================================================

void CL_PrepRefresh (void);
void CL_RegisterSounds (void);

NORETURN void CL_Quit_f (void);

void IN_Accumulate (void);

void VID_ReloadRefresh (void);

//void CL_ParseLayout (void);


//
// cl_main
//
extern	refexport_t	re;		// interface to refresh .dll
extern	vrxrefexport_t	vre;	// Vortex refresh extensions, members NULL if the .dll lacks them

void CL_Init (void);

void CL_FixUpGender(void);
void CL_Disconnect (qboolean skipdisconnect);
void CL_Disconnect_f (void);
void CL_GetChallengePacket (void);
void CL_PingServers_f (void);
void CL_Snd_Restart_f (void);
void CL_RequestNextDownload (void);

#ifdef CLIENT_DLL
void CL_ClDLL_Restart_f (void);
#endif

//
// cl_input
//
typedef struct
{
	int32	down[2];		// key nums holding it down
	uint32	downtime;		// msec timestamp
	uint32	msec;			// msec down this frame
	int32	state;
} kbutton_t;

extern	kbutton_t	in_mlook, in_klook;
extern 	kbutton_t 	in_strafe;
extern 	kbutton_t 	in_speed;

void CL_InitInput (void);
void CL_SendCmd (void);
void CL_SendCmd_Synchronous (void);
void CL_SendMove (usercmd_t *cmd);

void CL_ClearState (void);

void CL_ReadPackets (void);

int  CL_ReadFromServer (void);
void CL_WriteToServer (usercmd_t *cmd);
void CL_BaseMove (usercmd_t *cmd);

void IN_CenterView (void);

float CL_KeyState (kbutton_t *key);
char *Key_KeynumToString (int keynum);

//
// cl_demo.c
//
void CL_WriteFullDemoMessage (void);
void CL_WriteDemoMessage (byte *buff, int len, qboolean forceFlush);
void CL_Stop_f (void);
void CL_Record_f (void);

//
// cl_parse.c
//
extern	int	serverPacketCount;
extern	int noFrameFromServerPacket;

qboolean CL_ParseServerMessage (void);
void CL_LoadClientinfo (clientinfo_t *ci, char *s);
void SHOWNET(const char *s);
void CL_ParseClientinfo (int player);
void CL_Download_f (void);
void CL_Passive_f (void);
void CL_ParsePlayerUpdate (void);
//
// cl_view.c
//
extern	int			gun_frame;
extern	struct model_s	*gun_model;

void V_Init (void);
#ifdef CL_STEREO_SUPPORT
void V_RenderView( float stereo_separation );
#else
void V_RenderView( void );
#endif
void V_CrosshairOffset (int *dx, int *dy);
void CL_ClipMoveToEntities (vec3_t start, vec3_t mins, vec3_t maxs, vec3_t end, trace_t *tr);
void V_AddEntity (entity_t *ent);
void V_AddParticle (vec3_t org, unsigned color, float alpha);
void V_AddLight (vec3_t org, float intensity, float r, float g, float b);
void V_AddLightStyle (int style, float r, float g, float b);

void IN_DeactivateMouse (void);

//
// cl_tent.c
//
void CL_RegisterTEntSounds (void);
void CL_RegisterTEntModels (void);
void CL_SmokeAndFlash(vec3_t origin);


//
// cl_pred.c
//
void CL_InitPrediction (void);
void CL_PredictMove (void);
void CL_CheckPredictionError (void);

//
// cl_fx.c
//
cdlight_t *CL_AllocDlight (int entity, qboolean follow);
void CL_BigTeleportParticles (vec3_t org);
void CL_RocketTrail (vec3_t start, vec3_t end, centity_t *old);
void CL_DiminishingTrail (vec3_t start, vec3_t end, centity_t *old, int flags);
void CL_FlyEffect (centity_t *ent, vec3_t origin);
void CL_BfgParticles (entity_t *ent);
void CL_PowerScreenParticles (entity_t *ent, int solid, float alpha);
void CL_WhirlwindParticles (const vec3_t origin, float floor_z, int seed, float alpha, qboolean firstperson);
void CL_AddParticles (void);
void CL_EntityEvent (entity_state_t *ent);
// RAFAEL
void CL_TrapParticles (entity_t *ent);

//
// menus
//
void M_Init (void);
void M_Keydown (int key);
void M_Draw (void);
void M_Menu_Main_f (void);
void M_Menu_Color_f (void);
void M_ForceMenuOff (void);
qboolean M_AskSoldier (const char *server);
void M_KeyUp (int key);
qboolean M_BindKeyEvent (int key);				// the page of the keys waits for one: true if it took it
void M_Connecting (void);
void M_ConnectMessage (const char *text);		// what a server says instead of letting the player in
qboolean M_DrawConnecting (void);
void M_DropReason (const char *text);			// for M_Disconnected
void M_Disconnected (void);
void M_ServerPrint (const char *text);
void M_Shutdown (void);							// before the config is written for the last time

//
// cl_defaults.c
//
void CL_InitDefaults (void);
void CL_DefaultBinds (void);
void CL_DefaultCvars (void);
void CL_WriteConfiguration (void);				// cl_main.c

//
// cl_inv.c
//
void CL_ParseInventory (void);
void CL_KeyInventory (int key);
void CL_DrawInventory (void);

void IN_Restart_f (void);

//
// cl_pred.c
//
void CL_PredictMovement (void);

void CL_FixCvarCheats (void);

#ifdef CLIENT_DLL
typedef struct
{
	// if api_version is different, the dll cannot be used
	int		api_version;

	// called when the library is loaded
	int		(IMPORT *Init) ( void *hinstance );

	// called before the library is unloaded
	void	(IMPORT *Shutdown) (void);

	// exported functions
	qboolean	(IMPORT *CLParseTempEnt) (int type);
} clexport_t;


typedef struct
{
	//network reading functions
	int		(EXPORT *MSG_ReadChar) (sizebuf_t *sb);
	int		(EXPORT *MSG_ReadByte) (sizebuf_t *sb);
	int		(EXPORT *MSG_ReadShort) (sizebuf_t *sb);
	int		(EXPORT *MSG_ReadLong) (sizebuf_t *sb);
	float	(EXPORT *MSG_ReadFloat) (sizebuf_t *sb);
	char	*(EXPORT *MSG_ReadString) (sizebuf_t *sb);
	char	*(EXPORT *MSG_ReadStringLine) (sizebuf_t *sb);

	float	(EXPORT *MSG_ReadCoord) (sizebuf_t *sb);
	void	(EXPORT *MSG_ReadPos) (sizebuf_t *sb, vec3_t pos);
	float	(EXPORT *MSG_ReadAngle) (sizebuf_t *sb);
	float	(EXPORT *MSG_ReadAngle16) (sizebuf_t *sb);

	void	(EXPORT *MSG_ReadDir) (sizebuf_t *sb, vec3_t vector);
	void	(EXPORT *MSG_ReadData) (sizebuf_t *sb, void *buffer, int size);

	void	(EXPORT *Cmd_AddCommand) (const char *name, void(*cmd)(void));
	void	(EXPORT *Cmd_RemoveCommand) (const char *name);

	int		(EXPORT *Cmd_Argc) (void);
	char	*(EXPORT *Cmd_Argv) (int i);

	void	(EXPORT *Cmd_ExecuteText) (int exec_when, char *text);

	void	(EXPORT *Com_Error) (int err_level, const char *str, ...);
	void	(EXPORT *Com_Printf) (const char *str, ...);

	// files will be memory mapped read only
	// the returned buffer may be part of a larger pak file,
	// or a discrete file from anywhere in the quake search path
	// a -1 return means the file does not exist
	// NULL can be passed for buf to just determine existance
	int		(EXPORT *FS_LoadFile) (const char *name, void **buf);
	void	(EXPORT *FS_FreeFile) (void *buf);

	// gamedir will be the current directory that generated
	// files should be stored to, ie: "f:\quake\id1"
	char	*(EXPORT *FS_Gamedir) (void);

	cvar_t	*(EXPORT *Cvar_Get) (const char *name, const char *value, int flags);
	cvar_t	*(EXPORT *Cvar_Set)( const char *name, const char *value );
	void	 (EXPORT *Cvar_SetValue)( const char *name, float value );

	// memory management
	void	*(EXPORT *Z_Alloc) (int size);
	void	(EXPORT *Z_Free) (void *buf);
} climport_t;


// this is the only function actually exported at the linker level
typedef	clexport_t	(EXPORT *GetClAPI_t) (climport_t);

extern	clexport_t ce;
extern	qboolean cllib_active;
#endif

#define _CLIENT_H

#endif
