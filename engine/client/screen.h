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
// screen.h

void	SCR_Init (void);

void	SCR_UpdateScreen (void);
void	SCR_AddChatMessage (const char *chat);

void	SCR_SizeUp (void);
void	SCR_SizeDown (void);
void	SCR_CenterPrint (char *str);
void	SCR_BeginLoadingPlaque (void);
void	SCR_EndLoadingPlaque (void);

void	EXPORT SCR_DebugGraph (float value, int color);

void	SCR_TouchPics (void);

void	SCR_RunConsole (void);

extern	float		scr_con_current;
extern	float		scr_conlines;		// lines of console to display

extern	int			sb_lines;

extern	cvar_t		*scr_viewsize;
extern	cvar_t		*crosshair;

extern	vrect_t		scr_vrect;		// position of render window

extern	char		crosshair_pic[8];
extern	int			crosshair_width, crosshair_height;

void SCR_AddDirtyPoint (int x, int y);
void SCR_DirtyScreen (void);

// the Vortex panel's mouse cursor: true when it took the movement or the click
qboolean SCR_InvMouseMove (float mx, float my);
qboolean SCR_InvMouseClick (int button);
void SCR_DrawCursor (int x, int y);
qboolean SCR_InvMouseWheel (int dir);
void SCR_InvMouseRelease (void);
// the key binds tab waits for a key: true when key went to it instead of its binding
qboolean SCR_BindKeyEvent (int key);

// the floating numbers' kinds whose color is a cvar (scr_dmgcolor_*), in the menu's order
enum {DMGKIND_DAMAGE, DMGKIND_CRIT, DMGKIND_SUMMON, DMGKIND_TAKEN, DMGKIND_HEAL, DMGKIND_ARMOR,
	DMGKIND_DODGE, DMGKIND_COUNT};

typedef struct
{
	const char	*cvar;
	const char	*label;		// in the menu
	const char	*color;		// default, one of dmgcolor_names
	const char	*sample;	// the menu's preview
} dmgkind_t;

extern const dmgkind_t	dmgkinds[DMGKIND_COUNT];
extern const char		*dmgcolor_names[];		// NULL at the end
qboolean SCR_IsDamageColorName (const char *s);
void SCR_DrawDamageSample (int x, int y, int height, int kind);

//
// scr_cin.c
//

#ifdef CINEMATICS
void SCR_PlayCinematic (char *name);
qboolean SCR_DrawCinematic (void);
void SCR_RunCinematic (void);
void SCR_StopCinematic (void);
void SCR_FinishCinematic (void);
#endif
