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
// cl_scrn.c -- master for refresh, status bar, console, chat, notify, etc

/*

  full screen console
  put up loading plaque
  blanked background with loading plaque
  blanked background with menu
  cinematics
  full screen image for quit and victory

  end of unit intermissions

  */

#include "client.h"
#include "cl_panel.h"

float		scr_con_current;	// aproaches scr_conlines at scr_conspeed
float		scr_conlines;		// 0.0 to 1.0 lines of console to display

qboolean	scr_initialized;		// ready to draw

int			scr_draw_loading;

vrect_t		scr_vrect;		// position of render window on screen


cvar_t		*scr_viewsize;
cvar_t		*scr_conspeed;
cvar_t		*scr_conheight;
cvar_t		*scr_centertime;
cvar_t		*scr_showturtle;
cvar_t		*scr_showpause;
//cvar_t		*scr_printspeed;

cvar_t		*scr_netgraph;
cvar_t		*scr_timegraph;
cvar_t		*scr_sizegraph;
cvar_t		*scr_debuggraph;
cvar_t		*scr_graphheight;
cvar_t		*scr_graphscale;
cvar_t		*scr_graphshift;
cvar_t		*scr_drawall;
cvar_t		*scr_chathud;
cvar_t		*scr_chathud_lines;
cvar_t		*scr_chathud_ignore_duplicates;
cvar_t		*scr_chathud_colored;
cvar_t		*scr_chathud_x;
cvar_t		*scr_chathud_y;
cvar_t		*scr_chathud_highlight;
cvar_t		*scr_chathud_highlight_char;

cvar_t		*scr_targetmodel;
cvar_t		*scr_targetmodel_size;

cvar_t		*scr_damagenumbers;
cvar_t		*scr_damagenumbers_scale;
cvar_t		*scr_damagenumbers_self;
cvar_t		*scr_damagenumbers_merge;
static cvar_t	*scr_dmgcolor[DMGKIND_COUNT];
cvar_t		*scr_markers;

cvar_t		*scr_invscale;
cvar_t		*scr_invmouse;
cvar_t		*scr_invstyle;

static cvar_t	*scr_actionbar;
static cvar_t	*scr_actionbar_size;

typedef struct
{
	int		x1, y1, x2, y2;
} dirty_t;

dirty_t		scr_dirty, scr_old_dirty[2];

char		crosshair_pic[8];
int			crosshair_width, crosshair_height;

void SCR_TimeRefresh_f (void);
void SCR_Loading_f (void);


/*
===============================================================================

BAR GRAPHS

===============================================================================
*/

/*
==============
CL_AddNetgraph

A new packet was just parsed
==============
*/
void CL_AddNetgraph (void)
{
	int		i;
	int		in;
	int		ping;

	// if using the debuggraph for something else, don't
	// add the net lines
	if (scr_debuggraph->intvalue || scr_timegraph->intvalue || scr_sizegraph->intvalue)
		return;

	for (i=0 ; i<cls.netchan.dropped ; i++)
		SCR_DebugGraph (30, 0x40);

	for (i=0 ; i<cl.surpressCount ; i++)
		SCR_DebugGraph (30, 0xdf);

	// see what the latency was on this packet
	in = cls.netchan.incoming_acknowledged & (CMD_BACKUP-1);
	ping = cls.realtime - cl.cmd_time[in];
	ping /= 30;
	if (ping > 30)
		ping = 30;
	SCR_DebugGraph ((float)ping, 0xd0);
}

void CL_AddSizegraph (void)
{
	int		ping;
	int		color;

	// if using the debuggraph for something else, don't
	// add the net lines
	if (scr_debuggraph->intvalue || scr_timegraph->intvalue || scr_netgraph->intvalue)
		return;
	
	for (ping=0 ; ping<cl.surpressCount ; ping++)
		SCR_DebugGraph (30, 0);

	for (ping=0 ; ping<cls.netchan.dropped ; ping++)
		SCR_DebugGraph (30, 111);

	ping = net_message.cursize;

	if (ping < 200)
		color = 61;
	else if (ping < 500)
		color = 59;
	else if (ping < 800)
		color = 57;
	else if (ping < 1200)
		color = 224;
	else
		color = 242;

	ping /= 40;
	if (ping > 30)
		ping = 30;

	SCR_DebugGraph ((float)ping, color);
}

typedef struct
{
	float	value;
	int		color;
} graphsamp_t;

#define	DEBUGGRAPH_SAMPLES	2048
#define	DEBUGGRAPH_MASK		2047

static	int			current_graph_value;
static	graphsamp_t	values[DEBUGGRAPH_SAMPLES];

/*
==============
SCR_DebugGraph
==============
*/
void EXPORT SCR_DebugGraph (float value, int color)
{
	values[current_graph_value&DEBUGGRAPH_MASK].value = value;
	values[current_graph_value&DEBUGGRAPH_MASK].color = color;
	current_graph_value++;
}

/*
==============
SCR_DrawDebugGraph
==============
*/
void SCR_DrawDebugGraph (void)
{
	int		a, x, y, w, i, h;
	float	v;
	int		color;

	//
	// draw the graph
	//
	w = scr_vrect.width;

	x = scr_vrect.x;
	y = scr_vrect.y+scr_vrect.height;
	//re.DrawFill (x, y-scr_graphheight->value, w, scr_graphheight->value, 8);

	for (a=0 ; a<w ; a++)
	{
		i = (current_graph_value-1-a+DEBUGGRAPH_SAMPLES) & DEBUGGRAPH_MASK;
		v = values[i].value;
		color = values[i].color;
		v = v*scr_graphscale->value + scr_graphshift->value;
		
		if (FLOAT_LT_ZERO(v))
			v += scr_graphheight->value * (1+(int)(-v/scr_graphheight->value));
		h = (int)v % scr_graphheight->intvalue;
		re.DrawFill (x+w-1-a, y - h, 1,	h, color);
	}
}

/*
===============================================================================

CENTER PRINTING

===============================================================================
*/

char		scr_centerstring[1024];
//float		scr_centertime_start;	// for slow victory printing
uint32		scr_centertime_off;
static uint32	scr_centertime_came;	// when it arrived
int			scr_center_lines;
int			scr_erase_center;

/*
==============
SCR_CenterPrint

Called for important messages that should stay in the center of the screen
for a few moments
==============
*/
void SCR_CenterPrint (char *str)
{
	int			len;
	char		*s;
	qboolean	itsTheSameAsBefore;
	static char	keys[sizeof(scr_centerstring)];

	// the game says {command} and the player reads his key
	if (strchr (str, '{'))
	{
		CL_PanelKeys (str, keys, sizeof(keys));
		str = keys;
	}

	if (!strcmp (scr_centerstring, str))
		itsTheSameAsBefore = true;
	else
		itsTheSameAsBefore = false;

	strncpy (scr_centerstring, str, sizeof(scr_centerstring)-1);
	scr_centertime_off = (cls.realtime + (int)scr_centertime->value * 1000);
	scr_centertime_came = cls.realtime;
	//scr_centertime_start = cl.time;

	// count the number of lines for centering
	scr_center_lines = 1;
	s = str;
	while (*s)
	{
		if (*s == '\n')
			scr_center_lines++;
		s++;
	}

	// echo it to the console

	//r1: less spam plz
	if (!itsTheSameAsBefore)
	{
		/*s = str;
		while (*s) {
			if (*s == '\n')
				*s = ' ';
			s++;
		}*/
		Com_Printf ("%s\n", LOG_CLIENT, str);
	}

	//strip newline for trigger match
	len = strlen(str);
	if (str[len-1] == '\n')
		str[len-1] = '\0';

	Cmd_ExecTrigger (str); //Triggers

	/*s = str;
	do	
	{
	// scan the width of the line
		i = 0;
		for (l=0 ; l<40 ; l++)
			if (s[l] == '\n')
				continue;
			if (!s[l])
				break;
		//for (i=0 ; i<(40-l)/2 ; i++)
		//	line[i] = ' ';

		for (j=0 ; j<l ; j++)
		{
			line[i++] = s[j];
		}

		line[i] = '\n';
		line[i+1] = 0;

		Com_Printf ("%s", line);

		while (*s && *s != '\n')
			s++;

		if (!*s)
			break;
		s++;		// skip the \n
	} while (1);
	//Com_Printf("\n\n\35\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\36\37\n\n");
	//Con_ClearNotify ();*/
}


static qboolean SCR_InvNotice (const char *text);

// the center print there is now, if it came after since, for a panel over its place; "" without one
const char *SCR_CenterText (uint32 since)
{
	if (scr_centertime_off <= cls.realtime || (int)(scr_centertime_came - since) < 0)
		return "";
	return scr_centerstring;
}

void SCR_DrawCenterString (void)
{
	char	*start;
	int		l;
	int		j;
	int		x, y;
	int		remaining;

// the finale prints the characters one at a time
	remaining = 9999;

	scr_erase_center = 0;
	start = scr_centerstring;

	if (scr_center_lines <= 4)
		y = (int)(viddef.height*0.35f);
	else
		y = 48;

	for (;;)	
	{
	// scan the width of the line
		for (l=0 ; l<40 ; l++)
			if (start[l] == '\n' || !start[l])
				break;
		x = (viddef.width - l*8)/2;
		SCR_AddDirtyPoint (x, y);
		for (j=0 ; j<l ; j++, x+=8)
		{
			re.DrawChar (x, y, start[j]);	
			if (!remaining--)
				return;
		}
		SCR_AddDirtyPoint (x, y+8);
			
		y += 8;

		while (*start && *start != '\n')
			start++;

		if (!*start)
			break;
		start++;		// skip the \n
	};
}

void SCR_CheckDrawCenterString (void)
{
	if (scr_centertime_off <= cls.realtime)
		return;
	// a panel shows it itself
	if (CL_PanelUp ())
		return;
	if (SCR_InvNotice (scr_centerstring))
		return;

	SCR_DrawCenterString ();
}

//=============================================================================

/*
=================
SCR_CalcVrect

Sets scr_vrect, the coordinates of the rendered window
=================
*/
static void SCR_CalcVrect (void)
{
	int		size;

	size = scr_viewsize->intvalue;

	scr_vrect.width = viddef.width*size/100;
	scr_vrect.width &= ~7;

	scr_vrect.height = viddef.height*size/100;
	scr_vrect.height &= ~1;

	scr_vrect.x = (viddef.width - scr_vrect.width)/2;
	scr_vrect.y = (viddef.height - scr_vrect.height)/2;
}


/*
=================
SCR_SizeUp_f

Keybinding command
=================
*/
void SCR_SizeUp_f (void)
{
	Cvar_SetValue ("viewsize", (float)scr_viewsize->intvalue+10);
}


/*
=================
SCR_SizeDown_f

Keybinding command
=================
*/
void SCR_SizeDown_f (void)
{
	Cvar_SetValue ("viewsize", (float)scr_viewsize->intvalue-10);
}

/*
=================
SCR_Sky_f

Set a specific sky and rotation speed
=================
*/
void SCR_Sky_f (void)
{
	float	rotate;
	vec3_t	axis;

	if (Cmd_Argc() < 2)
	{
		Com_Printf ("Usage: sky <basename> <rotate> <axis x y z>\n", LOG_CLIENT);
		return;
	}

	if (Cmd_Argc() > 2)
		rotate = (float)atof(Cmd_Argv(2));
	else
		rotate = 0;

	if (Cmd_Argc() == 6)
	{
		axis[0] = (float)atof(Cmd_Argv(3));
		axis[1] = (float)atof(Cmd_Argv(4));
		axis[2] = (float)atof(Cmd_Argv(5));
	}
	else
	{
		axis[0] = 0;
		axis[1] = 0;
		axis[2] = 1;
	}

	re.SetSky (Cmd_Argv(1), rotate, axis);
}

//============================================================================


#define CHATHUD_MAX_LINES 32

static char		chathud_messages[CHATHUD_MAX_LINES][512];
static unsigned	chathud_index = 0;

void SCR_ClearChatMessages (void)
{
	int	i;

	for (i = 0; i < CHATHUD_MAX_LINES; i++)
		chathud_messages[i][0] = 0;

	chathud_index = 0;
}

void SCR_Chathud_Changed (cvar_t *self, char *old, char *newValue)
{
	if (self->intvalue >= CHATHUD_MAX_LINES)
		Cvar_Set (self->name, "32");
	else if (self->intvalue < 1)
		Cvar_Set (self->name, "1");

	SCR_ClearChatMessages ();
}

void SCR_DrawChatHud (void)
{
	int		x, v;
	int		i, j;

	if (!scr_chathud_y->intvalue)
		v = cl.refdef.height - (8 * (scr_chathud_lines->intvalue + 4));
	else
		v = scr_chathud_y->intvalue;

	for (i = chathud_index, j = 0; j <  scr_chathud_lines->intvalue; i++, j++)
	{
		for (x = 0; chathud_messages[i % scr_chathud_lines->intvalue][x] ; x++)
			re.DrawChar ( (x+scr_chathud_x->intvalue)<<3, v, chathud_messages[i % scr_chathud_lines->intvalue][x]);

		v += 8;
	}
}

void SCR_AddChatMessage (const char *chat)
{
	unsigned	i, index;
	size_t		j;
	size_t		length;
	char		*p;
	char		tempchat[512];

	index = chathud_index % scr_chathud_lines->intvalue;

	Q_strncpy (tempchat, chat, sizeof(tempchat)-1);

	p = strchr (tempchat, '\n');
	if (p)
		p[0] = 0;
	
	if (scr_chathud_colored->intvalue)
	{
		for (j = 0; tempchat[j]; j++)
			tempchat[j] |= 128;
	}

	if (scr_chathud_highlight->intvalue)
	{
		char	player_name[MAX_QPATH];
		int			best;
		size_t		bestlen;
		ptrdiff_t	bestoffset = 0;

		best = -1;
		bestlen = 0;

		for (i = 0; i < cl.maxclients; i++)
		{
			if (cl.configstrings[CS_PLAYERSKINS + i][0])
			{
				char *separator, *foundname;
				
				separator = strchr (cl.configstrings[CS_PLAYERSKINS + i], '\\');
				if (!separator)
					continue;
				
				Q_strncpy (player_name, cl.configstrings[CS_PLAYERSKINS + i], (separator - cl.configstrings[CS_PLAYERSKINS + i]) >= sizeof(player_name)-1 ? sizeof(player_name) - 1 : (separator - cl.configstrings[CS_PLAYERSKINS + i]));

				foundname = strstr (tempchat, player_name);
				if (foundname != NULL)
				{
					size_t	len;

					len = strlen (player_name);

					if (len > bestlen)
					{
						best = i;
						bestlen = len;
						bestoffset = (foundname - tempchat);
					}
				}
			}
		}

		if (best != -1)
		{
			ptrdiff_t start;

			length = bestlen;

			if (scr_chathud_highlight->intvalue & 4)
				length++;

			if (!(scr_chathud_highlight->intvalue & 2))
			{
				length += bestoffset;
				start = 0;
			}
			else
			{
				start = bestoffset;
			}

			if (scr_chathud_highlight_char->string[0])
			{
				char *p = strchr (tempchat + start + length, scr_chathud_highlight_char->string[0]);
				if (p)
					length += p - (tempchat + start + length); 
			}

			if (scr_chathud_colored->intvalue)
			{
				for (j = start; j < start + length; j++)
					tempchat[j] &= ~128;
			}
			else
			{
				for (j = start; j < start + length; j++)
					tempchat[j] |= 128;
			}
		}
	}

	//unfortunate way of doing this but necessary
	if (scr_chathud_ignore_duplicates->intvalue && chathud_index)
	{
		for (i = 1; i <= scr_chathud_ignore_duplicates->intvalue; i++)
		{
			if (!strcmp (tempchat, chathud_messages[(chathud_index - i) % scr_chathud_lines->intvalue]))
				return;
			if (chathud_index == i)
				break;
		}
	}

	strncpy (chathud_messages[chathud_index % scr_chathud_lines->intvalue], tempchat, sizeof(chathud_messages[0])-1);
	chathud_index++;
}

void SCR_Conheight_Changed (cvar_t *self, char *old, char *newValue)
{
	if (self->value > 1.0f)
	{
		//Com_Printf ("scr_conheight ranges from 0 to 1\n", LOG_CLIENT);
		Cvar_ForceSet ("scr_conheight", "1");
	}
	else if (FLOAT_LT_ZERO(self->value))
	{
		//Com_Printf ("scr_conheight ranges from 0 to 1\n", LOG_CLIENT);
		Cvar_ForceSet ("scr_conheight", "0");
	}
}

static void _viewsize_changed (cvar_t *self, char *oldValue, char *newValue)
{
	// bound viewsize
	if (self->intvalue < 40)
		Cvar_Set (self->name, "40");
	else if (self->intvalue > 100)
		Cvar_Set (self->name, "100");
}

/*
==================
SCR_Init
==================
*/
static void SCR_BindKey_f (void);

void SCR_Init (void)
{
	int		i;

	scr_viewsize = Cvar_Get ("viewsize", "100", CVAR_ARCHIVE);
	scr_conspeed = Cvar_Get ("scr_conspeed", "3", 0);
	scr_conheight = Cvar_Get ("scr_conheight", "0.5", 0);
	scr_showturtle = Cvar_Get ("scr_showturtle", "1", 0);
	scr_showpause = Cvar_Get ("scr_showpause", "1", 0);
	scr_centertime = Cvar_Get ("scr_centertime", "2.5", 0);
	//scr_printspeed = Cvar_Get ("scr_printspeed", "8", 0);
	scr_netgraph = Cvar_Get ("netgraph", "0", 0);
	scr_timegraph = Cvar_Get ("timegraph", "0", 0);
	scr_sizegraph = Cvar_Get ("sizegraph", "0", 0);
	scr_debuggraph = Cvar_Get ("debuggraph", "0", 0);
	scr_graphheight = Cvar_Get ("graphheight", "32", 0);
	scr_graphscale = Cvar_Get ("graphscale", "1", 0);
	scr_graphshift = Cvar_Get ("graphshift", "0", 0);
	scr_drawall = Cvar_Get ("scr_drawall", "0", 0);

	scr_chathud = Cvar_Get ("scr_chathud", "0", 0);
	scr_chathud_lines = Cvar_Get ("scr_chathud_lines", "4", 0);
	scr_chathud_colored = Cvar_Get ("scr_chathud_colored", "0", 0);
	scr_chathud_ignore_duplicates = Cvar_Get ("scr_chathud_ignore_duplicates", "1", 0);
	scr_chathud_x = Cvar_Get ("scr_chathud_x", "0", 0);
	scr_chathud_y = Cvar_Get ("scr_chathud_y", "0", 0);
	scr_chathud_highlight = Cvar_Get ("scr_chathud_highlight", "0", 0);
	scr_chathud_highlight_char = Cvar_Get ("scr_chathud_highlight_char", " ", 0);

	scr_targetmodel = Cvar_Get ("scr_targetmodel", "1", CVAR_ARCHIVE);
	scr_targetmodel_size = Cvar_Get ("scr_targetmodel_size", "48", CVAR_ARCHIVE);

	scr_damagenumbers = Cvar_Get ("scr_damagenumbers", "1", CVAR_ARCHIVE);
	scr_damagenumbers_scale = Cvar_Get ("scr_damagenumbers_scale", "1", CVAR_ARCHIVE);
	scr_damagenumbers_self = Cvar_Get ("scr_damagenumbers_self", "1", CVAR_ARCHIVE);
	scr_damagenumbers_merge = Cvar_Get ("scr_damagenumbers_merge", "0", CVAR_ARCHIVE);
	for (i = 0; i < DMGKIND_COUNT; i++)
		scr_dmgcolor[i] = Cvar_Get (dmgkinds[i].cvar, dmgkinds[i].color, CVAR_ARCHIVE);
	scr_markers = Cvar_Get ("scr_markers", "1", CVAR_ARCHIVE);

	CL_PanelInit ();
	scr_invscale = Cvar_Get ("scr_invscale", "0", CVAR_ARCHIVE);
	scr_invmouse = Cvar_Get ("scr_invmouse", "1", CVAR_ARCHIVE);
	scr_invstyle = Cvar_Get ("scr_invstyle", "1", CVAR_ARCHIVE);

	// the abilities' squares at the bottom: 1 the ones with a key and those cooling down, 2 all, 0 none
	scr_actionbar = Cvar_Get ("scr_actionbar", "1", CVAR_ARCHIVE);
	scr_actionbar_size = Cvar_Get ("scr_actionbar_size", "36", CVAR_ARCHIVE);

	scr_chathud_lines->changed = SCR_Chathud_Changed;
	scr_chathud_lines->changed (scr_chathud_lines, scr_chathud_lines->string, scr_chathud_lines->string);

	scr_conheight->changed = SCR_Conheight_Changed;
	scr_conheight->changed (scr_conheight, scr_conheight->string, scr_conheight->string);

	scr_viewsize->changed = _viewsize_changed;
	scr_viewsize->changed (scr_viewsize, scr_viewsize->string, scr_viewsize->string);

//
// register our commands
//
	Cmd_AddCommand ("timerefresh",SCR_TimeRefresh_f);
	Cmd_AddCommand ("loading",SCR_Loading_f);
	Cmd_AddCommand ("sizeup",SCR_SizeUp_f);
	Cmd_AddCommand ("sizedown",SCR_SizeDown_f);
	Cmd_AddCommand ("sky",SCR_Sky_f);
	Cmd_AddCommand ("clearchathud", SCR_ClearChatMessages);
	// the game picked an ability on the key binds tab: the next key is bound to it
	Cmd_AddCommand ("vbindkey", SCR_BindKey_f);

	scr_initialized = true;
}


/*
==============
SCR_DrawNet
==============
*/
void SCR_DrawNet (void)
{
	if (cls.netchan.outgoing_sequence - cls.netchan.incoming_acknowledged 
		< CMD_BACKUP-1)
		return;

	re.DrawPic (scr_vrect.x+64, scr_vrect.y, "net");
}

/*
==============
SCR_DrawPause
==============
*/
void SCR_DrawPause (void)
{
	int		w, h;

	if (!scr_showpause->intvalue)		// turn off for screenshots
		return;

	if (!cl_paused->intvalue)
		return;

	re.DrawGetPicSize (&w, &h, "pause");
	re.DrawPic ((viddef.width-w)/2, viddef.height/2 + 8, "pause");
}

/*
==============
SCR_DrawLoading
==============
*/
void SCR_DrawLoading (void)
{
	int		w, h;
		
	if (!scr_draw_loading)
		return;

	scr_draw_loading = 0;
	re.DrawGetPicSize (&w, &h, "loading");
	re.DrawPic ((viddef.width-w)/2, (viddef.height-h)/2, "loading");
}

//=============================================================================

/*
==================
SCR_RunConsole

Scroll it up or down
==================
*/
void SCR_RunConsole (void)
{
// decide on the height of the console
	if (cls.key_dest == key_console)
		//scr_conlines = 1;//0.5;		// half screen
		scr_conlines = scr_conheight->value;// / 100.0;
	else
		scr_conlines = 0;				// none visible
	
	if (scr_conlines < scr_con_current)
	{
		scr_con_current -= scr_conspeed->value*cls.frametime;
		if (scr_conlines > scr_con_current)
			scr_con_current = scr_conlines;

	}
	else if (scr_conlines > scr_con_current)
	{
		scr_con_current += scr_conspeed->value*cls.frametime;
		if (scr_conlines < scr_con_current)
			scr_con_current = scr_conlines;
	}

}

/*
==================
SCR_DrawConsole
==================
*/
void SCR_DrawConsole (void)
{
	//Con_CheckResize ();
	
	// the menu's own page while it connects (menu.c)
	if ((cls.state != ca_active || !cl.refresh_prepped) && M_DrawConnecting ())
		return;

	if (cls.state <= ca_connecting)
	{	// forced full screen console
		Con_DrawConsole (1.0);
		return;
	}

	if (cls.state != ca_active || !cl.refresh_prepped)
	{	// connected, but can't render
		Con_DrawConsole (0.5);
		re.DrawFill (0, viddef.height/2, viddef.width, viddef.height/2, 0);
		return;
	}

	if (FLOAT_NE_ZERO(scr_con_current))
	{
		Con_DrawConsole (scr_con_current);
	}
	else
	{
		if (cls.key_dest == key_game || cls.key_dest == key_message)
		{
			Con_DrawNotify ();	// only draw notify in game
		}
	}
}

//=============================================================================

/*
================
SCR_BeginLoadingPlaque
================
*/
void SCR_BeginLoadingPlaque (void)
{
	S_StopAllSounds ();
	cl.sound_prepped = false;		// don't play ambients
#ifdef CD_AUDIO
	CDAudio_Stop ();
#endif
	if (cls.disable_screen)
		return;
	if (developer->intvalue)
		return;
	if (cls.state == ca_disconnected)
		return;	// if at console, don't bring up the plaque
	if (cls.key_dest == key_console)
		return;
#ifdef CINEMATICS
	if (cl.cinematictime > 0)
		scr_draw_loading = 2;	// clear to balack first
	else
#endif
		scr_draw_loading = 1;
	SCR_UpdateScreen ();
	cls.disable_screen = Sys_Milliseconds ();
	cls.disable_servercount = cl.servercount;
}

/*
================
SCR_EndLoadingPlaque
================
*/
void SCR_EndLoadingPlaque (void)
{
	cls.disable_screen = 0;
	Con_ClearNotify ();
}

/*
================
SCR_Loading_f
================
*/
void SCR_Loading_f (void)
{
	SCR_BeginLoadingPlaque ();
}

/*
================
SCR_TimeRefresh_f
================
*/
int EXPORT entitycmpfnc( const entity_t *a, const entity_t *b )
{
	/*
	** all other models are sorted by model then skin
	*/
	if ( a->model == b->model )
	{
		return (int)( ( ptrdiff_t ) a->skin - ( ptrdiff_t ) b->skin );
	}
	else
	{
		return (int)( ( ptrdiff_t ) a->model - ( ptrdiff_t ) b->model );
	}
}

void SCR_TimeRefresh_f (void)
{
	int				i;
	unsigned int	start, stop;
	float			time;

	if ( cls.state != ca_active )
		return;

	start = Sys_Milliseconds ();

	if (Cmd_Argc() == 2)
	{	// run without page flipping
		re.BeginFrame( 0 );
		for (i=0 ; i<128 ; i++)
		{
			cl.refdef.viewangles[1] = i/128.0f*360.0f;
			re.RenderFrame (&cl.refdef);
		}
		re.EndFrame();
	}
	else
	{
		for (i=0 ; i<128 ; i++)
		{
			cl.refdef.viewangles[1] = i/128.0f*360.0f;

			re.BeginFrame( 0 );
			re.RenderFrame (&cl.refdef);
			re.EndFrame();
		}
	}

	stop = Sys_Milliseconds ();
	time = (unsigned)(stop-start)/1000.0f;

	if (Cmd_Argc() == 2)
		Com_Printf ("%f seconds (%f fps)\n", LOG_CLIENT, time, 128000/time);
	else
		Com_Printf ("%f seconds (%f fps)\n", LOG_CLIENT, time, 128/time);
}

/*
=================
Vortex panel zoom

The Vortex panels grow by fractions of their whole scale (SCR_InvScale):
while one is drawn scr_zoom multiplies the coordinates SCR_FillRGBA,
SCR_PicRegion, the HUD models' viewports and the dirty points get. Both edges
of a rectangle are rounded, so what touches still touches, and a line one
pixel thick stays one pixel thick.
=================
*/
static float	scr_zoom = 1;

static void SCR_ZoomSpan (int pos, int size, int *out_pos, int *out_size)
{
	*out_pos = (int)floor (pos * scr_zoom + 0.5f);
	if (size == 1)
		*out_size = 1;
	else
		*out_size = (int)floor ((pos + size) * scr_zoom + 0.5f) - *out_pos;
}

/*
=================
SCR_AddDirtyPoint
=================
*/
void SCR_AddDirtyPoint (int x, int y)
{
	if (scr_zoom != 1)
	{
		x = (int)(x * scr_zoom);
		y = (int)(y * scr_zoom);
	}
	if (x < scr_dirty.x1)
		scr_dirty.x1 = x;
	if (x > scr_dirty.x2)
		scr_dirty.x2 = x;
	if (y < scr_dirty.y1)
		scr_dirty.y1 = y;
	if (y > scr_dirty.y2)
		scr_dirty.y2 = y;
}

void SCR_DirtyScreen (void)
{
	SCR_AddDirtyPoint (0, 0);
	SCR_AddDirtyPoint (viddef.width-1, viddef.height-1);
}

/*
==============
SCR_TileClear

Clear any parts of the tiled background that were drawn on last frame
==============
*/
void SCR_TileClear (void)
{
	int		i;
	int		top, bottom, left, right;
	dirty_t	clear;

	if (scr_viewsize->intvalue == 100)
		return;		// full screen rendering

	if (scr_drawall->intvalue)
		SCR_DirtyScreen ();	// for power vr or broken page flippers...

	if (scr_con_current == 1.0f)
		return;		// full screen console

#ifdef CINEMATICS
	if (cl.cinematictime > 0)
		return;		// full screen cinematic
#endif

	// erase rect will be the union of the past three frames
	// so tripple buffering works properly
	clear = scr_dirty;
	for (i=0 ; i<2 ; i++)
	{
		if (scr_old_dirty[i].x1 < clear.x1)
			clear.x1 = scr_old_dirty[i].x1;
		if (scr_old_dirty[i].x2 > clear.x2)
			clear.x2 = scr_old_dirty[i].x2;
		if (scr_old_dirty[i].y1 < clear.y1)
			clear.y1 = scr_old_dirty[i].y1;
		if (scr_old_dirty[i].y2 > clear.y2)
			clear.y2 = scr_old_dirty[i].y2;
	}

	scr_old_dirty[1] = scr_old_dirty[0];
	scr_old_dirty[0] = scr_dirty;

	scr_dirty.x1 = 9999;
	scr_dirty.x2 = -9999;
	scr_dirty.y1 = 9999;
	scr_dirty.y2 = -9999;

	// don't bother with anything convered by the console
	top = (int)(scr_con_current*viddef.height);
	if (top >= clear.y1)
		clear.y1 = top;

	if (clear.y2 <= clear.y1)
		return;		// nothing disturbed

	top = scr_vrect.y;
	bottom = top + scr_vrect.height-1;
	left = scr_vrect.x;
	right = left + scr_vrect.width-1;

	if (clear.y1 < top)
	{	// clear above view screen
		i = clear.y2 < top-1 ? clear.y2 : top-1;
		re.DrawTileClear (clear.x1 , clear.y1,
			clear.x2 - clear.x1 + 1, i - clear.y1+1, "backtile");
		clear.y1 = top;
	}

	if (clear.y2 > bottom)
	{	// clear below view screen
		i = clear.y1 > bottom+1 ? clear.y1 : bottom+1;
		re.DrawTileClear (clear.x1, i,
			clear.x2-clear.x1+1, clear.y2-i+1, "backtile");
		clear.y2 = bottom;
	}

	if (clear.x1 < left)
	{	// clear left of view screen
		i = clear.x2 < left-1 ? clear.x2 : left-1;
		re.DrawTileClear (clear.x1, clear.y1,
			i-clear.x1+1, clear.y2 - clear.y1 + 1, "backtile");
		clear.x1 = left;
	}

	if (clear.x2 > right)
	{	// clear left of view screen
		i = clear.x1 > right+1 ? clear.x1 : right+1;
		re.DrawTileClear (i, clear.y1,
			clear.x2-i+1, clear.y2 - clear.y1 + 1, "backtile");
		clear.x2 = right;
	}

}


//===============================================================


#define STAT_MINUS		10	// num frame for '-' stats digit
static char		*sb_nums[2][11] = 
{
	{
			"num_0", "num_1", "num_2", "num_3",	"num_4", "num_5",
			"num_6", "num_7", "num_8", "num_9", "num_minus"
	},
	{
		"anum_0", "anum_1", "anum_2", "anum_3", "anum_4", "anum_5",
		"anum_6", "anum_7", "anum_8", "anum_9", "anum_minus"
	}
};

#define	ICON_WIDTH	24
#define	ICON_HEIGHT	24
#define	CHAR_WIDTH	16
#define	ICON_SPACE	8



/*
================
SizeHUDString

Allow embedded \n in the string
================
*/
void SizeHUDString (char *string, int *w, int *h)
{
	int		lines, width, current;

	lines = 1;
	width = 0;

	current = 0;
	while (*string)
	{
		if (*string == '\n')
		{
			lines++;
			current = 0;
		}
		else
		{
			current++;
			if (current > width)
				width = current;
		}
		string++;
	}

	*w = width * 8;
	*h = lines * 8;
}

void DrawHUDString (const char *string, int x, int y, int centerwidth, int xor)
{
	int		margin;
	char	line[1024];
	int		width;
	int		i;

	margin = x;

	while (*string)
	{
		// scan out one line of text from the string
		width = 0;
		while (*string && *string != '\n')
			line[width++] = *string++;
		line[width] = 0;

		if (centerwidth)
			x = margin + (centerwidth - width*8)/2;
		else
			x = margin;
		for (i=0 ; i<width ; i++)
		{
			re.DrawChar (x, y, line[i]^xor);
			x += 8;
		}
		if (*string)
		{
			string++;	// skip the \n
			x = margin;
			y += 8;
		}
	}
}


/*
==============
SCR_DrawField
==============
*/
void SCR_DrawField (int x, int y, int color, int width, int value)
{
	char	num[16], *ptr;
	int		l;
	int		frame;

	if (width < 1)
		return;

	// draw number string
	if (width > 5)
		width = 5;

	SCR_AddDirtyPoint (x, y);
	SCR_AddDirtyPoint (x+width*CHAR_WIDTH+2, y+23);

	Com_sprintf (num, sizeof(num), "%i", value);
	l = (int)strlen(num);
	if (l > width)
		l = width;
	x += 2 + CHAR_WIDTH*(width - l);

	ptr = num;
	while (ptr[0] && l)
	{
		if (ptr[0] == '-')
			frame = STAT_MINUS;
		else
			frame = ptr[0] -'0';

		re.DrawPic (x, y, sb_nums[color][frame]);
		x += CHAR_WIDTH;
		ptr++;
		l--;
	}
}


/*
===============
SCR_TouchPics

Allows rendering code to cache all needed sbar graphics
===============
*/
void SCR_TouchPics (void)
{
	int		i, j;

	for (i=0 ; i<2 ; i++)
		for (j=0 ; j<11 ; j++)
			re.RegisterPic (sb_nums[i][j]);
	UI_TouchPics ();

	if (crosshair->intvalue)
	{
		if (crosshair->intvalue < 0)
			Cvar_Set ("crosshair", "0");

		Com_sprintf (crosshair_pic, sizeof(crosshair_pic), "ch%i", crosshair->intvalue);
		re.DrawGetPicSize (&crosshair_width, &crosshair_height, crosshair_pic);
		if (!crosshair_width)
			crosshair_pic[0] = 0;
	}
}

/*
================
Vortex HUD drawing helpers

SCR_FillRGBA blends a rectangle, fading from top to bottom; renderers without
DrawFillRGBA get the solid palette color instead (nothing for -1).
SCR_DrawBevel draws a 1 pixel raised or sunken edge inside a rectangle.
SCR_PicRegion is DrawPicRegion; it and SCR_FillRGBA follow scr_zoom.
================
*/
static void SCR_FillRGBA (int x, int y, int w, int h, const float *top, const float *bottom, int fallback)
{
	if (w <= 0 || h <= 0)
		return;
	if (scr_zoom != 1)
	{
		SCR_ZoomSpan (x, w, &x, &w);
		SCR_ZoomSpan (y, h, &y, &h);
	}

	if (vre.DrawFillRGBA)
		vre.DrawFillRGBA (x, y, w, h, top, bottom);
	else if (fallback >= 0)
		re.DrawFill (x, y, w, h, fallback);
}

static void SCR_DrawBevel (int x, int y, int w, int h, qboolean raised)
{
	static const float	light[4] = {1.0f, 1.0f, 1.0f, 0.22f};
	static const float	dark[4] = {0.0f, 0.0f, 0.0f, 0.55f};
	const float			*tl = raised ? light : dark;
	const float			*br = raised ? dark : light;

	SCR_FillRGBA (x, y, w, 1, tl, NULL, -1);
	SCR_FillRGBA (x, y + 1, 1, h - 1, tl, NULL, -1);
	SCR_FillRGBA (x + 1, y + h - 1, w - 1, 1, br, NULL, -1);
	SCR_FillRGBA (x + w - 1, y + 1, 1, h - 2, br, NULL, -1);
}

// vre.DrawPicRegion, zoomed; the caller checks it is there
static void SCR_PicRegion (float x, float y, float w, float h, float s1, float t1, float s2, float t2,
	const float *rgba, char *name)
{
	float	x2, y2;

	if (scr_zoom != 1)
	{
		x2 = (float)floor ((x + w) * scr_zoom + 0.5f);
		y2 = (float)floor ((y + h) * scr_zoom + 0.5f);
		x = (float)floor (x * scr_zoom + 0.5f);
		y = (float)floor (y * scr_zoom + 0.5f);
		w = x2 - x;
		h = y2 - y;
	}
	vre.DrawPicRegion (x, y, w, h, s1, t1, s2, t2, rgba, name);
}

static void SCR_DrawMenuPanel (int left, int top, int right, int bottom, int selected, int title);
static void SCR_DrawMenuModel (const char *path, int renderfx);
static void SCR_DrawInventory (const char **s);
static void SCR_DrawPanelTabs (const char **s);
static void SCR_DrawTalentTree (const char **s);
static void SCR_DrawAbilityTab (const char **s);
static void SCR_DrawBindsTab (const char **s);
static void SCR_DrawWeaponTab (const char **s);
static void SCR_DrawForgeTab (const char **s);
static void SCR_DrawListPanel (const char **s);
static void SCR_DrawCharacterTab (const char **s);
static void SCR_DrawScoreboard (const char **s);
static qboolean SCR_InvMenuFrame (void);
static void SCR_InvMenuLine (int y, int line);
static void SCR_InvMenuId (int id);
static void SCR_InvMenuButtons (qboolean on);
static void SCR_DrawUndo (const char **s);
static void SCR_DrawHeroTab (const char **s);
static void SCR_DrawStashGrid (const char **s);
static void SCR_DrawClassScreen (const char **s);

/*
================
SCR_ExecuteLayoutString

================
*/
void SCR_ExecuteLayoutString (char *s)
{
	int				x, y;
	int				value;
	const char		*token;
	int				width;
	int				index;
	int				menu_line = 0;	// the next line of a Vortex menu, 0 outside one
	clientinfo_t	*ci;

	if (cls.state != ca_active || !cl.refresh_prepped)
		return;

	if (!s[0])
		return;

	x = 0;
	y = 0;
	width = 3;

	while (s)
	{
		token = COM_Parse (&s);

		//r1: rewrote how this is parsed to minimize use of redundant strcmps
		//note this only works since token is defined as char[512]
		switch (token[0])
		{
			case 'x':
				if (token[1] == 'v')
				{
					token = COM_Parse (&s);
					x = viddef.width/2 - 160 + atoi(token);
					continue;
				}
				else if (token[1] == 'r')
				{
					token = COM_Parse (&s);
					x = viddef.width + atoi(token);
					continue;
				}
				else if (token[1] == 'l')
				{
					token = COM_Parse (&s);
					x = atoi(token);
					continue;
				}
				break;

			case 'y':
				if (token[1] == 'v')
				{
					token = COM_Parse (&s);
					y = viddef.height/2 - 120 + atoi(token);
					continue;
				}
				else if (token[1] == 'b')
				{
					token = COM_Parse (&s);
					y = viddef.height + atoi(token);
					continue;
				}
				else if (token[1] == 't')
				{
					token = COM_Parse (&s);
					y = atoi(token);
					continue;
				}
				break;
			case 0:
				break;
			default:
				// Vortex menus (vrx_client 5, showmenu in the game): "vmenu left top
				// right bottom selected title" in virtual coordinates, then
				// "vmodel path renderfx" for the model beside it
				if (token[0] == 'v' && !strcmp (token, "vmenu"))
				{
					int	v[6];

					for (index = 0; index < 6; index++)
					{
						token = COM_Parse (&s);
						v[index] = atoi (token);
					}
					SCR_DrawMenuPanel (v[0], v[1], v[2], v[3], v[4], v[5]);
					menu_line = SCR_InvMenuFrame ();
					continue;
				}
				// the id of the menu (vrx_client 6), which the mouse sends back
				else if (token[0] == 'v' && (!strcmp (token, "vmenuid") || !strcmp (token, "vmenuid2")))
				{
					// 2: a game that knows the other buttons on the panel (vrx_client 25)
					SCR_InvMenuButtons (token[7] == '2');
					token = COM_Parse (&s);
					SCR_InvMenuId (atoi (token));
					continue;
				}
				else if (token[0] == 'v' && !strcmp (token, "vmodel"))
				{
					char	path[MAX_QPATH];

					token = COM_Parse (&s);
					Q_strncpy (path, token, sizeof(path)-1);
					token = COM_Parse (&s);
					SCR_DrawMenuModel (path, atoi (token));
					continue;
				}
				// the inventory, Diablo style (vrx_client 6): "vinv selected count
				// title credits orbs level class r g b bonuses slot... tooltip"
				else if (token[0] == 'v' && !strcmp (token, "vinv"))
				{
					SCR_DrawInventory ((const char **)&s);
					continue;
				}
				// the other tabs of that panel (vrx_client 6), then the tabs themselves
				else if (token[0] == 'v' && !strcmp (token, "vtree"))
				{
					SCR_DrawTalentTree ((const char **)&s);
					continue;
				}
				else if (token[0] == 'v' && !strcmp (token, "vskills"))
				{
					SCR_DrawAbilityTab ((const char **)&s);
					continue;
				}
				else if (token[0] == 'v' && !strcmp (token, "vweap"))
				{
					SCR_DrawWeaponTab ((const char **)&s);
					continue;
				}
				// the Strogg Forge tab and the game's menus in the panel (vrx_client 8)
				else if (token[0] == 'v' && !strcmp (token, "vforge"))
				{
					SCR_DrawForgeTab ((const char **)&s);
					continue;
				}
				else if (token[0] == 'v' && !strcmp (token, "vlist"))
				{
					SCR_DrawListPanel ((const char **)&s);
					continue;
				}
				// the character tab (vrx_client 9)
				else if (token[0] == 'v' && !strcmp (token, "vchar"))
				{
					SCR_DrawCharacterTab ((const char **)&s);
					continue;
				}
				// the scoreboard (vrx_client 10)
				else if (token[0] == 'v' && !strcmp (token, "vscore"))
				{
					SCR_DrawScoreboard ((const char **)&s);
					continue;
				}
				// the key binds tab (vrx_client 19)
				else if (token[0] == 'v' && !strcmp (token, "vbinds"))
				{
					SCR_DrawBindsTab ((const char **)&s);
					continue;
				}
				else if (token[0] == 'v' && !strcmp (token, "vtabs"))
				{
					SCR_DrawPanelTabs ((const char **)&s);
					continue;
				}
				// the panels of vrx_client 25
				else if (token[0] == 'v' && !strcmp (token, "vundo"))
				{
					SCR_DrawUndo ((const char **)&s);
					continue;
				}
				else if (token[0] == 'v' && !strcmp (token, "vhero"))
				{
					SCR_DrawHeroTab ((const char **)&s);
					continue;
				}
				else if (token[0] == 'v' && !strcmp (token, "vstash"))
				{
					SCR_DrawStashGrid ((const char **)&s);
					continue;
				}
				else if (token[0] == 'v' && !strcmp (token, "vclass"))
				{
					SCR_DrawClassScreen ((const char **)&s);
					continue;
				}

				// this mod: "dhud" and "dscore mode" are what cl_hud.c draws. What goes until "dend" is the same
				// for the clients that don't have it
				if (token[0] == 'd' && (!strcmp (token, "dhud") || !strcmp (token, "dscore")) && strstr (s, " dend"))
				{
					value = -1;
					if (token[1] == 's')
						value = atoi (COM_Parse (&s));
					s = strstr (s, " dend") + 5;
					if (value < 0)
						CL_DrawHud ();
					else
						CL_DrawScore (value);
					continue;
				}

				if (token[0] == 'p' && token[1] == 'i' && token[2] == 'c')
				{	// draw a pic from a stat number
					if (token[3] == 'n' && token[4] == 0)
					{	// draw a pic from a name
						token = COM_Parse (&s);
						SCR_AddDirtyPoint (x, y);
						SCR_AddDirtyPoint (x+23, y+23);
						re.DrawPic (x, y, (char *)token);
					}
					else
					{
						token = COM_Parse (&s);

						index = atoi(token);

						if (index < 0 || index >= MAX_STATS)
							Com_Error (ERR_DROP, "Bad stats index %d in block 'pic' whilst parsing layout string", index);

						value = cl.frame.playerstate.stats[index];

						if (value >= MAX_IMAGES)
							Com_Error (ERR_DROP, "Bad picture index %d in block 'pic' whilst parsing layout string", value);

						if (cl.configstrings[CS_IMAGES+value][0])
						{
							SCR_AddDirtyPoint (x, y);
							SCR_AddDirtyPoint (x+23, y+23);
							re.DrawPic (x, y, cl.configstrings[CS_IMAGES+value]);
						}
					}
					continue;
				}
				else if (token[0] == 'n' && token[1] == 'u' && token[2] == 'm')
				{	
					// draw a number
					token = COM_Parse (&s);
					width = atoi(token);
					token = COM_Parse (&s);

					index = atoi(token);

					if (index < 0 || index >= MAX_STATS)
						Com_Error (ERR_DROP, "Bad stats index %d in block 'num' whilst parsing layout string", index);

					value = cl.frame.playerstate.stats[index];
					SCR_DrawField (x, y, 0, width, value);
					continue;
				}
				else  if (token[1] == 'n' && token[2] == 'u' && token[3] == 'm')
				{
					int		color;

					switch (token[0])
					{
					case 'a':
						width = 3;
						value = cl.frame.playerstate.stats[STAT_AMMO];
						if (value > 5)
							color = 0;	// green
						else if (value >= 0)
							color = (cl.frame.serverframe>>2) & 1;		// flash
						else
							continue;	// negative number = don't show

						if (cl.frame.playerstate.stats[STAT_FLASHES] & 4)
							re.DrawPic (x, y, "field_3");

						SCR_DrawField (x, y, color, width, value);
						continue;

					case 'h':
						// health number
						width = 3;
						value = cl.frame.playerstate.stats[STAT_HEALTH];
						if (value > 25)
							color = 0;	// green
						else if (value > 0)
							color = (cl.frame.serverframe>>2) & 1;		// flash
						else
							color = 1;

						if (cl.frame.playerstate.stats[STAT_FLASHES] & 1)
							re.DrawPic (x, y, "field_3");

						SCR_DrawField (x, y, color, width, value);
						continue;

					case 'r':
						width = 3;
						value = cl.frame.playerstate.stats[STAT_ARMOR];
						if (value < 1)
							continue;

						color = 0;	// green

						if (cl.frame.playerstate.stats[STAT_FLASHES] & 2)
							re.DrawPic (x, y, "field_3");

						SCR_DrawField (x, y, color, width, value);
						continue;
					}
				}
				else if (!strcmp(token, "stat_string"))
				{
					token = COM_Parse (&s);
					index = atoi(token);

					if (index < 0 || index >= MAX_STATS)
						Com_Error (ERR_DROP, "Bad stats index %d in block 'stat_string' whilst parsing layout string", index);

					index = cl.frame.playerstate.stats[index];

					if (index < 0 || index >= MAX_CONFIGSTRINGS)
						Com_Error (ERR_DROP, "Bad stat_string index %d whilst parsing layout string", index);

					DrawString (x, y, cl.configstrings[index]);
					continue;
				}

				if (!strncmp(token, "cstring", 6))
				{
					if (token[7] == '2' && token[8] == 0)
					{
						token = COM_Parse (&s);
						DrawHUDString (token, x, y, 320,0x80);
						continue;
					}
					else
					{
						token = COM_Parse (&s);
						DrawHUDString (token, x, y, 320, 0);
						continue;
					}
				}
				else if (!strncmp(token, "string", 5))
				{
					// after "vmenu" each string is a line of the menu, for the mouse
					if (menu_line)
						SCR_InvMenuLine (y, menu_line++);
					if (token[6] == '2' && token[7] == 0)
					{
						token = COM_Parse (&s);
						DrawAltString (x, y, token);
						continue;
					}
					else
					{
						token = COM_Parse (&s);
						DrawString (x, y, token);
						continue;
					}
				}
				else if (token[0] == 'i' && token[1] == 'f')
				{	// draw a number
					token = COM_Parse (&s);
					index = atoi(token);

					if (index < 0 || index >= MAX_STATS)
						Com_Error (ERR_DROP, "Bad stats index %d in block 'if' whilst parsing layout string", index);

					value = cl.frame.playerstate.stats[index];
					if (!value)
					{	// skip to endif
						/*while (s && strcmp(token, "endif") )
						{
							token = COM_Parse (&s);
						}*/
						//hack for speed
						s = strstr (s, " endif");
						if (s)
							s += 6;
					}

					continue;
				}
				else if (!strcmp(token, "client"))
				{	// draw a deathmatch client block
					int		score, ping, time;

					token = COM_Parse (&s);
					x = viddef.width/2 - 160 + atoi(token);
					token = COM_Parse (&s);
					y = viddef.height/2 - 120 + atoi(token);
					SCR_AddDirtyPoint (x, y);
					SCR_AddDirtyPoint (x+159, y+31);

					token = COM_Parse (&s);
					value = atoi(token);

					if (value >= cl.maxclients || value < 0)
						Com_Error (ERR_DROP, "Bad client index %d in block 'client' whilst parsing layout string", value);

					ci = &cl.clientinfo[value];

					token = COM_Parse (&s);
					score = atoi(token);

					token = COM_Parse (&s);
					ping = atoi(token);

					token = COM_Parse (&s);
					time = atoi(token);

					DrawAltString (x+32, y, ci->name);
					DrawString (x+32, y+8,  "Score: ");
					DrawAltString (x+32+7*8, y+8,  va("%i", score));

					DrawString (x+32, y+16, va("Ping:  %ims", ping));
					DrawString (x+32, y+24, va("Time:  %i", time));

					if (!ci->icon)
						ci = &cl.baseclientinfo;
					re.DrawPic (x, y, ci->iconname);
					continue;
				}
				else if (!strcmp(token, "ctf"))
				{	// draw a ctf client block
					int		score, ping;
					char	block[80];

					token = COM_Parse (&s);
					x = viddef.width/2 - 160 + atoi(token);
					token = COM_Parse (&s);
					y = viddef.height/2 - 120 + atoi(token);
					SCR_AddDirtyPoint (x, y);
					SCR_AddDirtyPoint (x+159, y+31);

					token = COM_Parse (&s);

					value = atoi(token);
					
					if (value >= cl.maxclients || value < 0)
						Com_Error (ERR_DROP, "Bad client index %d in block 'ctf' whilst parsing layout string", value);

					ci = &cl.clientinfo[value];

					token = COM_Parse (&s);
					score = atoi(token);

					token = COM_Parse (&s);
					ping = atoi(token);
					if (ping > 999)
						ping = 999;

					sprintf(block, "%3d %3d %-12.12s", score, ping, ci->name);

					if (value == cl.playernum)
						DrawAltString (x, y, block);
					else
						DrawString (x, y, block);
					continue;
				}
		}
	}
}


/*
================
SCR_DrawStats

The status bar is a small layout program that
is based on the stats array
================
*/
void SCR_DrawStats (void)
{
	SCR_ExecuteLayoutString (cl.configstrings[CS_STATUSBAR]);
}


/*
================
SCR_DrawSummonText

Draws active summon/skill info on the left side of the screen, from servers
that don't send svc_vrx_summons (SCR_DrawSummonHUD).
Stats 32-39 contain configstring indices; 0 means empty slot.
================
*/
#define STAT_SUMMON_BASE	32
#define SUMMON_HUD_SLOTS	8

static void SCR_DrawSummonText (void)
{
	int i, index, y;
	const int x = 0;	// left edge
	const int y_start = viddef.height / 2 - (SUMMON_HUD_SLOTS * 8) / 2; // vertically centered

	for (i = 0; i < SUMMON_HUD_SLOTS; i++)
	{
		index = cl.frame.playerstate.stats[STAT_SUMMON_BASE + i];
		if (index <= 0 || index >= MAX_CONFIGSTRINGS)
			continue;
		if (!cl.configstrings[index][0])
			continue;

		y = y_start + i * 9; // 9 pixels per line (8px char + 1px gap)
		DrawString (x, y, cl.configstrings[index]);
	}
}

/*
================
SCR_DrawCapturedModel

Vortex HUD portraits: draws a model captured in CL_AddPacketEntities (ID
target, player's body) live in a small viewport, with the same animation,
skin and shells as in the world view. mode 1 = facing the viewer,
2 = turntable. A target made of two entities (sentry gun and its stand,
STAT_ID_PART) is drawn with the part at its offset from the target.
================
*/
#define PORTRAIT_FOV		30

extern float CalcFov (float fov_x, int width, int height);

// pitch tilts the view down from the origin (0 = level)
static void SCR_RenderHUDEntities (entity_t *ents, int num_ents, int x, int y, int w, int h, float pitch)
{
	refdef_t	refdef;

	if (scr_zoom != 1)
	{
		SCR_ZoomSpan (x, w, &x, &w);
		SCR_ZoomSpan (y, h, &y, &h);
	}

	memset (&refdef, 0, sizeof(refdef));
	refdef.viewangles[PITCH] = pitch;
	refdef.x = x;
	refdef.y = y;
	refdef.width = w;
	refdef.height = h;
	refdef.fov_x = PORTRAIT_FOV;
	refdef.fov_y = CalcFov (refdef.fov_x, refdef.width, refdef.height);
	refdef.time = cl.time * 0.001f;
	refdef.rdflags = RDF_NOWORLDMODEL | RDF_NOCLEARCOLOR;
	refdef.num_entities = num_ents;
	refdef.entities = ents;

	re.RenderFrame (&refdef);
}

static qboolean SCR_ModelBounds (const char *path, vec3_t center, vec3_t half);

static void SCR_DrawCapturedModel (const capturedmodel_t *cap, int x, int y, int size, int mode)
{
	entity_t	ents[MAX_CAPTURED_ENTS];
	int			i, solid;
	int			bx, zd, zu;
	float		radius, dist, zofs, yaw, turn, s, c;
	vec3_t		ofs, center, half;
	qboolean	parts;

	if (!cap->num_ents)
		return;

	// frame the bbox the server sent for prediction (same decoding as cl_pred.c)
	solid = cap->solid;
	if (solid && solid != 31)
	{
		if (cls.protocolVersion >= MINOR_VERSION_R1Q2_32BIT_SOLID)
		{
			bx = (solid & 255);
			zd = ((solid>>8) & 255);
			zu = ((solid>>16) & 65535) - 32768;
		}
		else
		{
			bx = 8*(solid & 31);
			zd = 8*((solid>>5) & 31);
			zu = 8*((solid>>10) & 63) - 32;
		}
	}
	else
	{
		// not solid: assume a player sized box
		bx = 16;
		zd = 24;
		zu = 32;

		// the server sends no box of what the player owns, and the body of a Replicant in tank form
		// is one of those: a bigger model takes its own size, or its head is cut off
		if (!cap->has_part && cap->modelindex > 0 && cap->modelindex < 255 &&
			SCR_ModelBounds (cl.configstrings[CS_MODELS + cap->modelindex], center, half))
		{
			if (zd < half[2] - center[2])
				zd = (int)(half[2] - center[2]);
			if (zu < half[2] + center[2])
				zu = (int)(half[2] + center[2]);
			for (i = 0; i < 2; i++)
				if (bx < half[i])
					bx = (int)half[i];
		}
	}

	radius = (float)(zd + zu);
	if (radius < 2.0f * bx)
		radius = 2.0f * bx;
	radius *= 0.5f;
	if (radius < 8)
		radius = 8;

	// models stick out of their bbox a bit, leave some margin
	dist = radius * 1.2f / (float)tan (PORTRAIT_FOV * 0.5f * M_PI / 180.0f);
	zofs = (zd - zu) * 0.5f;

	if (mode == 2)
		yaw = anglemod (cls.realtime * 0.05f);
	else
		yaw = 150;

	// with a part (sentry stand) the whole group turns around the main
	// entity's origin, so the part keeps its place; pitch and roll are kept
	parts = cap->has_part && cap->has_origin;
	turn = parts ? yaw - cap->yaw : 0;
	s = (float)sin (turn * M_PI / 180.0f);
	c = (float)cos (turn * M_PI / 180.0f);

	for (i = 0; i < cap->num_ents; i++)
	{
		ents[i] = cap->ents[i];
		if (parts)
		{
			VectorSubtract (ents[i].origin, cap->origin, ofs);
			ents[i].origin[0] = dist + ofs[0] * c - ofs[1] * s;
			ents[i].origin[1] = ofs[0] * s + ofs[1] * c;
			ents[i].origin[2] = zofs + ofs[2];
			ents[i].angles[1] += turn;
		}
		else
		{
			ents[i].origin[0] = dist;
			ents[i].origin[1] = 0;
			ents[i].origin[2] = zofs;
			ents[i].angles[0] = 0;
			ents[i].angles[1] = yaw;
			ents[i].angles[2] = 0;
		}
		VectorCopy (ents[i].origin, ents[i].oldorigin);

		// there is no world to light it from; shells keep their own color
		ents[i].flags &= ~(RF_VIEWERMODEL | RF_WEAPONMODEL | RF_DEPTHHACK);
		ents[i].flags |= RF_FULLBRIGHT;
	}

	SCR_RenderHUDEntities (ents, cap->num_ents, x, y, size, size, 0);
}

/*
================
SCR_ModelBounds

Center and half size of frame 0 of an md2, read from the file once per path
(the last few paths are kept: the player frame's weapon and icons, the menu
model and the inventory's items are all drawn every frame). Pickup models sit well
above their origin (z 9 to 31) and are up to 64 units long, so they can't be
framed around the origin like a portrait.
================
*/
#define MODELBOUNDS_CACHE	32

static qboolean SCR_ModelBounds (const char *path, vec3_t center, vec3_t half)
{
	static struct
	{
		char		path[MAX_QPATH];
		qboolean	valid;
		vec3_t		center, half;
	} cache[MODELBOUNDS_CACHE];
	static int		next;
	byte			*buf = NULL;
	dmdl_t			*hdr;
	daliasframe_t	*frame;
	int				len, ofs, num_xyz, i, j, k;
	float			v, scale[3], translate[3], mins[3], maxs[3];

	for (k = 0; k < MODELBOUNDS_CACHE; k++)
		if (!strcmp (path, cache[k].path))
			break;

	if (k == MODELBOUNDS_CACHE)
	{
		k = next;
		next = (next + 1) % MODELBOUNDS_CACHE;
		Q_strncpy (cache[k].path, path, sizeof(cache[k].path)-1);
		cache[k].valid = false;

		len = FS_LoadFile (path, (void **)&buf);
		if (buf)
		{
			hdr = (dmdl_t *)buf;
			ofs = (int)LittleLong (hdr->ofs_frames);
			num_xyz = LittleLong (hdr->num_xyz);

			if (len >= (int)sizeof(dmdl_t) && LittleLong (hdr->ident) == IDALIASHEADER &&
				LittleLong (hdr->num_frames) > 0 && num_xyz > 0 && ofs > 0 &&
				ofs + (int)sizeof(daliasframe_t) + (num_xyz - 1) * (int)sizeof(dtrivertx_t) <= len)
			{
				frame = (daliasframe_t *)(buf + ofs);
				for (j = 0; j < 3; j++)
				{
					scale[j] = LittleFloat (frame->scale[j]);
					translate[j] = LittleFloat (frame->translate[j]);
					mins[j] = 999999;
					maxs[j] = -999999;
				}

				for (i = 0; i < num_xyz; i++)
				{
					for (j = 0; j < 3; j++)
					{
						v = frame->verts[i].v[j] * scale[j] + translate[j];
						if (v < mins[j])
							mins[j] = v;
						if (v > maxs[j])
							maxs[j] = v;
					}
				}

				for (j = 0; j < 3; j++)
				{
					cache[k].center[j] = (mins[j] + maxs[j]) * 0.5f;
					cache[k].half[j] = (maxs[j] - mins[j]) * 0.5f;
				}
				cache[k].valid = true;
			}

			FS_FreeFile (buf);
		}
	}

	// not FastVectorCopy: it copies through &dst, and these are pointers
	VectorCopy (cache[k].center, center);
	VectorCopy (cache[k].half, half);
	return cache[k].valid;
}

/*
================
SCR_DrawItemModel

Draws a pickup model in a w x h box, at yaw around the center of its bounds
and framed so it fits at any yaw (the menu model turns, the inventory's
items stand still until selected), or with ITEMMODEL_SWAY swaying around its
side view with the barrel to the right (the player frame's weapon, end on it
is a sliver in such a short box). renderfx adds a color shell, as
EF_COLOR_SHELL does in the world. The model is loaded by name, as the player
setup menu does, so it needs no model configstring; the last few paths that
failed to load are not retried every frame.
================
*/
#define WEAPONMODEL_SWAY	30		// degrees each way from the side view
#define ITEMMODEL_SWAY		-1		// yaw for the swaying side view
#define ITEMMODEL_TURN		0.09f	// degrees per ms of the turning models
#define ITEMMODEL_SHELLS	(RF_SHELL_RED | RF_SHELL_GREEN | RF_SHELL_BLUE | RF_SHELL_DOUBLE | RF_SHELL_HALF_DAM)

// renders model at yaw with the center of its bounds dist ahead of the view,
// which looks down pitch degrees
static void SCR_RenderItemModel (struct model_s *model, const vec3_t center, float yaw, float pitch, float dist,
	int x, int y, int w, int h, int renderfx)
{
	entity_t	ents[2];
	float		s, c, ahead, below;
	int			num_ents;

	memset (ents, 0, sizeof(ents));
	s = (float)sin (yaw * M_PI / 180.0f);
	c = (float)cos (yaw * M_PI / 180.0f);
	ahead = dist * (float)cos (pitch * M_PI / 180.0f);
	below = dist * (float)sin (pitch * M_PI / 180.0f);

	// place the origin so the rotated center lands on the view axis
	ents[0].model = model;
	ents[0].origin[0] = ents[0].oldorigin[0] = ahead - (center[0] * c - center[1] * s);
	ents[0].origin[1] = ents[0].oldorigin[1] = -(center[0] * s + center[1] * c);
	ents[0].origin[2] = ents[0].oldorigin[2] = -below - center[2];
	ents[0].angles[1] = yaw;
	ents[0].flags = RF_FULLBRIGHT;
	num_ents = 1;

	if (renderfx)
	{
		ents[1] = ents[0];
		ents[1].flags = renderfx | RF_TRANSLUCENT;
		ents[1].alpha = 0.30f;
		num_ents = 2;
	}

	SCR_RenderHUDEntities (ents, num_ents, x, y, w, h, pitch);
}

static qboolean SCR_DrawItemModel (const char *path, int x, int y, int w, int h, float yaw, int renderfx)
{
	static char	failed[4][MAX_QPATH];
	static int	next_failed;
	struct model_s	*model;
	vec3_t		center, half;
	float		dist, dist_v, near_side, pad, tan_h, tan_v;
	int			i;

	if (!path[0])
		return false;
	for (i = 0; i < 4; i++)
		if (!strcmp (path, failed[i]))
			return false;

	model = re.RegisterModel ((char *)path);
	if (!model || !SCR_ModelBounds (path, center, half))
	{
		Q_strncpy (failed[next_failed], path, sizeof(failed[0])-1);
		next_failed = (next_failed + 1) & 3;
		return false;
	}

	// a shell sticks out of the model
	renderfx &= ITEMMODEL_SHELLS;
	pad = renderfx ? 3.0f : 0.0f;

	// far enough that it fits across while it turns and up and down; the near
	// side of the model is closer than its center
	tan_h = (float)tan (PORTRAIT_FOV * 0.5f * M_PI / 180.0f);
	tan_v = (float)tan (CalcFov (PORTRAIT_FOV, w, h) * 0.5f * M_PI / 180.0f);
	if (yaw != ITEMMODEL_SWAY)
	{
		// a point r from the center fits at any angle from d = r * sqrt(1 + 1/tan^2)
		near_side = (float)sqrt (half[0] * half[0] + half[1] * half[1]) + pad;
		dist = near_side * (float)sqrt (1 + 1 / (tan_h * tan_h));
	}
	else
	{
		// widest over the sway (sin 30 = 0.5)
		yaw = 270 + WEAPONMODEL_SWAY * (float)sin (cls.realtime * 0.0015f);
		near_side = half[1] + pad;
		dist = (half[0] + half[1] * 0.5f + pad) / tan_h + near_side;
	}

	dist_v = (half[2] + pad) / tan_v + near_side;
	if (dist < dist_v)
		dist = dist_v;

	SCR_RenderItemModel (model, center, yaw, 0, dist * 1.05f, x, y, w, h, renderfx);
	return true;
}

/*
================
SCR_DrawItemIcon

A pickup model (with the shells of renderfx) as a 3D HUD icon in a size x
size box, seen a little from above and swaying ITEMICON_SWAY degrees each way
around yaw like Quake 3's icons. It is framed for that sway only, not for any
yaw like SCR_DrawItemModel, so flat or long models (the health pack, ammo
boxes) still fill the box.
================
*/
#define ITEMICON_SWAY		20
#define ITEMICON_PITCH		25		// degrees the view looks down on the icons

static qboolean SCR_DrawItemIcon (const char *path, int x, int y, int size, float yaw, int renderfx)
{
	struct model_s	*model;
	vec3_t		center, half;
	float		tan_fov, sp, cp, a, s, c, across, deep, up, d, dist;
	int			i;

	if (!SCR_ModelBounds (path, center, half))
		return false;
	model = re.RegisterModel ((char *)path);
	if (!model)
		return false;

	// a shell sticks out of the model
	renderfx &= ITEMMODEL_SHELLS;
	if (renderfx)
		for (i = 0; i < 3; i++)
			half[i] += 3.0f;

	// far enough for the wider of the side across and the height (the top
	// shows from above) seen from the near edge, sampled across the sway
	tan_fov = (float)tan (PORTRAIT_FOV * 0.5f * M_PI / 180.0f);
	sp = (float)sin (ITEMICON_PITCH * M_PI / 180.0f);
	cp = (float)cos (ITEMICON_PITCH * M_PI / 180.0f);
	dist = 0;
	for (i = -2; i <= 2; i++)
	{
		a = (yaw + ITEMICON_SWAY * i * 0.5f) * (float)M_PI / 180.0f;
		s = (float)fabs (sin (a));
		c = (float)fabs (cos (a));
		across = half[0] * s + half[1] * c;
		deep = half[0] * c + half[1] * s;
		up = half[2] * cp + deep * sp;
		d = (across > up ? across : up) / tan_fov + deep * cp + half[2] * sp;
		if (dist < d)
			dist = d;
	}

	yaw = anglemod (yaw + ITEMICON_SWAY * (float)sin (cls.realtime * 0.001f));
	SCR_RenderItemModel (model, center, yaw, ITEMICON_PITCH, dist * 1.05f, x, y, size, size, renderfx);
	return true;
}

/*
================
Vortex menu panel

The game sends "vmenu" and "vmodel" before the lines of a menu (vrx_client 5,
showmenu): a translucent raised panel behind the lines, a band behind the
title, a bar behind the selected line that slides to it, and a sunken box
beside the panel with the model of the selected line (or of the whole menu)
turning, "$player" being the player's own body as in the player frame.
================
*/
#define MENUMODEL_SIZE		96

static struct
{
	int		left, top, right, bottom;	// screen pixels of the panel last drawn
	uint32	drawn;						// cls.realtime then
	float	bar_y;						// selection bar, slides to the selected line
} menupanel;

static void SCR_DrawMenuPanel (int left, int top, int right, int bottom, int selected, int title)
{
	static const float	shadow[4] = {0.0f, 0.0f, 0.0f, 0.45f};
	static const float	border[4] = {0.0f, 0.0f, 0.0f, 0.90f};
	static const float	back_top[4] = {0.11f, 0.13f, 0.19f, 0.86f};
	static const float	back_bottom[4] = {0.03f, 0.04f, 0.07f, 0.90f};
	static const float	title_top[4] = {0.36f, 0.25f, 0.10f, 0.95f};
	static const float	title_bottom[4] = {0.15f, 0.09f, 0.03f, 0.95f};
	static const float	bar_top[4] = {0.34f, 0.50f, 0.80f, 0.90f};
	static const float	bar_bottom[4] = {0.10f, 0.18f, 0.40f, 0.90f};
	static const float	accent[4] = {1.0f, 0.75f, 0.25f, 1.0f};
	// scr_invstyle 1: as the panels, a steel frame round a dark plate and an amber selection
	static const float	steel_top[4] = {0.45f, 0.46f, 0.42f, 1.0f};
	static const float	steel_bottom[4] = {0.31f, 0.32f, 0.29f, 1.0f};
	static const float	plate_top[4] = {0.09f, 0.095f, 0.085f, 0.95f};
	static const float	plate_bottom[4] = {0.05f, 0.055f, 0.05f, 0.95f};
	static const float	head_top[4] = {0.17f, 0.18f, 0.16f, 0.95f};
	static const float	head_bottom[4] = {0.11f, 0.115f, 0.10f, 0.95f};
	static const float	amber_top[4] = {0.47f, 0.33f, 0.12f, 0.90f};
	static const float	amber_bottom[4] = {0.27f, 0.19f, 0.07f, 0.90f};
	qboolean			steel = scr_invstyle->intvalue != 0;
	int					x0, y0, w, h, target;
	float				step;

	x0 = viddef.width / 2 - 160;
	y0 = viddef.height / 2 - 120;
	left += x0;
	right += x0;
	top += y0;
	bottom += y0;
	title += y0;
	w = right - left;
	h = bottom - top;
	if (w <= 4 || h <= 4)
		return;

	SCR_FillRGBA (left + 4, top + 4, w, h, shadow, NULL, -1);
	if (steel)
	{
		SCR_FillRGBA (left - 6, top - 6, w + 12, h + 12, border, NULL, -1);
		SCR_FillRGBA (left - 5, top - 5, w + 10, h + 10, steel_top, steel_bottom, 0x04);
		SCR_DrawBevel (left - 5, top - 5, w + 10, h + 10, true);
	}
	SCR_FillRGBA (left - 1, top - 1, w + 2, h + 2, border, NULL, -1);
	SCR_FillRGBA (left, top, w, h, steel ? plate_top : back_top, steel ? plate_bottom : back_bottom, 0);

	if (title > top + 2)
	{
		SCR_FillRGBA (left, top, w, title - top, steel ? head_top : title_top, steel ? head_bottom : title_bottom, -1);
		SCR_DrawBevel (left + 1, title - 1, w - 2, 2, false);
	}

	// the bar slides to the selected line, unless the menu just opened
	if (selected > -1000)
	{
		target = selected + y0;
		if ((int)(cls.realtime - menupanel.drawn) > 250)
			menupanel.bar_y = (float)target;
		else
		{
			step = cls.frametime * 18.0f;
			if (step > 1)
				step = 1;
			menupanel.bar_y += (target - menupanel.bar_y) * step;
		}

		SCR_FillRGBA (left + 3, (int)menupanel.bar_y - 1, w - 6, 10, steel ? amber_top : bar_top, steel ? amber_bottom : bar_bottom, 0xf1);
		SCR_DrawBevel (left + 3, (int)menupanel.bar_y - 1, w - 6, 10, true);
		SCR_FillRGBA (left + 3, (int)menupanel.bar_y - 1, 2, 10, accent, NULL, -1);
	}

	SCR_DrawBevel (left, top, w, h, !steel);

	menupanel.left = left;
	menupanel.top = top;
	menupanel.right = right;
	menupanel.bottom = bottom;
	menupanel.drawn = cls.realtime;

	SCR_AddDirtyPoint (left - 6, top - 6);
	SCR_AddDirtyPoint (right + 6, bottom + 6);
}

static void SCR_DrawMenuModel (const char *path, int renderfx)
{
	static const float	shadow[4] = {0.0f, 0.0f, 0.0f, 0.45f};
	static const float	border[4] = {0.0f, 0.0f, 0.0f, 0.90f};
	static const float	back_top[4] = {0.16f, 0.19f, 0.27f, 0.90f};
	static const float	back_bottom[4] = {0.01f, 0.01f, 0.02f, 0.92f};
	static const float	steel_frame[4] = {0.38f, 0.39f, 0.36f, 1.0f};
	static const float	steel_back[4] = {0.05f, 0.055f, 0.05f, 0.95f};
	int					x, y, size;

	// only with the panel drawn this frame
	if (menupanel.drawn != cls.realtime || !path[0])
		return;

	size = MENUMODEL_SIZE;
	x = menupanel.right + 14;
	if (x + size + 4 > viddef.width)
		x = menupanel.left - 8 - size;
	y = menupanel.top;

	SCR_FillRGBA (x + 4, y + 4, size, size, shadow, NULL, -1);
	if (scr_invstyle->intvalue)
	{
		SCR_FillRGBA (x - 6, y - 6, size + 12, size + 12, border, NULL, -1);
		SCR_FillRGBA (x - 5, y - 5, size + 10, size + 10, steel_frame, NULL, 0x04);
		SCR_DrawBevel (x - 5, y - 5, size + 10, size + 10, true);
		SCR_FillRGBA (x - 1, y - 1, size + 2, size + 2, border, NULL, -1);
		SCR_FillRGBA (x, y, size, size, steel_back, NULL, 0x2e);
	}
	else
	{
		SCR_FillRGBA (x - 1, y - 1, size + 2, size + 2, border, NULL, -1);
		SCR_FillRGBA (x, y, size, size, back_top, back_bottom, 0x2e);
	}
	SCR_DrawBevel (x, y, size, size, false);

	if (!strcmp (path, "$player"))
		SCR_DrawCapturedModel (&cl_playermodel, x + 2, y + 2, size - 4, 2);
	else
		SCR_DrawItemModel (path, x + 2, y + 2, size - 4, size - 4, anglemod (cls.realtime * ITEMMODEL_TURN), renderfx);

	SCR_AddDirtyPoint (x - 1, y - 1);
	SCR_AddDirtyPoint (x + size + 4, y + size + 4);
}

/*
================
Vortex inventory

The game sends "vinv" instead of the lines of the inventory menu (vrx_client
6, InventoryPanel in item_menu.c), drawn Diablo style: a stone panel in a
metal frame with the title in Cinzel, the equip slots around the player's
body, which stands in an aura of its class's tint over the plate with its
class and level, what the equipped runes give beside them, the stash as a
grid with the model of each item (the selected one turns) and the credits
and corruption orbs under it. An empty
equip slot shows the ghost of what it holds; an item glows in the color of
its rarity from the bottom of its slot, red under the items the player can't
equip yet, and the selected one gets a tooltip with its name in that color.
While an item is dragged its equip slot pulses green. The art (pics/vrx/
invstone.png, invglow.png and titlefont.png, scripts/tools/
gen_inventory_art.py; the icons of talenticons.png) is optional. The panel
is half the screen high, in whole scales and a zoom for the rest (scr_zoom);
scr_invscale sets the size instead (1.5 is half as big again as the
unscaled panel). When the tooltips don't fit right of the centered panel it
moves left to leave them room (INV_TIP_ROOM), as Diablo's panels hug a side.

scr_invstyle 1 (the default) dresses every panel in Quake 2's own steel
instead: the walls' textures of pak0 (INV_STEEL_PIC round INV_PLATE_PIC, a
texel a unit of the panel), dark panes set into it, plain steel buttons and
tabs with a thin amber edge for the selection, bars of amber cells and all of
the text in conchars, the title stamped twice as big (SCR_InvSteel). 0 is the
stone, gold and Cinzel above.

"vinv selected count title credits orbs level class r g b bonuses slot...
tooltip": selected is a slot, count for the close button, -1 for none; r g b
is the class's tint (0-255); bonuses is "color value:name|..."; the first
INV_EQUIP slots are the equip slots, the rest the stash: up to INV_STASH_ROW in
a row under the body with the credits under it, more (the 14 of a game with
MAX_VRXITEMS 18) in two rows of smaller cells with the credits, orbs and fill
beside them. A slot is "-" or "color[flags]:renderfx:corner:model" (flags
c corrupted, x unusable, a digit the equip slot it goes in; model without
"models/" and "/tris.md2" when it has no '.'), the tooltip lines are
separated by '\n' and begin with their color, '-' being a rule
(SCR_InvDrawTooltip).

The abilities, weapons and talents menus, the Strogg Forge and the character
are the other tabs of the panel ("vskills", "vweap", "vtree", "vforge",
"vchar", each one described at its function), the game's other menus can be
lists in it ("vlist"), and every tab's layout ends with "vtabs"
(SCR_DrawPanelTabs).
================
*/
#include "cl_titlefont.h"
#include "cl_talenticons.h"

#define INV_WIDTH			320		// panel size in inventory units, scaled to pixels
#define INV_HEIGHT			240
#define INV_EQUIP			4		// equip slots before the stash
#define INV_MAX_SLOTS		18		// the stash in a row of up to INV_STASH_ROW, else in two rows of 7
#define INV_MAX_TIPLINES	20
#define INV_TIP_CASE		58		// the item card's projector, over the name
#define INV_TIP_WIDTH		136		// the item card at least
#define INV_CELL			38		// stash grid cell
#define INV_STASH_Y			168
#define INV_FOOTER_Y		214
#define INV_STASH_ROW		8		// stash cells across in one row under the body (8 fit)
#define INV_CELL_SMALL		30		// the cells of a stash in two rows (a game of MAX_VRXITEMS 18)
#define INV_GRID_X			14		// where its cells begin, the tray in line with the hand slot
#define INV_GRID_Y			166
#define INV_PLATE_H			24		// the class plate at the bottom of the body
#define INV_MODEL_YAW		300		// still models, three quarters from the side
#define INV_STONE_PIC		"/pics/vrx/invstone.png"
#define INV_GLOW_PIC		"/pics/vrx/invglow.png"
#define INV_STEEL_PIC		"/textures/e1u1/c_met7_1.wal"	// pak0's, for scr_invstyle 1
#define INV_PLATE_PIC		"/textures/e1u1/metal1_1.wal"
#define INV_TAB_WIDTH		28		// the tabs stick out of the panel this much
#define INV_TIP_ROOM		264		// right of the panel for the tooltips (30 characters across)
#define INV_TAB_NAMED		85		// or this, with their names on them, where the screen is wide enough
#define INV_PANE_W			256		// the pane right of the panel and its tabs, where the tooltips go
#define INV_PANE_FRAME		3		// its steel
#define INV_MAX_HITS		112		// a menu has up to 96 lines (MAX_LINES in the game)
#define INV_DRAG_SLOTS		60		// what can be dragged: the shared stash's 40 cells and the player's
#define INV_TIPICON_ABILITY	1		// + a cell of abilityicons.png
#define INV_TIPICON_TALENT	1000	// + a cell of talenticons.png

// the panels, keying their selection (SCR_InvTrack) and the elements of the mouse
#define INV_KIND_ITEMS		0
#define INV_KIND_TALENTS	1
#define INV_KIND_ABILITIES	2
#define INV_KIND_WEAPONS	3
#define INV_KIND_MENU		4		// the other menus, lines on SCR_DrawMenuPanel
#define INV_KIND_FORGE		5
#define INV_KIND_LIST		6		// a menu of the game in the panel (SCR_DrawListPanel)
#define INV_KIND_CHARACTER	7
#define INV_KIND_BINDS		8
#define INV_KIND_HERO		9		// vrx_client 25
#define INV_KIND_STASH		10
#define INV_KIND_CLASS		11

typedef struct
{
	char		color;		// rarity color code, 0 = empty slot
	qboolean	corrupted, unusable;
	int			equip;		// the equip slot it goes in, -1 none
	int			renderfx, corner;
	char		model[MAX_QPATH];
} invslot_t;

typedef struct
{
	int			x, y, w, h;
	const char	*label;		// shown in the empty slot without its icon
	int			icon;		// its ghost, a cell of talenticons.png
} invrect_t;

// the equip slots in the order of the game's items: the weapon rune on the
// left like a weapon, the ability rune by the head like an amulet, the combo
// rune under the body like a belt and the class rune on the right like a cape
static const invrect_t inv_equip[INV_EQUIP] =
{
	{12, 32, 40, 100, "Hand", TALENTICON_HAND},
	{138, 32, 40, 32, "Neck", TALENTICON_NECK},
	{58, 136, 74, 24, "Belt", TALENTICON_BELT},
	{138, 70, 40, 62, "Back", TALENTICON_BACK}
};
static const invrect_t inv_body = {58, 32, 74, 100, NULL, -1};
static const invrect_t inv_bonuses = {186, 32, 122, 128, NULL, -1};	// what the runes give
static const invrect_t inv_close = {300, 7, 14, 14, NULL, -1};

// an element the mouse can point at, numbered as the game does (Panel_Mouse in menu_panel.c)
typedef struct
{
	int			x, y, w, h;		// pixels of the panel, the screen's over inv.zoom
	int			space;			// 0 the panel's elements, numbered as its "selected", 1 the tabs,
								// 2 the lines of a menu, from 1
	int			index;
} invhit_t;

static struct
{
	int		selected;		// SCR_InvTrack key of the selection
	uint32	selected_time;	// cls.realtime then: the model turns from its still yaw
	uint32	drawn;			// cls.realtime of the last frame drawn
	int		stone;			// width of the stone pic, -1 missing, 0 unknown
	int		steel, plate;	// of the steel look's textures, the same
	int		font;			// title font: 1 there, -1 missing, 0 unknown
	int		icons;			// talent icons, the same
	int		glow;			// the glow pic, the same
	int		chars;			// the smooth letters, the same (SCR_InvFont)
	int		tab_w;			// how much the tabs stick out of the panel: INV_TAB_NAMED with their names
	int		left, top, scale;	// the panel SCR_InvFrame drew last, for the content and the tabs
	float	zoom;			// its scr_zoom, 1 for the menus
	int		view_w, view_h;	// the screen in the panel's pixels
	uint32	framed;			// cls.realtime then
	int		kind;			// INV_KIND_* of that panel
	uint32	tabs_right;		// cls.realtime of the last frame its tabs had a right side

	// the mouse (SCR_InvMouseMove): the panel's elements as drawn last, the cursor in screen
	// pixels and the element it went onto
	invhit_t	hits[INV_MAX_HITS];
	int			num_hits;
	float		cursor_x, cursor_y;
	qboolean	cursor_placed;
	qboolean	moved;			// since the last frame
	int			hover;			// kind, space and index of the element, -1 none
	int			hover_space, hover_index, hover_menu;
	int			menu_id;		// "vmenuid" of the layout, 0 none
	qboolean	buttons;		// the game takes the right button and shift too ("vmenuid2")
	qboolean	hover_pending;	// its vhover is still to go
	uint32		hover_sent;		// cls.realtime of the last vhover
	uint32		mouse_framed;	// cls.realtime of the last frame the cursor was drawn

	// the items of the inventory drawn last, which the mouse drags (SCR_InvMouseClick): the
	// slot pressed, where, and the item while it is dragged
	invslot_t	slots[INV_DRAG_SLOTS];
	int			num_slots;		// 0 for the other panels
	int			drag_own;		// the shared stash's grid: from this one on they are the player's; 0 the inventory
	int			page_prev, page_next;	// the elements the wheel clicks to turn a page, -1 none
	qboolean	pressing, dragging;
	int			press_index, press_menu;
	float		press_x, press_y;
	invslot_t	drag_slot;

	// the panel's tooltip, kept until the layout is done (SCR_InvTooltip): its text and anchor,
	// and for an item (SCR_InvTooltipItem) its slot, shown on the card beside the panel
	char		tip[MAX_TOKEN_CHARS];
	int			tip_x, tip_y, tip_w, tip_h, tip_scale;
	qboolean	tip_beside;
	uint32		tip_framed;		// cls.realtime of the layout that has it
	qboolean	tip_item;
	invslot_t	tip_slot;
	int			tip_icon;		// beside the name in the pane, INV_TIPICON_* + a cell of its atlas; 0 none
	float		tip_tint[4];

	// the item popup drawn last (SCR_InvPopup): a click outside it is one on its x; the
	// tooltip's card keeps off its box
	int			popup_close;
	int			popup_x, popup_y, popup_w, popup_h;
	uint32		popup_framed;	// cls.realtime of the frame it was drawn in
} inv;

static qboolean SCR_TreeIcon (int cell, int x, int y, int size, const float *rgba);
static void SCR_TreeColor (float *out, const float *rgb, float k, float a);

static const float *SCR_InvColor (char code)
{
	static const float	white[4] = {0.86f, 0.86f, 0.86f, 1.0f};
	static const float	blue[4] = {0.58f, 0.64f, 1.0f, 1.0f};
	static const float	yellow[4] = {1.0f, 1.0f, 0.40f, 1.0f};
	static const float	gold[4] = {0.80f, 0.70f, 0.47f, 1.0f};
	static const float	green[4] = {0.12f, 1.0f, 0.12f, 1.0f};
	static const float	red[4] = {1.0f, 0.32f, 0.32f, 1.0f};
	static const float	gray[4] = {0.70f, 0.70f, 0.66f, 1.0f};
	static const float	next[4] = {0.49f, 0.86f, 0.45f, 1.0f};

	switch (code)
	{
	case 'n':	return next;
	case 'b':	return blue;
	case 'y':	return yellow;
	case 'u':	return gold;
	case 's':	return green;
	case 'r':	return red;
	case 'g':	return gray;
	}
	return white;
}

// the panel's size over its units: half the screen high, or scr_invscale, as a whole scale
// (returned) and the zoom for the rest, at least 1
static int SCR_InvScale (float *zoom)
{
	float	size = scr_invscale->value, fit;
	int		scale;

	if (size <= 0)
		size = viddef.height / 480.0f;
	// room for the tabs on the left and as much on the right
	fit = (float)viddef.width / (INV_WIDTH + 2 * INV_TAB_WIDTH);
	if (size > fit)
		size = fit;
	fit = (float)viddef.height / INV_HEIGHT;
	if (size > fit)
		size = fit;
	// conchars text only grows with DrawPicRegion
	if (size < 1 || !vre.DrawPicRegion)
		size = 1;

	scale = (int)size;
	*zoom = size / scale;
	return scale;
}

// the letters of the panels: conchars drawn again with smooth edges, which the renderer makes
// (GL_MakeSmoothChars in ref_gl), or conchars itself with an older ref_gl.dll
static char *SCR_InvFont (void)
{
	int	w, h;

	if (!inv.chars)
	{
		re.DrawGetPicSize (&w, &h, "vrxchars");
		inv.chars = (w > 0) ? 1 : -1;
	}
	return (inv.chars > 0) ? "vrxchars" : "conchars";
}

// conchars text of size x size glyphs with a shadow, tinted by rgba (the white
// half of the font); plain text without DrawPicRegion
static void SCR_InvTextSize (int x, int y, int size, const char *text, const float *rgba)
{
	static const float	shadow[4] = {0.0f, 0.0f, 0.0f, 0.85f};
	static const float	next[4] = {0.49f, 0.86f, 0.45f, 1.0f};
	char				*font = SCR_InvFont ();
	float				s1, t1;
	int					c, drop = (size >= 16) ? size / 8 : 1;

	if (!vre.DrawPicRegion)
	{
		DrawString (x, y, text);
		return;
	}

	for (; *text; text++, x += size)
	{
		c = *text & 127;
		if (c == ' ')
			continue;
		s1 = (c & 15) * 0.0625f;
		t1 = (c >> 4) * 0.0625f;
		// dark letters on a lit plate would only get smeared by theirs
		if (rgba[0] + rgba[1] + rgba[2] > 0.6f)
			SCR_PicRegion ((float)(x + drop), (float)(y + drop), (float)size, (float)size,
				s1, t1, s1 + 0.0625f, t1 + 0.0625f, shadow, font);
		// the high bit marks what the next level gives (Panel_InfoAtLevel in the game)
		SCR_PicRegion ((float)x, (float)y, (float)size, (float)size,
			s1, t1, s1 + 0.0625f, t1 + 0.0625f, (*text & 128) ? next : rgba, font);
	}
}

// conchars text 8 * scale pixels high
static void SCR_InvText (int x, int y, int scale, const char *text, const float *rgba)
{
	SCR_InvTextSize (x, y, 8 * scale, text, rgba);
}

// conchars text of size x size glyphs lit from the top down, as letters stamped in steel: four
// bands of two rows of each glyph, darker down
static void SCR_InvStampText (int x, int y, int size, const char *text, const float *rgba)
{
	static const float	shadow[4] = {0.0f, 0.0f, 0.0f, 0.85f};
	char				*font = SCR_InvFont ();
	float				band[4], s1, t1, k;
	int					c, b, drop = (size >= 16) ? size / 16 : 1;

	if (!vre.DrawPicRegion)
	{
		DrawString (x, y, text);
		return;
	}

	band[3] = rgba[3];
	for (; *text; text++, x += size)
	{
		c = *text & 127;
		if (c == ' ')
			continue;
		s1 = (c & 15) * 0.0625f;
		t1 = (c >> 4) * 0.0625f;
		SCR_PicRegion ((float)(x + drop), (float)(y + drop), (float)size, (float)size,
			s1, t1, s1 + 0.0625f, t1 + 0.0625f, shadow, font);
		for (b = 0; b < 4; b++)
		{
			k = 1.0f - 0.12f * b;
			band[0] = rgba[0] * k;
			band[1] = rgba[1] * k;
			band[2] = rgba[2] * k;
			SCR_PicRegion ((float)x, y + b * size * 0.25f, (float)size, size * 0.25f,
				s1, t1 + b * 0.015625f, s1 + 0.0625f, t1 + (b + 1) * 0.015625f, band, font);
		}
	}
}

// the steel of Quake 2's walls (scr_invstyle 1) rather than the stone of the Diablo look
static qboolean SCR_InvSteel (void)
{
	return scr_invstyle->intvalue != 0;
}

// its text: pale steel labels, values and the selection in a soft amber
static const float	inv_steel_label[4] = {0.69f, 0.72f, 0.66f, 1.0f};
static const float	inv_steel_text[4] = {0.83f, 0.84f, 0.79f, 1.0f};
static const float	inv_steel_dim[4] = {0.47f, 0.49f, 0.43f, 1.0f};
static const float	inv_steel_value[4] = {0.89f, 0.72f, 0.41f, 1.0f};

static const titleglyph_t *SCR_TitleGlyph (char c)
{
	int	i;

	for (i = 0; i < (int)(sizeof(titlefont_glyphs) / sizeof(titlefont_glyphs[0])); i++)
		if (titlefont_glyphs[i].c == c)
			return &titlefont_glyphs[i];
	return NULL;
}

// the title font, but for the steel look, all conchars
static qboolean SCR_TitleFont (void)
{
	int	w, h;

	if (SCR_InvSteel ())
		return false;
	if (!inv.font)
	{
		re.DrawGetPicSize (&w, &h, TITLEFONT_PIC);
		inv.font = (w > 0 && vre.DrawPicRegion) ? 1 : -1;
	}
	return inv.font > 0;
}

// the width of text in the title font, its capitals cap pixels high; of the
// conchars text SCR_DrawTitleText draws instead without the font
static int SCR_TitleTextWidth (int cap, const char *text)
{
	const titleglyph_t	*g;
	float				pen = 0;

	if (!SCR_TitleFont ())
		return (int)strlen (text) * 8 * ((cap >= 16) ? cap / 8 : 1);
	for (; *text; text++)
		pen += ((g = SCR_TitleGlyph (*text)) != NULL) ? g->advance : TITLEFONT_SPACE;
	return (int)(pen * cap / TITLEFONT_CAP + 0.5f);
}

// text in the title font centered on cx, its capitals cap pixels high from
// top, tinted by rgba; conchars text without the font
static void SCR_DrawTitleText (int cx, int top, int cap, const char *text, const float *rgba)
{
	const titleglyph_t	*g;
	const char			*p;
	float				scale, pen, y;
	int					w;

	if (!SCR_TitleFont ())
	{
		w = (cap >= 16) ? cap / 8 : 1;
		SCR_InvText (cx - (int)strlen (text) * 4 * w, top, w, text, rgba);
		return;
	}

	scale = (float)cap / TITLEFONT_CAP;
	pen = cx - SCR_TitleTextWidth (cap, text) * 0.5f;
	y = top - TITLEFONT_CAPTOP * scale;

	for (p = text; *p; p++)
	{
		if ((g = SCR_TitleGlyph (*p)) == NULL)
		{
			pen += TITLEFONT_SPACE * scale;
			continue;
		}

		SCR_PicRegion (pen + g->xoff * scale, y, g->w * scale, TITLEFONT_CELL * scale,
			(float)g->x / TITLEFONT_WIDTH, (float)g->y / TITLEFONT_HEIGHT,
			(float)(g->x + g->w) / TITLEFONT_WIDTH, (float)(g->y + TITLEFONT_CELL) / TITLEFONT_HEIGHT,
			rgba, TITLEFONT_PIC);
		pen += g->advance * scale;
	}
}

// a square pic tiled over x,y,w,h from its corner, texel pixels a texel of it, tinted by rgba;
// *size keeps its size (0 unknown, -1 missing). False without it.
static qboolean SCR_InvTile (char *pic, int *size, int x, int y, int w, int h, int texel, const float *rgba)
{
	int		tx, ty, tw, th, step;

	// the walls' textures only came out now and then (they aren't of the map being played, so the
	// first look at them can find nothing): the steel is always the flat one, not either of two
	if (strstr (pic, ".wal"))
		return false;

	if (!*size)
	{
		// a missing wall texture comes as r_notexture's small checker
		re.DrawGetPicSize (&tw, &th, pic);
		*size = (tw >= 32 && th == tw && vre.DrawPicRegion) ? tw : -1;
	}
	if (*size < 0)
		return false;

	step = *size * texel;
	for (ty = 0; ty < h; ty += step)
	{
		th = (h - ty < step) ? h - ty : step;
		for (tx = 0; tx < w; tx += step)
		{
			tw = (w - tx < step) ? w - tx : step;
			SCR_PicRegion ((float)(x + tx), (float)(y + ty), (float)tw, (float)th,
				0, 0, (float)tw / step, (float)th / step, rgba, pic);
		}
	}
	return true;
}

// the stone pic tiled one texel a pixel, the steel a texel a unit of the panel in the steel
// look; false without it
static qboolean SCR_InvStone (int x, int y, int w, int h, const float *rgba)
{
	if (SCR_InvSteel ())
		return SCR_InvTile (INV_STEEL_PIC, &inv.steel, x, y, w, h, (inv.scale > 0) ? inv.scale : 1, rgba);
	return SCR_InvTile (INV_STONE_PIC, &inv.stone, x, y, w, h, 1, rgba);
}

// the glow pic stretched over x,y,w,h, tinted by rgba: a soft ellipse; false without it
static qboolean SCR_InvGlowPic (int x, int y, int w, int h, const float *rgba)
{
	int	pw, ph;

	if (!inv.glow)
	{
		re.DrawGetPicSize (&pw, &ph, INV_GLOW_PIC);
		inv.glow = (pw > 0 && vre.DrawPicRegion) ? 1 : -1;
	}
	if (inv.glow < 0 || w <= 0 || h <= 0)
		return false;
	SCR_PicRegion ((float)x, (float)y, (float)w, (float)h, 0, 0, 1, 1, rgba, INV_GLOW_PIC);
	return true;
}

// a t pixels wide border around x,y,w,h
static void SCR_InvBorder (int x, int y, int w, int h, int t, const float *rgba)
{
	SCR_FillRGBA (x - t, y - t, w + 2 * t, t, rgba, NULL, -1);
	SCR_FillRGBA (x - t, y + h, w + 2 * t, t, rgba, NULL, -1);
	SCR_FillRGBA (x - t, y, t, h, rgba, NULL, -1);
	SCR_FillRGBA (x + w, y, t, h, rgba, NULL, -1);
}

// a sunken box with a bronze edge: dark for the equip slots, navy for the
// stash grid as in Diablo. In the steel look a dark pane set into the steel,
// its cut lit from below and a shadow under its top edge, cooler for navy.
static void SCR_InvBox (int x, int y, int w, int h, int scale, qboolean navy)
{
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 0.95f};
	static const float	edge[4] = {0.40f, 0.33f, 0.21f, 1.0f};
	static const float	dark_top[4] = {0.01f, 0.01f, 0.01f, 0.90f};
	static const float	dark_bottom[4] = {0.06f, 0.06f, 0.07f, 0.90f};
	static const float	navy_top[4] = {0.02f, 0.02f, 0.06f, 0.92f};
	static const float	navy_bottom[4] = {0.04f, 0.04f, 0.12f, 0.92f};
	static const float	pane_top[4] = {0.03f, 0.035f, 0.03f, 0.92f};
	static const float	pane_bottom[4] = {0.05f, 0.055f, 0.05f, 0.92f};
	static const float	cool_top[4] = {0.03f, 0.035f, 0.05f, 0.92f};
	static const float	cool_bottom[4] = {0.05f, 0.055f, 0.08f, 0.92f};
	static const float	inner_top[4] = {0.0f, 0.0f, 0.0f, 0.45f};
	static const float	inner_bottom[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	static const float	inner_side[4] = {0.0f, 0.0f, 0.0f, 0.30f};

	if (SCR_InvSteel ())
	{
		SCR_DrawBevel (x - 2, y - 2, w + 4, h + 4, false);
		SCR_InvBorder (x, y, w, h, 1, outline);
		SCR_FillRGBA (x, y, w, h, navy ? cool_top : pane_top, navy ? cool_bottom : pane_bottom, 0);
		SCR_FillRGBA (x, y, w, 3 * scale, inner_top, inner_bottom, -1);
		SCR_FillRGBA (x, y + 3 * scale, scale, h - 3 * scale, inner_side, NULL, -1);
		return;
	}

	SCR_InvBorder (x - scale, y - scale, w + 2 * scale, h + 2 * scale, 1, outline);
	SCR_InvBorder (x, y, w, h, scale, edge);
	SCR_DrawBevel (x - scale, y - scale, w + 2 * scale, h + 2 * scale, true);
	SCR_FillRGBA (x, y, w, h, navy ? navy_top : dark_top, navy ? navy_bottom : dark_bottom, 0);
	SCR_DrawBevel (x, y, w, h, false);
}

// the selection: a gold glow from the top of x,y,w,h, then a pulsing frame (red in respec
// mode) once the contents are drawn
static void SCR_InvGlow (int x, int y, int w, int h)
{
	static const float	glow_top[4] = {1.0f, 0.82f, 0.40f, 0.32f};
	static const float	glow_bottom[4] = {1.0f, 0.82f, 0.40f, 0.0f};

	SCR_FillRGBA (x, y, w, h / 2, glow_top, glow_bottom, -1);
}

// (thinner and amber in the steel look)
static void SCR_InvSelectFrame (int x, int y, int w, int h, int scale, qboolean red)
{
	float	frame[4];

	frame[0] = 1.0f;
	frame[1] = red ? 0.25f : 0.80f;
	frame[2] = red ? 0.20f : 0.35f;
	frame[3] = 0.75f + 0.25f * (float)sin (cls.realtime * 0.008f);
	if (SCR_InvSteel ())
	{
		if (!red)
		{
			frame[0] = inv_steel_value[0];
			frame[1] = inv_steel_value[1];
			frame[2] = inv_steel_value[2];
		}
		scale = (scale + 1) / 2;
	}
	SCR_InvBorder (x, y, w, h, scale, frame);
}

// the selection of each panel gets a key; a new one starts turning its model from still
static void SCR_InvTrack (int key)
{
	if (key != inv.selected || (int)(cls.realtime - inv.drawn) > 250)
	{
		inv.selected = key;
		inv.selected_time = cls.realtime;
	}
	inv.drawn = cls.realtime;
}

// x,y,w,h is element index of space for the mouse (see invhit_t)
static void SCR_InvHit (int x, int y, int w, int h, int space, int index)
{
	invhit_t	*hit;

	if (inv.num_hits >= INV_MAX_HITS)
		return;
	hit = &inv.hits[inv.num_hits++];
	hit->x = x;
	hit->y = y;
	hit->w = w;
	hit->h = h;
	hit->space = space;
	hit->index = index;
}

static float SCR_InvModelYaw (qboolean selected)
{
	if (!selected)
		return INV_MODEL_YAW;
	return anglemod (INV_MODEL_YAW + (cls.realtime - inv.selected_time) * ITEMMODEL_TURN);
}

// an item in its slot: the color of its rarity rising from the bottom as in Diablo III (red
// while it can't be equipped) with an edge of that color, its model, the orb's mark when it
// is corrupted and its number in the corner. An empty equip slot shows the ghost of what it
// holds (icon), or its label without the icons.
static void SCR_InvSlot (const invslot_t *slot, const char *label, int icon, int x, int y, int w, int h, int scale,
	qboolean selected)
{
	static const float	unusable_top[4] = {0.24f, 0.02f, 0.02f, 0.60f};
	static const float	unusable_bottom[4] = {0.66f, 0.06f, 0.05f, 0.75f};
	static const float	ghost[4] = {0.46f, 0.42f, 0.36f, 0.38f};
	static const float	label_color[4] = {0.45f, 0.42f, 0.36f, 0.70f};
	static const float	corrupt[4] = {0.90f, 0.30f, 0.85f, 1.0f};
	static const float	corrupt_fallback[4] = {0.85f, 0.10f, 0.10f, 1.0f};
	static const float	badge[4] = {0.0f, 0.0f, 0.0f, 0.72f};
	const float			*rarity = SCR_InvColor (slot->color);
	float				top[4], bottom[4], glow[4], edge[4];
	char				num[16];
	int					len, size;

	if (slot->color)
	{
		if (slot->unusable)
		{
			memcpy (top, unusable_top, sizeof(top));
			memcpy (bottom, unusable_bottom, sizeof(bottom));
		}
		else
		{
			SCR_TreeColor (top, rarity, 0.06f, 0.55f);
			SCR_TreeColor (bottom, rarity, 0.32f, 0.72f);
		}
		SCR_FillRGBA (x, y, w, h, top, bottom, -1);
		SCR_TreeColor (glow, slot->unusable ? unusable_bottom : rarity, 1.0f, 0.32f);
		SCR_InvGlowPic (x + w / 8, y + h / 3, w - w / 4, h - h / 3, glow);
	}
	if (selected)
		SCR_InvGlow (x, y, w, h);

	if (slot->color)
	{
		SCR_TreeColor (edge, rarity, 1.0f, 0.50f);
		SCR_InvBorder (x + scale, y + scale, w - 2 * scale, h - 2 * scale, scale, edge);

		if (!SCR_DrawItemModel (slot->model, x + 2 * scale, y + 2 * scale, w - 4 * scale, h - 4 * scale,
			SCR_InvModelYaw (selected), slot->renderfx))
			SCR_InvText (x + (w - 8 * scale) / 2, y + (h - 8 * scale) / 2, scale, "?", rarity);

		if (slot->corrupted && !SCR_TreeIcon (TALENTICON_ORBS, x + scale, y + scale, 11 * scale, corrupt))
			SCR_FillRGBA (x + 2 * scale, y + 2 * scale, 3 * scale, 3 * scale, corrupt_fallback, NULL, -1);
		if (slot->corner > 0)
		{
			Com_sprintf (num, sizeof(num), "%d", slot->corner);
			len = (int)strlen (num);
			SCR_FillRGBA (x + w - (len * 8 + 3) * scale, y + h - 11 * scale, (len * 8 + 2) * scale, 10 * scale,
				badge, NULL, -1);
			SCR_InvText (x + w - (len * 8 + 2) * scale, y + h - 10 * scale, scale, num, SCR_InvColor ('w'));
		}
	}
	else if (label)
	{
		size = ((w < h) ? w : h) * 4 / 5;
		if (!SCR_TreeIcon (icon, x + (w - size) / 2, y + (h - size) / 2, size, ghost))
		{
			len = (int)strlen (label);
			SCR_InvText (x + (w - len * 8 * scale) / 2, y + (h - 8 * scale) / 2, scale, label, label_color);
		}
	}

	if (selected)
		SCR_InvSelectFrame (x, y, w, h, scale, false);
}

// the tooltip of the anchor ax,ay,aw,ah: above it, as in Diablo, or below when it doesn't
// fit; beside it (right, else left) for the rows of a list. It goes once the whole layout
// is drawn (SCR_InvDrawTooltip), over the tabs that come after the panel.
static void SCR_InvTooltip (const char *tip, int ax, int ay, int aw, int ah, int scale, qboolean beside)
{
	Q_strncpy (inv.tip, tip, sizeof(inv.tip)-1);
	inv.tip_x = ax;
	inv.tip_y = ay;
	inv.tip_w = aw;
	inv.tip_h = ah;
	inv.tip_scale = scale;
	inv.tip_beside = beside;
	inv.tip_framed = cls.realtime;
	inv.tip_item = false;
	inv.tip_icon = 0;
}

// the icon beside the name of the tooltip just set: a cell of an atlas (INV_TIPICON_*), tinted
static void SCR_InvTooltipIcon (int icon, const float *tint)
{
	inv.tip_icon = icon;
	memcpy (inv.tip_tint, tint, sizeof(inv.tip_tint));
}

// the tooltip just set is of the item in slot: a card, Diablo II style, with its model turning
// over a holo projector, right of the panel (else where SCR_InvTooltip puts it)
static void SCR_InvTooltipItem (const invslot_t *slot)
{
	inv.tip_item = true;
	inv.tip_slot = *slot;
}

// the holo projector of the item card and the forge: a dark well with a glow of the rarity
// color rising from an emitter, the model at yaw in it, scanlines and the corners bracketed
static void SCR_InvTipShowcase (const invslot_t *slot, int x, int y, int w, int h, int scale,
	float yaw)
{
	static const float	well_top[4] = {0.01f, 0.01f, 0.02f, 0.95f};
	static const float	well_bottom[4] = {0.04f, 0.05f, 0.07f, 0.95f};
	static const float	scanline[4] = {0.0f, 0.0f, 0.0f, 0.16f};
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 0.95f};
	const float			*rarity = SCR_InvColor (slot->color);
	float				glow[4], glow_top[4], emitter[4], core[4], bracket[4];
	int					i, b = 7 * scale, ex, ey, ew, eh;

	SCR_InvBorder (x, y, w, h, 1, outline);
	SCR_FillRGBA (x, y, w, h, well_top, well_bottom, 0);

	ew = w / 2;
	eh = 8 * scale;
	ex = x + (w - ew) / 2;
	ey = y + h - eh - scale;
	SCR_TreeColor (glow, rarity, 0.85f, 0.30f);
	SCR_TreeColor (emitter, rarity, 1.0f, 0.55f);
	SCR_TreeColor (core, rarity, 1.0f, 0.85f);
	if (SCR_InvGlowPic (x + w / 5, y + h / 6, w - 2 * (w / 5), h - h / 6, glow))
	{
		SCR_InvGlowPic (ex, ey, ew, eh, emitter);
		SCR_InvGlowPic (ex + ew / 4, ey + eh / 4, ew / 2, eh / 2, core);
	}
	else
	{
		SCR_TreeColor (glow_top, rarity, 0.85f, 0.0f);
		SCR_FillRGBA (x + w / 5, y + h / 4, w - 2 * (w / 5), h - h / 4, glow_top, glow, -1);
		SCR_FillRGBA (ex, ey + eh / 2, ew, scale, core, NULL, -1);
	}

	if (!SCR_DrawItemModel (slot->model, x + 3 * scale, y + 2 * scale, w - 6 * scale, h - eh / 2 - 4 * scale,
		yaw, slot->renderfx))
		SCR_InvText (x + (w - 8 * scale) / 2, y + (h - 8 * scale) / 2, scale, "?", rarity);

	for (i = 2 * scale; i < h; i += 3 * scale)
		SCR_FillRGBA (x, y + i, w, scale, scanline, NULL, -1);

	SCR_TreeColor (bracket, rarity, 1.0f, 0.90f);
	for (i = 0; i < 4; i++)
	{
		int	bx = (i & 1) ? x + w - b : x, by = (i & 2) ? y + h - scale : y;

		SCR_FillRGBA (bx, by, b, scale, bracket, NULL, -1);
		SCR_FillRGBA ((i & 1) ? x + w - scale : x, (i & 2) ? y + h - b : y, scale, b, bracket, NULL, -1);
	}
}

// a rule of the tooltip across x..x+w at y, brightest in the middle, in the color of rgb
static void SCR_InvTipRule (int x, int y, int w, int scale, const float *rgb)
{
	static const float	dark[4] = {0.0f, 0.0f, 0.0f, 0.60f};
	float				bright[4], faint[4];
	int					rx = x + 8 * scale, rw = w - 16 * scale, q = rw / 4;

	y += 3 * scale;
	SCR_TreeColor (faint, rgb, 0.85f, 0.22f);
	SCR_TreeColor (bright, rgb, 0.85f, 0.70f);
	SCR_FillRGBA (rx, y, q, scale, faint, NULL, -1);
	SCR_FillRGBA (rx + q, y, rw - 2 * q, scale, bright, NULL, -1);
	SCR_FillRGBA (rx + rw - q, y, q, scale, faint, NULL, -1);
	SCR_FillRGBA (rx, y + scale, rw, scale, dark, NULL, -1);
}

static qboolean SCR_AbilityIcon (int cell, int x, int y, int size, float bright);

static void SCR_InvTipIcon (int x, int y, int size, int icon)
{
	static const float	back_top[4] = {0.05f, 0.05f, 0.07f, 1.0f};
	static const float	back_bottom[4] = {0.10f, 0.10f, 0.13f, 1.0f};
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 1.0f};

	SCR_InvBorder (x, y, size, size, 1, outline);
	SCR_FillRGBA (x, y, size, size, back_top, back_bottom, 0);
	if (icon >= INV_TIPICON_TALENT)
		SCR_TreeIcon (icon - INV_TIPICON_TALENT, x + size / 12, y + size / 12, size - size / 6, inv.tip_tint);
	else
		SCR_AbilityIcon (icon - INV_TIPICON_ABILITY, x, y, size, 1.0f);
	SCR_DrawBevel (x, y, size, size, false);
}

/*
================
SCR_InvDrawTooltip

As in Diablo and Path of Exile: the header (the first line, the name, with
the lines up to the first rule when it comes within three lines) on a band
of the name's color, in Cinzel from scale 2, then a rule; '-' lines are the
rules between the parts. The frame is of the name's color too. An item's
card (SCR_InvTooltipItem) has its model over the header and goes right of
the panel, level with its top, when there is room for it there.
================
*/

// a tooltip cut into its lines and measured (SCR_InvMeasureCard), ready to draw anywhere
typedef struct
{
	char		*lines[INV_MAX_TIPLINES];
	int			num_lines, header_lines;
	qboolean	header_rule, title;
	int			scale, w, h, header_h, case_h;
	int			line_h, rule_h, name_h, name_cap;
} invcard_t;

// cuts tip into its lines (in place), without rules at the ends or twice in a row, and
// measures them at scale; an item's card (showcase) has its projector over the name. False
// when there is nothing to show.
static qboolean SCR_InvMeasureCard (invcard_t *card, char *tip, int scale, qboolean showcase)
{
	char		**lines = card->lines, *line, *p;
	int			num_lines, header_lines, i, len, longest, h, header_h;
	qboolean	title, header_rule;
	int			line_h, rule_h, name_h, name_cap;

	num_lines = 0;
	for (p = tip; *p; )
	{
		line = p;
		p = strchr (p, '\n');
		if (p)
			*p++ = 0;
		else
			p = line + strlen (line);
		if (line[0] == '-' && (!num_lines || lines[num_lines - 1][0] == '-'))
			continue;
		if (num_lines < INV_MAX_TIPLINES)
			lines[num_lines++] = line;
	}
	while (num_lines && lines[num_lines - 1][0] == '-')
		num_lines--;
	if (!num_lines || !lines[0][0])
		return false;

	for (header_lines = 1; header_lines < num_lines && header_lines <= 3 && lines[header_lines][0] != '-'; header_lines++)
		;
	if (header_lines >= num_lines || lines[header_lines][0] != '-')
		header_lines = 1;
	// a rule under the name when the game didn't put one
	header_rule = (num_lines > 1 && lines[header_lines][0] != '-');

	title = (scale >= 2 && SCR_TitleFont ());
	line_h = 10 * scale;
	rule_h = 7 * scale;
	name_cap = 8 * scale;
	name_h = title ? 12 * scale : line_h;

	longest = title ? SCR_TitleTextWidth (name_cap, lines[0] + 1) : (int)strlen (lines[0] + 1) * 8 * scale;
	h = 10 * scale + name_h + (header_rule ? rule_h : 0);
	header_h = 5 * scale + name_h;
	for (i = 1; i < num_lines; i++)
	{
		if (lines[i][0] == '-')
		{
			h += rule_h;
			if (i == header_lines)
				header_h += rule_h / 2;
			continue;
		}
		len = lines[i][0] ? (int)strlen (lines[i] + 1) * 8 * scale : 0;
		if (longest < len)
			longest = len;
		h += line_h;
		if (i < header_lines)
			header_h += line_h;
	}
	if (header_rule)
		header_h += rule_h / 2;
	card->w = longest + 16 * scale;

	// an item's card has its projector over the name
	card->case_h = showcase ? INV_TIP_CASE * scale : 0;
	h += card->case_h;
	header_h += card->case_h;
	if (showcase && card->w < INV_TIP_WIDTH * scale)
		card->w = INV_TIP_WIDTH * scale;

	card->num_lines = num_lines;
	card->header_lines = header_lines;
	card->header_rule = header_rule;
	card->title = title;
	card->scale = scale;
	card->h = h;
	card->header_h = header_h;
	card->line_h = line_h;
	card->rule_h = rule_h;
	card->name_h = name_h;
	card->name_cap = name_cap;
	return true;
}

// the card at x,y: the box, the header's band and the frame with a stud in each corner, the
// model of slot turning at yaw in its projector, then the lines
static void SCR_InvDrawCard (const invcard_t *card, int x, int y, const invslot_t *slot, float yaw)
{
	static const float	shadow[4] = {0.0f, 0.0f, 0.0f, 0.50f};
	static const float	back_top[4] = {0.07f, 0.06f, 0.05f, 0.95f};
	static const float	back_bottom[4] = {0.01f, 0.01f, 0.01f, 0.95f};
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	char *const			*lines = card->lines;
	const float			*header = SCR_InvColor (lines[0][0]);
	float				band_top[4], band_bottom[4], edge[4], stud[4];
	int					scale = card->scale, w = card->w, h = card->h, i, len, ly;

	SCR_FillRGBA (x + 3 * scale, y + 3 * scale, w, h, shadow, NULL, -1);
	SCR_FillRGBA (x, y, w, h, back_top, back_bottom, 0);
	SCR_TreeColor (band_top, header, 1.0f, 0.26f);
	SCR_TreeColor (band_bottom, header, 1.0f, 0.03f);
	SCR_FillRGBA (x, y, w, card->header_h, band_top, band_bottom, -1);
	SCR_InvBorder (x, y, w, h, 1, outline);
	SCR_TreeColor (edge, header, 0.50f, 0.95f);
	SCR_InvBorder (x + scale, y + scale, w - 2 * scale, h - 2 * scale, scale, edge);
	SCR_TreeColor (stud, header, 0.90f, 1.0f);
	for (i = 0; i < 4; i++)
		SCR_FillRGBA ((i & 1) ? x + w - 3 * scale : x, (i & 2) ? y + h - 3 * scale : y, 3 * scale, 3 * scale,
			stud, NULL, -1);

	ly = y + 5 * scale;
	if (card->case_h)
	{
		SCR_InvTipShowcase (slot, x + 5 * scale, ly, w - 10 * scale, card->case_h - 4 * scale, scale, yaw);
		ly += card->case_h;
	}
	for (i = 0; i < card->num_lines; i++)
	{
		if (lines[i][0] == '-')
		{
			SCR_InvTipRule (x, ly, w, scale, header);
			ly += card->rule_h;
			continue;
		}
		if (!i && card->title)
			SCR_DrawTitleText (x + w / 2, ly + 2 * scale, card->name_cap, lines[0] + 1, header);
		else if (lines[i][0])
		{
			len = (int)strlen (lines[i] + 1);
			SCR_InvText (x + (w - len * 8 * scale) / 2, ly + scale, scale, lines[i] + 1, SCR_InvColor (lines[i][0]));
		}
		ly += i ? card->line_h : card->name_h;
		if (!i && card->header_rule)
		{
			SCR_InvTipRule (x, ly, w, scale, header);
			ly += card->rule_h;
		}
	}

	SCR_AddDirtyPoint (x - 1, y - 1);
	SCR_AddDirtyPoint (x + w + 3 * scale, y + h + 3 * scale);
}

// whether a card w,h at x,y would cover the item popup drawn this frame (their shadows and a
// gap counted)
static qboolean SCR_InvOverPopup (int x, int y, int w, int h, int scale)
{
	int	m = 4 * scale;

	if (inv.popup_framed != cls.realtime)
		return false;
	return x < inv.popup_x + inv.popup_w + m && x + w + m > inv.popup_x
		&& y < inv.popup_y + inv.popup_h + m && y + h + m > inv.popup_y;
}

// a line of the pane: "a|b" in two columns for the keys ('k', a in amber) and the parts of a
// number ('p', b at the right), the rest from the left
static void SCR_InvPaneLine (int x, int y, int w, int scale, const char *line)
{
	static const float	part[4] = {0.84f, 0.83f, 0.79f, 1.0f};
	char				text[64], *second;
	int					len;

	Q_strncpy (text, line + 1, sizeof(text)-1);
	second = (line[0] == 'k' || line[0] == 'p') ? strchr (text, '|') : NULL;
	if (!second)
	{
		SCR_InvText (x, y, scale, text, SCR_InvColor (line[0]));
		return;
	}
	*second++ = 0;
	len = (int)strlen (second);
	SCR_InvText (x, y, scale, text, (line[0] == 'k') ? inv_steel_value : part);
	if (line[0] == 'k')
		SCR_InvText (x + 96 * scale, y, scale, second, SCR_InvColor ('w'));
	else
		SCR_InvText (x + w - len * 8 * scale, y, scale, second, SCR_InvColor ('n'));
}

// the tooltip in a steel pane right of the panel and its tabs, as high as the panel (or more, when
// it has more to say): it is always in the same place, and never over what the player is reading.
// The name goes big at the top with its icon, an item's model over it.
static void SCR_InvDrawPane (const invcard_t *card, const invslot_t *slot, float yaw)
{
	static const float	shadow[4] = {0.0f, 0.0f, 0.0f, 0.50f};
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	static const float	bezel[4] = {0.68f, 0.69f, 0.63f, 1.0f};
	static const float	bezel_flat[4] = {0.27f, 0.27f, 0.25f, 1.0f};
	static const float	plate[4] = {0.30f, 0.31f, 0.28f, 1.0f};
	static const float	plate_flat[4] = {0.10f, 0.10f, 0.09f, 1.0f};
	static const float	line_dark[4] = {0.0f, 0.0f, 0.0f, 0.75f};
	static const float	line_lit[4] = {0.63f, 0.63f, 0.55f, 0.40f};
	char *const			*lines = card->lines;
	const float			*name_color = SCR_InvColor (lines[0][0]);
	int					scale = inv.scale, x, y, w, h, tx, tw, ly, i, len, size, t = INV_PANE_FRAME * scale;
	int					icon = inv.tip_item ? 0 : inv.tip_icon, head;

	x = inv.left + (INV_WIDTH + inv.tab_w + ((inv.tab_w == INV_TAB_NAMED) ? 8 : 4)) * scale;
	w = INV_PANE_W * scale;
	tx = x + 8 * scale;
	tw = w - 16 * scale;

	// how high: the head, then the lines
	head = inv.tip_item ? (INV_TIP_CASE + 8 + card->header_lines * 10) : icon ? 40 : (13 + card->header_lines * 10);
	size = (!inv.tip_item && (int)strlen (lines[0] + 1) * 16 <= (icon ? 206 : 240)) ? 16 : 8;
	if (!inv.tip_item && !icon && size == 16)
		head += 8;
	h = (head + 8) * scale;
	for (i = card->header_lines; i < card->num_lines; i++)
		h += (lines[i][0] == '-' ? 9 : 11) * scale;
	if (h < INV_HEIGHT * scale)
		h = INV_HEIGHT * scale;
	y = inv.top;
	if (y + h > inv.view_h - 4)
		y = inv.view_h - 4 - h;
	if (y < 2)
		y = 2;

	SCR_FillRGBA (x + 5 * scale, y + 5 * scale, w, h, shadow, NULL, -1);
	if (!SCR_InvTile (INV_STEEL_PIC, &inv.steel, x, y, w, h, scale, bezel))
		SCR_FillRGBA (x, y, w, h, bezel_flat, NULL, 0);
	if (!SCR_InvTile (INV_PLATE_PIC, &inv.plate, x + t, y + t, w - 2 * t, h - 2 * t, scale, plate))
		SCR_FillRGBA (x + t, y + t, w - 2 * t, h - 2 * t, plate_flat, NULL, 0);
	SCR_InvBorder (x, y, w, h, 1, outline);
	SCR_DrawBevel (x, y, w, h, true);
	SCR_DrawBevel (x + t - 1, y + t - 1, w - 2 * t + 2, h - 2 * t + 2, false);
	SCR_AddDirtyPoint (x - 1, y - 1);
	SCR_AddDirtyPoint (x + w + 5 * scale, y + h + 5 * scale);

	// the head
	ly = y + 9 * scale;
	if (inv.tip_item)
	{
		SCR_InvTipShowcase (slot, tx, ly, tw, INV_TIP_CASE * scale, scale, yaw);
		ly += (INV_TIP_CASE + 5) * scale;
		for (i = 0; i < card->header_lines; i++, ly += 10 * scale)
		{
			len = (int)strlen (lines[i] + 1);
			if (len)
				SCR_InvText (tx + (tw - len * 8 * scale) / 2, ly, scale, lines[i] + 1, SCR_InvColor (lines[i][0]));
		}
	}
	else
	{
		if (icon)
		{
			SCR_InvTipIcon (tx, ly, 27 * scale, icon);
			tx += 33 * scale;
		}
		if (size == 16)
			SCR_InvStampText (tx, ly, 16 * scale, lines[0] + 1, name_color);
		else
			SCR_InvText (tx, ly + (icon ? 4 : 0) * scale, scale, lines[0] + 1, name_color);
		ly += ((size == 16) ? 18 : icon ? 16 : 10) * scale;
		for (i = 1; i < card->header_lines; i++, ly += 10 * scale)
			SCR_InvText (tx, ly, scale, lines[i] + 1, SCR_InvColor (lines[i][0]));
		tx = x + 8 * scale;
	}

	// the rest under it, each part after a rule
	ly = y + (head + 4) * scale;
	if (card->num_lines > card->header_lines && lines[card->header_lines][0] != '-')
	{
		SCR_FillRGBA (tx, ly - 2 * scale, tw, scale, line_dark, NULL, -1);
		SCR_FillRGBA (tx, ly - scale, tw, 1, line_lit, NULL, -1);
		ly += 3 * scale;
	}
	for (i = card->header_lines; i < card->num_lines; i++)
	{
		if (lines[i][0] == '-')
		{
			SCR_FillRGBA (tx, ly + 2 * scale, tw, scale, line_dark, NULL, -1);
			SCR_FillRGBA (tx, ly + 3 * scale, tw, 1, line_lit, NULL, -1);
			ly += 9 * scale;
			continue;
		}
		if (lines[i][0])
			SCR_InvPaneLine (tx, ly, tw, scale, lines[i]);
		ly += 11 * scale;
	}
}

static void SCR_InvDrawTooltip (void)
{
	invcard_t	card;
	int			ax = inv.tip_x, ay = inv.tip_y, aw = inv.tip_w, ah = inv.tip_h, scale = inv.tip_scale;
	qboolean	beside = inv.tip_beside;
	int			w, h, x, y, right, gap, beside_y;

	// only the one of this frame's layout
	if (inv.tip_framed != cls.realtime)
		return;
	inv.tip_framed = 0;

	if (!SCR_InvMeasureCard (&card, inv.tip, scale, inv.tip_item))
		return;

	// in its pane, wherever there is room right of the panel: 4:3 and wider
	if (inv.framed == cls.realtime && inv.kind != INV_KIND_MENU && SCR_InvSteel ()
		&& inv.left + (INV_WIDTH + inv.tab_w + 4 + INV_PANE_W) * scale <= inv.view_w)
	{
		SCR_InvDrawPane (&card, &inv.tip_slot, SCR_InvModelYaw (true));
		return;
	}
	w = card.w;
	h = card.h;

	// the tabs on the right of the panel this frame, which an anchor at its right edge goes past
	right = (inv.tabs_right == cls.realtime) ? inv.tab_w * scale : 0;
	if (ax + aw < inv.left + INV_WIDTH * scale)
		right = 0;

	// the card right of the panel (past its shadow and its tabs), level with its top, when it
	// fits there
	x = inv.left + (INV_WIDTH + 10) * scale + ((inv.tabs_right == cls.realtime) ? inv.tab_w * scale : 0);
	if (inv.tip_item && inv.framed == cls.realtime && x + w <= inv.view_w - 2)
		y = inv.top;
	// else beside the anchor only when it fits on a side, else as usual
	else
	{
		x = ax;
		if (beside && ax + aw + right + 4 * scale + w <= inv.view_w - 2)
			x = ax + aw + right + 4 * scale;
		else if (beside && ax - w - 4 * scale >= 2)
			x = ax - w - 4 * scale;
		else
			beside = false;

		if (beside)
		{
			y = ay + (ah - h) / 2;
			if (y < 2)
				y = 2;
		}
		else
		{
			x = ax + (aw - w) / 2;
			y = ay - h - 4 * scale;
			if (y < 2)
				y = ay + ah + 4 * scale;
		}
	}
	// in the panel's pixels, as all of it (scr_zoom)
	if (x > inv.view_w - w - 2)
		x = inv.view_w - w - 2;
	if (x < 2)
		x = 2;
	if (y > inv.view_h - h - 2)
		y = inv.view_h - h - 2;

	// never over the item popup, which is what the click was for: above it, else beside it
	// (right, else left), else under it, else not at all
	if (SCR_InvOverPopup (x, y, w, h, scale))
	{
		gap = 4 * scale;
		beside_y = inv.popup_y;
		if (beside_y > inv.view_h - h - 2)
			beside_y = inv.view_h - h - 2;
		if (beside_y < 2)
			beside_y = 2;

		if (inv.popup_y - h - gap >= 2)
			y = inv.popup_y - h - gap;
		else if (inv.popup_x + inv.popup_w + gap + w <= inv.view_w - 2)
		{
			x = inv.popup_x + inv.popup_w + gap;
			y = beside_y;
		}
		else if (inv.popup_x - w - gap >= 2)
		{
			x = inv.popup_x - w - gap;
			y = beside_y;
		}
		else if (inv.popup_y + inv.popup_h + gap + h <= inv.view_h - 2)
			y = inv.popup_y + inv.popup_h + gap;
		else
			return;
	}

	SCR_InvDrawCard (&card, x, y, &inv.tip_slot, SCR_InvModelYaw (true));
}

static void SCR_ParseInvSlot (const char *token, invslot_t *slot)
{
	const char	*p;

	memset (slot, 0, sizeof(*slot));
	slot->equip = -1;
	if (!token[0] || token[0] == '-')
		return;

	slot->color = token[0];
	for (p = token + 1; *p && *p != ':'; p++)
	{
		if (*p == 'c')
			slot->corrupted = true;
		else if (*p == 'x')
			slot->unusable = true;
		else if (*p >= '0' && *p < '0' + INV_EQUIP)
			slot->equip = *p - '0';
	}
	if (*p == ':')
	{
		slot->renderfx = atoi (++p);
		p = strchr (p, ':');
	}
	if (p && *p == ':')
	{
		slot->corner = atoi (++p);
		p = strchr (p, ':');
	}
	if (p && *p == ':' && p[1])
	{
		// "#n": model n of the map, as an entity's modelindex (the loot toasts)
		if (*++p == '#')
		{
			int	n = atoi (p + 1);

			if (n > 0 && n < MAX_MODELS)
				Q_strncpy (slot->model, cl.configstrings[CS_MODELS + n], sizeof(slot->model)-1);
		}
		else if (strchr (p, '.'))
			Q_strncpy (slot->model, p, sizeof(slot->model)-1);
		else
			Com_sprintf (slot->model, sizeof(slot->model), "models/%s/tris.md2", p);
	}
}

/*
================
Vortex loot toasts

The game sends the card of what the player touches on the ground
(svc_vrx_loot, vrx_client 11, V_SendLootCard in v_items.c) with the tooltip of
the inventory. That is half a screen to read in the middle of a fight, so what
comes up is a toast of the HUD's size (gl_hudscale, not the panels' zoom) at
the right of the screen, under the character plate: the model, the name in the
color of its rarity, what it is for, its level (or the one it needs, in red),
what became of it, how many modifiers would go up and down with it on, and the
modifiers. The rest stays in the inventory's card.

The newest is open, the ones before it a row each under it, up to LOOT_TOASTS.
It slides in from the edge and out again LOOT_TIME later; the item still under
the player comes again each second, which only keeps it up. An open panel goes
over them.

SCR_LootParse finds its way in the tooltip by the labels of InventoryTooltip and
InventoryTooltipCompare in item_menu.c, and V_PickupCard's in v_items.c.
================
*/
#define LOOT_TIME			4000	// ms it stays up
#define LOOT_SLIDE			200		// ms it takes to slide in, and out
#define LOOT_TOASTS			3
#define LOOT_LINES			5		// modifiers of the open one, the last says how many more
#define LOOT_LINE			40
#define LOOT_TOP			158		// under the plate with all its rows
#define LOOT_MARGIN			6		// from the right edge, as the plate
#define LOOT_MIN_WIDTH		176
#define LOOT_PAD			5
#define LOOT_STRIPE			3		// in the rarity's color at the left edge
#define LOOT_ICON			30		// as high as the three rows of the head
#define LOOT_HEAD			(LOOT_ICON + 2 * LOOT_PAD)
#define LOOT_ROW			18		// the ones before the newest
#define LOOT_ROW_ICON		16
#define LOOT_GAP			3
#define LOOT_ARROW			9		// width of the up and down arrows
#define LOOT_SEEN			32

// each text has its color code first (SCR_InvColor)
typedef struct
{
	char		slot[MAX_QPATH + 32];
	char		tip[1024];
	invslot_t	item;
	qboolean	card;				// an item of the inventory, not a currency
	char		status[LOOT_LINE];	// empty for none
	char		name[LOOT_LINE], kind[LOOT_LINE], level[LOOT_LINE];
	char		lines[LOOT_LINES][LOOT_LINE];
	int			num_lines, more;
	int			up, down;			// modifiers it raises and lowers against the one worn
	qboolean	same;				// it has the same ones
	uint32		start, end;			// cls.realtime it came, and goes
	float		y;					// under the top of the first
} loottoast_t;

static loottoast_t	loot[LOOT_TOASTS];	// the newest first

static float SCR_PointsPulse (void);

// text after label in line, NULL when it doesn't start with it
static const char *SCR_LootLabel (const char *line, const char *label)
{
	size_t	len = strlen (label);

	return strncmp (line, label, len) ? NULL : line + len;
}

static void SCR_LootParse (loottoast_t *t)
{
	char		line[LOOT_LINE];
	const char	*p, *end, *text, *value;
	int			len, part = 0;
	qboolean	compare = false;

	// every item has its price, the currencies and glyphs don't
	t->card = strstr (t->tip, "Sell Value: ") != NULL;

	for (p = t->tip; *p; p = *end ? end + 1 : end)
	{
		end = strchr (p, '\n');
		if (!end)
			end = p + strlen (p);
		len = (int)(end - p);
		if (len > (int)sizeof(line) - 1)
			len = sizeof(line) - 1;
		memcpy (line, p, len);
		line[len] = 0;
		if (!line[0])
			continue;
		text = line + 1;

		if (line[0] == '-')
			part++;
		else if (!t->name[0])
			Q_strncpy (t->name, line, sizeof(t->name)-1);
		else if (!part)
		{
			// under the name the last line says the most (its weapon, the class it is for), but
			// one in red is why the player can't wear it
			if (t->kind[0] != 'r')
				Q_strncpy (t->kind, line, sizeof(t->kind)-1);
		}
		else if (SCR_LootLabel (text, "Equipping it:"))
			compare = true;
		else if (compare)
		{
			if (line[0] == 's')
				t->up++;
			else if (line[0] == 'r')
				t->down++;
		}
		else if (SCR_LootLabel (text, "Same mods"))
			t->same = true;
		else if ((value = SCR_LootLabel (text, "Item Level: ")) != NULL)
			Com_sprintf (t->level, sizeof(t->level), "gLv %s", value);
		else if ((value = SCR_LootLabel (text, "Required Level: ")) != NULL)
		{
			if (line[0] == 'r')
				Com_sprintf (t->level, sizeof(t->level), "rNeeds Lv %s", value);
		}
		else if ((value = SCR_LootLabel (text, "You have: ")) != NULL
			|| (value = SCR_LootLabel (text, "Quantity: ")) != NULL
			|| (value = SCR_LootLabel (text, "Charges: ")) != NULL)
			Com_sprintf (t->level, sizeof(t->level), "wx%s", value);
		// an item's modifiers, or what a currency is for
		else if (!t->card || text[0] == '+')
		{
			// (Q_strncpy is a macro that has its destination twice)
			if (t->num_lines < LOOT_LINES)
			{
				Q_strncpy (t->lines[t->num_lines], line, sizeof(t->lines[0])-1);
				t->num_lines++;
			}
			else
				t->more++;
		}
	}
	if (t->more)
		Com_sprintf (t->lines[LOOT_LINES - 1], sizeof(t->lines[0]), "g... %d more", t->more + 1);
}

// whether this is the first of name since the client started: what a currency is for is worth
// its lines once
static qboolean SCR_LootFirst (const char *name)
{
	static char	seen[LOOT_SEEN][LOOT_LINE];
	static int	next;
	int			i;

	for (i = 0; i < LOOT_SEEN; i++)
	{
		if (!strcmp (seen[i], name))
			return false;
	}
	Q_strncpy (seen[next], name, sizeof(seen[0])-1);
	next = (next + 1) % LOOT_SEEN;
	return true;
}

void SCR_LootCard (const char *status, const char *slot, const char *tip)
{
	static loottoast_t	toast;
	const loottoast_t	*old = NULL;
	int					i;

	memset (&toast, 0, sizeof(toast));
	Q_strncpy (toast.status, status, sizeof(toast.status)-1);
	Q_strncpy (toast.slot, slot, sizeof(toast.slot)-1);
	Q_strncpy (toast.tip, tip, sizeof(toast.tip)-1);
	SCR_ParseInvSlot (toast.slot, &toast.item);
	SCR_LootParse (&toast);
	if (!toast.name[0])
		return;

	// the same item again (still under the player, or just picked up), or more of the same
	// currency, takes the place of its toast; else the last one goes
	for (i = 0; i < LOOT_TOASTS; i++)
	{
		if (cls.realtime < loot[i].end && !strcmp (loot[i].slot, toast.slot)
			&& !strcmp (toast.card ? loot[i].tip : loot[i].name, toast.card ? toast.tip : toast.name))
		{
			old = &loot[i];
			break;
		}
	}
	// a single line is not a help, but what it gave (an experience rune's)
	if (!toast.card && toast.num_lines > 1 && !SCR_LootFirst (toast.name) && !(old && old->num_lines))
		toast.num_lines = 0;

	toast.start = old ? old->start : cls.realtime;
	toast.y = old ? old->y : 0;
	toast.end = cls.realtime + LOOT_TIME;
	if (i == LOOT_TOASTS)
		i--;
	memmove (loot + 1, loot, i * sizeof(loot[0]));
	loot[0] = toast;
}

// the width of text (its color code first) in the HUD's letters
static int SCR_LootTextWidth (const char *text)
{
	return text[0] ? (int)strlen (text + 1) * 8 : 0;
}

static void SCR_LootText (int x, int y, const char *text)
{
	if (text[0])
		SCR_InvText (x, y, 1, text + 1, SCR_InvColor (text[0]));
}

// the arrows of the comparison ending at x (0 only measures): how many modifiers it raises, and
// how many it lowers. Returns their width.
static int SCR_LootCompare (const loottoast_t *t, int x, int y)
{
	int		count[2], width = 0, side, i, w;
	char	number[12];

	if (t->same)
	{
		if (x)
			SCR_LootText (x - 4 * 8, y, "gsame");
		return 4 * 8;
	}
	count[0] = t->up;
	count[1] = t->down;
	for (side = 1; side >= 0; side--)
	{
		if (!count[side])
			continue;
		if (width)
			width += 6;
		Com_sprintf (number, sizeof(number), "%d", count[side]);
		w = LOOT_ARROW + 2 + (int)strlen (number) * 8;
		width += w;
		if (!x)
			continue;
		for (i = 0; i <= LOOT_ARROW / 2; i++)
			SCR_FillRGBA (x - width + i, y + 1 + (side ? i : LOOT_ARROW / 2 - i), LOOT_ARROW - 2 * i, 1,
				SCR_InvColor (side ? 'r' : 's'), NULL, -1);
		SCR_InvText (x - width + LOOT_ARROW + 2, y, 1, number, SCR_InvColor (side ? 'r' : 's'));
	}
	return width;
}

// two texts on a row, with a gap between them when there are both
static int SCR_LootRowWidth (int left, int right)
{
	return left + right + ((left && right) ? 12 : 0);
}

static int SCR_LootWidth (const loottoast_t *t, qboolean open)
{
	int	w, row, i;

	if (!open)
		return LOOT_STRIPE + LOOT_PAD + LOOT_ROW_ICON + 5 + SCR_LootTextWidth (t->name) + LOOT_PAD;

	w = SCR_LootTextWidth (t->name);
	row = SCR_LootRowWidth (SCR_LootTextWidth (t->kind), SCR_LootTextWidth (t->level));
	if (w < row)
		w = row;
	row = SCR_LootRowWidth (SCR_LootTextWidth (t->status), SCR_LootCompare (t, 0, 0));
	if (w < row)
		w = row;
	w += LOOT_ICON + 6;
	for (i = 0; i < t->num_lines; i++)
	{
		row = SCR_LootTextWidth (t->lines[i]);
		if (w < row)
			w = row;
	}
	return LOOT_STRIPE + LOOT_PAD + w + LOOT_PAD;
}

static void SCR_DrawLootToast (const loottoast_t *t, int x, int y, int w, int h, qboolean open)
{
	static const float	back_top[4] = {0.06f, 0.065f, 0.07f, 0.84f};
	static const float	back_bottom[4] = {0.02f, 0.02f, 0.025f, 0.84f};
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 0.85f};
	const float			*rarity = SCR_InvColor (t->name[0]);
	float				tint_top[4], tint_bottom[4], stripe[4], edge[4];
	int					size = open ? LOOT_ICON : LOOT_ROW_ICON, tx, right = x + w - LOOT_PAD, i;

	SCR_FillRGBA (x, y, w, h, back_top, back_bottom, 0);
	SCR_TreeColor (tint_top, rarity, 1.0f, 0.20f);
	SCR_TreeColor (tint_bottom, rarity, 1.0f, 0.02f);
	SCR_FillRGBA (x, y, w, open ? LOOT_HEAD : h, tint_top, tint_bottom, -1);
	SCR_TreeColor (stripe, rarity, 1.0f, 0.95f);
	SCR_FillRGBA (x, y, LOOT_STRIPE, h, stripe, NULL, -1);

	// left on the ground: its edge pulses in red
	if (t->status[0] == 'r')
	{
		SCR_TreeColor (edge, SCR_InvColor ('r'), 1.0f, 0.55f + 0.40f * SCR_PointsPulse ());
		SCR_InvBorder (x, y, w, h, 1, edge);
	}
	else
		SCR_InvBorder (x, y, w, h, 1, outline);

	tx = x + LOOT_STRIPE + LOOT_PAD;
	i = y + (open ? LOOT_PAD : (h - size) / 2);
	if (!SCR_DrawItemIcon (t->item.model, tx, i, size, 210, t->item.renderfx))
		SCR_InvText (tx + (size - 8) / 2, i + (size - 8) / 2, 1, "?", rarity);
	tx += size + (open ? 6 : 5);

	if (!open)
		SCR_LootText (tx, y + (h - 8) / 2, t->name);
	else
	{
		y += LOOT_PAD + 1;
		SCR_LootText (tx, y, t->name);
		SCR_LootText (tx, y + 10, t->kind);
		SCR_LootText (right - SCR_LootTextWidth (t->level), y + 10, t->level);
		SCR_LootText (tx, y + 20, t->status);
		SCR_LootCompare (t, right, y + 20);

		y += LOOT_HEAD - LOOT_PAD - 1;
		if (t->num_lines)
		{
			SCR_TreeColor (edge, rarity, 0.85f, 0.30f);
			SCR_FillRGBA (x + LOOT_STRIPE + LOOT_PAD, y, w - LOOT_STRIPE - 2 * LOOT_PAD, 1, edge, NULL, -1);
		}
		for (i = 0; i < t->num_lines; i++)
			SCR_LootText (x + LOOT_STRIPE + LOOT_PAD, y + 5 + i * 10, t->lines[i]);
	}
}

static void SCR_DrawLootToasts (void)
{
	int		i, count, w, row, h, x, y, top, target, shown, left, away;
	float	step;

	// they go in the order they came, so the ones that are over are the last
	w = LOOT_MIN_WIDTH;
	for (count = 0; count < LOOT_TOASTS && cls.realtime < loot[count].end; count++)
	{
		row = SCR_LootWidth (&loot[count], !count);
		if (w < row)
			w = row;
	}
	if (!count)
		return;

	top = viddef.height / 3;
	if (top < LOOT_TOP)
		top = LOOT_TOP;
	step = cls.frametime * 18.0f;
	if (step > 1)
		step = 1;

	// the ones before the newest move down to make room for it
	target = 0;
	for (i = 0; i < count; i++)
	{
		loot[i].y += (target - loot[i].y) * step;
		target += (i ? LOOT_ROW : LOOT_HEAD + (loot[0].num_lines ? 7 + loot[0].num_lines * 10 : 0)) + LOOT_GAP;
	}

	// the newest over them
	for (i = count - 1; i >= 0; i--)
	{
		h = i ? LOOT_ROW : LOOT_HEAD + (loot[0].num_lines ? 7 + loot[0].num_lines * 10 : 0);
		x = viddef.width - LOOT_MARGIN - w;
		if (x < 2)
			x = 2;
		shown = (int)(cls.realtime - loot[i].start);
		left = (int)(loot[i].end - cls.realtime);
		away = LOOT_SLIDE - ((shown < left) ? shown : left);
		if (away > 0)
			x += (viddef.width - x) * away / LOOT_SLIDE;
		y = top + (int)(loot[i].y + 0.5f);
		SCR_DrawLootToast (&loot[i], x, y, w, h, !i);
		SCR_AddDirtyPoint (x - 1, y - 1);
		SCR_AddDirtyPoint (viddef.width - 1, y + h + 1);
	}
}

/*
================
SCR_InvFrame

The panel of kind: its stone in a metal frame, the title and the close button
(Exit, element close, gold when selected). Keeps where it is in inv, for the
content and the tabs drawn after it, and starts its elements for the mouse.
================
*/
static const float	inv_gold[4] = {1.0f, 0.86f, 0.55f, 1.0f};
// what runes give: the items' blue ('b') is too dark on the navy rows
static const float	inv_rune[4] = {0.55f, 0.66f, 1.0f, 1.0f};

// the panel's body: stone, darker towards the top and the bottom, in a metal frame lit from
// above with an ornament in each corner; in the steel look the steel of the walls round a
// darker plate, nothing else
static void SCR_InvPanel (int left, int top, int w, int h, int scale)
{
	static const float	shadow[4] = {0.0f, 0.0f, 0.0f, 0.55f};
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	static const float	bezel[4] = {0.68f, 0.69f, 0.63f, 1.0f};
	static const float	bezel_flat[4] = {0.27f, 0.27f, 0.25f, 1.0f};
	static const float	plate[4] = {0.38f, 0.39f, 0.35f, 1.0f};
	static const float	plate_flat[4] = {0.11f, 0.11f, 0.10f, 1.0f};
	static const float	stone[4] = {1.0f, 1.0f, 1.0f, 0.97f};
	static const float	stone_top[4] = {0.17f, 0.16f, 0.15f, 0.96f};
	static const float	stone_bottom[4] = {0.08f, 0.08f, 0.07f, 0.96f};
	static const float	shade_top[4] = {0.0f, 0.0f, 0.0f, 0.45f};
	static const float	shade_bottom[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	static const float	metal_top[4] = {0.46f, 0.43f, 0.38f, 1.0f};
	static const float	metal_mid[4] = {0.32f, 0.30f, 0.27f, 1.0f};
	static const float	metal_bottom[4] = {0.20f, 0.19f, 0.17f, 1.0f};
	static const float	ornament[4] = {0.66f, 0.53f, 0.28f, 1.0f};
	int					t, i, x, y;

	SCR_FillRGBA (left + 6 * scale, top + 6 * scale, w, h, shadow, NULL, -1);
	if (SCR_InvSteel ())
	{
		t = 6 * scale;
		if (!SCR_InvTile (INV_STEEL_PIC, &inv.steel, left, top, w, h, scale, bezel))
			SCR_FillRGBA (left, top, w, h, bezel_flat, NULL, 0);
		if (!SCR_InvTile (INV_PLATE_PIC, &inv.plate, left + t, top + t, w - 2 * t, h - 2 * t, scale, plate))
			SCR_FillRGBA (left + t, top + t, w - 2 * t, h - 2 * t, plate_flat, NULL, 0);
		SCR_InvBorder (left, top, w, h, 1, outline);
		SCR_DrawBevel (left, top, w, h, true);
		SCR_InvBorder (left + t, top + t, w - 2 * t, h - 2 * t, 1, outline);
		SCR_DrawBevel (left + t - 2, top + t - 2, w - 2 * t + 4, h - 2 * t + 4, false);
		SCR_AddDirtyPoint (left - 1, top - 1);
		SCR_AddDirtyPoint (left + w + 6 * scale, top + h + 6 * scale);
		return;
	}

	if (!SCR_InvStone (left, top, w, h, stone))
		SCR_FillRGBA (left, top, w, h, stone_top, stone_bottom, 0);
	SCR_FillRGBA (left, top, w, 40 * scale, shade_top, shade_bottom, -1);
	SCR_FillRGBA (left, top + h - 30 * scale, w, 30 * scale, shade_bottom, shade_top, -1);

	t = 4 * scale;
	SCR_FillRGBA (left, top, w, t, metal_top, metal_bottom, 0x0a);
	SCR_FillRGBA (left, top + h - t, w, t, metal_top, metal_bottom, 0x0a);
	SCR_FillRGBA (left, top + t, t, h - 2 * t, metal_mid, NULL, 0x0a);
	SCR_FillRGBA (left + w - t, top + t, t, h - 2 * t, metal_mid, NULL, 0x0a);
	SCR_InvBorder (left, top, w, h, 1, outline);
	SCR_InvBorder (left + t, top + t, w - 2 * t, h - 2 * t, 1, outline);
	SCR_DrawBevel (left, top, w, h, true);
	SCR_DrawBevel (left + t, top + t, w - 2 * t, h - 2 * t, false);
	for (i = 0; i < 4; i++)
	{
		x = (i & 1) ? left + w - 9 * scale : left + scale;
		y = (i & 2) ? top + h - 9 * scale : top + scale;
		SCR_FillRGBA (x - 1, y - 1, 8 * scale + 2, 8 * scale + 2, outline, NULL, -1);
		SCR_FillRGBA (x, y, 8 * scale, 8 * scale, ornament, metal_bottom, -1);
		SCR_DrawBevel (x, y, 8 * scale, 8 * scale, true);
		SCR_FillRGBA (x + 3 * scale, y + 3 * scale, 2 * scale, 2 * scale, outline, NULL, -1);
	}

	SCR_AddDirtyPoint (left - 1, top - 1);
	SCR_AddDirtyPoint (left + w + 6 * scale, top + h + 6 * scale);
}

// the title of a panel w wide from left, over its top: gold in the title font, or stamped in
// conchars twice as big as the text in the steel look (as big when it doesn't fit)
static void SCR_InvTitle (int left, int top, int w, int scale, const char *title)
{
	static const float	stamp[4] = {0.93f, 0.93f, 0.89f, 1.0f};
	int					len = (int)strlen (title), size = 16 * scale;

	if (!SCR_InvSteel ())
	{
		SCR_DrawTitleText (left + w / 2, top + 9 * scale, 11 * scale, title, inv_gold);
		return;
	}
	if (len * size > w - 80 * scale)
		size = 8 * scale;
	SCR_InvStampText (left + (w - len * size) / 2, top + 16 * scale - size / 2, size, title, stamp);
}

// the rule under the title from 40 units in, faint for faint units at either end; in the steel
// look a groove lit from below instead of a gold line
static void SCR_InvTitleRule (int left, int y, int w, int faint, int scale)
{
	static const float	rule[4] = {0.70f, 0.58f, 0.32f, 0.70f};
	static const float	rule_faint[4] = {0.70f, 0.58f, 0.32f, 0.25f};
	static const float	rule_dark[4] = {0.0f, 0.0f, 0.0f, 0.50f};
	static const float	lit[4] = {0.63f, 0.63f, 0.55f, 0.47f};
	static const float	lit_faint[4] = {0.63f, 0.63f, 0.55f, 0.20f};
	static const float	groove[4] = {0.0f, 0.0f, 0.0f, 0.78f};
	qboolean			steel = SCR_InvSteel ();
	int					ly = steel ? y + scale : y;

	SCR_FillRGBA (left + 40 * scale, steel ? y : y + scale, w - 80 * scale, scale, steel ? groove : rule_dark, NULL, -1);
	SCR_FillRGBA (left + 40 * scale, ly, faint * scale, scale, steel ? lit_faint : rule_faint, NULL, -1);
	SCR_FillRGBA (left + (40 + faint) * scale, ly, w - (80 + 2 * faint) * scale, scale, steel ? lit : rule, NULL, -1);
	SCR_FillRGBA (left + w - (40 + faint) * scale, ly, faint * scale, scale, steel ? lit_faint : rule_faint, NULL, -1);
}

static void SCR_InvFrame (int kind, const char *title, int selected, int close)
{
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	static const float	close_top[4] = {0.62f, 0.10f, 0.07f, 1.0f};
	static const float	close_bottom[4] = {0.30f, 0.03f, 0.02f, 1.0f};
	static const float	close_hot_top[4] = {0.90f, 0.20f, 0.12f, 1.0f};
	static const float	close_steel[4] = {0.55f, 0.42f, 0.38f, 1.0f};
	static const float	close_steel_hot[4] = {0.80f, 0.50f, 0.42f, 1.0f};
	static const float	close_x[4] = {0.86f, 0.47f, 0.39f, 1.0f};
	static const float	close_x_hot[4] = {1.0f, 0.78f, 0.66f, 1.0f};
	qboolean			close_selected = (selected == close);
	int					scale, left, top, w, h, x, y, cw, ch;

	SCR_InvTrack (kind * 1000 + selected);
	inv.kind = kind;
	inv.num_hits = 0;
	inv.num_slots = 0;

	// all of the panel is zoomed until its layout is done (SCR_DrawLayout)
	scale = SCR_InvScale (&inv.zoom);
	scr_zoom = inv.zoom;
	inv.view_w = (int)(viddef.width / inv.zoom);
	inv.view_h = (int)(viddef.height / inv.zoom);
	w = INV_WIDTH * scale;
	h = INV_HEIGHT * scale;
	top = (inv.view_h - h) / 2;
	// the panel with its tabs and the pane of the tooltips, all of it centered; the tabs have
	// their names where that still fits (not at 4:3)
	inv.tab_w = (inv.view_w >= (INV_WIDTH + 2 * INV_TAB_NAMED + INV_TIP_ROOM + 4) * scale) ? INV_TAB_NAMED : INV_TAB_WIDTH;
	left = (inv.view_w - (INV_WIDTH + 2 * inv.tab_w + INV_TIP_ROOM) * scale) / 2 + inv.tab_w * scale;
	if (left < inv.tab_w * scale)
		left = inv.tab_w * scale;
	inv.page_prev = inv.page_next = -1;
	inv.drag_own = 0;

	SCR_InvPanel (left, top, w, h, scale);

	// title, engraved rule under it and the close button (a plate of reddened steel in the
	// steel look)
	SCR_InvTitle (left, top, w, scale, title);
	SCR_InvTitleRule (left, top + 25 * scale, w, 60, scale);

	x = left + inv_close.x * scale;
	y = top + inv_close.y * scale;
	cw = inv_close.w * scale;
	ch = inv_close.h * scale;
	SCR_InvBorder (x, y, cw, ch, 1, outline);
	if (SCR_InvSteel ())
	{
		if (!SCR_InvTile (INV_STEEL_PIC, &inv.steel, x, y, cw, ch, scale, close_selected ? close_steel_hot : close_steel))
			SCR_FillRGBA (x, y, cw, ch, close_selected ? close_hot_top : close_top, close_bottom, 0xf2);
		SCR_DrawBevel (x, y, cw, ch, true);
		SCR_InvText (x + 3 * scale, y + 3 * scale, scale, "x", close_selected ? close_x_hot : close_x);
		if (close_selected)
			SCR_InvBorder (x, y, cw, ch, 1, inv_steel_value);
	}
	else
	{
		SCR_FillRGBA (x, y, cw, ch, close_selected ? close_hot_top : close_top, close_bottom, 0xf2);
		SCR_DrawBevel (x, y, cw, ch, true);
		SCR_InvText (x + 3 * scale, y + 3 * scale, scale, "x", close_selected ? inv_gold : SCR_InvColor ('w'));
		if (close_selected)
			SCR_InvBorder (x, y, cw, ch, scale, inv_gold);
	}
	SCR_InvHit (x, y, cw, ch, 0, close);

	inv.left = left;
	inv.top = top;
	inv.scale = scale;
	inv.framed = cls.realtime;
}

// the button of element index: the label centered, pressed while its mode is on (the
// category shown, respec in red), with the selection frame when it is selected. In the steel
// look a plate of the steel, sunk while pressed, lit with a thin amber edge when selected.
static void SCR_InvButton (int x, int y, int w, int h, int scale, const char *label, qboolean pressed,
	int selected, int index, qboolean red)
{
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 0.95f};
	static const float	up_top[4] = {0.40f, 0.37f, 0.32f, 1.0f};
	static const float	up_bottom[4] = {0.18f, 0.17f, 0.15f, 1.0f};
	static const float	down_top[4] = {0.10f, 0.08f, 0.05f, 1.0f};
	static const float	down_bottom[4] = {0.26f, 0.19f, 0.09f, 1.0f};
	static const float	red_top[4] = {0.28f, 0.04f, 0.03f, 1.0f};
	static const float	red_bottom[4] = {0.52f, 0.10f, 0.07f, 1.0f};
	static const float	text[4] = {0.86f, 0.84f, 0.80f, 1.0f};
	static const float	plate[4] = {0.73f, 0.75f, 0.68f, 1.0f};
	static const float	plate_lit[4] = {0.85f, 0.86f, 0.79f, 1.0f};
	static const float	plate_down[4] = {0.45f, 0.45f, 0.41f, 1.0f};
	int					len = (int)strlen (label), push = pressed ? scale : 0;
	qboolean			lit = (selected == index);

	SCR_InvBorder (x, y, w, h, 1, outline);
	if (SCR_InvSteel ())
	{
		if (pressed && red)
			SCR_FillRGBA (x, y, w, h, red_top, red_bottom, 0xf2);
		else if (!SCR_InvTile (INV_STEEL_PIC, &inv.steel, x, y, w, h, scale, pressed ? plate_down : lit ? plate_lit : plate))
			SCR_FillRGBA (x, y, w, h, pressed ? down_top : up_top, pressed ? down_bottom : up_bottom, 0x04);
		SCR_DrawBevel (x, y, w, h, !pressed);
		SCR_InvText (x + (w - len * 8 * scale) / 2 + push, y + (h - 8 * scale) / 2 + push, scale, label,
			(pressed || lit) ? inv_steel_value : inv_steel_text);
		if (lit)
			SCR_InvBorder (x, y, w, h, 1, inv_steel_value);
		SCR_InvHit (x, y, w, h, 0, index);
		return;
	}

	if (!pressed)
		SCR_FillRGBA (x, y, w, h, up_top, up_bottom, 0x04);
	else if (red)
		SCR_FillRGBA (x, y, w, h, red_top, red_bottom, 0xf2);
	else
		SCR_FillRGBA (x, y, w, h, down_top, down_bottom, 0x04);
	SCR_DrawBevel (x, y, w, h, !pressed);
	SCR_InvText (x + (w - len * 8 * scale) / 2 + push, y + (h - 8 * scale) / 2 + push, scale, label,
		pressed ? inv_gold : text);
	if (selected == index)
		SCR_InvSelectFrame (x, y, w, h, scale, false);
	SCR_InvHit (x, y, w, h, 0, index);
}

// the steel look's bars are rows of cells as long as the bar is high, with dark gaps
static void SCR_InvBarCells (int x, int y, int w, int h)
{
	static const float	gap_color[4] = {0.02f, 0.02f, 0.02f, 1.0f};
	int					gap = (h >= 6) ? h / 6 : 1, cx;

	for (cx = x + h; cx < x + w; cx += h)
		SCR_FillRGBA (cx - gap, y, gap, h, gap_color, NULL, -1);
}

// how far value goes to max, in gold (bright when full), in amber cells in the steel look
static void SCR_InvBar (int x, int y, int w, int h, int value, int max)
{
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 0.90f};
	static const float	track[4] = {0.03f, 0.03f, 0.03f, 0.85f};
	static const float	fill_top[4] = {0.80f, 0.62f, 0.25f, 1.0f};
	static const float	fill_bottom[4] = {0.45f, 0.32f, 0.10f, 1.0f};
	static const float	full_top[4] = {1.0f, 0.88f, 0.45f, 1.0f};
	static const float	cell_track[4] = {0.14f, 0.12f, 0.08f, 0.90f};
	static const float	amber_bottom[4] = {0.62f, 0.44f, 0.18f, 1.0f};
	static const float	amber_full[4] = {1.0f, 0.84f, 0.52f, 1.0f};
	qboolean			steel = SCR_InvSteel ();

	SCR_InvBorder (x, y, w, h, 1, outline);
	SCR_FillRGBA (x, y, w, h, steel ? cell_track : track, NULL, 0x04);
	if (max > 0 && value > 0)
	{
		if (value > max)
			value = max;
		if (steel)
			SCR_FillRGBA (x, y, w * value / max, h, value == max ? amber_full : inv_steel_value, amber_bottom, 0xde);
		else
			SCR_FillRGBA (x, y, w * value / max, h, value == max ? full_top : fill_top, fill_bottom, 0xde);
	}
	if (steel)
		SCR_InvBarCells (x, y, w, h);
}

// SCR_InvBar of the points put in, what the runes add after them in blue up to max
static void SCR_InvBarBonus (int x, int y, int w, int h, int value, int bonus, int max)
{
	static const float	bonus_bottom[4] = {0.20f, 0.28f, 0.72f, 1.0f};
	int					from, to;

	SCR_InvBar (x, y, w, h, value, max);
	if (max <= 0 || bonus <= 0 || value >= max)
		return;
	from = (value > 0) ? value : 0;
	to = (from + bonus < max) ? from + bonus : max;
	SCR_FillRGBA (x + w * from / max, y, w * to / max - w * from / max, h, inv_rune, bonus_bottom, -1);
	if (SCR_InvSteel ())
		SCR_InvBarCells (x, y, w, h);
}

// what the runes add to a level, "+n" in their blue from x; nothing without any
static void SCR_InvBonusText (int x, int y, int scale, int bonus)
{
	char	text[16];

	if (bonus <= 0)
		return;
	Com_sprintf (text, sizeof(text), "+%d", bonus);
	SCR_InvText (x, y, scale, text, inv_rune);
}

// a row of a list: faint stripes on every other row, the selection's glow
static void SCR_InvRow (int x, int y, int w, int h, int index, qboolean selected)
{
	static const float	stripe[4] = {1.0f, 1.0f, 1.0f, 0.04f};
	static const float	glow_top[4] = {0.80f, 0.60f, 0.25f, 0.35f};
	static const float	glow_bottom[4] = {0.45f, 0.30f, 0.10f, 0.20f};

	if (selected)
		SCR_FillRGBA (x, y, w, h, glow_top, glow_bottom, -1);
	else if (index & 1)
		SCR_FillRGBA (x, y, w, h, stripe, NULL, -1);
}

// the box of the footer with its text on the left; the buttons go right of it
static void SCR_InvFooter (int x, int y, int w, int scale, const char *text, const float *color)
{
	SCR_InvBox (x, y, w, 16 * scale, scale, false);
	SCR_InvText (x + 4 * scale, y + 4 * scale, scale, text, color);
}

// "a:b:c" fields into out (at most max), the last one taking the rest; returns how many
static int SCR_InvFields (char *token, char **out, int max)
{
	int		n = 0;

	while (n < max)
	{
		out[n++] = token;
		if (n == max || (token = strchr (token, ':')) == NULL)
			break;
		*token++ = 0;
	}
	return n;
}

// value with a comma every three digits
static void SCR_InvThousands (unsigned value, char *out, int size)
{
	char	digits[16];
	int		len, i, n = 0;

	Com_sprintf (digits, sizeof(digits), "%u", value);
	len = (int)strlen (digits);
	for (i = 0; i < len && n < size - 2; i++)
	{
		if (i && !((len - i) % 3))
			out[n++] = ',';
		out[n++] = digits[i];
	}
	out[n] = 0;
}

// as SCR_InvThousands up to 999,999, millions as "1.23M": at most 7 characters
static void SCR_InvShortAmount (unsigned value, char *out, int size)
{
	if (value < 1000000)
		SCR_InvThousands (value, out, size);
	else if (value < 10000000)
		Com_sprintf (out, size, "%u.%02uM", value / 1000000, value % 1000000 / 10000);
	else if (value < 100000000)
		Com_sprintf (out, size, "%u.%uM", value / 1000000, value % 1000000 / 100000);
	else
		Com_sprintf (out, size, "%uM", value / 1000000);
}

// an amount in the footer from x, its top at y: its icon (its label without the icons) and the
// number; returns where the next one goes
static int SCR_InvAmount (int x, int y, int scale, int icon, const char *label, const char *amount, const float *color)
{
	char	text[32];

	if (SCR_TreeIcon (icon, x, y + scale, 14 * scale, color))
		x += 15 * scale;
	else
	{
		Com_sprintf (text, sizeof(text), "%s:", label);
		SCR_InvText (x, y + 4 * scale, scale, text, color);
		x += ((int)strlen (text) * 8 + 4) * scale;
	}
	SCR_InvText (x, y + 4 * scale, scale, amount, color);
	return x + ((int)strlen (amount) * 8 + 12) * scale;
}

// the player's body: in an aura of its class's tint, standing on a glow with a shadow at its
// feet, over the plate with its class and level; the aura is fainter in the steel look, the
// class in conchars, smaller when it doesn't fit
static void SCR_InvBody (int x, int y, int w, int h, int scale, const float *tint, const char *classname, int level)
{
	static const float	shadow[4] = {0.0f, 0.0f, 0.0f, 0.75f};
	static const float	plate_top[4] = {0.0f, 0.0f, 0.0f, 0.30f};
	static const float	plate_bottom[4] = {0.0f, 0.0f, 0.0f, 0.70f};
	static const float	level_color[4] = {0.78f, 0.70f, 0.52f, 1.0f};
	static const float	steel_line[4] = {0.40f, 0.41f, 0.37f, 0.70f};
	qboolean			steel = SCR_InvSteel ();
	float				aura[4], aura_core[4], line[4], k = steel ? 0.4f : 1.0f;
	char				text[32];
	int					plate = INV_PLATE_H * scale, room = h - plate, size, mx, my, cap, py, len;

	SCR_InvBox (x, y, w, h, scale, false);
	SCR_TreeColor (aura, tint, 1.0f, 0.30f * k);
	SCR_TreeColor (aura_core, tint, 1.0f, 0.32f * k);
	if (SCR_InvGlowPic (x, y, w, room, aura))
		SCR_InvGlowPic (x + w / 4, y + room / 5, w / 2, room * 3 / 5, aura_core);
	else
	{
		SCR_TreeColor (aura_core, tint, 1.0f, 0.0f);
		SCR_FillRGBA (x, y, w, room, aura_core, aura, -1);
	}

	// the feet are about 11/12 down the model's square (SCR_DrawCapturedModel); spectators
	// have no body
	size = ((w < room) ? w : room) - 4 * scale;
	mx = x + (w - size) / 2;
	my = y + (room - size) / 2;
	if (cl_playermodel.num_ents)
	{
		SCR_TreeColor (aura, tint, 1.0f, 0.45f * k);
		SCR_InvGlowPic (mx + size / 8, my + size * 11 / 12 - size / 10, size * 3 / 4, size / 5, aura);
		SCR_InvGlowPic (mx + size / 4, my + size * 11 / 12 - size / 16, size / 2, size / 8, shadow);
		SCR_DrawCapturedModel (&cl_playermodel, mx, my, size, 2);
	}

	// the plate: its class in Cinzel, smaller when it doesn't fit, a rule of the tint over it
	py = y + h - plate;
	SCR_FillRGBA (x, py, w, plate, plate_top, plate_bottom, -1);
	if (steel)
		memcpy (line, steel_line, sizeof(line));
	else
		SCR_TreeColor (line, tint, 1.0f, 0.60f);
	SCR_FillRGBA (x + 6 * scale, py, w - 12 * scale, scale, line, NULL, -1);
	if (steel)
	{
		len = (int)strlen (classname);
		for (cap = 8 * scale; cap > 5 && len * cap > w - 6 * scale; cap--)
			;
		SCR_InvTextSize (x + (w - len * cap) / 2, py + 4 * scale + (8 * scale - cap) / 2, cap, classname,
			inv_steel_text);
	}
	else
	{
		for (cap = 8 * scale; cap > 5 * scale && SCR_TitleTextWidth (cap, classname) > w - 6 * scale; cap -= scale)
			;
		SCR_DrawTitleText (x + w / 2, py + 4 * scale + (8 * scale - cap) / 2, cap, classname, inv_gold);
	}
	Com_sprintf (text, sizeof(text), "Level %d", level);
	SCR_InvText (x + (w - (int)strlen (text) * 8 * scale) / 2, py + 14 * scale, scale, text,
		steel ? inv_steel_value : level_color);
}

#define INV_BONUS_LINES		3		// lines a bonus' name can take

// what the runes give, beside the body ("color value:name|..."): the names on the left, the
// values on the right in their color (gray ones give nothing, the whole row is gray), in
// smaller text from scale 2; the names that don't fit go on more lines, broken at spaces,
// the bonuses that don't fit as "+n more"
static void SCR_InvBonuses (int x, int y, int w, int h, int scale, char *bonuses, const float *tint)
{
	static const float	head_color[4] = {0.95f, 0.80f, 0.42f, 1.0f};
	static const float	name_color[4] = {0.90f, 0.89f, 0.86f, 1.0f};
	static const float	none_color[4] = {0.50f, 0.49f, 0.46f, 1.0f};
	static const char	*head = "RUNE BONUSES";
	float				line[4];
	char				*entries[32], *p, *name, value[16], lines[INV_BONUS_LINES][48], more[16];
	int					glyph = (scale >= 2) ? 6 * scale : 8, row = glyph + 2 * scale;
	int					n, i, j, ly, rows, used, vx, room, len, cut, num_lines;

	SCR_InvBox (x, y, w, h, scale, false);
	SCR_InvTextSize (x + (w - (int)strlen (head) * glyph) / 2, y + 4 * scale, glyph, head, head_color);
	SCR_TreeColor (line, tint, 1.0f, 0.60f);
	SCR_FillRGBA (x + 6 * scale, y + 7 * scale + glyph, w - 12 * scale, scale, line, NULL, -1);
	ly = y + 11 * scale + glyph;
	rows = (y + h - 3 * scale - ly) / row;

	for (n = 0, p = bonuses; *p && n < (int)(sizeof(entries) / sizeof(entries[0])); )
	{
		entries[n++] = p;
		if ((p = strchr (p, '|')) == NULL)
			break;
		*p++ = 0;
	}
	if (!n)
	{
		// shorter when it doesn't fit the box
		p = (17 * glyph <= w - 6 * scale) ? "No runes equipped" : "No runes";
		SCR_InvTextSize (x + (w - (int)strlen (p) * glyph) / 2, ly, glyph, p, none_color);
		return;
	}

	for (i = 0, used = 0; i < n && used < rows; i++)
	{
		if (!entries[i][0] || (name = strchr (entries[i], ':')) == NULL)
			continue;
		*name++ = 0;
		Com_sprintf (value, sizeof(value), "+%s", entries[i] + 1);

		// the name in lines of the room left of the value, a word longer than that cut
		vx = x + w - 4 * scale - (int)strlen (value) * glyph;
		room = (vx - x - 4 * scale) / glyph - 1;
		if (room < 2)
			room = 2;
		if (room > (int)sizeof(lines[0]) - 2)
			room = (int)sizeof(lines[0]) - 2;
		for (num_lines = 0; num_lines < INV_BONUS_LINES; num_lines++)
		{
			while (*name == ' ')
				name++;
			if (!*name)
				break;
			cut = len = (int)strlen (name);
			if (len > room)
			{
				for (cut = room; cut > 0 && name[cut] != ' '; cut--)
					;
				if (!cut)
					cut = room;
			}
			Q_strncpy (lines[num_lines], name, cut);
			name += cut;
		}
		if (!num_lines)
			lines[num_lines++][0] = 0;
		// and a '.' where the lines run out
		while (*name == ' ')
			name++;
		if (*name)
		{
			len = (int)strlen (lines[num_lines - 1]);
			if (len >= room)
				len = room - 1;
			lines[num_lines - 1][len] = '.';
			lines[num_lines - 1][len + 1] = 0;
		}

		// the last row is for "+n more" while more come after
		if (num_lines > rows - used - ((i < n - 1) ? 1 : 0))
		{
			Com_sprintf (more, sizeof(more), "+%d more", n - i);
			SCR_InvRow (x + scale, ly - scale, w - 2 * scale, row, i, false);
			SCR_InvTextSize (x + 4 * scale, ly, glyph, more, none_color);
			break;
		}

		SCR_InvRow (x + scale, ly - scale, w - 2 * scale, num_lines * row, i, false);
		for (j = 0; j < num_lines; j++)
			SCR_InvTextSize (x + 4 * scale, ly + j * row, glyph, lines[j], (entries[i][0] == 'g') ? none_color : name_color);
		SCR_InvTextSize (vx, ly, glyph, value, (entries[i][0] == 'b') ? inv_rune : SCR_InvColor (entries[i][0]));
		ly += num_lines * row;
		used += num_lines;
	}
}

/*
================
The item popup

"vipop slot close confirm title buttons" in the inventory's layout, before its
tooltip (vrx_client 18, InventoryPopupLayout in item_menu.c): what can be done
with the item clicked, as a box of buttons beside its slot (above a stash
cell), over the panel. title is the item's name, or with confirm the question,
whose buttons go side by side under it. buttons is "element:color:icon:value:
label|...": color w, g (can't now) or r, icon c credits, o orbs or - none
before value at the right. A click outside the box is one on its x (close).
================
*/
#define INV_POPUP_WIDTH		124
#define INV_POPUP_BUTTON	14		// a button's height
#define INV_POPUP_GAP		2
#define INV_POPUP_PAD		4
#define INV_POPUP_CLOSE		10		// its x
#define INV_POPUP_LINES		4		// of the question
#define INV_POPUP_MAX		8		// buttons

typedef struct
{
	int			slot;		// -1 none
	int			close;
	qboolean	confirm;
	char		title[64];
	char		buttons[256];
} invpopup_t;

// a button of the popup: steel, red for what destroys, gold while selected
static void SCR_InvPopupButton (int x, int y, int w, int h, int scale, char **field, int selected)
{
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 0.95f};
	static const float	steel_top[4] = {0.22f, 0.23f, 0.27f, 1.0f};
	static const float	steel_bottom[4] = {0.09f, 0.10f, 0.12f, 1.0f};
	static const float	red_top[4] = {0.36f, 0.07f, 0.05f, 1.0f};
	static const float	red_bottom[4] = {0.17f, 0.03f, 0.02f, 1.0f};
	static const float	hot_top[4] = {0.52f, 0.40f, 0.17f, 1.0f};
	static const float	hot_bottom[4] = {0.24f, 0.17f, 0.06f, 1.0f};
	static const float	text[4] = {0.90f, 0.88f, 0.84f, 1.0f};
	static const float	credits[4] = {0.95f, 0.80f, 0.42f, 1.0f};
	static const float	orbs[4] = {0.88f, 0.45f, 0.92f, 1.0f};
	const float			*color, *value_color;
	char				value[16];
	int					element = atoi (field[0]), len, vx;
	qboolean			hot = (element == selected), gray = (field[1][0] == 'g'), red = (field[1][0] == 'r');

	SCR_InvBorder (x, y, w, h, 1, outline);
	if (hot)
		SCR_FillRGBA (x, y, w, h, hot_top, hot_bottom, -1);
	else if (red)
		SCR_FillRGBA (x, y, w, h, red_top, red_bottom, -1);
	else
		SCR_FillRGBA (x, y, w, h, steel_top, steel_bottom, -1);
	SCR_DrawBevel (x, y, w, h, true);

	color = gray ? SCR_InvColor ('g') : red ? SCR_InvColor ('r') : hot ? inv_gold : text;
	len = (int)strlen (field[4]);

	// the value at the right, its icon before it; the label centered when there is none
	if (field[2][0] == 'c' || field[2][0] == 'o')
	{
		value_color = gray ? SCR_InvColor ('g') : (field[2][0] == 'c') ? credits : orbs;
		SCR_InvThousands ((unsigned)atoi (field[3]), value, sizeof(value));
		vx = x + w - (4 + (int)strlen (value) * 8) * scale;
		SCR_InvText (vx, y + (h - 8 * scale) / 2, scale, value, value_color);
		SCR_TreeIcon ((field[2][0] == 'c') ? TALENTICON_CREDITS : TALENTICON_ORBS, vx - 11 * scale, y + (h - 10 * scale) / 2,
			10 * scale, value_color);
		SCR_InvText (x + 5 * scale, y + (h - 8 * scale) / 2, scale, field[4], color);
	}
	else
		SCR_InvText (x + (w - len * 8 * scale) / 2, y + (h - 8 * scale) / 2, scale, field[4], color);

	if (hot)
		SCR_InvSelectFrame (x, y, w, h, scale, false);
	SCR_InvHit (x, y, w, h, 0, element);
}

// the popup of the item in the slot at ax,ay,aw,ah (pixels): right of an equip slot (left
// when it doesn't fit), above a stash cell; inside the panel
static void SCR_InvPopup (invpopup_t *popup, const invslot_t *slot, int ax, int ay, int aw, int ah, qboolean stash,
	int selected)
{
	static const float	shadow[4] = {0.0f, 0.0f, 0.0f, 0.55f};
	static const float	rule[4] = {0.70f, 0.58f, 0.32f, 0.60f};
	static const float	question[4] = {0.92f, 0.90f, 0.86f, 1.0f};
	static const float	close_top[4] = {0.62f, 0.10f, 0.07f, 1.0f};
	static const float	close_bottom[4] = {0.30f, 0.03f, 0.02f, 1.0f};
	static const float	close_hot_top[4] = {0.90f, 0.20f, 0.12f, 1.0f};
	char				*fields[INV_POPUP_MAX][5], *p, *next;
	char				lines[INV_POPUP_LINES][24];
	int					scale = inv.scale, left = inv.left, top = inv.top;
	int					n = 0, num_lines = 0, room, len, cut, i, w, h, head, x, y, bx, by, bw, cx, cy, cs;

	// the buttons, "a|b|..." of "element:color:icon:value:label"
	for (p = popup->buttons; *p && n < INV_POPUP_MAX; p = next)
	{
		next = strchr (p, '|');
		if (next)
			*next++ = 0;
		else
			next = p + strlen (p);
		if (SCR_InvFields (p, fields[n], 5) == 5)
			n++;
	}
	if (!n)
		return;

	// the title: the name on one line beside the x, the question wrapped under it across the box
	for (p = popup->title; *p && num_lines < INV_POPUP_LINES; )
	{
		room = (INV_POPUP_WIDTH - 2 * INV_POPUP_PAD - (num_lines ? 0 : INV_POPUP_CLOSE + 2)) / 8;
		while (*p == ' ')
			p++;
		len = (int)strlen (p);
		cut = len;
		if (cut > room)
		{
			for (cut = room; cut > 0 && p[cut] != ' '; cut--)
				;
			if (!cut || !popup->confirm)
				cut = room;
		}
		Com_sprintf (lines[num_lines++], sizeof(lines[0]), "%.*s", cut, p);
		p += cut;
		// a name is one line
		if (!popup->confirm)
			break;
	}

	head = INV_POPUP_PAD + (num_lines ? num_lines : 1) * 10 + 3;
	h = head + (popup->confirm ? INV_POPUP_BUTTON : n * (INV_POPUP_BUTTON + INV_POPUP_GAP) - INV_POPUP_GAP)
		+ INV_POPUP_PAD;
	w = INV_POPUP_WIDTH * scale;
	h *= scale;

	if (stash)
	{
		x = ax + (aw - w) / 2;
		y = ay - h - 4 * scale;
	}
	else
	{
		x = ax + aw + 4 * scale;
		if (x + w > left + (INV_WIDTH - 6) * scale)
			x = ax - w - 4 * scale;
		y = ay;
	}
	if (x < left + 6 * scale)
		x = left + 6 * scale;
	if (x + w > left + (INV_WIDTH - 6) * scale)
		x = left + (INV_WIDTH - 6) * scale - w;
	if (y + h > top + (INV_HEIGHT - 6) * scale)
		y = top + (INV_HEIGHT - 6) * scale - h;
	if (y < top + 28 * scale)
		y = top + 28 * scale;

	// the box, which takes the clicks that miss its buttons
	SCR_FillRGBA (x + 3 * scale, y + 3 * scale, w, h, shadow, NULL, -1);
	SCR_InvBox (x, y, w, h, scale, true);
	SCR_InvHit (x - scale, y - scale, w + 2 * scale, h + 2 * scale, 0, -1);

	// the name in its rarity color, or the question
	for (i = 0; i < num_lines; i++)
		SCR_InvText (x + INV_POPUP_PAD * scale, y + (INV_POPUP_PAD + 1 + i * 10) * scale, scale, lines[i],
			popup->confirm ? question : SCR_InvColor (slot->color));
	SCR_FillRGBA (x + INV_POPUP_PAD * scale, y + (head - 2) * scale, w - 2 * INV_POPUP_PAD * scale, scale, rule, NULL, -1);

	// the x, top right
	cs = INV_POPUP_CLOSE * scale;
	cx = x + w - (INV_POPUP_PAD + INV_POPUP_CLOSE) * scale;
	cy = y + (INV_POPUP_PAD - 1) * scale;
	SCR_FillRGBA (cx, cy, cs, cs, (selected == popup->close) ? close_hot_top : close_top, close_bottom, -1);
	SCR_DrawBevel (cx, cy, cs, cs, true);
	SCR_InvText (cx + scale, cy + scale, scale, "x", (selected == popup->close) ? inv_gold : SCR_InvColor ('w'));
	if (selected == popup->close)
		SCR_InvBorder (cx, cy, cs, cs, scale, inv_gold);
	SCR_InvHit (cx, cy, cs, cs, 0, popup->close);

	// the buttons: down the box, or side by side under the question
	bx = x + INV_POPUP_PAD * scale;
	by = y + head * scale;
	bw = w - 2 * INV_POPUP_PAD * scale;
	if (popup->confirm)
		bw = (bw - INV_POPUP_GAP * scale * (n - 1)) / n;
	for (i = 0; i < n; i++)
	{
		SCR_InvPopupButton (bx, by, bw, INV_POPUP_BUTTON * scale, scale, fields[i], selected);
		if (popup->confirm)
			bx += bw + INV_POPUP_GAP * scale;
		else
			by += (INV_POPUP_BUTTON + INV_POPUP_GAP) * scale;
	}

	inv.popup_close = popup->close;
	inv.popup_x = x;
	inv.popup_y = y;
	inv.popup_w = w;
	inv.popup_h = h;
	inv.popup_framed = cls.realtime;
}

static void SCR_DrawInventory (const char **s)
{
	static const float	credits_color[4] = {0.95f, 0.80f, 0.42f, 1.0f};
	static const float	orbs_color[4] = {0.88f, 0.45f, 0.92f, 1.0f};
	static const float	stash_color[4] = {0.62f, 0.60f, 0.56f, 1.0f};
	static const float	navy_top[4] = {0.03f, 0.03f, 0.08f, 0.92f};
	static const float	navy_bottom[4] = {0.06f, 0.06f, 0.17f, 0.92f};
	static const float	drop_top[4] = {0.30f, 1.0f, 0.30f, 0.22f};
	static const float	drop_bottom[4] = {0.30f, 1.0f, 0.30f, 0.0f};
	static const invslot_t	no_slot = {0};
	invslot_t			*slots = inv.slots;
	char				title[64], classname[32], bonuses[256], tip[MAX_TOKEN_CHARS], text[32];
	float				tint[3], drop[4];
	unsigned			credits;
	int					selected, count, close, stash, orbs, level, scale, left, top, w, i, n, x, y, cell, ew, eh;
	int					rows, cols, cx, cy, gap;
	int					ax = 0, ay = 0, aw = 0, ah = 0, px = 0, py = 0, pw = 0, ph = 0, anchor;
	const char			*token;
	invpopup_t			popup;

	selected = atoi (COM_Parse (s));
	count = atoi (COM_Parse (s));
	Q_strncpy (title, COM_Parse (s), sizeof(title)-1);
	credits = (unsigned)strtoul (COM_Parse (s), NULL, 10);
	orbs = atoi (COM_Parse (s));
	level = atoi (COM_Parse (s));
	Q_strncpy (classname, COM_Parse (s), sizeof(classname)-1);
	for (i = 0; i < 3; i++)
		tint[i] = atoi (COM_Parse (s)) / 255.0f;
	Q_strncpy (bonuses, COM_Parse (s), sizeof(bonuses)-1);
	for (i = 0; i < count; i++)
	{
		token = COM_Parse (s);
		if (i < INV_MAX_SLOTS)
			SCR_ParseInvSlot (token, &slots[i]);
	}
	// the popup beside an item (vrx_client 18) comes before the tooltip
	popup.slot = -1;
	token = COM_Parse (s);
	if (!strcmp (token, "vipop"))
	{
		popup.slot = atoi (COM_Parse (s));
		popup.close = atoi (COM_Parse (s));
		popup.confirm = (atoi (COM_Parse (s)) != 0);
		Q_strncpy (popup.title, COM_Parse (s), sizeof(popup.title)-1);
		Q_strncpy (popup.buttons, COM_Parse (s), sizeof(popup.buttons)-1);
		token = COM_Parse (s);
	}
	Q_strncpy (tip, token, sizeof(tip)-1);

	// the slots that don't fit aren't drawn; the close button is the element after them all
	close = count;
	if (count > INV_MAX_SLOTS)
		count = INV_MAX_SLOTS;
	if (count < INV_EQUIP)
		return;
	stash = count - INV_EQUIP;
	if (popup.slot >= count || (popup.slot >= 0 && !slots[popup.slot].color))
		popup.slot = -1;

	// the slot with the tooltip and the selection's look: on the popup's buttons, its item's
	// (which keeps turning)
	anchor = (selected >= 0 && selected < count) ? selected : (popup.slot >= 0 && selected != close) ? popup.slot : -1;

	SCR_InvFrame (INV_KIND_ITEMS, title, (anchor >= 0) ? anchor : selected, close);
	inv.num_slots = count;
	scale = inv.scale;
	left = inv.left;
	top = inv.top;
	w = INV_WIDTH * scale;

	SCR_InvBody (left + inv_body.x * scale, top + inv_body.y * scale, inv_body.w * scale, inv_body.h * scale, scale,
		tint, classname, level);
	SCR_InvBonuses (left + inv_bonuses.x * scale, top + inv_bonuses.y * scale, inv_bonuses.w * scale,
		inv_bonuses.h * scale, scale, bonuses, tint);

	for (i = 0; i < INV_EQUIP; i++)
	{
		x = left + inv_equip[i].x * scale;
		y = top + inv_equip[i].y * scale;
		ew = inv_equip[i].w * scale;
		eh = inv_equip[i].h * scale;
		SCR_InvBox (x, y, ew, eh, scale, false);
		// the item being dragged leaves its slot (SCR_InvMouseFrame draws it at the cursor)
		SCR_InvSlot ((inv.dragging && i == inv.press_index) ? &no_slot : &slots[i], inv_equip[i].label,
			inv_equip[i].icon, x, y, ew, eh, scale, i == anchor || i == popup.slot);
		// and its own slot pulses green
		if (inv.dragging && inv.drag_slot.equip == i && inv.press_index != i)
		{
			SCR_FillRGBA (x, y, ew, eh / 2, drop_top, drop_bottom, -1);
			drop[0] = 0.40f;
			drop[1] = 1.0f;
			drop[2] = 0.40f;
			drop[3] = 0.55f + 0.45f * (float)sin (cls.realtime * 0.012f);
			SCR_InvBorder (x, y, ew, eh, scale, drop);
		}
		SCR_InvHit (x, y, ew, eh, 0, i);
		if (i == anchor)
		{
			ax = x;
			ay = y;
			aw = ew;
			ah = eh;
		}
		if (i == popup.slot)
		{
			px = x;
			py = y;
			pw = ew;
			ph = eh;
		}
	}

	// the stash: a tray of navy cells, in a row under the body; a bigger one (14 slots) in two
	// rows of smaller cells from the left, in line with the hand slot
	rows = (stash > INV_STASH_ROW) ? 2 : 1;
	cols = (stash + rows - 1) / rows;
	if (rows == 1)
	{
		cell = INV_CELL * scale;
		x = left + (w - stash * cell) / 2;
		y = top + INV_STASH_Y * scale;
	}
	else
	{
		cell = INV_CELL_SMALL * scale;
		x = left + INV_GRID_X * scale;
		y = top + INV_GRID_Y * scale;
	}
	SCR_InvBox (x - 2 * scale, y - 2 * scale, cols * cell + 4 * scale, rows * cell + 4 * scale, scale, false);
	for (i = 0, n = 0; i < stash; i++)
	{
		cx = x + (i % cols) * cell;
		cy = y + (i / cols) * cell;
		SCR_FillRGBA (cx + scale, cy + scale, cell - 2 * scale, cell - 2 * scale, navy_top, navy_bottom, 0);
		SCR_DrawBevel (cx + scale, cy + scale, cell - 2 * scale, cell - 2 * scale, false);
		SCR_InvSlot ((inv.dragging && INV_EQUIP + i == inv.press_index) ? &no_slot : &slots[INV_EQUIP + i], NULL, -1,
			cx + scale + 1, cy + scale + 1, cell - 2 * scale - 2, cell - 2 * scale - 2, scale,
			INV_EQUIP + i == anchor || INV_EQUIP + i == popup.slot);
		SCR_InvHit (cx, cy, cell, cell, 0, INV_EQUIP + i);
		if (slots[INV_EQUIP + i].color)
			n++;
		if (INV_EQUIP + i == anchor)
		{
			ax = cx;
			ay = cy;
			aw = ah = cell;
		}
		if (INV_EQUIP + i == popup.slot)
		{
			px = cx;
			py = cy;
			pw = ph = cell;
		}
	}

	if (rows == 1)
	{
		// the footer: the credits and the orbs, how full the stash is on the right
		y = top + INV_FOOTER_Y * scale;
		SCR_InvBox (x, y, stash * cell, 16 * scale, scale, false);
		SCR_InvThousands (credits, text, sizeof(text));
		i = SCR_InvAmount (x + 4 * scale, y, scale, TALENTICON_CREDITS, "Credits", text, credits_color);
		Com_sprintf (text, sizeof(text), "%d", orbs);
		SCR_InvAmount (i, y, scale, TALENTICON_ORBS, "Orbs", text, orbs_color);
		Com_sprintf (text, sizeof(text), "%d/%d", n, stash);
		i = x + stash * cell - ((int)strlen (text) * 8 + 4) * scale;
		SCR_InvText (i, y + 4 * scale, scale, text, stash_color);
		SCR_TreeIcon (TALENTICON_STASH, i - 15 * scale, y + scale, 14 * scale, stash_color);
	}
	else
	{
		// beside the tray, as high as it, out to the bonuses' right edge: the credits, the orbs
		// and how full the stash is, a line each
		cx = x + cols * cell + 6 * scale;
		cy = y - 2 * scale;
		ew = left + (INV_WIDTH - 12) * scale - cx;
		eh = rows * cell + 4 * scale;
		SCR_InvBox (cx, cy, ew, eh, scale, false);
		gap = (eh - 3 * 16 * scale) / 4;
		cy += gap;
		SCR_InvShortAmount (credits, text, sizeof(text));
		SCR_InvAmount (cx + 4 * scale, cy, scale, TALENTICON_CREDITS, "Cr", text, credits_color);
		cy += 16 * scale + gap;
		Com_sprintf (text, sizeof(text), "%d", orbs);
		SCR_InvAmount (cx + 4 * scale, cy, scale, TALENTICON_ORBS, "Orbs", text, orbs_color);
		cy += 16 * scale + gap;
		Com_sprintf (text, sizeof(text), "%d/%d", n, stash);
		SCR_InvAmount (cx + 4 * scale, cy, scale, TALENTICON_STASH, "Stash", text, stash_color);
	}

	// over it all, out of the way while an item is dragged
	if (popup.slot >= 0 && pw && !inv.dragging)
		SCR_InvPopup (&popup, &slots[popup.slot], px, py, pw, ph, popup.slot >= INV_EQUIP, selected);

	if (aw && tip[0] && !inv.dragging)
	{
		SCR_InvTooltip (tip, ax, ay, aw, ah, scale, false);
		if (slots[anchor].color)
			SCR_InvTooltipItem (&slots[anchor]);
	}
}

/*
================
SCR_DrawPanelTabs

"vtabs mask active selected" after the layout of a panel tab (Panel_Finish in
menu_panel.c): the tabs hang from the left edge of the panel drawn this frame,
and from vrx_client 9 also from its right edge (the menus of the general menu,
with the character on top of the left side), each one with a model of what it
opens; the active one is of the panel's stone and joins it, the selected one
turns its model and shows its name. They get shorter when there are too many
to fit down the panel.
================
*/
#define INV_TAB_Y			30
#define INV_TAB_STEP		48		// at most, from the top of a tab to the next one's
#define INV_TAB_GAP			4

// numbered as the game's tabs (PANEL_TAB_* in menu.h)
static const struct
{
	const char	*name, *model;		// "$player" is the player's own body
	int			renderfx;
	qboolean	right;				// on the right of the panel
	const char	*label;				// on the tab, where there is room for it
	int			icon;				// a cell of talenticons.png; under 0 the letter -icon on a keycap
} inv_tabs[] =
{
	{"Inventory", "models/items/band/tris.md2", RF_SHELL_RED | RF_SHELL_BLUE, false, "Items", TALENTICON_STASH},
	{"Abilities", "models/items/keys/power/tris.md2", RF_SHELL_BLUE, false, "Skills", TALENTICON_NECK},
	{"Weapons", "models/weapons/g_rail/tris.md2", RF_SHELL_RED, false, "Weapons", TALENTICON_HAND},
	{"Talents", "models/items/adrenal/tris.md2", 0, false, "Talents", TALENTICON_POINTS},
	{"Strogg Forge", "models/items/keys/target/tris.md2", RF_SHELL_RED | RF_SHELL_GREEN, false, "Forge", TALENTICON_FORGE},	// vrx_client 8
	// vrx_client 9
	{"Character", "$player", 0, false, "Hero", TALENTICON_PLAYERS},
	{"Armory", "models/items/armor/body/tris.md2", RF_SHELL_GREEN, true, "Shop", TALENTICON_CREDITS},
	{"Shared Stash", "models/items/pack/tris.md2", 0, true, "Stash", TALENTICON_SHARED},
	{"Trade", "models/items/ammo/cells/medium/tris.md2", RF_SHELL_RED | RF_SHELL_GREEN, true, "Trade", TALENTICON_TRADE},
	{"Alliance", "models/items/armor/shield/tris.md2", RF_SHELL_BLUE, true, "Allies", TALENTICON_ALLIES},
	{"Vote", "models/items/keys/pass/tris.md2", RF_SHELL_RED, true, "Vote", TALENTICON_VOTE},
	{"Help", "models/items/keys/spinner/tris.md2", RF_SHELL_GREEN | RF_SHELL_BLUE, true, "Help", -'?'},
	// vrx_client 19 (scripts/tools/gen_keycap.py)
	{"Key Binds", "models/vrx/keycap/tris.md2", 0, false, "Binds", -'Q'}
};

// down each side in this order: the character over the other tabs of the left, the key binds
// under the abilities
static const int inv_tab_order[] = {5, 0, 1, 12, 2, 3, 4, 6, 7, 8, 9, 10, 11};

// the points the player has to spend on the abilities, weapons and talents tabs (stats 58-60,
// 0 from servers that don't send them); 0 for the inventory tab
#define STAT_POINTS_ABILITY		58

static int SCR_TabPoints (int tab)
{
	if (tab < 1 || tab > 3)
		return 0;
	return cl.frame.playerstate.stats[STAT_POINTS_ABILITY + tab - 1];
}

// how much the points pulse, 0-1
static float SCR_PointsPulse (void)
{
	return 0.5f + 0.5f * (float)sin (cls.realtime * 0.005f);
}

// the count of points on the corner of a tab: an amber plate with the number in black
static void SCR_TabBadge (int x, int y, int scale, int points)
{
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	static const float	text[4] = {0.05f, 0.03f, 0.0f, 1.0f};
	float				top[4] = {1.0f, 0.86f, 0.40f, 1.0f}, bottom[4] = {0.80f, 0.45f, 0.05f, 1.0f};
	char				num[8];
	int					w, h = 10 * scale;

	Com_sprintf (num, sizeof(num), "%d", points > 99 ? 99 : points);
	w = ((int)strlen (num) * 8 + 4) * scale;
	top[3] = bottom[3] = 0.75f + 0.25f * SCR_PointsPulse ();
	SCR_FillRGBA (x - 1, y - 1, w + 2, h + 2, outline, NULL, -1);
	SCR_FillRGBA (x, y, w, h, top, bottom, 0xdc);
	SCR_DrawBevel (x, y, w, h, true);
	SCR_InvText (x + 2 * scale, y + scale, scale, num, text);
}

// the model of tab i in x,y,w,h, turning while it is selected
static void SCR_DrawTabModel (int i, int x, int y, int w, int h, qboolean selected)
{
	int	size;

	if (!strcmp (inv_tabs[i].model, "$player"))
	{
		size = (w < h) ? w : h;
		SCR_DrawCapturedModel (&cl_playermodel, x + (w - size) / 2, y + (h - size) / 2, size, selected ? 2 : 1);
		return;
	}
	SCR_DrawItemModel (inv_tabs[i].model, x, y, w, h, selected ? anglemod (cls.realtime * ITEMMODEL_TURN) : INV_MODEL_YAW,
		inv_tabs[i].renderfx);
}

// the icon of tab i, flat and in the color of its state, size x size at x,y; false without the atlas
static qboolean SCR_DrawTabIcon (int i, int x, int y, int size, int scale, const float *color)
{
	static const float	key_top[4] = {0.30f, 0.31f, 0.28f, 1.0f};
	static const float	key_bottom[4] = {0.14f, 0.15f, 0.13f, 1.0f};
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	char				letter[2];
	int					key = 13 * scale;

	if (inv_tabs[i].icon >= 0)
		return SCR_TreeIcon (inv_tabs[i].icon, x, y, size, color);
	if (!SCR_TreeIcon (TALENTICON_POINTS, x, y, 0, color))	// no atlas: the models
		return false;
	x += (size - key) / 2;
	y += (size - key) / 2;
	SCR_InvBorder (x, y, key, key, 1, outline);
	SCR_FillRGBA (x, y, key, key, key_top, key_bottom, 0x04);
	SCR_DrawBevel (x, y, key, key, true);
	letter[0] = (char)-inv_tabs[i].icon;
	letter[1] = 0;
	SCR_InvText (x + (key - 8 * scale) / 2, y + (key - 8 * scale) / 2, scale, letter, color);
	return true;
}

static void SCR_DrawPanelTabs (const char **s)
{
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	static const float	stone[4] = {1.0f, 1.0f, 1.0f, 0.97f};
	static const float	stone_dim[4] = {0.55f, 0.55f, 0.55f, 0.97f};
	static const float	flat[4] = {0.15f, 0.14f, 0.13f, 0.96f};
	static const float	flat_dim[4] = {0.08f, 0.08f, 0.07f, 0.96f};
	static const float	label_back[4] = {0.0f, 0.0f, 0.0f, 0.86f};
	static const float	steel_lit[4] = {0.76f, 0.77f, 0.71f, 0.97f};
	static const float	steel_dim[4] = {0.58f, 0.59f, 0.54f, 0.97f};
	static const float	steel_label_back[4] = {0.04f, 0.045f, 0.04f, 0.92f};
	static const float	steel_label_edge[4] = {0.27f, 0.28f, 0.25f, 1.0f};
	static const float	tab_text[4] = {0.84f, 0.83f, 0.79f, 1.0f};
	qboolean			steel = SCR_InvSteel (), named;
	int					mask, active, selected, scale, side, i, k, n, x, y, w, h, mw, mx, lx, lw, len, step, size;

	mask = atoi (COM_Parse (s));
	active = atoi (COM_Parse (s));
	selected = atoi (COM_Parse (s));

	// only on the panel drawn this frame
	if (inv.framed != cls.realtime)
		return;

	scale = inv.scale;
	named = (inv.tab_w == INV_TAB_NAMED);
	mw = (INV_TAB_WIDTH - 6) * scale;
	for (side = 0; side < 2; side++)
	{
		// as many as fit down the panel, under its title and over its bottom edge
		for (k = 0, n = 0; k < (int)(sizeof(inv_tab_order) / sizeof(inv_tab_order[0])); k++)
			if ((mask & (1 << inv_tab_order[k])) && inv_tabs[inv_tab_order[k]].right == side)
				n++;
		if (!n)
			continue;
		// the tooltips go past them (SCR_InvDrawTooltip)
		if (side)
			inv.tabs_right = cls.realtime;
		step = INV_TAB_STEP;
		if (step * n > INV_HEIGHT - INV_TAB_Y - 8 + INV_TAB_GAP)
			step = (INV_HEIGHT - INV_TAB_Y - 8 + INV_TAB_GAP) / n;
		h = (step - INV_TAB_GAP) * scale;

		for (k = 0, n = 0; k < (int)(sizeof(inv_tab_order) / sizeof(inv_tab_order[0])); k++)
		{
			i = inv_tab_order[k];
			if (!(mask & (1 << i)) || inv_tabs[i].right != side)
				continue;

			y = inv.top + (INV_TAB_Y + n++ * step) * scale;
			if (i == active)
			{
				// over the frame's edge, into the panel
				w = (inv.tab_w + 4) * scale;
				x = side ? inv.left + (INV_WIDTH - 4) * scale : inv.left - inv.tab_w * scale;
				SCR_FillRGBA (side ? x : x - 1, y - 1, w + 1, h + 2, outline, NULL, -1);
				if (!SCR_InvStone (x, y, w, h, steel ? steel_lit : stone))
					SCR_FillRGBA (x, y, w, h, flat, NULL, 0);
				// a thin amber edge in the steel look
				SCR_FillRGBA (side ? x + w - (steel ? 1 : 2) * scale : x, y, (steel ? 1 : 2) * scale, h,
					steel ? inv_steel_value : inv_gold, NULL, -1);
			}
			else
			{
				w = (inv.tab_w - (named ? 1 : 3)) * scale;
				x = side ? inv.left + INV_WIDTH * scale : inv.left - w;
				SCR_InvBorder (x, y, w, h, 1, outline);
				if (!SCR_InvStone (x, y, w, h, steel ? steel_dim : stone_dim))
					SCR_FillRGBA (x, y, w, h, flat_dim, NULL, 0);
				SCR_DrawBevel (x, y, w, h, true);
			}

			// the model in the part out of the panel, in a dark window in the steel look; or its
			// flat icon, with its name beside it where the tabs are wide
			mx = side ? x + w - 2 * scale - mw : x + 2 * scale;
			size = (h < 24 * scale) ? h - 4 * scale : 18 * scale;
			if (named)
				mx = x + ((side && i == active) ? 8 : 4) * scale;
			else
				mx += (mw - size) / 2;
			if (steel && SCR_DrawTabIcon (i, mx, y + (h - size) / 2, size, scale,
				(i == active || i == selected) ? inv_steel_value : tab_text))
			{
				if (named)
					SCR_InvText (mx + size + 4 * scale, y + (h - 8 * scale) / 2, scale, inv_tabs[i].label,
						(i == active || i == selected) ? inv_steel_value : tab_text);
			}
			else
			{
				mx = side ? x + w - 2 * scale - mw : x + 2 * scale;
				if (steel)
					SCR_InvBox (mx, y + 4 * scale, mw, h - 8 * scale, scale, false);
				SCR_DrawTabModel (i, mx, y + 4 * scale, mw, h - 8 * scale, i == selected);
			}
			if (SCR_TabPoints (i) > 0)
				SCR_TabBadge (x - 3 * scale, y - 3 * scale, scale, SCR_TabPoints (i));
			SCR_InvHit (x, y, w, h, 1, i);

			lx = x;
			lw = w;
			if (i == selected && named)
				SCR_InvSelectFrame (x, y, w, h, scale, false);
			else if (i == selected)
			{
				SCR_InvSelectFrame (x, y, w, h, scale, false);

				// its name beside it, out of the panel, or over the panel when there's no room
				len = (int)strlen (inv_tabs[i].name);
				lw = (len * 8 + 8) * scale;
				if (!side)
					lx = (x - lw - 2 * scale > 2) ? x - lw - 2 * scale : inv.left + 6 * scale;
				else
					lx = (x + w + 2 * scale + lw < inv.view_w - 2) ? x + w + 2 * scale
						: inv.left + (INV_WIDTH - 6) * scale - lw;
				if (steel)
					SCR_InvBorder (lx, y + (h - 14 * scale) / 2, lw, 14 * scale, 1, steel_label_edge);
				SCR_FillRGBA (lx, y + (h - 14 * scale) / 2, lw, 14 * scale, steel ? steel_label_back : label_back, NULL, 0);
				SCR_InvText (lx + 4 * scale, y + (h - 8 * scale) / 2, scale, inv_tabs[i].name,
					steel ? inv_steel_text : inv_gold);
			}

			SCR_AddDirtyPoint (((lx < x) ? lx : x) - 1, y - 1);
			SCR_AddDirtyPoint (((lx + lw > x + w) ? lx + lw : x + w) + 1, y + h + 1);
		}
	}
}

/*
================
SCR_DrawTalentTree

"vtree" (the talents tab, TalentTree_Layout in Talents.c): a Diablo II skill
tree of three columns and up to five tiers (the Rogue's has five; the server
sends the levels of four, the fifth opens with the fourth), each one opening at
a character level. Each talent is its icon (pics/vrx/talenticons.png with cl_talenticons.h,
scripts/tools/gen_talent_icons.py; its initials in Cinzel without them) in a
well of the class's tint with a metal frame, and its ranks as pips under it:
- locked (level or parent): iron frame, dark well and icon;
- open: bronze frame, with a pulsing golden halo while there are points to spend;
- learned: the well lit in the class's tint;
- maxed: gold frame and pips.
In respec mode the learned ones pulse red instead. Links join the talents to
their parents, gold with a spark running down them once the parent has a
point. The tiers after the last one with talents are left out and the rest
spread over the tree; a locked tier is veiled and its plaque is a padlock.
A branched tree (the server names its columns) shows each branch's name and
the points in it over its column, with grooves between the branches.
================
*/
#define TREE_MAX_CELLS		18
#define TREE_ROWS			6		// the fifth and sixth only in the Rogue's tree
#define TREE_SENT_LEVELS	4		// the tiers the server sends a level for
#define TREE_COLS			3
#define TREE_NODE			32		// the stones, smaller when five or six tiers don't leave the room (tree_node)
#define TREE_FRAME			2		// metal around the well
#define TREE_BOX_X			66		// the tree, right of the tier plaques
#define TREE_BOX_Y			31
#define TREE_BOX_W			240
#define TREE_BOX_H			174
#define TREE_BRANCH_H		10		// the branch names take that off the top of the tree
#define TREE_ROW_STEP		50		// at most from tier to tier
#define TREE_MAX_PIPS		6		// more ranks than that go as "level/max"
#define TREE_SPARK			10		// length of the light running down a link
#define TREE_SPARK_TIME		1800	// ms from one spark to the next, 2/3 of it running

static const int tree_col_x[TREE_COLS] = {96, 170, 244};	// left of the stones
static int tree_row_y[TREE_ROWS];		// top of the stones and of the tiers' bands, set each
static int tree_band_y[TREE_ROWS];		// frame by SCR_TreeRows
static int tree_band_h;
static int tree_node = TREE_NODE;		// the size of the stones, set by SCR_TreeRows too

typedef struct
{
	int			row, col, level, max, parent, talent;
	qboolean	locked;
	char		initials[4];
} treecell_t;

// the tiers of rows rows spread over the tree from box_y, box_h high, TREE_ROW_STEP apart at most
static void SCR_TreeRows (int rows, int box_y, int box_h)
{
	int	i, first;

	tree_band_h = box_h / rows;
	if (tree_band_h > TREE_ROW_STEP)
		tree_band_h = TREE_ROW_STEP;
	// the room for the "level/max" plate under it (SCR_TreePips) before the next tier's stone
	tree_node = tree_band_h - 8;
	if (tree_node > TREE_NODE)
		tree_node = TREE_NODE;
	first = box_y + (box_h - rows * tree_band_h) / 2;
	for (i = 0; i < TREE_ROWS; i++)
	{
		tree_band_y[i] = first + i * tree_band_h;
		// a little above the middle, the pips hang under the stone
		tree_row_y[i] = tree_band_y[i] + (tree_band_h - tree_node) / 2 - 1;
	}
}

// 0 to 1 and back, about once a second
static float SCR_TreePulse (void)
{
	return 0.5f + 0.5f * (float)sin (cls.realtime * 0.005f);
}

static int SCR_TalentIconCell (int talent)
{
	int	i;

	for (i = 0; i < (int)(sizeof(talenticons) / sizeof(talenticons[0])); i++)
	{
		if (talenticons[i].talent == talent)
			return talenticons[i].cell;
	}
	return -1;
}

// the icon of cell in size x size, tinted by rgba; false without it
static qboolean SCR_TreeIcon (int cell, int x, int y, int size, const float *rgba)
{
	float	s, t;
	int		w, h;

	if (!inv.icons)
	{
		re.DrawGetPicSize (&w, &h, TALENTICONS_PIC);
		inv.icons = (w > 0 && vre.DrawPicRegion) ? 1 : -1;
	}
	if (inv.icons < 0 || cell < 0)
		return false;

	s = (float)(cell % TALENTICONS_COLS * TALENTICONS_CELL) / TALENTICONS_WIDTH;
	t = (float)(cell / TALENTICONS_COLS * TALENTICONS_CELL) / TALENTICONS_HEIGHT;
	SCR_PicRegion ((float)x, (float)y, (float)size, (float)size, s, t,
		s + (float)TALENTICONS_CELL / TALENTICONS_WIDTH, t + (float)TALENTICONS_CELL / TALENTICONS_HEIGHT,
		rgba, TALENTICONS_PIC);
	return true;
}

// out = rgb * k, with alpha a
static void SCR_TreeColor (float *out, const float *rgb, float k, float a)
{
	out[0] = rgb[0] * k;
	out[1] = rgb[1] * k;
	out[2] = rgb[2] * k;
	out[3] = a;
}

// a soft ring around x,y,size: three borders fading out, alpha at the brightest
static void SCR_TreeHalo (int x, int y, int size, int scale, const float *rgb, float alpha)
{
	float	ring[4];
	int		i, d;

	for (i = 0; i < 3; i++)
	{
		d = 1 + i * scale;
		SCR_TreeColor (ring, rgb, 1.0f, alpha * (0.90f - 0.32f * i));
		SCR_InvBorder (x - d, y - d, size + 2 * d, size + 2 * d, scale, ring);
	}
}

// the part of a link's path from x0,y0 to x1,y1 (across or down), t wide around it
static void SCR_TreeSegment (int x0, int y0, int x1, int y1, int t, int grow, const float *color)
{
	int	x = (x0 < x1) ? x0 : x1;
	int	y = (y0 < y1) ? y0 : y1;

	SCR_FillRGBA (x - t / 2 - grow, y - t / 2 - grow, abs (x1 - x0) + t + 2 * grow, abs (y1 - y0) + t + 2 * grow,
		color, NULL, -1);
}

// from under the parent's pips to the top of the child's stone: straight down in the same
// column, else down, across halfway to the child's tier and down into it, ending in an arrow
// head. Once the parent has a point it is gold, with a spark running down it now and then.
static void SCR_TreeLink (const treecell_t *parent, const treecell_t *child, int left, int top, int scale)
{
	static const float	edge[4] = {0.0f, 0.0f, 0.0f, 0.80f};
	static const float	lit[4] = {0.78f, 0.58f, 0.22f, 1.0f};
	static const float	lit_core[4] = {1.0f, 0.86f, 0.48f, 1.0f};
	static const float	dark[4] = {0.20f, 0.19f, 0.17f, 1.0f};
	static const float	dark_core[4] = {0.30f, 0.29f, 0.26f, 1.0f};
	static const float	spark[4] = {1.0f, 0.97f, 0.84f, 0.95f};
	qboolean			on = (parent->level > 0);
	int					t = 3 * scale, x[4], y[4], n, i, w, len, at, from, to, a, b, cx, cy;
	unsigned			phase;

	// the corners of the path, the last one where the arrow head starts
	x[0] = left + (tree_col_x[parent->col] + TREE_NODE / 2) * scale;
	y[0] = top + (tree_row_y[parent->row] + tree_node + 3) * scale;
	cx = left + (tree_col_x[child->col] + TREE_NODE / 2) * scale;
	cy = top + (tree_row_y[child->row] - 3) * scale;
	n = 0;
	if (parent->col != child->col)
	{
		x[1] = x[0];
		x[2] = cx;
		y[1] = y[2] = (y[0] + cy) / 2;
		n = 2;
	}
	n++;
	x[n] = cx;
	y[n] = cy;

	for (i = 0; i < n; i++)
		SCR_TreeSegment (x[i], y[i], x[i + 1], y[i + 1], t, 1, edge);
	for (i = 0; i < n; i++)
		SCR_TreeSegment (x[i], y[i], x[i + 1], y[i + 1], t, 0, on ? lit : dark);
	for (i = 0; i < n; i++)
		SCR_TreeSegment (x[i], y[i], x[i + 1], y[i + 1], scale, 0, on ? lit_core : dark_core);

	// the spark: its head at "at" along the path, lower tiers a little later
	if (on)
	{
		for (i = 0, len = 0; i < n; i++)
			len += abs (x[i + 1] - x[i]) + abs (y[i + 1] - y[i]);
		phase = ((unsigned)cls.realtime + 100000u - (unsigned)parent->row * 400u) % TREE_SPARK_TIME;
		at = (int)(phase * 3 / 2 * (unsigned)(len + TREE_SPARK * scale) / TREE_SPARK_TIME);
		for (i = 0, from = 0; i < n && at <= len + TREE_SPARK * scale; i++, from = to)
		{
			to = from + abs (x[i + 1] - x[i]) + abs (y[i + 1] - y[i]);
			a = (at - TREE_SPARK * scale > from) ? at - TREE_SPARK * scale : from;
			b = (at < to) ? at : to;
			if (a >= b)
				continue;
			if (x[i] == x[i + 1])
				SCR_TreeSegment (x[i], y[i] + (y[i + 1] > y[i] ? a - from : from - a), x[i],
					y[i] + (y[i + 1] > y[i] ? b - from : from - b), t, 0, spark);
			else
				SCR_TreeSegment (x[i] + (x[i + 1] > x[i] ? a - from : from - a), y[i],
					x[i] + (x[i + 1] > x[i] ? b - from : from - b), y[i], t, 0, spark);
		}
	}

	// arrow head, with the dark edge on its sides and under its tip
	for (i = 0; i < 3; i++)
	{
		w = (5 - 2 * i) * scale;
		SCR_FillRGBA (cx - w / 2 - 1, cy + i * scale, w + 2, scale + (i == 2), edge, NULL, -1);
		SCR_FillRGBA (cx - w / 2, cy + i * scale, w, scale, on ? lit_core : dark_core, NULL, -1);
	}
}

// the ranks under the stone: a pip each, gold up to the level; "level/max" when too many
static void SCR_TreePips (const treecell_t *cell, int x, int y, int scale)
{
	static const float	plate[4] = {0.02f, 0.02f, 0.02f, 0.92f};
	static const float	rim[4] = {0.42f, 0.35f, 0.22f, 1.0f};
	static const float	pip_on_top[4] = {1.0f, 0.86f, 0.45f, 1.0f};
	static const float	pip_on_bottom[4] = {0.78f, 0.52f, 0.14f, 1.0f};
	static const float	pip_off[4] = {0.17f, 0.16f, 0.15f, 1.0f};
	char				num[16];
	int					size = tree_node * scale, w, h, px, py, i;

	if (cell->max <= 0)
		return;
	h = 5 * scale;
	py = y + size - 2 * scale;
	if (cell->max > TREE_MAX_PIPS)
	{
		Com_sprintf (num, sizeof(num), "%d/%d", cell->level, cell->max);
		w = ((int)strlen (num) * 8 + 4) * scale;
		h = 10 * scale;
		px = x + (size - w) / 2;
		SCR_InvBorder (px, py, w, h, 1, rim);
		SCR_FillRGBA (px, py, w, h, plate, NULL, 0);
		SCR_InvText (px + 2 * scale, py + scale, scale, num, (cell->level >= cell->max) ? inv_gold : SCR_InvColor ('w'));
		return;
	}

	w = (cell->max * 4 + 1) * scale;
	px = x + (size - w) / 2;
	SCR_InvBorder (px, py, w, h, 1, rim);
	SCR_FillRGBA (px, py, w, h, plate, NULL, 0);
	for (i = 0; i < cell->max; i++)
	{
		if (i < cell->level)
			SCR_FillRGBA (px + (1 + 4 * i) * scale, py + scale, 3 * scale, 3 * scale, pip_on_top, pip_on_bottom, 0xdc);
		else
			SCR_FillRGBA (px + (1 + 4 * i) * scale, py + scale, 3 * scale, 3 * scale, pip_off, NULL, 0);
	}
}

static void SCR_TreeNode (const treecell_t *cell, int x, int y, int scale, const float *tint, int points,
	qboolean selected, qboolean respec)
{
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	static const float	iron_top[4] = {0.30f, 0.29f, 0.27f, 1.0f};
	static const float	iron_bottom[4] = {0.12f, 0.11f, 0.10f, 1.0f};
	static const float	bronze_top[4] = {0.64f, 0.52f, 0.31f, 1.0f};
	static const float	bronze_bottom[4] = {0.27f, 0.20f, 0.10f, 1.0f};
	static const float	gold_top[4] = {1.0f, 0.86f, 0.48f, 1.0f};
	static const float	gold_bottom[4] = {0.58f, 0.40f, 0.12f, 1.0f};
	static const float	gloss_top[4] = {1.0f, 1.0f, 1.0f, 0.12f};
	static const float	gloss_bottom[4] = {1.0f, 1.0f, 1.0f, 0.0f};
	static const float	halo_gold[3] = {1.0f, 0.80f, 0.35f};
	static const float	halo_red[3] = {1.0f, 0.22f, 0.15f};
	static const float	icon_open[4] = {0.74f, 0.73f, 0.70f, 1.0f};
	static const float	icon_locked[4] = {0.34f, 0.33f, 0.31f, 1.0f};
	static const float	icon_maxed[4] = {1.0f, 0.91f, 0.64f, 1.0f};
	static const float	initials_lit[4] = {1.0f, 0.88f, 0.60f, 1.0f};
	qboolean			learned = (cell->level > 0);
	qboolean			maxed = (cell->max > 0 && cell->level >= cell->max);
	qboolean			dim = (cell->locked && !learned);
	float				well[4], glow_top[4], glow_bottom[4], icon[4];
	int					size = tree_node * scale, f = TREE_FRAME * scale, wx, wy, ws;

	// where a point can go, or come out in respec mode
	if (respec ? learned : (!cell->locked && !maxed && points > 0))
		SCR_TreeHalo (x, y, size, scale, respec ? halo_red : halo_gold, 0.40f + 0.60f * SCR_TreePulse ());

	// the frame, lit from above
	SCR_InvBorder (x, y, size, size, 1, outline);
	if (maxed)
		SCR_FillRGBA (x, y, size, size, gold_top, gold_bottom, 0xdc);
	else if (dim)
		SCR_FillRGBA (x, y, size, size, iron_top, iron_bottom, 0x0a);
	else
		SCR_FillRGBA (x, y, size, size, bronze_top, bronze_bottom, 0xde);
	SCR_DrawBevel (x, y, size, size, true);

	// the well: stone of the class's tint, lit from below once learned
	wx = x + f;
	wy = y + f;
	ws = size - 2 * f;
	SCR_InvBorder (wx, wy, ws, ws, 1, outline);
	SCR_TreeColor (well, tint, learned ? 0.62f : (dim ? 0.16f : 0.34f), 1.0f);
	if (dim)
		well[0] = well[1] = well[2] = (well[0] + well[1] + well[2]) / 3;
	if (!SCR_InvStone (wx, wy, ws, ws, well))
		SCR_FillRGBA (wx, wy, ws, ws, well, NULL, 0);
	if (learned)
	{
		SCR_TreeColor (glow_top, tint, 1.0f, 0.0f);
		SCR_TreeColor (glow_bottom, tint, 1.0f, 0.45f);
		SCR_FillRGBA (wx, wy + ws / 3, ws, ws - ws / 3, glow_top, glow_bottom, -1);
	}
	SCR_FillRGBA (wx, wy, ws, ws / 2, gloss_top, gloss_bottom, -1);
	if (selected)
		SCR_InvGlow (wx, wy, ws, ws);
	SCR_DrawBevel (wx, wy, ws, ws, false);

	// the icon: warm white with a little of the tint once learned
	if (maxed)
		memcpy (icon, icon_maxed, sizeof(icon));
	else if (learned)
	{
		icon[0] = 0.80f + 0.20f * tint[0];
		icon[1] = 0.76f + 0.20f * tint[1];
		icon[2] = 0.70f + 0.20f * tint[2];
		icon[3] = 1.0f;
	}
	else
		memcpy (icon, dim ? icon_locked : icon_open, sizeof(icon));
	if (!SCR_TreeIcon (SCR_TalentIconCell (cell->talent), wx, wy, ws, icon))
		SCR_DrawTitleText (x + size / 2, y + 10 * scale, 12 * scale, cell->initials, learned ? initials_lit : icon);

	SCR_TreePips (cell, x, y, scale);

	if (selected)
		SCR_InvSelectFrame (x, y, size, size, scale, respec);
}

// the height of the tiers' plaques: shorter when the tiers are closer than that (six of them)
static int SCR_TreeTierHeight (void)
{
	return tree_band_h - 1 < 28 ? tree_band_h - 1 : 28;
}

// the tier's plaque left of the tree: its numeral, a padlock while locked, over the level it opens at
static void SCR_TreeTier (int row, int level, qboolean open, int x, int y, int scale)
{
	static const char	*numerals[TREE_ROWS] = {"I", "II", "III", "IV", "V", "VI"};
	static const float	numeral_dim[4] = {0.40f, 0.38f, 0.35f, 1.0f};
	static const float	lock[4] = {0.80f, 0.36f, 0.30f, 1.0f};
	static const float	level_open[4] = {0.78f, 0.70f, 0.52f, 1.0f};
	static const float	level_locked[4] = {0.85f, 0.32f, 0.26f, 1.0f};
	char				label[16];
	int					ph = SCR_TreeTierHeight (), w = 46 * scale, h = ph * scale;

	SCR_InvBox (x, y, w, h, scale, false);
	if (open)
		SCR_DrawTitleText (x + w / 2, y + (ph - 23) * scale, 9 * scale, numerals[row], inv_gold);
	else if (!SCR_TreeIcon (TALENTICON_LOCK, x + w / 2 - 7 * scale, y + 2 * scale, 14 * scale, lock))
		SCR_DrawTitleText (x + w / 2, y + (ph - 23) * scale, 9 * scale, numerals[row], numeral_dim);

	Com_sprintf (label, sizeof(label), "Lv %d", level);
	SCR_InvText (x + (w - (int)strlen (label) * 8 * scale) / 2, y + (ph - 11) * scale, scale, label,
		open ? level_open : level_locked);
}

// a talent of a branched tree: its icon in a frame, and right of it its ranks in numbers and pips,
// or the level that opens it. x,y,w,h is its place in the column.
static void SCR_TreeRow (const treecell_t *cell, int x, int y, int w, int h, int scale, const float *tint,
	int level_needed, int points, qboolean selected, qboolean respec)
{
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	static const float	iron[4] = {0.34f, 0.35f, 0.32f, 1.0f};
	static const float	bronze[4] = {0.62f, 0.55f, 0.38f, 1.0f};
	static const float	off_top[4] = {0.10f, 0.11f, 0.13f, 1.0f};
	static const float	off_bottom[4] = {0.05f, 0.05f, 0.07f, 1.0f};
	static const float	icon_off[4] = {0.58f, 0.58f, 0.56f, 1.0f};
	static const float	icon_locked[4] = {0.36f, 0.36f, 0.35f, 1.0f};
	static const float	white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
	static const float	halo_gold[3] = {1.0f, 0.80f, 0.35f};
	static const float	halo_red[3] = {1.0f, 0.22f, 0.15f};
	static const float	lock_color[4] = {0.93f, 0.50f, 0.42f, 1.0f};
	static const float	pip_on[4] = {1.0f, 0.77f, 0.35f, 1.0f};
	static const float	pip_off[4] = {0.22f, 0.22f, 0.20f, 1.0f};
	qboolean			learned = (cell->level > 0), maxed = (cell->max > 0 && cell->level >= cell->max);
	qboolean			locked = (cell->locked && !learned);
	const float			*frame = maxed ? inv_gold : learned ? bronze : iron;
	float				top[4], bottom[4], left_color[4], right_color[4];
	char				text[16];
	int					size = ((h < 32 * scale) ? h - 4 * scale : 28 * scale), ix = x + 5 * scale, iy = y + (h - size) / 2;
	int					tx = ix + size + 5 * scale, i, pips, on, pw;

	if (selected)
		SCR_InvRow (x + scale, y, w - 2 * scale, h, 0, true);
	// where a point can go, or come out in respec mode
	if (respec ? learned : (!cell->locked && !maxed && points > 0))
		SCR_TreeHalo (ix, iy, size, scale, respec ? halo_red : halo_gold, 0.25f + 0.40f * SCR_TreePulse ());

	SCR_InvBorder (ix, iy, size, size, 1, outline);
	if (learned)
	{
		SCR_TreeColor (top, tint, 0.85f, 1.0f);
		SCR_TreeColor (bottom, tint, 0.42f, 1.0f);
		SCR_FillRGBA (ix, iy, size, size, top, bottom, 0);
	}
	else
		SCR_FillRGBA (ix, iy, size, size, off_top, off_bottom, 0);
	memcpy (left_color, frame, sizeof(left_color));
	SCR_InvBorder (ix + scale, iy + scale, size - 2 * scale, size - 2 * scale, scale, left_color);
	if (!SCR_TreeIcon (SCR_TalentIconCell (cell->talent), ix + 2 * scale, iy + 2 * scale, size - 4 * scale, size - 4 * scale > 0
		? (learned ? white : locked ? icon_locked : icon_off) : white))
		SCR_InvText (ix + (size - (int)strlen (cell->initials) * 8 * scale) / 2, iy + (size - 8 * scale) / 2, scale,
			cell->initials, learned ? white : icon_off);

	// the character's level first: the points only matter once it is there
	if (locked && level_needed > 0)
	{
		Com_sprintf (text, sizeof(text), "Lv %d", level_needed);
		SCR_InvText (tx, y + (h - 8 * scale) / 2, scale, text, lock_color);
	}
	else
	{
		Com_sprintf (text, sizeof(text), "%d/%d", cell->level, cell->max);
		memcpy (right_color, maxed ? inv_gold : learned ? SCR_InvColor ('w') : SCR_InvColor ('g'), sizeof(right_color));
		SCR_InvText (tx, y + (h - 15 * scale) / 2, scale, text, right_color);
		if (locked)
			SCR_TreeIcon (TALENTICON_LOCK, tx + ((int)strlen (text) * 8 + 2) * scale, y + (h - 17 * scale) / 2, 11 * scale, lock_color);
		// a pip a rank, five for the talents with more
		pips = (cell->max > 5) ? 5 : cell->max;
		on = (cell->max > 5) ? (cell->level * 5 + cell->max - 1) / cell->max : cell->level;
		pw = 7 * scale;
		for (i = 0; i < pips; i++)
		{
			SCR_InvBorder (tx + i * (pw + 2 * scale), y + (h + 5 * scale) / 2, pw, 4 * scale, 1, outline);
			SCR_FillRGBA (tx + i * (pw + 2 * scale), y + (h + 5 * scale) / 2, pw, 4 * scale, (i < on) ? pip_on : pip_off, NULL, 0);
		}
	}
	if (selected)
		SCR_InvSelectFrame (x + scale, y, w - 2 * scale, h, scale, respec);
}

// the branched tree (every class's since vrx_client 9's servers): a column a branch, its name and
// the points in it over it
static void SCR_TreeBranches (const treecell_t *cells, int n, char branches[][16], const int *branch_points, const int *levels,
	int mylevel, int rows, int points, int selected, qboolean respec, const float *tint, int left, int top, int scale)
{
	static const float	head_on = 0.42f, head_off = 0.12f;
	static const float	groove[4] = {0.40f, 0.41f, 0.37f, 0.55f};
	static const float	plate_top[4] = {1.0f, 0.79f, 0.36f, 1.0f};
	static const float	plate_bottom[4] = {0.80f, 0.50f, 0.13f, 1.0f};
	static const float	plate_text[4] = {0.08f, 0.05f, 0.0f, 1.0f};
	static const float	branch_off[4] = {0.70f, 0.70f, 0.66f, 1.0f};
	float				band[4];
	char				num[8];
	int					i, x, y, w, h, col_w = 292 * scale / TREE_COLS, len, glyph, room;

	x = left + 14 * scale;
	y = top + 31 * scale;
	SCR_InvBox (x, y, 292 * scale, 174 * scale, scale, false);
	for (i = 0; i < TREE_COLS; i++)
	{
		SCR_TreeColor (band, tint, 1.0f, branch_points[i] > 0 ? head_on : head_off);
		SCR_FillRGBA (x + i * col_w + 1, y + 1, col_w - 2, 15 * scale, band, NULL, -1);
		if (i)
			SCR_FillRGBA (x + i * col_w, y + scale, 1, 172 * scale, groove, NULL, -1);
		Com_sprintf (num, sizeof(num), "%d", branch_points[i]);
		w = ((int)strlen (num) * 8 + 5) * scale;
		SCR_FillRGBA (x + (i + 1) * col_w - w - 3 * scale, y + 3 * scale, w, 11 * scale, plate_top, plate_bottom, 0xdc);
		SCR_InvText (x + (i + 1) * col_w - w, y + 4 * scale + scale / 2, scale, num, plate_text);
		// the name in smaller letters when the points don't leave it the room
		len = (int)strlen (branches[i]);
		room = col_w - w - 10 * scale;
		for (glyph = 8 * scale; glyph > 5 * scale && len * glyph > room; glyph--)
			;
		SCR_InvTextSize (x + i * col_w + 5 * scale, y + (16 * scale - glyph) / 2, glyph, branches[i],
			branch_points[i] > 0 ? SCR_InvColor ('w') : branch_off);
	}

	h = 154 * scale / (rows > 4 ? rows : 4);
	if (h > 36 * scale)
		h = 36 * scale;
	for (i = 0; i < n; i++)
	{
		x = left + 14 * scale + cells[i].col * col_w;
		y = top + 49 * scale + cells[i].row * h;
		SCR_TreeRow (&cells[i], x, y, col_w, h - scale, scale, tint, (mylevel < levels[cells[i].row]) ? levels[cells[i].row] : 0,
			points, i == selected, respec);
		SCR_InvHit (x, y, col_w, h - scale, 0, i);
	}
}

static void SCR_DrawTalentTree (const char **s)
{
	static const float	well_stone[4] = {0.40f, 0.40f, 0.44f, 0.45f};
	static const float	shade_top[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	static const float	shade_bottom[4] = {0.0f, 0.0f, 0.0f, 0.40f};
	static const float	veil[4] = {0.0f, 0.0f, 0.0f, 0.42f};
	static const float	groove_dark[4] = {0.0f, 0.0f, 0.0f, 0.55f};
	static const float	groove_light[4] = {1.0f, 1.0f, 1.0f, 0.06f};
	static const float	crystal_off[4] = {0.42f, 0.42f, 0.42f, 1.0f};
	static const float	label_color[4] = {0.78f, 0.70f, 0.52f, 1.0f};
	static const float	respec_color[4] = {1.0f, 0.40f, 0.32f, 1.0f};
	static const float	branch_off[4] = {0.50f, 0.48f, 0.44f, 1.0f};
	treecell_t			cells[TREE_MAX_CELLS];
	char				title[64], footer[64], tip[MAX_TOKEN_CHARS], token[64], num[16], *f[8];
	char				branches[TREE_COLS][16], label[24];
	float				tint[3], glow_top[4], glow_bottom[4], crystal[4];
	int					selected, respec, count, mylevel, points, levels[TREE_ROWS], scale, left, top, i, n;
	int					rows, x, y, w, h, box_y, box_h, lane, branch_points[TREE_COLS], ay = 0;
	qboolean			branched;

	selected = atoi (COM_Parse (s));
	respec = atoi (COM_Parse (s));
	Q_strncpy (title, COM_Parse (s), sizeof(title)-1);
	Q_strncpy (footer, COM_Parse (s), sizeof(footer)-1);
	for (i = 0; i < 3; i++)
		tint[i] = atoi (COM_Parse (s)) / 255.0f;
	for (i = 0; i < TREE_ROWS; i++)
		levels[i] = (i < TREE_SENT_LEVELS) ? atoi (COM_Parse (s)) : levels[TREE_SENT_LEVELS - 1];
	mylevel = atoi (COM_Parse (s));
	points = atoi (COM_Parse (s));
	for (i = 0, branched = false; i < TREE_COLS; i++)
	{
		Q_strncpy (branches[i], COM_Parse (s), sizeof(branches[i])-1);
		if (branches[i][0])
			branched = true;
		branch_points[i] = 0;
	}
	count = atoi (COM_Parse (s));
	for (i = 0, n = 0, rows = 1; i < count; i++)
	{
		Q_strncpy (token, COM_Parse (s), sizeof(token)-1);
		if (n >= TREE_MAX_CELLS || SCR_InvFields (token, f, 8) < 8)
			continue;
		cells[n].row = atoi (f[0]);
		cells[n].col = atoi (f[1]);
		cells[n].level = atoi (f[2]);
		cells[n].max = atoi (f[3]);
		cells[n].locked = (f[4][0] == 'x');
		cells[n].parent = atoi (f[5]);
		cells[n].talent = atoi (f[6]);
		Q_strncpy (cells[n].initials, f[7], sizeof(cells[n].initials)-1);
		if (cells[n].row < 0 || cells[n].row >= TREE_ROWS || cells[n].col < 0 || cells[n].col >= TREE_COLS)
			continue;
		if (rows <= cells[n].row)
			rows = cells[n].row + 1;
		branch_points[cells[n].col] += cells[n].level;
		n++;
	}
	Q_strncpy (tip, COM_Parse (s), sizeof(tip)-1);
	if (n != count && selected >= n && selected < count)
		selected = -1;

	SCR_InvFrame (INV_KIND_TALENTS, title, selected, count + 1);
	scale = inv.scale;
	left = inv.left;
	top = inv.top;

	if (branched && SCR_InvSteel ())
	{
		SCR_TreeBranches (cells, n, branches, branch_points, levels, mylevel, rows, points, selected, respec, tint, left, top, scale);
		if (respec)
			Q_strncpy (label, footer, sizeof(label)-1);
		else
			Com_sprintf (label, sizeof(label), "Points: %d", points);
		SCR_InvFooter (left + 14 * scale, top + 210 * scale, 160 * scale, scale, label, respec ? respec_color : inv_steel_value);
		SCR_InvButton (left + 244 * scale, top + 210 * scale, 62 * scale, 16 * scale, scale, "Respec", respec, selected, count, true);
		if (selected >= 0 && selected < n && tip[0])
		{
			SCR_InvTooltip (tip, left, top + 49 * scale, INV_WIDTH * scale, 24 * scale, scale, true);
			i = SCR_TalentIconCell (cells[selected].talent);
			if (i >= 0)
				SCR_InvTooltipIcon (INV_TIPICON_TALENT + i, inv_steel_value);
		}
		return;
	}

	box_y = TREE_BOX_Y + (branched ? TREE_BRANCH_H : 0);
	box_h = TREE_BOX_H - (branched ? TREE_BRANCH_H : 0);
	SCR_TreeRows (rows, box_y, box_h);

	// the branches over their columns: the name and the points in it, lit once it has some
	for (i = 0; branched && i < TREE_COLS; i++)
	{
		Com_sprintf (label, sizeof(label), "%s %d", branches[i], branch_points[i]);
		SCR_InvText (left + (tree_col_x[i] + TREE_NODE / 2) * scale - (int)strlen (label) * 4 * scale,
			top + TREE_BOX_Y * scale, scale, label, branch_points[i] > 0 ? inv_gold : branch_off);
	}

	// the tree: a dark well of stone glowing faintly in the class's tint
	x = left + TREE_BOX_X * scale;
	y = top + box_y * scale;
	w = TREE_BOX_W * scale;
	h = box_h * scale;
	SCR_InvBox (x, y, w, h, scale, false);
	SCR_InvStone (x, y, w, h, well_stone);
	SCR_TreeColor (glow_top, tint, 1.0f, 0.16f);
	SCR_TreeColor (glow_bottom, tint, 1.0f, 0.0f);
	SCR_FillRGBA (x, y, w, h / 2, glow_top, glow_bottom, -1);
	SCR_FillRGBA (x, y + h - h / 3, w, h / 3, shade_top, shade_bottom, -1);

	// the tiers: a groove between them, a veil over the ones the character hasn't reached
	for (i = 0; i < rows; i++)
	{
		y = top + tree_band_y[i] * scale;
		if (mylevel < levels[i])
			SCR_FillRGBA (x, y, w, tree_band_h * scale, veil, NULL, -1);
		if (i)
		{
			SCR_FillRGBA (x + 2 * scale, y, w - 4 * scale, scale, groove_dark, NULL, -1);
			SCR_FillRGBA (x + 2 * scale, y + scale, w - 4 * scale, scale, groove_light, NULL, -1);
		}
		SCR_TreeTier (i, levels[i], mylevel >= levels[i], left + 14 * scale,
			top + (tree_row_y[i] + tree_node / 2 - SCR_TreeTierHeight () / 2) * scale, scale);
	}
	// and between the branches
	y = top + box_y * scale;
	for (i = 1; branched && i < TREE_COLS; i++)
	{
		lane = left + (tree_col_x[i - 1] + TREE_NODE + tree_col_x[i]) / 2 * scale;
		SCR_FillRGBA (lane, y + 2 * scale, scale, h - 4 * scale, groove_dark, NULL, -1);
		SCR_FillRGBA (lane + scale, y + 2 * scale, scale, h - 4 * scale, groove_light, NULL, -1);
	}
	SCR_DrawBevel (x, y, w, h, false);

	for (i = 0; i < n; i++)
	{
		if (cells[i].parent >= 0 && cells[i].parent < n)
			SCR_TreeLink (&cells[cells[i].parent], &cells[i], left, top, scale);
	}
	for (i = 0; i < n; i++)
	{
		// centered where a full size stone would be
		x = left + (tree_col_x[cells[i].col] + (TREE_NODE - tree_node) / 2) * scale;
		y = top + tree_row_y[cells[i].row] * scale;
		SCR_TreeNode (&cells[i], x, y, scale, tint, points, i == selected, respec);
		SCR_InvHit (x, y, tree_node * scale, tree_node * scale, 0, i);
		if (i == selected)
			ay = y;
	}

	// the points: a crystal glowing while there are some to spend, how many, and the label
	x = left + 14 * scale;
	y = top + 210 * scale;
	SCR_InvBox (x, y, 220 * scale, 16 * scale, scale, false);
	if (points > 0)
		SCR_TreeColor (crystal, inv_gold, 0.75f + 0.25f * SCR_TreePulse (), 1.0f);
	else
		memcpy (crystal, crystal_off, sizeof(crystal));
	SCR_TreeIcon (TALENTICON_POINTS, x + scale, y, 16 * scale, crystal);
	// Cinzel's digits read as bars at 9 pixels
	Com_sprintf (num, sizeof(num), "%d", points);
	if (scale > 1)
		SCR_DrawTitleText (x + 24 * scale, y + 4 * scale, 9 * scale, num, crystal);
	else
		SCR_InvText (x + 24 - (int)strlen (num) * 4, y + 4, 1, num, crystal);
	SCR_InvText (x + 34 * scale, y + 4 * scale, scale, footer, respec ? respec_color : label_color);
	SCR_InvButton (left + 240 * scale, y, 66 * scale, 16 * scale, scale, "Respec", respec, selected, count, true);

	// beside the panel, over it the tooltip would hide the title or the tree
	if (selected >= 0 && selected < n && tip[0])
		SCR_InvTooltip (tip, left, ay, INV_WIDTH * scale, tree_node * scale, scale, true);
}

/*
================
SCR_DrawAbilityTab

"vskills" (the abilities tab, AbilityTab_Layout in upgrades.c): the category
buttons, a page of abilities with their level as a bar and in numbers (what
the runes add in blue, "+n"), the ability points, the page buttons and respec. The tooltip goes beside the
panel, the list fills it across. From vrx_client 25 a row's flags end in the ability's id: its
icon goes before the name and the key that uses it after, as on the action bar.
================
*/
#define SKILL_MAX_ROWS		12
#define SKILL_ROW_Y			50
#define SKILL_ROW_H			12

static int SCR_DrawKeycap (int right, int y, int scale, const char *text, qboolean waiting);
// the look of an ability from the action bar's tables, which come further down
static qboolean SCR_AbilityLook (int id, int *cell, char *key);

// the icon of ability id at x,y: its square of the action bar, or the flat one of a passive in the
// colors of what it is for; false without one. bright darkens it while there are no points in it.
static qboolean SCR_DrawAbilityIcon (int id, int x, int y, int size, float bright)
{
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	float				rgba[4];
	int					i, cell;

	if (SCR_AbilityLook (id, &cell, NULL) && SCR_AbilityIcon (cell, x, y, size, bright))
	{
		SCR_InvBorder (x, y, size, size, 1, outline);
		return true;
	}
	SCR_TreeColor (rgba, inv_steel_text, bright, 1.0f);
	for (i = 0; i < (int)(sizeof(abilityglyphs) / sizeof(abilityglyphs[0])); i++)
	{
		if (abilityglyphs[i].talent == id)
			return SCR_TreeIcon (abilityglyphs[i].cell, x, y, size, rgba);
	}
	return false;
}

// the same as the icon of the tooltip just set
static void SCR_AbilityTipIcon (int id)
{
	int	i, cell;

	if (SCR_AbilityLook (id, &cell, NULL))
	{
		SCR_InvTooltipIcon (INV_TIPICON_ABILITY + cell, inv_steel_text);
		return;
	}
	for (i = 0; i < (int)(sizeof(abilityglyphs) / sizeof(abilityglyphs[0])); i++)
	{
		if (abilityglyphs[i].talent == id)
			SCR_InvTooltipIcon (INV_TIPICON_TALENT + abilityglyphs[i].cell, inv_steel_text);
	}
}

static void SCR_DrawAbilityTab (const char **s)
{
	static const char	*categories[] = {"Class", "General", "Passive", "Swap"};
	static const float	points_color[4] = {0.90f, 0.78f, 0.45f, 1.0f};
	static const float	name_zero[4] = {0.70f, 0.70f, 0.66f, 1.0f};
	char				title[64], footer[64], tip[MAX_TOKEN_CHARS], token[64], text[48], *f[5];
	int					selected, respec, mask, category, page, pages, count, scale, left, top, i, n, x, y;
	int					level, max, bonus, rows = 0, ay = 0, name_x;
	char				key[8];
	struct
	{
		char		name[32];
		int			level, max, current;
		int			id;			// -1 from the games that don't send it
		qboolean	runed;
	}					list[SKILL_MAX_ROWS];

	selected = atoi (COM_Parse (s));
	respec = atoi (COM_Parse (s));
	Q_strncpy (title, COM_Parse (s), sizeof(title)-1);
	Q_strncpy (footer, COM_Parse (s), sizeof(footer)-1);
	mask = atoi (COM_Parse (s));
	category = atoi (COM_Parse (s));
	page = atoi (COM_Parse (s));
	pages = atoi (COM_Parse (s));
	count = atoi (COM_Parse (s));
	for (i = 0; i < count; i++)
	{
		Q_strncpy (token, COM_Parse (s), sizeof(token)-1);
		if (rows >= SKILL_MAX_ROWS || SCR_InvFields (token, f, 5) < 5)
			continue;
		Q_strncpy (list[rows].name, f[0], sizeof(list[rows].name)-1);
		list[rows].level = atoi (f[1]);
		list[rows].max = atoi (f[2]);
		list[rows].current = atoi (f[3]);
		list[rows].runed = (f[4][0] == 'r');
		list[rows].id = (f[4][0] && f[4][1]) ? atoi (f[4] + 1) : -1;
		rows++;
	}
	Q_strncpy (tip, COM_Parse (s), sizeof(tip)-1);

	SCR_InvFrame (INV_KIND_ABILITIES, title, selected, count + 7);
	scale = inv.scale;
	left = inv.left;
	top = inv.top;

	// the categories across the top
	for (i = 0, n = 0; i < 4; i++)
	{
		if (!(mask & (1 << i)))
			continue;
		SCR_InvButton (left + (14 + n++ * 74) * scale, top + 31 * scale, 70 * scale, 13 * scale, scale, categories[i],
			i == category, selected, count + i, false);
	}

	SCR_InvBox (left + 14 * scale, top + (SKILL_ROW_Y - 2) * scale, 292 * scale, (SKILL_MAX_ROWS * SKILL_ROW_H + 4) * scale,
		scale, false);
	for (i = 0; i < rows; i++)
	{
		x = left + 14 * scale;
		y = top + (SKILL_ROW_Y + i * SKILL_ROW_H) * scale;
		level = list[i].level;
		max = list[i].max;
		SCR_InvRow (x, y, 292 * scale, SKILL_ROW_H * scale, i, i == selected);
		SCR_InvHit (x, y, 292 * scale, SKILL_ROW_H * scale, 0, i);

		bonus = list[i].current - level;

		// its icon, and the key that uses it on a keycap
		name_x = x + 5 * scale;
		if (list[i].id >= 0)
		{
			SCR_DrawAbilityIcon (list[i].id, x + 4 * scale, y + scale / 2 + 1, (SKILL_ROW_H - 1) * scale - 1,
				(level > 0 || bonus > 0) ? 1.0f : 0.55f);
			name_x = x + 19 * scale;
			if (SCR_AbilityLook (list[i].id, NULL, key) && key[0] && (int)strlen (list[i].name) * 8 <= 112)
				SCR_DrawKeycap (x + 151 * scale, y + scale / 2, scale, key, false);
		}

		// the points put in, and after them in blue what the runes add (all of it for the
		// abilities only a rune gives)
		SCR_InvText (name_x, y + 2 * scale, scale, list[i].name,
			list[i].runed ? inv_rune : (level >= max && max > 0) ? inv_gold
			: level > 0 ? SCR_InvColor ('w') : name_zero);
		SCR_InvBarBonus (x + 154 * scale, y + 4 * scale, 60 * scale, 4 * scale, level, bonus, max);
		Com_sprintf (text, sizeof(text), "%d/%d", level, max);
		SCR_InvText (x + (258 - (int)strlen (text) * 8) * scale, y + 2 * scale, scale, text,
			(level >= max && max > 0) ? inv_gold : SCR_InvColor ('w'));
		SCR_InvBonusText (x + 262 * scale, y + 2 * scale, scale, bonus);

		if (i == selected)
		{
			SCR_InvSelectFrame (x, y, 292 * scale, SKILL_ROW_H * scale, scale, respec);
			ay = y;
		}
	}

	// points, pages and respec
	y = top + 208 * scale;
	if (rows && list[0].id >= 0)
	{
		// a game that has the undo button (SCR_DrawUndo), between the pages and respec
		footer[0] = 0;
		Com_sprintf (footer, sizeof(footer), "Points: %d", SCR_TabPoints (1));
		SCR_InvFooter (left + 14 * scale, y, 94 * scale, scale, footer, points_color);
		x = left + 112 * scale;
	}
	else
	{
		SCR_InvFooter (left + 14 * scale, y, 156 * scale, scale, footer, points_color);
		x = left + 174 * scale;
	}
	if (pages > 1)
	{
		SCR_InvButton (x, y, 14 * scale, 16 * scale, scale, "<", false, selected, count + 4, false);
		Com_sprintf (text, sizeof(text), "%d/%d", page + 1, pages);
		SCR_InvText (x + (32 - (int)strlen (text) * 4) * scale, y + 4 * scale, scale, text, SCR_InvColor ('w'));
		SCR_InvButton (x + 50 * scale, y, 14 * scale, 16 * scale, scale, ">", false, selected, count + 5, false);
		// the wheel turns them too
		inv.page_prev = (page > 0) ? count + 4 : -1;
		inv.page_next = (page < pages - 1) ? count + 5 : -1;
	}
	SCR_InvButton (left + 244 * scale, y, 62 * scale, 16 * scale, scale, "Respec", respec, selected, count + 6, true);

	if (selected >= 0 && selected < rows && tip[0])
	{
		SCR_InvTooltip (tip, left, ay, INV_WIDTH * scale, SKILL_ROW_H * scale, scale, true);
		if (list[selected].id >= 0)
			SCR_AbilityTipIcon (list[selected].id);
	}
}

/*
================
SCR_DrawUndo

"vundo count selected" after the tabs (Panel_Finish in menu_panel.c, vrx_client 25): the button
that takes back the last of the count points put in since the panel opened, left of respec on the
tabs points go into.
================
*/
static void SCR_DrawUndo (const char **s)
{
	char	label[16];
	int		count, selected, scale, x, y;

	count = atoi (COM_Parse (s));
	selected = atoi (COM_Parse (s));
	if (inv.framed != cls.realtime)
		return;

	scale = inv.scale;
	x = inv.left + 180 * scale;
	y = inv.top + ((inv.kind == INV_KIND_ABILITIES) ? 208 : 210) * scale;
	Com_sprintf (label, sizeof(label), count ? "Undo %d" : "Undo", count > 99 ? 99 : count);
	SCR_InvButton (x, y, 60 * scale, 16 * scale, scale, label, false, selected ? 0 : -1, 0, false);
	// the button is of the third space, not of the panel's elements
	inv.hits[inv.num_hits - 1].space = 3;
}

/*
================
SCR_DrawBindsTab

"vbinds" (the key binds tab, vrx_client 19, BindsTab_Layout in
menu/binds_tab.c): the abilities and talents the player can use by a command,
each with the keys of the client's own bindings that run it, as keycaps.
Enter or a click on one has the game send back "vbindkey command name": the
next key pressed gets that command (SCR_BindKeyEvent), Escape cancels and
Backspace or Del clears its keys. A key that runs something else has to be
pressed twice. The command keeps one key: its other keys come free.
================
*/
#define BINDS_MAX_ROWS		12
#define BINDS_ROW_Y			34
#define BINDS_ROW_H			14
#define BINDS_KEYS			2		// keycaps on a row at most
#define BINDS_CAPTURE_MS	15000	// the capture gives up after this
#define BINDS_NOTICE_MS		4000	// what the last key did stays in the footer this long

void CL_WriteConfiguration (void);

static struct
{
	char		command[64];	// what the next key gets, "" none
	char		name[32];		// of the ability
	uint32		started;
	int			confirm;		// the key running something else pressed once, -1 none
	char		notice[64];		// what the last key did, in the footer
	const float	*notice_color;
	uint32		notice_time;
} bindcap;

// a command lowercased and with single spaces, without a leading "cmd": how bindings run it
static void SCR_BindNormalize (const char *in, int len, char *out, int size)
{
	qboolean	space = false;
	int			n = 0;

	while (len > 0 && (*in == ' ' || *in == '\t'))
	{
		in++;
		len--;
	}
	if (len >= 4 && !Q_strncasecmp (in, "cmd ", 4))
	{
		in += 4;
		len -= 4;
	}
	for (; len > 0 && n < size - 2; in++, len--)
	{
		if (*in == ' ' || *in == '\t')
		{
			space = (n > 0);
			continue;
		}
		if (space)
			out[n++] = ' ';
		space = false;
		out[n++] = (*in >= 'A' && *in <= 'Z') ? *in + 'a' - 'A' : *in;
	}
	out[n] = 0;
}

// binding runs command, alone or among the commands it chains with ';'
static qboolean SCR_BindingRuns (const char *binding, const char *command)
{
	char		want[64], part[64];
	const char	*end;

	if (!binding || !binding[0] || !command[0])
		return false;
	SCR_BindNormalize (command, (int)strlen (command), want, sizeof(want));
	for (;;)
	{
		end = strchr (binding, ';');
		SCR_BindNormalize (binding, end ? (int)(end - binding) : (int)strlen (binding), part, sizeof(part));
		if (!strcmp (part, want))
			return true;
		if (!end)
			return false;
		binding = end + 1;
	}
}

// the keys that run command, at most max
static int SCR_BindKeysOf (const char *command, int *keys, int max)
{
	int	i, n = 0;

	for (i = 1; i < 256 && n < max; i++)
	{
		if (SCR_BindingRuns (keybindings[i], command))
			keys[n++] = i;
	}
	return n;
}

// frees every key that runs command; returns how many did
static int SCR_BindClear (const char *command, int except)
{
	int	i, n = 0;

	for (i = 1; i < 256; i++)
	{
		if (i != except && SCR_BindingRuns (keybindings[i], command))
		{
			Key_SetBinding (i, "");
			n++;
		}
	}
	return n;
}

// the name of key on a keycap: in capitals, the long ones shorter
static void SCR_BindKeyName (int key, char *out, int size)
{
	static const char	*names[][2] =
	{
		{"MWHEELUP", "WHL UP"}, {"MWHEELDOWN", "WHL DN"}, {"UPARROW", "UP"}, {"DOWNARROW", "DOWN"},
		{"LEFTARROW", "LEFT"}, {"RIGHTARROW", "RIGHT"}, {"BACKSPACE", "BKSP"}, {"KP_LEFTARROW", "KP_4"},
		{"KP_RIGHTARROW", "KP_6"}, {"KP_UPARROW", "KP_8"}, {"KP_DOWNARROW", "KP_2"}, {"KP_HOME", "KP_7"},
		{"KP_END", "KP_1"}, {"KP_PGUP", "KP_9"}, {"KP_PGDN", "KP_3"}, {"KP_ENTER", "KP_ENT"}
	};
	const char			*name = Key_KeynumToString (key);
	int					i;

	for (i = 0; i < (int)(sizeof(names) / sizeof(names[0])); i++)
	{
		if (!strcmp (name, names[i][0]))
		{
			name = names[i][1];
			break;
		}
	}
	for (i = 0; name[i] && i < size - 1 && i < 8; i++)
		out[i] = (name[i] >= 'a' && name[i] <= 'z') ? name[i] + 'A' - 'a' : name[i];
	out[i] = 0;
}

// the notice just written, shown in color from now
static void SCR_BindNotice (const float *color)
{
	bindcap.notice_color = color;
	bindcap.notice_time = cls.realtime;
}

// "vbindkey command name", sent by the game for the ability picked on the tab
static void SCR_BindKey_f (void)
{
	const char	*command = Cmd_Argv (1);

	// a command of the game's: nothing that would chain other commands into the binding
	if (Cmd_Argc () < 2 || !command[0] || strlen (command) >= sizeof(bindcap.command) - 4
		|| strpbrk (command, ";\"\n\r$"))
		return;
	Q_strncpy (bindcap.command, command, sizeof(bindcap.command) - 1);
	Q_strncpy (bindcap.name, Cmd_Argc () > 2 ? Cmd_Argv (2) : command, sizeof(bindcap.name) - 1);
	bindcap.started = cls.realtime;
	bindcap.confirm = -1;
	bindcap.notice[0] = 0;
}

// key goes to the command being bound: its other keys come free
static void SCR_BindSet (int key)
{
	char	binding[80], name[16];

	SCR_BindClear (bindcap.command, key);
	// the command as the game names it ("monster tank", "+hook"): what the client does not know
	// goes to the game by itself, a "cmd" in front of it does not work
	Q_strncpy (binding, bindcap.command, sizeof(binding) - 1);
	Key_SetBinding (key, binding);
	CL_WriteConfiguration ();

	SCR_BindKeyName (key, name, sizeof(name));
	Com_sprintf (bindcap.notice, sizeof(bindcap.notice), "%s: %s", name, bindcap.name);
	SCR_BindNotice (SCR_InvColor ('s'));
	Com_Printf ("%s bound to \"%s\"\n", LOG_CLIENT, Key_KeynumToString (key), binding);
	bindcap.command[0] = 0;
}

// a key went down: true when it went to the ability being bound instead of its binding
qboolean SCR_BindKeyEvent (int key)
{
	char	name[16];

	if (!bindcap.command[0])
		return false;
	// only while the tab is up, for a while
	if (cls.key_dest != key_game || inv.kind != INV_KIND_BINDS || (int)(cls.realtime - inv.framed) > 250
		|| (int)(cls.realtime - bindcap.started) > BINDS_CAPTURE_MS)
	{
		bindcap.command[0] = 0;
		return false;
	}

	switch (key)
	{
	case K_ESCAPE:
		bindcap.command[0] = 0;
		return true;
	// the panel's click: on another ability it picks that one
	case K_MOUSE1:
		bindcap.command[0] = 0;
		return false;
	case K_BACKSPACE:
	case K_DEL:
		if (SCR_BindClear (bindcap.command, -1))
			CL_WriteConfiguration ();
		Com_sprintf (bindcap.notice, sizeof(bindcap.notice), "%s: no key", bindcap.name);
		SCR_BindNotice (SCR_InvColor ('w'));
		bindcap.command[0] = 0;
		return true;
	}

	SCR_BindKeyName (key, name, sizeof(name));
	// the key has it as "cmd monster tank" (how this tab bound it before): the bare command instead
	if (SCR_BindingRuns (keybindings[key], bindcap.command) && !strchr (keybindings[key], ';')
		&& Q_stricmp (keybindings[key], bindcap.command))
	{
		SCR_BindSet (key);
		return true;
	}
	if (SCR_BindingRuns (keybindings[key], bindcap.command))
	{
		Com_sprintf (bindcap.notice, sizeof(bindcap.notice), "%s already does it", name);
		SCR_BindNotice (SCR_InvColor ('w'));
		bindcap.command[0] = 0;
		return true;
	}
	// what else it runs, and again to replace it
	if (keybindings[key] && keybindings[key][0] && key != bindcap.confirm)
	{
		bindcap.confirm = key;
		bindcap.started = cls.realtime;
		Com_sprintf (bindcap.notice, sizeof(bindcap.notice), "%s again? It is %s", name, keybindings[key]);
		SCR_BindNotice (SCR_InvColor ('r'));
		return true;
	}
	SCR_BindSet (key);
	return true;
}

// the ability of command waits for its key
static qboolean SCR_BindCapturing (const char *command)
{
	return bindcap.command[0] && (int)(cls.realtime - bindcap.started) <= BINDS_CAPTURE_MS
		&& !Q_stricmp (bindcap.command, command);
}

// a keycap of text ending at right: gunmetal with a lit foot and the name in gold, amber and
// pulsing while it waits for a key; returns its left
static int SCR_DrawKeycap (int right, int y, int scale, const char *text, qboolean waiting)
{
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	static const float	cap_top[4] = {0.36f, 0.37f, 0.41f, 1.0f};
	static const float	cap_bottom[4] = {0.14f, 0.14f, 0.17f, 1.0f};
	static const float	foot[4] = {1.0f, 0.70f, 0.20f, 0.85f};
	float				hot_top[4] = {0.95f, 0.62f, 0.12f, 1.0f}, hot_bottom[4] = {0.45f, 0.22f, 0.02f, 1.0f};
	int					w = ((int)strlen (text) * 8 + 8) * scale, h = 11 * scale, x = right - w;

	SCR_FillRGBA (x - 1, y - 1, w + 2, h + 2, outline, NULL, -1);
	if (waiting)
	{
		hot_top[3] = hot_bottom[3] = 0.55f + 0.45f * SCR_PointsPulse ();
		SCR_FillRGBA (x, y, w, h, hot_top, hot_bottom, 0xdc);
	}
	else
		SCR_FillRGBA (x, y, w, h, cap_top, cap_bottom, 0x04);
	SCR_DrawBevel (x, y, w, h, true);
	if (!waiting)
		SCR_FillRGBA (x + scale, y + h - scale, w - 2 * scale, scale, foot, NULL, -1);
	SCR_InvText (x + 4 * scale, y + (h - 8 * scale) / 2, scale, text, waiting ? SCR_InvColor ('w') : inv_gold);
	return x;
}

static void SCR_DrawBindsTab (const char **s)
{
	static const float	hint_color[4] = {0.62f, 0.62f, 0.60f, 1.0f};
	static const float	unbound[4] = {0.45f, 0.45f, 0.43f, 1.0f};
	char				title[64], footer[64], tip[MAX_TOKEN_CHARS], token[128], text[48], *f[3];
	int					selected, page, pages, count, scale, left, top, i, k, n, x, y, ky, right, fit;
	int					keys[BINDS_KEYS], rows = 0, ay = 0;
	const char			*status;
	const float			*status_color;
	struct
	{
		char		name[32], command[64];
		char		kind;
	}					list[BINDS_MAX_ROWS];

	selected = atoi (COM_Parse (s));
	Q_strncpy (title, COM_Parse (s), sizeof(title)-1);
	Q_strncpy (footer, COM_Parse (s), sizeof(footer)-1);
	page = atoi (COM_Parse (s));
	pages = atoi (COM_Parse (s));
	count = atoi (COM_Parse (s));
	for (i = 0; i < count; i++)
	{
		Q_strncpy (token, COM_Parse (s), sizeof(token)-1);
		if (rows >= BINDS_MAX_ROWS || SCR_InvFields (token, f, 3) < 3)
			continue;
		Q_strncpy (list[rows].name, f[0], sizeof(list[rows].name)-1);
		list[rows].kind = f[1][0];
		Q_strncpy (list[rows].command, f[2], sizeof(list[rows].command)-1);
		rows++;
	}
	Q_strncpy (tip, COM_Parse (s), sizeof(tip)-1);

	SCR_InvFrame (INV_KIND_BINDS, title, selected, count + 2);
	scale = inv.scale;
	left = inv.left;
	top = inv.top;

	SCR_InvBox (left + 14 * scale, top + (BINDS_ROW_Y - 2) * scale, 292 * scale,
		(BINDS_MAX_ROWS * BINDS_ROW_H + 4) * scale, scale, false);
	if (!rows)
		SCR_InvText (left + (160 - 12 * 8) * scale, top + (BINDS_ROW_Y + 5 * BINDS_ROW_H) * scale, scale,
			"No abilities to bind yet", hint_color);
	for (i = 0; i < rows; i++)
	{
		x = left + 14 * scale;
		y = top + (BINDS_ROW_Y + i * BINDS_ROW_H) * scale;
		SCR_InvRow (x, y, 292 * scale, BINDS_ROW_H * scale, i, i == selected);
		SCR_InvHit (x, y, 292 * scale, BINDS_ROW_H * scale, 0, i);

		// its keys on the right, the newest binding rightmost
		right = x + 288 * scale;
		ky = y + (BINDS_ROW_H - 11) * scale / 2;
		if (SCR_BindCapturing (list[i].command))
			right = SCR_DrawKeycap (right, ky, scale, bindcap.confirm >= 0 ? "AGAIN?" : "PRESS A KEY", true);
		else if ((n = SCR_BindKeysOf (list[i].command, keys, BINDS_KEYS)) == 0)
		{
			right -= 6 * 8 * scale;
			SCR_InvText (right, ky + 2 * scale, scale, "no key", unbound);
		}
		else
		{
			for (k = n - 1; k >= 0; k--)
			{
				SCR_BindKeyName (keys[k], text, sizeof(text));
				right = SCR_DrawKeycap (right, ky, scale, text, false) - 4 * scale;
			}
		}

		// its name, as much as fits left of them: talents in gold, what a rune gives in its blue
		fit = (right - x - 9 * scale) / (8 * scale);
		Q_strncpy (text, list[i].name, sizeof(text)-1);
		if (fit >= 0 && fit < (int)sizeof(text))
			text[fit] = 0;
		SCR_InvText (x + 5 * scale, y + 3 * scale, scale, text,
			list[i].kind == 't' ? inv_gold : list[i].kind == 'r' ? inv_rune : SCR_InvColor ('w'));

		if (i == selected)
		{
			SCR_InvSelectFrame (x, y, 292 * scale, BINDS_ROW_H * scale, scale, false);
			ay = y;
		}
	}

	// how to, or what the last key did, and the pages
	status = footer;
	status_color = hint_color;
	if (bindcap.command[0] && (int)(cls.realtime - bindcap.started) <= BINDS_CAPTURE_MS && bindcap.confirm < 0)
	{
		status = "Esc cancels, Del clears";
		status_color = inv_gold;
	}
	else if (bindcap.notice[0] && (int)(cls.realtime - bindcap.notice_time) <= BINDS_NOTICE_MS)
	{
		status = bindcap.notice;
		status_color = bindcap.notice_color;
	}
	// what fits in the footer
	Q_strncpy (text, status, sizeof(text)-1);
	text[26] = 0;
	y = top + (BINDS_ROW_Y + BINDS_MAX_ROWS * BINDS_ROW_H + 6) * scale;
	SCR_InvFooter (left + 14 * scale, y, 220 * scale, scale, text, status_color);
	if (pages > 1)
	{
		SCR_InvButton (left + 240 * scale, y, 14 * scale, 16 * scale, scale, "<", false, selected, count, false);
		Com_sprintf (text, sizeof(text), "%d/%d", page + 1, pages);
		SCR_InvText (left + (274 - (int)strlen (text) * 4) * scale, y + 4 * scale, scale, text, SCR_InvColor ('w'));
		SCR_InvButton (left + 292 * scale, y, 14 * scale, 16 * scale, scale, ">", false, selected, count + 1, false);
	}

	if (selected >= 0 && selected < rows && tip[0])
		SCR_InvTooltip (tip, left, ay, INV_WIDTH * scale, BINDS_ROW_H * scale, scale, true);
}

/*
================
SCR_DrawWeaponTab

"vweap" (the weapons tab, WeaponTab_Layout in weapon_upgrades.c): the weapons
as a grid of their models with how far each one is upgraded, the one whose
mods are shown marked in blue; under it that weapon turning, its name and its
mods with their levels.
================
*/
#define WEAP_MAX_CELLS		16
#define WEAP_MODS			5
#define WEAP_COLS			8
#define WEAP_CELL			34

static void SCR_DrawWeaponTab (const char **s)
{
	static const float	points_color[4] = {0.90f, 0.78f, 0.45f, 1.0f};
	static const float	current_back[4] = {0.15f, 0.30f, 0.75f, 0.35f};
	static const float	current_edge[4] = {0.35f, 0.55f, 1.0f, 0.90f};
	static const float	grid_line[4] = {0.20f, 0.20f, 0.36f, 1.0f};
	char				title[64], footer[64], name[64], tip[MAX_TOKEN_CHARS], token[MAX_QPATH + 16], text[32], *f[4];
	int					selected, respec, current, count, scale, left, top, i, n, x, y, gx, gy, cols, cell;
	int					ax = 0, ay = 0, aw = 0, ah = 0;
	qboolean			beside = false;
	struct
	{
		char		model[MAX_QPATH];
		int			percent;
	}					cells[WEAP_MAX_CELLS];
	struct
	{
		char		name[32];
		int			level, max, current;
	}					mods[WEAP_MODS];

	selected = atoi (COM_Parse (s));
	respec = atoi (COM_Parse (s));
	Q_strncpy (title, COM_Parse (s), sizeof(title)-1);
	Q_strncpy (footer, COM_Parse (s), sizeof(footer)-1);
	current = atoi (COM_Parse (s));
	Q_strncpy (name, COM_Parse (s), sizeof(name)-1);
	count = atoi (COM_Parse (s));
	for (i = 0, n = 0; i < count; i++)
	{
		Q_strncpy (token, COM_Parse (s), sizeof(token)-1);
		if (n >= WEAP_MAX_CELLS || SCR_InvFields (token, f, 2) < 2)
			continue;
		if (f[0][0] && !strchr (f[0], '.'))
			Com_sprintf (cells[n].model, sizeof(cells[n].model), "models/%s/tris.md2", f[0]);
		else
			Q_strncpy (cells[n].model, f[0], sizeof(cells[n].model)-1);
		cells[n].percent = atoi (f[1]);
		n++;
	}
	for (i = 0; i < WEAP_MODS; i++)
	{
		Q_strncpy (token, COM_Parse (s), sizeof(token)-1);
		mods[i].name[0] = 0;
		mods[i].level = mods[i].max = mods[i].current = 0;
		if (SCR_InvFields (token, f, 4) < 4)
			continue;
		Q_strncpy (mods[i].name, f[0], sizeof(mods[i].name)-1);
		mods[i].level = atoi (f[1]);
		mods[i].max = atoi (f[2]);
		mods[i].current = atoi (f[3]);
	}
	Q_strncpy (tip, COM_Parse (s), sizeof(tip)-1);
	// the grid has the n cells that fit; the mods and the buttons are numbered after all count
	if (current >= n)
		current = -1;

	SCR_InvFrame (INV_KIND_WEAPONS, title, selected, count + WEAP_MODS + 1);
	scale = inv.scale;
	left = inv.left;
	top = inv.top;

	// the grid of weapons
	cell = WEAP_CELL * scale;
	cols = (n < WEAP_COLS) ? n : WEAP_COLS;
	gx = left + (INV_WIDTH * scale - cols * cell) / 2;
	gy = top + 32 * scale;
	if (n)
	{
		SCR_InvBox (gx, gy, cols * cell, ((n + WEAP_COLS - 1) / WEAP_COLS) * cell, scale, true);
		for (i = 1; i < cols; i++)
			SCR_FillRGBA (gx + i * cell, gy, scale, ((n + WEAP_COLS - 1) / WEAP_COLS) * cell, grid_line, NULL, -1);
		for (i = cell; i < ((n + WEAP_COLS - 1) / WEAP_COLS) * cell; i += cell)
			SCR_FillRGBA (gx, gy + i, cols * cell, scale, grid_line, NULL, -1);
	}
	for (i = 0; i < n; i++)
	{
		SCR_InvHit (gx + (i % WEAP_COLS) * cell, gy + (i / WEAP_COLS) * cell, cell, cell, 0, i);
		x = gx + (i % WEAP_COLS) * cell + scale;
		y = gy + (i / WEAP_COLS) * cell + scale;
		if (i == current)
			SCR_FillRGBA (x, y, cell - 2 * scale, cell - 2 * scale, current_back, NULL, -1);
		if (i == selected)
			SCR_InvGlow (x, y, cell - 2 * scale, cell - 2 * scale);
		SCR_DrawItemModel (cells[i].model, x + scale, y + scale, cell - 4 * scale, cell - 4 * scale,
			SCR_InvModelYaw (i == selected), 0);
		Com_sprintf (text, sizeof(text), "%d%%", cells[i].percent);
		SCR_InvText (x + cell - ((int)strlen (text) * 8 + 3) * scale, y + cell - 11 * scale, scale, text,
			(cells[i].percent >= 100) ? inv_gold : SCR_InvColor ('w'));
		if (i == current)
			SCR_InvBorder (x + 1, y + 1, cell - 2 * scale - 2, cell - 2 * scale - 2, 1, current_edge);
		if (i == selected)
		{
			SCR_InvSelectFrame (x, y, cell - 2 * scale, cell - 2 * scale, scale, false);
			ax = x;
			ay = y;
			aw = ah = cell - 2 * scale;
		}
	}

	// the weapon whose mods are shown, its name and its mods
	y = top + 108 * scale;
	SCR_InvBox (left + 14 * scale, y, 82 * scale, 96 * scale, scale, false);
	if (current >= 0)
		SCR_DrawItemModel (cells[current].model, left + 16 * scale, y + 2 * scale, 78 * scale, 92 * scale,
			anglemod (cls.realtime * ITEMMODEL_TURN), 0);
	SCR_DrawTitleText (left + 205 * scale, y + 2 * scale, 10 * scale, name, inv_gold);

	SCR_InvBox (left + 104 * scale, top + 124 * scale, 202 * scale, (WEAP_MODS * 15 + 4) * scale, scale, false);
	for (i = 0; i < WEAP_MODS; i++)
	{
		x = left + 104 * scale;
		y = top + (126 + i * 15) * scale;
		SCR_InvRow (x, y, 202 * scale, 15 * scale, i, count + i == selected);
		SCR_InvHit (x, y, 202 * scale, 15 * scale, 0, count + i);
		SCR_InvText (x + 5 * scale, y + 4 * scale, scale, mods[i].name,
			(mods[i].level >= mods[i].max && mods[i].max > 0) ? inv_gold
			: mods[i].level > 0 ? SCR_InvColor ('w') : SCR_InvColor ('g'));
		// as the abilities: the rune's part in blue after the points put in
		SCR_InvBarBonus (x + 98 * scale, y + 6 * scale, 32 * scale, 4 * scale, mods[i].level,
			mods[i].current - mods[i].level, mods[i].max);
		Com_sprintf (text, sizeof(text), "%d/%d", mods[i].level, mods[i].max);
		SCR_InvText (x + (174 - (int)strlen (text) * 8) * scale, y + 4 * scale, scale, text,
			(mods[i].level >= mods[i].max && mods[i].max > 0) ? inv_gold : SCR_InvColor ('w'));
		SCR_InvBonusText (x + 178 * scale, y + 4 * scale, scale, mods[i].current - mods[i].level);
		if (count + i == selected)
		{
			SCR_InvSelectFrame (x, y, 202 * scale, 15 * scale, scale, respec);
			ax = left;
			ay = y;
			aw = INV_WIDTH * scale;
			ah = 15 * scale;
			beside = true;
		}
	}

	SCR_InvFooter (left + 14 * scale, top + 210 * scale, 160 * scale, scale, footer, points_color);
	SCR_InvButton (left + 244 * scale, top + 210 * scale, 62 * scale, 16 * scale, scale, "Respec", respec,
		selected, count + WEAP_MODS, true);

	if (aw && tip[0])
		SCR_InvTooltip (tip, ax, ay, aw, ah, scale, beside);
}

/*
================
SCR_DrawForgeTab

"vforge" (the Strogg Forge tab, vrx_client 8, ForgeTab_Layout in
strogg_forge.c): the three fragments on holo projectors, gold while the
player has some, with how many and their names; the forge button, alight once
there is one of each; the buttons of what else the forge does; a footer with
the maps forged, the map stash and the orbs. The tooltip goes beside the panel.

"vforge selected title fragment fragment fragment can_forge forges maps max
orbs button... tooltip": selected numbers the fragments from 0, then the forge
button, the buttons and the close button; a fragment is "count:model:name",
the model as in a slot of the inventory.
================
*/
#define FORGE_FRAGMENTS		3
#define FORGE_BUTTONS		6
#define FORGE_CASE_Y		32
#define FORGE_CASE_W		96		// 100 apart
#define FORGE_CASE_H		72
#define FORGE_NAME_H		22		// two lines under the case
#define FORGE_BUTTON_Y		132
#define FORGE_ROW_Y			162		// the buttons, two rows 21 apart
#define FORGE_FOOTER_Y		208

static void SCR_DrawForgeTab (const char **s)
{
	static const float	missing[4] = {0.0f, 0.0f, 0.0f, 0.50f};
	static const float	badge[4] = {0.0f, 0.0f, 0.0f, 0.72f};
	static const float	name_color[4] = {0.86f, 0.80f, 0.66f, 1.0f};
	static const float	none_color[4] = {0.50f, 0.49f, 0.46f, 1.0f};
	static const float	forged_color[4] = {0.90f, 0.78f, 0.45f, 1.0f};
	static const float	orbs_color[4] = {0.88f, 0.45f, 0.92f, 1.0f};
	static const float	stash_color[4] = {0.62f, 0.60f, 0.56f, 1.0f};
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 0.95f};
	static const float	off_top[4] = {0.20f, 0.19f, 0.17f, 1.0f};
	static const float	off_bottom[4] = {0.08f, 0.08f, 0.07f, 1.0f};
	static const float	on_bottom[4] = {0.55f, 0.24f, 0.03f, 1.0f};
	static const float	on_text[4] = {0.14f, 0.06f, 0.0f, 1.0f};
	char				title[64], tip[MAX_TOKEN_CHARS], token[MAX_QPATH + 64], text[48], *f[3], *p;
	char				names[FORGE_FRAGMENTS][32], labels[FORGE_BUTTONS][32];
	invslot_t			frag[FORGE_FRAGMENTS];
	int					counts[FORGE_FRAGMENTS];
	float				on_top[4], glow[4], pulse;
	int					selected, can_forge, forges, maps, max_maps, orbs, scale, left, top, i, len, x, y, w, h;
	int					ay = 0, ah = 0;

	selected = atoi (COM_Parse (s));
	Q_strncpy (title, COM_Parse (s), sizeof(title)-1);
	for (i = 0; i < FORGE_FRAGMENTS; i++)
	{
		memset (&frag[i], 0, sizeof(frag[i]));
		names[i][0] = 0;
		counts[i] = 0;
		Q_strncpy (token, COM_Parse (s), sizeof(token)-1);
		if (SCR_InvFields (token, f, 3) < 3)
			continue;
		counts[i] = atoi (f[0]);
		if (strchr (f[1], '.'))
			Q_strncpy (frag[i].model, f[1], sizeof(frag[i].model)-1);
		else if (f[1][0])
			Com_sprintf (frag[i].model, sizeof(frag[i].model), "models/%s/tris.md2", f[1]);
		frag[i].color = (counts[i] > 0) ? 'u' : 'g';
		Q_strncpy (names[i], f[2], sizeof(names[i])-1);
	}
	can_forge = atoi (COM_Parse (s));
	forges = atoi (COM_Parse (s));
	maps = atoi (COM_Parse (s));
	max_maps = atoi (COM_Parse (s));
	orbs = atoi (COM_Parse (s));
	for (i = 0; i < FORGE_BUTTONS; i++)
		Q_strncpy (labels[i], COM_Parse (s), sizeof(labels[i])-1);
	Q_strncpy (tip, COM_Parse (s), sizeof(tip)-1);

	SCR_InvFrame (INV_KIND_FORGE, title, selected, FORGE_FRAGMENTS + 1 + FORGE_BUTTONS);
	scale = inv.scale;
	left = inv.left;
	top = inv.top;

	// the fragments: dimmed while there are none, the count in the corner, the name under
	for (i = 0; i < FORGE_FRAGMENTS; i++)
	{
		x = left + (12 + i * 100) * scale;
		y = top + FORGE_CASE_Y * scale;
		w = FORGE_CASE_W * scale;
		h = FORGE_CASE_H * scale;
		SCR_InvTipShowcase (&frag[i], x, y, w, h, scale, (i == selected) ? SCR_InvModelYaw (true) : INV_MODEL_YAW);
		if (counts[i] <= 0)
			SCR_FillRGBA (x, y, w, h, missing, NULL, -1);

		Com_sprintf (text, sizeof(text), "x%d", counts[i]);
		len = (int)strlen (text);
		SCR_FillRGBA (x + w - (len * 8 + 6) * scale, y + 3 * scale, (len * 8 + 3) * scale, 10 * scale, badge, NULL, -1);
		SCR_InvText (x + w - (len * 8 + 4) * scale, y + 4 * scale, scale, text, counts[i] > 0 ? inv_gold : none_color);

		// on two lines when it doesn't fit on one
		len = (int)strlen (names[i]);
		p = (len * 8 * scale > w) ? strrchr (names[i], ' ') : NULL;
		if (p)
		{
			*p++ = 0;
			SCR_InvText (x + (w - (int)strlen (names[i]) * 8 * scale) / 2, y + h + 3 * scale, scale, names[i],
				counts[i] > 0 ? name_color : none_color);
			SCR_InvText (x + (w - (int)strlen (p) * 8 * scale) / 2, y + h + 12 * scale, scale, p,
				counts[i] > 0 ? name_color : none_color);
		}
		else
			SCR_InvText (x + (w - len * 8 * scale) / 2, y + h + 7 * scale, scale, names[i],
				counts[i] > 0 ? name_color : none_color);

		SCR_InvHit (x, y, w, h + FORGE_NAME_H * scale, 0, i);
		if (i == selected)
		{
			SCR_InvSelectFrame (x, y, w, h + FORGE_NAME_H * scale, scale, false);
			ay = y;
			ah = h + FORGE_NAME_H * scale;
		}
	}

	// the forge, alight and pulsing once there is one of each
	x = left + 60 * scale;
	y = top + FORGE_BUTTON_Y * scale;
	w = 200 * scale;
	h = 24 * scale;
	if (can_forge)
	{
		pulse = SCR_PointsPulse ();
		on_top[0] = 1.0f;
		on_top[1] = 0.66f + 0.14f * pulse;
		on_top[2] = 0.20f + 0.10f * pulse;
		on_top[3] = 1.0f;
		SCR_TreeColor (glow, on_top, 1.0f, 0.20f + 0.25f * pulse);
		SCR_InvGlowPic (x - 16 * scale, y - 10 * scale, w + 32 * scale, h + 20 * scale, glow);
	}
	SCR_InvBorder (x, y, w, h, 1, outline);
	SCR_FillRGBA (x, y, w, h, can_forge ? on_top : off_top, can_forge ? on_bottom : off_bottom, can_forge ? 0xdc : 0x04);
	SCR_DrawBevel (x, y, w, h, true);
	SCR_DrawTitleText (x + w / 2, y + 7 * scale, 10 * scale, "FORGE MAP", can_forge ? on_text : none_color);
	SCR_InvHit (x, y, w, h, 0, FORGE_FRAGMENTS);
	if (selected == FORGE_FRAGMENTS)
	{
		SCR_InvSelectFrame (x, y, w, h, scale, false);
		ay = y;
		ah = h;
	}

	// what else the forge does
	for (i = 0; i < FORGE_BUTTONS; i++)
	{
		x = left + (12 + (i % 3) * 100) * scale;
		y = top + (FORGE_ROW_Y + (i / 3) * 21) * scale;
		SCR_InvButton (x, y, FORGE_CASE_W * scale, 17 * scale, scale, labels[i], false, selected, FORGE_FRAGMENTS + 1 + i,
			false);
		if (selected == FORGE_FRAGMENTS + 1 + i)
		{
			ay = y;
			ah = 17 * scale;
		}
	}

	// the maps forged, the map stash and the orbs
	x = left + 12 * scale;
	y = top + FORGE_FOOTER_Y * scale;
	Com_sprintf (text, sizeof(text), "Forged: %d", forges);
	SCR_InvFooter (x, y, 296 * scale, scale, text, forged_color);
	Com_sprintf (text, sizeof(text), "%d/%d", maps, max_maps);
	x = SCR_InvAmount (left + 160 * scale, y, scale, TALENTICON_STASH, "Maps", text, stash_color);
	Com_sprintf (text, sizeof(text), "%d", orbs);
	SCR_InvAmount (x, y, scale, TALENTICON_ORBS, "Orbs", text, orbs_color);

	if (ah && tip[0])
		SCR_InvTooltip (tip, left, ay, INV_WIDTH * scale, ah, scale, true);
}

/*
================
SCR_DrawCharacterTab

"vchar" (the character tab, vrx_client 9, CharacterTab_Layout in p_menu.c):
the character sheet, as in Diablo II: the player's body in the aura of its
class over the plate with its class and level, its stats beside it, the
experience of the level as a bar under them, the buttons of what the general
menu had besides the tabs, and a footer with the respawn weapon and the
version. The tooltip goes beside the panel.

"vchar selected name class level r g b progress range stat... button...
footer version tooltip": selected numbers the buttons from 0, then the close
button; r g b is the class's tint (0-255), progress of range the experience of
this level (0 0 at the top level); a stat is "color:label:value", the color
being that of the value; a button is "flags:label", x when it can't be used
(gray).
================
*/
#define CHAR_STATS			8
#define CHAR_BUTTONS		3
#define CHAR_TOP			32
#define CHAR_BODY_W			100
#define CHAR_STATS_X		120
#define CHAR_BOX_H			128
#define CHAR_XP_Y			166
#define CHAR_BUTTON_Y		186
#define CHAR_FOOTER_Y		210

static void SCR_DrawCharacterTab (const char **s)
{
	static const float	head_color[4] = {0.95f, 0.80f, 0.42f, 1.0f};
	static const float	label_color[4] = {0.80f, 0.79f, 0.76f, 1.0f};
	static const float	footer_color[4] = {0.90f, 0.78f, 0.45f, 1.0f};
	static const float	version_color[4] = {0.50f, 0.49f, 0.46f, 1.0f};
	static const float	disabled[4] = {0.0f, 0.0f, 0.0f, 0.55f};
	static const float	disabled_text[4] = {0.45f, 0.44f, 0.41f, 1.0f};
	static const float	steel_line[4] = {0.40f, 0.41f, 0.37f, 0.63f};
	char				title[64], classname[32], tip[MAX_TOKEN_CHARS], token[160], footer[64], version[32];
	char				text[32], *f[3], *colon, after;
	char				stat_labels[CHAR_STATS][24], stat_values[CHAR_STATS][24], colors[CHAR_STATS];
	char				buttons[CHAR_BUTTONS][24];
	qboolean			usable[CHAR_BUTTONS], steel = SCR_InvSteel ();
	float				tint[3], line[4], pad;
	int					selected, level, progress, range, scale, left, top, i, x, y, w, h, len, row, pct, chars;
	int					ay = 0, ah = 0;

	selected = atoi (COM_Parse (s));
	Q_strncpy (title, COM_Parse (s), sizeof(title)-1);
	Q_strncpy (classname, COM_Parse (s), sizeof(classname)-1);
	level = atoi (COM_Parse (s));
	for (i = 0; i < 3; i++)
		tint[i] = atoi (COM_Parse (s)) / 255.0f;
	progress = atoi (COM_Parse (s));
	range = atoi (COM_Parse (s));
	for (i = 0; i < CHAR_STATS; i++)
	{
		stat_labels[i][0] = stat_values[i][0] = 0;
		colors[i] = 'w';
		Q_strncpy (token, COM_Parse (s), sizeof(token)-1);
		if (SCR_InvFields (token, f, 3) < 3)
			continue;
		colors[i] = f[0][0];
		Q_strncpy (stat_labels[i], f[1], sizeof(stat_labels[i])-1);
		Q_strncpy (stat_values[i], f[2], sizeof(stat_values[i])-1);
	}
	for (i = 0; i < CHAR_BUTTONS; i++)
	{
		buttons[i][0] = 0;
		usable[i] = true;
		Q_strncpy (token, COM_Parse (s), sizeof(token)-1);
		if (SCR_InvFields (token, f, 2) < 2)
			continue;
		usable[i] = !strchr (f[0], 'x');
		Q_strncpy (buttons[i], f[1], sizeof(buttons[i])-1);
	}
	Q_strncpy (footer, COM_Parse (s), sizeof(footer)-1);
	Q_strncpy (version, COM_Parse (s), sizeof(version)-1);
	Q_strncpy (tip, COM_Parse (s), sizeof(tip)-1);

	SCR_InvFrame (INV_KIND_CHARACTER, title, selected, CHAR_BUTTONS);
	scale = inv.scale;
	left = inv.left;
	top = inv.top;

	SCR_InvBody (left + 12 * scale, top + CHAR_TOP * scale, CHAR_BODY_W * scale, CHAR_BOX_H * scale, scale, tint,
		classname, level);

	// the stats, as the rune bonuses of the inventory: the stat_labels on the left, the stat_values on the
	// right in their color
	x = left + CHAR_STATS_X * scale;
	y = top + CHAR_TOP * scale;
	w = (INV_WIDTH - 12 - CHAR_STATS_X) * scale;
	h = CHAR_BOX_H * scale;
	SCR_InvBox (x, y, w, h, scale, false);
	SCR_InvText (x + (w - 5 * 8 * scale) / 2, y + 4 * scale, scale, "STATS", steel ? inv_steel_dim : head_color);
	if (steel)
		memcpy (line, steel_line, sizeof(line));
	else
		SCR_TreeColor (line, tint, 1.0f, 0.60f);
	SCR_FillRGBA (x + 6 * scale, y + 15 * scale, w - 12 * scale, scale, line, NULL, -1);
	row = 13 * scale;
	for (i = 0; i < CHAR_STATS; i++)
	{
		y = top + (CHAR_TOP + 19) * scale + i * row;
		SCR_InvRow (x + scale, y - 2 * scale, w - 2 * scale, row, i, false);
		SCR_InvText (x + 5 * scale, y, scale, stat_labels[i], steel ? inv_steel_label : label_color);
		len = (int)strlen (stat_values[i]);
		// the values the game leaves white are amber in the steel look
		SCR_InvText (x + w - 5 * scale - len * 8 * scale, y, scale, stat_values[i],
			(steel && colors[i] == 'w') ? inv_steel_value : SCR_InvColor (colors[i]));
	}

	// the experience of the level: gold up to where it got, full at the top level
	x = left + 12 * scale;
	y = top + CHAR_XP_Y * scale;
	w = (INV_WIDTH - 24) * scale;
	SCR_InvBox (x, y, w, 14 * scale, scale, false);
	SCR_InvText (x + 4 * scale, y + 3 * scale, scale, "XP", steel ? inv_steel_label : head_color);
	if (range > 0)
	{
		pct = (int)((float)progress * 100 / range);
		Com_sprintf (text, sizeof(text), "%d%%", pct > 99 ? 99 : pct);
		SCR_InvBar (x + 24 * scale, y + 4 * scale, w - 68 * scale, 6 * scale, progress, range);
	}
	else
	{
		Q_strncpy (text, "MAX", sizeof(text)-1);
		SCR_InvBar (x + 24 * scale, y + 4 * scale, w - 68 * scale, 6 * scale, 1, 1);
	}
	len = (int)strlen (text);
	SCR_InvText (x + w - (len * 8 + 6) * scale, y + 3 * scale, scale, text,
		steel ? inv_steel_value : (range > 0) ? SCR_InvColor ('w') : inv_gold);

	// what else the general menu had: grayed when it can't be used, the tooltip says why. Each
	// one as wide as its label and the same room round each label, as wide as the others when
	// the labels leave little room.
	for (i = 0, chars = 0; i < CHAR_BUTTONS; i++)
		chars += (int)strlen (buttons[i]);
	pad = (INV_WIDTH - 24 - (CHAR_BUTTONS - 1) * 4 - chars * 8) / (float)CHAR_BUTTONS;
	x = left + 12 * scale;
	for (i = 0; i < CHAR_BUTTONS; i++)
	{
		y = top + CHAR_BUTTON_Y * scale;
		if (pad >= 8)
			w = (int)(((int)strlen (buttons[i]) * 8 + pad) * scale);
		else
			w = (INV_WIDTH - 24 - (CHAR_BUTTONS - 1) * 4) * scale / CHAR_BUTTONS;
		if (i == CHAR_BUTTONS - 1)
			w = left + (INV_WIDTH - 12) * scale - x;
		h = 17 * scale;
		SCR_InvButton (x, y, w, h, scale, usable[i] ? buttons[i] : "", false, selected, i, false);
		if (!usable[i])
		{
			SCR_FillRGBA (x + scale, y + scale, w - 2 * scale, h - 2 * scale, disabled, NULL, -1);
			len = (int)strlen (buttons[i]);
			SCR_InvText (x + (w - len * 8 * scale) / 2, y + (h - 8 * scale) / 2, scale, buttons[i], disabled_text);
			if (selected == i)
				SCR_InvSelectFrame (x, y, w, h, scale, false);
		}
		if (selected == i)
		{
			ay = y;
			ah = h;
		}
		x += w + 4 * scale;
	}

	// the respawn weapon, the version on the right when there's room; in the steel look what is
	// after the colon (the weapon) in amber
	x = left + 12 * scale;
	y = top + CHAR_FOOTER_Y * scale;
	w = (INV_WIDTH - 24) * scale;
	colon = steel ? strchr (footer, ':') : NULL;
	if (colon)
	{
		after = colon[1];
		colon[1] = 0;
		SCR_InvFooter (x, y, w, scale, footer, inv_steel_label);
		colon[1] = after;
		SCR_InvText (x + (4 + (int)(colon + 1 - footer) * 8) * scale, y + 4 * scale, scale, colon + 1, inv_steel_value);
	}
	else
		SCR_InvFooter (x, y, w, scale, footer, footer_color);
	len = (int)strlen (version);
	if (((int)strlen (footer) + len + 3) * 8 * scale < w)
		SCR_InvText (x + w - (len * 8 + 4) * scale, y + 4 * scale, scale, version, version_color);

	if (ah && tip[0])
		SCR_InvTooltip (tip, left, ay, INV_WIDTH * scale, ah, scale, true);
}

/*
================
SCR_DrawHeroTab

"vhero" (the character tab of vrx_client 25, Hero_Layout in menu/panel2.c): the body over its class
and level, what the character is worth in a fight beside it, how much less damage of each kind it
takes as bars up to the cap, the experience of the level and the buttons. All of it can be pointed
at: the pane says where each number comes from.

"vhero selected name class level r g b progress range count stat... resist... button... tooltip":
a stat is "color:label:value", a resist "label:percent", a button "flags:label" (x can't be used).
================
*/
#define HERO_BUTTONS		3
#define HERO_CLOSE			3
#define HERO_STAT			10
#define HERO_RESIST			30
#define HERO_XP				40
#define HERO_MAX_STATS		8
#define HERO_RESISTS		5
#define HERO_CAP			80		// the most a resistance gives (RESILIENCE_MAX_REDUCTION)

static void SCR_DrawHeroTab (const char **s)
{
	static const float	disabled[4] = {0.0f, 0.0f, 0.0f, 0.55f};
	static const float	disabled_text[4] = {0.52f, 0.51f, 0.48f, 1.0f};
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	static const float	track[4] = {0.02f, 0.02f, 0.03f, 1.0f};
	static const float	resist_bottom[4] = {0.30f, 0.38f, 0.74f, 1.0f};
	char				title[64], classname[32], tip[MAX_TOKEN_CHARS], token[96], text[32], *f[3];
	char				labels[HERO_MAX_STATS][24], values[HERO_MAX_STATS][24], colors[HERO_MAX_STATS];
	char				resist_labels[HERO_RESISTS][12], buttons[HERO_BUTTONS][24];
	int					resists[HERO_RESISTS];
	qboolean			usable[HERO_BUTTONS];
	const float			*color;
	float				tint[3];
	int					selected, level, progress, range, count, scale, left, top, i, x, y, w, h, len, row, pct;

	selected = atoi (COM_Parse (s));
	Q_strncpy (title, COM_Parse (s), sizeof(title)-1);
	Q_strncpy (classname, COM_Parse (s), sizeof(classname)-1);
	level = atoi (COM_Parse (s));
	for (i = 0; i < 3; i++)
		tint[i] = atoi (COM_Parse (s)) / 255.0f;
	progress = atoi (COM_Parse (s));
	range = atoi (COM_Parse (s));
	count = atoi (COM_Parse (s));
	for (i = 0; i < count; i++)
	{
		Q_strncpy (token, COM_Parse (s), sizeof(token)-1);
		if (i >= HERO_MAX_STATS)
			continue;
		labels[i][0] = values[i][0] = 0;
		colors[i] = 'w';
		if (SCR_InvFields (token, f, 3) < 3)
			continue;
		colors[i] = f[0][0];
		Q_strncpy (labels[i], f[1], sizeof(labels[i])-1);
		Q_strncpy (values[i], f[2], sizeof(values[i])-1);
	}
	if (count > HERO_MAX_STATS)
		count = HERO_MAX_STATS;
	for (i = 0; i < HERO_RESISTS; i++)
	{
		resist_labels[i][0] = 0;
		resists[i] = 0;
		Q_strncpy (token, COM_Parse (s), sizeof(token)-1);
		if (SCR_InvFields (token, f, 2) < 2)
			continue;
		Q_strncpy (resist_labels[i], f[0], sizeof(resist_labels[i])-1);
		resists[i] = atoi (f[1]);
	}
	for (i = 0; i < HERO_BUTTONS; i++)
	{
		buttons[i][0] = 0;
		usable[i] = true;
		Q_strncpy (token, COM_Parse (s), sizeof(token)-1);
		if (SCR_InvFields (token, f, 2) < 2)
			continue;
		usable[i] = (f[0][0] != 'x');
		Q_strncpy (buttons[i], f[1], sizeof(buttons[i])-1);
	}
	Q_strncpy (tip, COM_Parse (s), sizeof(tip)-1);

	SCR_InvFrame (INV_KIND_HERO, title, selected, HERO_CLOSE);
	scale = inv.scale;
	left = inv.left;
	top = inv.top;

	SCR_InvBody (left + 14 * scale, top + 32 * scale, 92 * scale, 116 * scale, scale, tint, classname, level);

	// what it is worth in a fight
	x = left + 112 * scale;
	y = top + 32 * scale;
	w = 194 * scale;
	SCR_InvBox (x, y, w, 116 * scale, scale, false);
	row = 14 * scale;
	for (i = 0; i < count; i++)
	{
		y = top + 34 * scale + i * row;
		SCR_InvRow (x + 1, y, w - 2, row, i, selected == HERO_STAT + i);
		SCR_InvText (x + 6 * scale, y + 3 * scale, scale, labels[i], inv_steel_text);
		len = (int)strlen (values[i]);
		SCR_InvText (x + w - (len * 8 + 6) * scale, y + 3 * scale, scale, values[i], SCR_InvColor (colors[i]));
		if (selected == HERO_STAT + i)
			SCR_InvSelectFrame (x + 1, y, w - 2, row, scale, false);
		SCR_InvHit (x, y, w, row, 0, HERO_STAT + i);
	}

	// the resistances, a bar up to the cap
	x = left + 14 * scale;
	y = top + 152 * scale;
	SCR_InvBox (x, y, 292 * scale, 36 * scale, scale, false);
	w = 292 * scale / HERO_RESISTS;
	for (i = 0; i < HERO_RESISTS; i++, x += w)
	{
		SCR_InvRow (x + 1, y + 1, w - 2, 36 * scale - 2, 0, selected == HERO_RESIST + i);
		len = (int)strlen (resist_labels[i]);
		SCR_InvText (x + (w - len * 8 * scale) / 2, y + 4 * scale, scale, resist_labels[i],
			(selected == HERO_RESIST + i) ? inv_steel_value : SCR_InvColor ('g'));
		Com_sprintf (text, sizeof(text), "%d%%", resists[i]);
		len = (int)strlen (text);
		SCR_InvText (x + (w - len * 8 * scale) / 2, y + 15 * scale, scale, text, SCR_InvColor ('w'));
		h = 44 * scale;
		SCR_InvBorder (x + (w - h) / 2, y + 27 * scale, h, 4 * scale, 1, outline);
		SCR_FillRGBA (x + (w - h) / 2, y + 27 * scale, h, 4 * scale, track, NULL, 0);
		pct = (resists[i] > HERO_CAP) ? HERO_CAP : resists[i];
		SCR_FillRGBA (x + (w - h) / 2, y + 27 * scale, h * pct / HERO_CAP, 4 * scale, inv_rune, resist_bottom, 0xf1);
		if (selected == HERO_RESIST + i)
			SCR_InvSelectFrame (x + 1, y + 1, w - 2, 36 * scale - 2, scale, false);
		SCR_InvHit (x, y, w, 36 * scale, 0, HERO_RESIST + i);
	}

	// the experience of the level
	x = left + 14 * scale;
	y = top + 192 * scale;
	w = 292 * scale;
	SCR_InvBox (x, y, w, 13 * scale, scale, false);
	color = (selected == HERO_XP) ? inv_steel_value : SCR_InvColor ('g');
	SCR_InvText (x + 5 * scale, y + 3 * scale, scale, "XP", color);
	if (range > 0)
	{
		pct = (int)((float)progress * 100 / range);
		Com_sprintf (text, sizeof(text), "%d%%", pct > 99 ? 99 : pct);
		SCR_InvBar (x + 26 * scale, y + 4 * scale, w - 66 * scale, 5 * scale, progress, range);
	}
	else
	{
		Q_strncpy (text, "MAX", sizeof(text)-1);
		SCR_InvBar (x + 26 * scale, y + 4 * scale, w - 66 * scale, 5 * scale, 1, 1);
	}
	SCR_InvText (x + w - ((int)strlen (text) * 8 + 5) * scale, y + 3 * scale, scale, text, SCR_InvColor ('w'));
	if (selected == HERO_XP)
		SCR_InvSelectFrame (x, y, w, 13 * scale, scale, false);
	SCR_InvHit (x, y, w, 13 * scale, 0, HERO_XP);

	// the buttons
	w = 94 * scale;
	h = 16 * scale;
	y = top + 210 * scale;
	for (i = 0; i < HERO_BUTTONS; i++)
	{
		x = left + (14 + i * 99) * scale;
		SCR_InvButton (x, y, w, h, scale, usable[i] ? buttons[i] : "", false, selected, i, false);
		if (usable[i])
			continue;
		SCR_FillRGBA (x + scale, y + scale, w - 2 * scale, h - 2 * scale, disabled, NULL, -1);
		SCR_InvText (x + (w - (int)strlen (buttons[i]) * 8 * scale) / 2, y + (h - 8 * scale) / 2, scale, buttons[i], disabled_text);
	}

	if (tip[0])
		SCR_InvTooltip (tip, left, top + 32 * scale, INV_WIDTH * scale, 16 * scale, scale, true);
}

/*
================
SCR_DrawStashGrid

"vstash" (the shared stash of vrx_client 25, StashGrid_Layout in menu/panel2.c): the runes of a
category, 40 a page, over the player's own stash; an item goes to the other side with a click or
dragged there. Under them what else the shared stash has, how the runes are sorted, the uniques
alone and the pages, which the wheel turns too.

"vstash selected category uniques sort page pages used room credits orbs fragments maps models
cells own tooltip": models is "renderfx:model|...", a cell "-" or its color, the letter of its
model, flags (c corrupted, x unusable) and the number of its corner, with ',' between them.
================
*/
#define STASH_CELLS			40
#define STASH_COLS			10
#define STASH_CELL_H		26
#define STASH_OWN_MAX		18
#define STASH_EL_OWN		40
#define STASH_EL_CATEGORY	60
#define STASH_EL_SORT		65
#define STASH_EL_UNIQUES	66
#define STASH_EL_PREV		67
#define STASH_EL_NEXT		68
#define STASH_EL_CLOSE		69
#define STASH_MODELS		26

// the cells of list into slots (at most max); returns how many
static int SCR_ParseStashCells (char *list, char *models[], int num_models, invslot_t *slots, int max)
{
	char	*p = list, *next, *model;
	int		n = 0, i;

	for (; *p && n < max; p = next)
	{
		next = strchr (p, ',');
		if (next)
			*next++ = 0;
		else
			next = p + strlen (p);
		memset (&slots[n], 0, sizeof(slots[n]));
		slots[n].equip = -1;
		if (p[0] && p[0] != '-' && p[1])
		{
			slots[n].color = p[0];
			i = p[1] - 'A';
			if (i >= 0 && i < num_models && (model = strchr (models[i], ':')) != NULL)
			{
				slots[n].renderfx = atoi (models[i]);
				if (strchr (model + 1, '.'))
					Q_strncpy (slots[n].model, model + 1, sizeof(slots[n].model)-1);
				else
					Com_sprintf (slots[n].model, sizeof(slots[n].model), "models/%s/tris.md2", model + 1);
			}
			for (p += 2; *p == 'c' || *p == 'x'; p++)
			{
				if (*p == 'c')
					slots[n].corrupted = true;
				else
					slots[n].unusable = true;
			}
			slots[n].corner = atoi (p);
		}
		n++;
	}
	return n;
}

// a cell of the grid: SCR_InvSlot has a number of 8 pixels, too big for these
static void SCR_StashCell (const invslot_t *slot, int x, int y, int w, int h, int scale, qboolean selected)
{
	static const float	navy_top[4] = {0.03f, 0.03f, 0.07f, 0.92f};
	static const float	navy_bottom[4] = {0.06f, 0.06f, 0.14f, 0.92f};
	static const float	unusable[4] = {0.66f, 0.06f, 0.05f, 0.75f};
	static const float	corrupt[4] = {0.90f, 0.30f, 0.85f, 1.0f};
	float				top[4], bottom[4];
	char				num[8];
	int					glyph = 7 * scale;

	SCR_FillRGBA (x, y, w, h, navy_top, navy_bottom, 0);
	SCR_DrawBevel (x, y, w, h, false);
	if (slot->color)
	{
		SCR_TreeColor (top, SCR_InvColor (slot->color), 1.0f, 0.02f);
		SCR_TreeColor (bottom, slot->unusable ? unusable : SCR_InvColor (slot->color), 1.0f, 0.42f);
		SCR_FillRGBA (x + 1, y + h / 3, w - 2, h - h / 3 - 1, top, bottom, -1);
		if (selected)
			SCR_InvGlow (x, y, w, h);
		if (!SCR_DrawItemModel (slot->model, x + scale, y + scale, w - 2 * scale, h - 4 * scale, SCR_InvModelYaw (selected),
			slot->renderfx))
			SCR_InvText (x + (w - 8 * scale) / 2, y + (h - 8 * scale) / 2, scale, "?", SCR_InvColor (slot->color));
		if (slot->corrupted)
			SCR_TreeIcon (TALENTICON_ORBS, x + 1, y + 1, 9 * scale, corrupt);
		if (slot->corner > 0)
		{
			Com_sprintf (num, sizeof(num), "%d", slot->corner);
			SCR_InvTextSize (x + w - (int)strlen (num) * glyph - scale, y + h - glyph - scale, glyph, num, SCR_InvColor ('w'));
		}
	}
	if (selected)
		SCR_InvSelectFrame (x, y, w, h, scale, false);
}

static void SCR_DrawStashGrid (const char **s)
{
	static const char	*categories[] = {"Weapon", "Ability", "Class", "Combo", "Other"};
	static const float	orbs_color[4] = {0.88f, 0.45f, 0.92f, 1.0f};
	static const float	drop_edge[4] = {0.40f, 1.0f, 0.40f, 0.70f};
	static const float	drop_text[4] = {0.49f, 0.86f, 0.45f, 1.0f};
	static const invslot_t	no_slot = {0};
	char				sort[16], modeltext[1024], cells[MAX_TOKEN_CHARS], own[256], tip[MAX_TOKEN_CHARS], text[48];
	char				*models[STASH_MODELS], *p, *next;
	unsigned			credits;
	int					selected, category, uniques, page, pages, used, room, orbs, fragments, maps;
	int					scale, left, top, i, n, num_models = 0, num_own, own_used = 0, x, y, w, h, x2;
	qboolean			from_shared, from_own;

	selected = atoi (COM_Parse (s));
	category = atoi (COM_Parse (s));
	uniques = atoi (COM_Parse (s));
	Q_strncpy (sort, COM_Parse (s), sizeof(sort)-1);
	page = atoi (COM_Parse (s));
	pages = atoi (COM_Parse (s));
	used = atoi (COM_Parse (s));
	room = atoi (COM_Parse (s));
	credits = (unsigned)strtoul (COM_Parse (s), NULL, 10);
	orbs = atoi (COM_Parse (s));
	fragments = atoi (COM_Parse (s));
	maps = atoi (COM_Parse (s));
	Q_strncpy (modeltext, COM_Parse (s), sizeof(modeltext)-1);
	Q_strncpy (cells, COM_Parse (s), sizeof(cells)-1);
	Q_strncpy (own, COM_Parse (s), sizeof(own)-1);
	Q_strncpy (tip, COM_Parse (s), sizeof(tip)-1);

	for (p = modeltext; *p && num_models < STASH_MODELS; p = next)
	{
		next = strchr (p, '|');
		if (next)
			*next++ = 0;
		else
			next = p + strlen (p);
		models[num_models++] = p;
	}
	memset (inv.slots, 0, sizeof(inv.slots));
	SCR_ParseStashCells (cells, models, num_models, inv.slots, STASH_CELLS);
	num_own = SCR_ParseStashCells (own, models, num_models, &inv.slots[STASH_EL_OWN], STASH_OWN_MAX);

	SCR_InvFrame (INV_KIND_STASH, "Shared Stash", selected, STASH_EL_CLOSE);
	inv.num_slots = STASH_EL_OWN + num_own;
	inv.drag_own = STASH_EL_OWN;
	scale = inv.scale;
	left = inv.left;
	top = inv.top;
	from_shared = inv.dragging && inv.press_index < STASH_EL_OWN;
	from_own = inv.dragging && inv.press_index >= STASH_EL_OWN;

	// the kinds of runes, and the rest
	for (i = 0; i < 5; i++)
	{
		x = left + 14 * scale + i * 293 * scale / 5;
		SCR_InvButton (x, top + 30 * scale, 57 * scale, 14 * scale, scale, "", i == category, selected, STASH_EL_CATEGORY + i, false);
		n = (int)strlen (categories[i]) * 7 * scale;
		SCR_InvTextSize (x + (57 * scale - n) / 2, top + 33 * scale + scale / 2, 7 * scale, categories[i],
			(i == category || selected == STASH_EL_CATEGORY + i) ? inv_steel_value : inv_steel_text);
	}

	// the shared runes
	x = left + 14 * scale;
	y = top + 47 * scale;
	h = STASH_CELL_H * scale;
	SCR_InvBox (x, y, 292 * scale, 4 * h, scale, false);
	for (i = 0; i < STASH_CELLS; i++)
	{
		x = left + 14 * scale + (i % STASH_COLS) * 292 * scale / STASH_COLS;
		x2 = left + 14 * scale + (i % STASH_COLS + 1) * 292 * scale / STASH_COLS;
		w = x2 - x;
		SCR_StashCell ((inv.dragging && i == inv.press_index) ? &no_slot : &inv.slots[i], x, y + (i / STASH_COLS) * h, w, h, scale,
			i == selected);
		SCR_InvHit (x, y + (i / STASH_COLS) * h, w, h, 0, i);
	}
	if (from_own)
		SCR_InvBorder (left + 14 * scale, y, 292 * scale, 4 * h, scale, drop_edge);

	// the player's own
	for (i = 0; i < num_own; i++)
		own_used += (inv.slots[STASH_EL_OWN + i].color != 0);
	y = top + 155 * scale;
	Com_sprintf (text, sizeof(text), "Your stash %d/%d", own_used, num_own);
	SCR_InvText (left + 14 * scale, y, scale, text, SCR_InvColor ('w'));
	if (inv.dragging)
		SCR_InvText (left + (306 - 9 * 8) * scale, y, scale, from_own ? "drop over" : "drop here", drop_text);
	y = top + 166 * scale;
	h = 21 * scale;
	SCR_InvBox (left + 14 * scale, y, 292 * scale, h, scale, false);
	for (i = 0; i < num_own; i++)
	{
		x = left + 14 * scale + i * 292 * scale / num_own;
		x2 = left + 14 * scale + (i + 1) * 292 * scale / num_own;
		SCR_StashCell ((inv.dragging && STASH_EL_OWN + i == inv.press_index) ? &no_slot : &inv.slots[STASH_EL_OWN + i], x, y, x2 - x, h,
			scale, STASH_EL_OWN + i == selected);
		SCR_InvHit (x, y, x2 - x, h, 0, STASH_EL_OWN + i);
	}
	if (from_shared)
		SCR_InvBorder (left + 14 * scale, y, 292 * scale, h, scale, drop_edge);

	// what the shared stash has: the runes of the category, the orbs, the fragments and the maps;
	// the credits are the player's
	x = left + 14 * scale;
	y = top + 190 * scale;
	SCR_InvBox (x, y, 292 * scale, 15 * scale, scale, false);
	Com_sprintf (text, sizeof(text), "%d/%d", used, room);
	x = SCR_InvAmount (x + 3 * scale, y - scale / 2, scale, TALENTICON_STASH, "Runes", text, SCR_InvColor ('w'));
	Com_sprintf (text, sizeof(text), "%d", orbs);
	x = SCR_InvAmount (x - 3 * scale, y - scale / 2, scale, TALENTICON_ORBS, "Orbs", text, orbs_color);
	Com_sprintf (text, sizeof(text), "%d", fragments);
	x = SCR_InvAmount (x - 3 * scale, y - scale / 2, scale, TALENTICON_FORGE, "Frag", text, inv_steel_text);
	Com_sprintf (text, sizeof(text), "%d", maps);
	SCR_InvAmount (x - 3 * scale, y - scale / 2, scale, TALENTICON_WAVE, "Maps", text, inv_steel_text);
	SCR_InvShortAmount (credits, text, sizeof(text));
	SCR_InvAmount (left + (306 - 20 - (int)strlen (text) * 8) * scale, y - scale / 2, scale, TALENTICON_CREDITS, "Cr", text,
		inv_steel_value);

	// how they are shown
	y = top + 210 * scale;
	Com_sprintf (text, sizeof(text), "Sort: %s", sort);
	SCR_InvButton (left + 14 * scale, y, 108 * scale, 16 * scale, scale, text, false, selected, STASH_EL_SORT, false);
	SCR_InvButton (left + 126 * scale, y, 66 * scale, 16 * scale, scale, "Uniques", uniques != 0, selected, STASH_EL_UNIQUES, false);
	SCR_InvButton (left + 230 * scale, y, 14 * scale, 16 * scale, scale, "<", false, selected, STASH_EL_PREV, false);
	Com_sprintf (text, sizeof(text), "%d/%d", page + 1, pages);
	SCR_InvText (left + (268 - (int)strlen (text) * 4) * scale, y + 4 * scale, scale, text, SCR_InvColor ('w'));
	SCR_InvButton (left + 292 * scale, y, 14 * scale, 16 * scale, scale, ">", false, selected, STASH_EL_NEXT, false);
	inv.page_prev = (page > 0) ? STASH_EL_PREV : -1;
	inv.page_next = (page < pages - 1) ? STASH_EL_NEXT : -1;

	if (tip[0] && !inv.dragging)
	{
		SCR_InvTooltip (tip, left, top + 47 * scale, INV_WIDTH * scale, STASH_CELL_H * scale, scale, true);
		if (selected >= 0 && selected < inv.num_slots && inv.slots[selected].color)
			SCR_InvTooltipItem (&inv.slots[selected]);
	}
}

/*
================
SCR_DrawClassScreen

"vclass" (choosing the class of a new character, vrx_client 25, ClassScreen_Layout in
menu/panel2.c): the classes in their tints on the left, and on the right what the one picked is:
the player's own model, a line about it, its weapons, its talent branches and some abilities.

"vclass selected shown count class... title text weapons branch branch branch abilities": a class
is "name:r:g:b", abilities "id:name|...".
================
*/
#define CLASS_W				520
#define CLASS_H				292
#define CLASS_MAX			12
#define CLASS_EL_PLAY		20
#define CLASS_EL_BACK		21

// the model and skin the player has chosen (the "skin" cvar), standing at x,y: there is no body in
// the world to copy yet
static void SCR_DrawChosenBody (int x, int y, int size)
{
	entity_t	ent;
	char		skin[MAX_QPATH], path[MAX_QPATH], *slash;
	float		dist;

	Q_strncpy (skin, Cvar_VariableString ("skin"), sizeof(skin)-1);
	slash = strchr (skin, '/');
	if (!slash)
		slash = strchr (skin, '\\');
	memset (&ent, 0, sizeof(ent));
	if (slash)
	{
		*slash++ = 0;
		Com_sprintf (path, sizeof(path), "players/%s/tris.md2", skin);
		ent.model = re.RegisterModel (path);
		Com_sprintf (path, sizeof(path), "players/%s/%s.pcx", skin, slash);
		if (ent.model)
			ent.skin = re.RegisterSkin (path);
	}
	if (!ent.model || !ent.skin)
	{
		ent.model = re.RegisterModel ("players/male/tris.md2");
		ent.skin = re.RegisterSkin ("players/male/grunt.pcx");
	}
	if (!ent.model)
		return;

	// the standing frames, ten a second
	ent.frame = (cls.realtime / 100) % 40;
	ent.oldframe = (ent.frame + 39) % 40;
	ent.backlerp = 1.0f - (cls.realtime % 100) * 0.01f;
	ent.flags = RF_FULLBRIGHT;
	dist = 28 * 1.2f / (float)tan (PORTRAIT_FOV * 0.5f * M_PI / 180.0f);
	ent.origin[0] = ent.oldorigin[0] = dist;
	ent.origin[2] = ent.oldorigin[2] = -4;
	ent.angles[1] = anglemod (cls.realtime * 0.04f);
	SCR_RenderHUDEntities (&ent, 1, x, y, size, size, 0);
}

// text in lines of at most chars letters from x,y, 11 units apart; returns the y after it
static int SCR_InvParagraph (int x, int y, int scale, int chars, const char *text, const float *color)
{
	char	line[64];
	int		len, cut;

	while (*text)
	{
		while (*text == ' ')
			text++;
		cut = len = (int)strlen (text);
		if (cut > chars)
		{
			for (cut = chars; cut > 0 && text[cut] != ' '; cut--)
				;
			if (!cut)
				cut = chars;
		}
		Com_sprintf (line, sizeof(line), "%.*s", cut, text);
		SCR_InvText (x, y, scale, line, color);
		text += cut;
		y += 11 * scale;
	}
	return y;
}

static void SCR_DrawClassScreen (const char **s)
{
	static const float	groove[4] = {0.40f, 0.41f, 0.37f, 0.60f};
	char				names[CLASS_MAX][24], token[64], title[32], text[128], weapons[32], branches[3][20], abilities[256];
	char				label[48], *f[4], *p, *next;
	float				tints[CLASS_MAX][3], back[4], icon[4];
	int					selected, shown, count, scale, left, top, i, n = 0, x, y, w, h, len, id;

	selected = atoi (COM_Parse (s));
	shown = atoi (COM_Parse (s));
	count = atoi (COM_Parse (s));
	for (i = 0; i < count; i++)
	{
		Q_strncpy (token, COM_Parse (s), sizeof(token)-1);
		if (n >= CLASS_MAX || SCR_InvFields (token, f, 4) < 4)
			continue;
		Q_strncpy (names[n], f[0], sizeof(names[n])-1);
		tints[n][0] = atoi (f[1]) / 255.0f;
		tints[n][1] = atoi (f[2]) / 255.0f;
		tints[n][2] = atoi (f[3]) / 255.0f;
		n++;
	}
	Q_strncpy (title, COM_Parse (s), sizeof(title)-1);
	Q_strncpy (text, COM_Parse (s), sizeof(text)-1);
	Q_strncpy (weapons, COM_Parse (s), sizeof(weapons)-1);
	for (i = 0; i < 3; i++)
		Q_strncpy (branches[i], COM_Parse (s), sizeof(branches[i])-1);
	Q_strncpy (abilities, COM_Parse (s), sizeof(abilities)-1);
	if (!n)
		return;
	if (shown < 0 || shown >= n)
		shown = 0;

	// a frame of its own, wider than the panels' and without tabs
	SCR_InvTrack (INV_KIND_CLASS * 1000 + shown);
	inv.kind = INV_KIND_CLASS;
	inv.num_hits = 0;
	inv.num_slots = 0;
	inv.drag_own = 0;
	inv.page_prev = inv.page_next = -1;
	scale = SCR_InvScale (&inv.zoom);
	while (scale > 1 && (CLASS_W + 8) * scale * inv.zoom > viddef.width)
		scale--;
	if ((CLASS_W + 8) * scale * inv.zoom > viddef.width)
		inv.zoom = 1;
	scr_zoom = inv.zoom;
	inv.view_w = (int)(viddef.width / inv.zoom);
	inv.view_h = (int)(viddef.height / inv.zoom);
	left = (inv.view_w - CLASS_W * scale) / 2;
	top = (inv.view_h - CLASS_H * scale) / 2;
	inv.left = left;
	inv.top = top;
	inv.scale = scale;
	inv.framed = cls.realtime;
	SCR_InvPanel (left, top, CLASS_W * scale, CLASS_H * scale, scale);
	SCR_InvTitle (left, top, CLASS_W * scale, scale, "Choose your class");
	SCR_InvTitleRule (left, top + 26 * scale, CLASS_W * scale, 60, scale);

	// the classes, two across
	w = 106 * scale;
	h = 46 * scale;
	for (i = 0; i < n; i++)
	{
		x = left + (14 + (i % 2) * 110) * scale;
		y = top + (36 + (i / 2) * 49) * scale;
		SCR_InvBox (x, y, w, h, scale, false);
		SCR_TreeColor (back, tints[i], 1.0f, (i == shown) ? 0.42f : 0.14f);
		SCR_FillRGBA (x, y, w, h, back, NULL, -1);
		if (i == selected)
			SCR_InvGlow (x, y, w, h);
		icon[0] = 0.25f + 0.75f * tints[i][0];
		icon[1] = 0.25f + 0.75f * tints[i][1];
		icon[2] = 0.25f + 0.75f * tints[i][2];
		icon[3] = 1.0f;
		SCR_TreeIcon (TALENTICON_CLASS_SOLDIER + i, x + (w - 28 * scale) / 2, y + 3 * scale, 28 * scale,
			(i == shown) ? SCR_InvColor ('w') : icon);
		len = (int)strlen (names[i]);
		SCR_InvText (x + (w - len * 8 * scale) / 2, y + 34 * scale, scale, names[i], (i == shown) ? inv_steel_value : inv_steel_text);
		if (i == shown || i == selected)
			SCR_InvSelectFrame (x, y, w, h, scale, false);
		SCR_InvHit (x, y, w, h, 0, i);
	}

	// the one picked
	x = left + 238 * scale;
	y = top + 36 * scale;
	w = 268 * scale;
	h = 242 * scale;
	SCR_InvBox (x, y, w, h, scale, false);
	SCR_TreeColor (back, tints[shown], 1.0f, 0.20f);
	SCR_InvGlowPic (x + 2 * scale, y + 4 * scale, 92 * scale, 106 * scale, back);
	SCR_DrawChosenBody (x + 2 * scale, y + 6 * scale, 94 * scale);
	len = (int)strlen (title);
	SCR_InvText (x + (98 * scale - len * 8 * scale) / 2, y + 106 * scale, scale, title, inv_steel_value);
	SCR_FillRGBA (x + 98 * scale, y + 4 * scale, 1, 112 * scale, groove, NULL, -1);
	SCR_FillRGBA (x + 4 * scale, y + 122 * scale, w - 8 * scale, 1, groove, NULL, -1);

	i = SCR_InvParagraph (x + 104 * scale, y + 6 * scale, scale, 20, text, SCR_InvColor ('w'));
	SCR_InvText (x + 104 * scale, y + 76 * scale > i ? y + 76 * scale : i, scale, weapons, inv_steel_value);
	if (branches[0][0])
	{
		SCR_InvText (x + 6 * scale, y + 128 * scale, scale, "Talents", SCR_InvColor ('g'));
		for (i = 0; i < 3; i++)
			SCR_InvText (x + 6 * scale, y + (141 + i * 13) * scale, scale, branches[i], inv_steel_text);
	}
	SCR_InvText (x + 112 * scale, y + 128 * scale, scale, "Abilities", SCR_InvColor ('g'));
	if (!abilities[0])
		SCR_InvParagraph (x + 112 * scale, y + 141 * scale, scale, 18, "The ones every class shares", inv_steel_text);
	for (p = abilities, i = 0; *p && i < 5; p = next, i++)
	{
		next = strchr (p, '|');
		if (next)
			*next++ = 0;
		else
			next = p + strlen (p);
		if (SCR_InvFields (p, f, 2) < 2)
			continue;
		id = atoi (f[0]);
		SCR_DrawAbilityIcon (id, x + 112 * scale, y + (139 + i * 15) * scale, 13 * scale, 1.0f);
		Q_strncpy (label, f[1], sizeof(label)-1);
		label[16] = 0;
		SCR_InvText (x + 129 * scale, y + (142 + i * 15) * scale, scale, label, inv_steel_text);
	}

	y = top + (CLASS_H - 14 - 24) * scale;
	SCR_InvButton (x + 6 * scale, y, 60 * scale, 18 * scale, scale, "Back", false, selected, CLASS_EL_BACK, false);
	Com_sprintf (label, sizeof(label), "Play %s", title);
	SCR_InvButton (x + w - 142 * scale, y, 136 * scale, 18 * scale, scale, label, false, selected, CLASS_EL_PLAY, false);
}

/*
================
SCR_DrawScoreboard

"vscore" (the scoreboard, vrx_client 10, ScoreboardPanel in p_hud.c): the
players listed on the stone of the panel under the map's name and the mode:
rank (gold, silver and bronze for the first three that scored), name, level,
class in its tint, score, frags, spree and ping with its bars; the viewer's
row lit, a skull on the dead, the spectators gray at the end. Over the list
go the counters of the match (the time left, counting down between the
server's updates, frags left, wave, monsters with a bar...) and the forge
map's buffs and risks, under it how many players there are. It is no menu:
there is nothing to point at.

"vscore title subtitle color counters counter... buff risk players
spectators hidden rows row...": a counter is "icon:label:value:fill:max", a
row "client:flags:level:class:rgb:score:frags:spree:ping", the name being
the client's (ScoreboardPanel says what each one is).
================
*/
#define SCORE_WIDTH			496
#define SCORE_MAX_COUNTERS	8
#define SCORE_MAX_ROWS		64
#define SCORE_ROW			12		// a player's row
#define SCORE_LIST_X		10		// the list from the panel's left edge, as wide as the panel leaves
#define SCORE_RANK_R		28		// right edge of the rank (and of the other columns ending in _R)
#define SCORE_MARK_X		32		// the skull of the dead, the donor's star
#define SCORE_NAME_X		44
#define SCORE_LEVEL_X		168		// the level's badge
#define SCORE_LEVEL_W		24
#define SCORE_CLASS_X		198		// the class's dot, its name after it
#define SCORE_SCORE_R		344
#define SCORE_FRAGS_R		388
#define SCORE_SPREE_R		432
#define SCORE_BARS_X		440		// the ping's bars
#define SCORE_PING_R		476
#define SCORE_CHIP_H		18		// a counter's box
#define SCORE_CHIP_BAR		40		// its bar
#define SCORE_MOD_X			46		// the text of the buffs and risks, after their label
#define SCORE_MOD_CHARS		52		// a line of it

typedef struct
{
	char	icon;		// t time, f frags, w wave, m monsters, k kills, l lives
	char	label[24], value[24];
	int		fill, max;	// a bar when max > 0
} scorecounter_t;

typedef struct
{
	int		client, level, frags, spree, ping;
	char	flags[8], classname[16], score[12];
	float	tint[3];
} scorerow_t;

static const float	score_label[4] = {0.62f, 0.60f, 0.56f, 1.0f};
static const float	score_text[4] = {0.88f, 0.87f, 0.84f, 1.0f};
static const float	score_dim[4] = {0.42f, 0.41f, 0.39f, 1.0f};

// the time left from the seconds the server sent last, counting down until it sends them again
// (every few seconds while the scoreboard is up)
static int SCR_ScoreTimeLeft (int seconds)
{
	static int		last = -1;
	static uint32	seen;
	int				left;

	if (seconds != last)
	{
		last = seconds;
		seen = cls.realtime;
	}
	left = seconds - (int)(cls.realtime - seen) / 1000;
	if (left < seconds - 4)
		left = seconds - 4;
	return (left < 0) ? 0 : left;
}

// a counter's value as shown: the time as minutes and seconds
static void SCR_ScoreChipValue (const scorecounter_t *c, char *out, int size)
{
	int	left;

	if (c->icon != 't')
	{
		Q_strncpy (out, c->value, size - 1);
		return;
	}
	left = SCR_ScoreTimeLeft (atoi (c->value));
	if (left >= 3600)
		Com_sprintf (out, size, "%d:%02d:%02d", left / 3600, left / 60 % 60, left % 60);
	else
		Com_sprintf (out, size, "%d:%02d", left / 60, left % 60);
}

// a counter's box: the icon, the label, the value and the bar, in units
static int SCR_ScoreChipWidth (const scorecounter_t *c, qboolean labels)
{
	char	value[32];
	int		w = 22 + 5;

	SCR_ScoreChipValue (c, value, sizeof(value));
	if (labels && c->label[0])
		w += ((int)strlen (c->label) + 1) * 8;
	w += (int)strlen (value) * 8;
	if (c->max > 0)
		w += 6 + SCORE_CHIP_BAR;
	return w;
}

static void SCR_ScoreChip (const scorecounter_t *c, int x, int y, int scale, qboolean labels)
{
	static const float	time_color[4] = {0.86f, 0.86f, 0.90f, 1.0f};
	static const float	frags_color[4] = {1.0f, 0.45f, 0.35f, 1.0f};
	static const float	monsters_color[4] = {0.55f, 0.88f, 0.45f, 1.0f};
	static const float	wave_color[4] = {0.72f, 0.56f, 1.0f, 1.0f};
	static const float	lives_color[4] = {1.0f, 0.38f, 0.40f, 1.0f};
	static const float	time_low[4] = {1.0f, 0.35f, 0.30f, 1.0f};
	static const float	time_warn[4] = {1.0f, 0.85f, 0.35f, 1.0f};
	const float			*icon_color, *value_color = score_text;
	char				value[32];
	int					cell, left;

	switch (c->icon)
	{
	case 't':	cell = TALENTICON_TIME;		icon_color = time_color;		break;
	case 'f':	cell = TALENTICON_FRAGS;	icon_color = frags_color;		break;
	case 'w':	cell = TALENTICON_WAVE;		icon_color = wave_color;		break;
	case 'l':	cell = TALENTICON_LIVES;	icon_color = lives_color;		break;
	default:	cell = TALENTICON_MONSTERS;	icon_color = monsters_color;	break;
	}

	SCR_InvBox (x, y, SCR_ScoreChipWidth (c, labels) * scale, SCORE_CHIP_H * scale, scale, false);
	SCR_TreeIcon (cell, x + 4 * scale, y + 2 * scale, 14 * scale, icon_color);
	x += 22 * scale;
	if (labels && c->label[0])
	{
		SCR_InvText (x, y + 5 * scale, scale, c->label, score_label);
		x += ((int)strlen (c->label) + 1) * 8 * scale;
	}

	SCR_ScoreChipValue (c, value, sizeof(value));
	if (c->icon == 't')
	{
		left = SCR_ScoreTimeLeft (atoi (c->value));
		if (left < 60)
			value_color = time_low;
		else if (left < 300)
			value_color = time_warn;
	}
	SCR_InvText (x, y + 5 * scale, scale, value, value_color);
	x += ((int)strlen (value) * 8 + 6) * scale;
	if (c->max > 0)
		SCR_InvBar (x, y + 6 * scale, SCORE_CHIP_BAR * scale, 6 * scale, c->fill, c->max);
}

// text in lines of at most width characters, broken at spaces; returns how many (at most max)
static int SCR_ScoreWrap (const char *text, int width, char lines[][SCORE_MOD_CHARS + 1], int max)
{
	int		n = 0, len, cut;

	while (n < max)
	{
		while (*text == ' ')
			text++;
		len = (int)strlen (text);
		if (!len)
			break;
		cut = len;
		if (len > width)
		{
			for (cut = width; cut > 0 && text[cut] != ' '; cut--)
				;
			if (!cut)
				cut = width;
		}
		Q_strncpy (lines[n], text, cut);
		n++;
		text += cut;
	}
	return n;
}

static void SCR_ScoreTextRight (int right, int y, int scale, const char *text, const float *rgba)
{
	SCR_InvText (right - (int)strlen (text) * 8 * scale, y, scale, text, rgba);
}

// the ping as four bars of signal, in its color
static void SCR_ScorePing (int x, int bottom, int scale, int ping, const float *color)
{
	static const float	off[4] = {1.0f, 1.0f, 1.0f, 0.12f};
	int					bars = (ping < 100) ? 4 : (ping < 200) ? 3 : (ping < 350) ? 2 : 1;
	int					i, h;

	for (i = 0; i < 4; i++)
	{
		h = (i + 1) * 2 * scale;
		SCR_FillRGBA (x + i * 3 * scale, bottom - h, 2 * scale, h, i < bars ? color : off, NULL, -1);
	}
}

static void SCR_ScoreRow (const scorerow_t *r, int rank, int index, int left, int x, int y, int w, int scale,
	qboolean after_players)
{
	static const float	medal[3][4] = {{1.0f, 0.82f, 0.30f, 1.0f}, {0.80f, 0.82f, 0.88f, 1.0f},
		{0.82f, 0.52f, 0.28f, 1.0f}};
	static const float	red_team[4] = {1.0f, 0.42f, 0.38f, 1.0f};
	static const float	blue_team[4] = {0.45f, 0.64f, 1.0f, 1.0f};
	static const float	dead_color[4] = {0.60f, 0.54f, 0.52f, 1.0f};
	static const float	skull[4] = {1.0f, 0.36f, 0.30f, 1.0f};
	static const float	accent[4] = {1.0f, 0.82f, 0.40f, 0.95f};
	static const float	rule[4] = {0.70f, 0.58f, 0.32f, 0.35f};
	static const float	badge[4] = {0.0f, 0.0f, 0.0f, 0.50f};
	static const float	spree_hot[4] = {1.0f, 0.62f, 0.20f, 1.0f};
	static const float	spree_wild[4] = {1.0f, 0.32f, 0.25f, 1.0f};
	static const float	ping_good[4] = {0.45f, 0.90f, 0.45f, 1.0f};
	static const float	ping_fair[4] = {0.95f, 0.85f, 0.35f, 1.0f};
	static const float	ping_poor[4] = {1.0f, 0.60f, 0.20f, 1.0f};
	static const float	ping_bad[4] = {1.0f, 0.32f, 0.28f, 1.0f};
	qboolean			spectator = (strchr (r->flags, 's') != NULL);
	qboolean			dead = (strchr (r->flags, 'x') != NULL);
	qboolean			me = (r->client == cl.playernum);
	const float			*color;
	float				tint[4];
	char				text[32];
	int					ty = y + 2 * scale, h = SCORE_ROW * scale, bx, len;

	SCR_InvRow (x + scale, y, w - 2 * scale, h, index, me);
	if (me)
		SCR_FillRGBA (x + scale, y, 2 * scale, h, accent, NULL, -1);
	if (strchr (r->flags, 'r') || strchr (r->flags, 'b'))
		SCR_FillRGBA (x + w - 3 * scale, y, 2 * scale, h, strchr (r->flags, 'r') ? red_team : blue_team, NULL, -1);
	if (after_players)
		SCR_FillRGBA (x + 4 * scale, y, w - 8 * scale, scale, rule, NULL, -1);

	if (rank)
	{
		Com_sprintf (text, sizeof(text), "%d", rank);
		SCR_ScoreTextRight (left + SCORE_RANK_R * scale, ty, scale, text,
			(rank <= 3 && strcmp (r->score, "0")) ? medal[rank - 1] : score_label);
	}
	if (dead)
		SCR_TreeIcon (TALENTICON_DEAD, left + SCORE_MARK_X * scale, y + scale, 10 * scale, skull);
	else if (strchr (r->flags, 'd'))
		SCR_InvText (left + (SCORE_MARK_X + 1) * scale, ty, scale, "*", inv_gold);

	// the name in the colors of the team, an ally's blue or gold for the viewer
	Q_strncpy (text, (r->client >= 0 && r->client < MAX_CLIENTS) ? cl.clientinfo[r->client].name : "", 15);
	if (spectator)
		color = score_dim;
	else if (strchr (r->flags, 'r'))
		color = red_team;
	else if (strchr (r->flags, 'b') || strchr (r->flags, 'a'))
		color = blue_team;
	else if (me)
		color = inv_gold;
	else if (dead)
		color = dead_color;
	else
		color = score_text;
	SCR_InvText (left + SCORE_NAME_X * scale, ty, scale, text, color);

	if (spectator)
	{
		SCR_InvText (left + SCORE_CLASS_X * scale, ty, scale, "Spectator", score_dim);
		return;
	}

	// the level on a badge edged in the class's tint, the class after its dot
	bx = left + SCORE_LEVEL_X * scale;
	SCR_FillRGBA (bx, y + scale, SCORE_LEVEL_W * scale, h - 2 * scale, badge, NULL, -1);
	SCR_TreeColor (tint, r->tint, 0.85f, 0.90f);
	SCR_InvBorder (bx, y + scale, SCORE_LEVEL_W * scale, h - 2 * scale, 1, tint);
	Com_sprintf (text, sizeof(text), "%d", r->level);
	len = (int)strlen (text);
	SCR_InvText (bx + (SCORE_LEVEL_W - len * 8) * scale / 2, ty, scale, text, score_text);

	SCR_TreeColor (tint, r->tint, 1.0f, 1.0f);
	SCR_FillRGBA (left + SCORE_CLASS_X * scale, y + 3 * scale, 6 * scale, 6 * scale, tint, NULL, -1);
	SCR_DrawBevel (left + SCORE_CLASS_X * scale, y + 3 * scale, 6 * scale, 6 * scale, true);
	tint[0] = 0.35f + 0.65f * r->tint[0];
	tint[1] = 0.35f + 0.65f * r->tint[1];
	tint[2] = 0.35f + 0.65f * r->tint[2];
	SCR_InvText (left + (SCORE_CLASS_X + 10) * scale, ty, scale, r->classname, tint);

	// the numbers, dim at 0; a long spree glows
	SCR_ScoreTextRight (left + SCORE_SCORE_R * scale, ty, scale, r->score, strcmp (r->score, "0") ? score_text : score_dim);
	Com_sprintf (text, sizeof(text), "%d", r->frags);
	SCR_ScoreTextRight (left + SCORE_FRAGS_R * scale, ty, scale, text, r->frags ? score_text : score_dim);
	Com_sprintf (text, sizeof(text), "%d", r->spree);
	color = (r->spree >= 25) ? spree_wild : (r->spree >= 10) ? spree_hot : r->spree ? score_text : score_dim;
	SCR_ScoreTextRight (left + SCORE_SPREE_R * scale, ty, scale, text, color);

	color = (r->ping < 100) ? ping_good : (r->ping < 200) ? ping_fair : (r->ping < 350) ? ping_poor : ping_bad;
	SCR_ScorePing (left + SCORE_BARS_X * scale, y + h - 2 * scale, scale, r->ping, color);
	Com_sprintf (text, sizeof(text), "%d", r->ping);
	SCR_ScoreTextRight (left + SCORE_PING_R * scale, ty, scale, text, color);
}

static void SCR_DrawScoreboard (const char **s)
{
	static const float	head_color[4] = {0.95f, 0.80f, 0.42f, 1.0f};
	static const float	buff_color[4] = {0.45f, 0.90f, 0.45f, 1.0f};
	static const float	buff_text[4] = {0.72f, 0.92f, 0.70f, 1.0f};
	static const float	risk_color[4] = {1.0f, 0.38f, 0.32f, 1.0f};
	static const float	risk_text[4] = {0.96f, 0.70f, 0.66f, 1.0f};
	static scorecounter_t	counters[SCORE_MAX_COUNTERS];
	static scorerow_t		rows[SCORE_MAX_ROWS];
	scorerow_t			*r;
	char				title[64], subtitle[64], buff[200], risk[200], token[160], text[32], *f[9];
	char				buff_lines[2][SCORE_MOD_CHARS + 1], risk_lines[2][SCORE_MOD_CHARS + 1];
	char				subcolor;
	qboolean			labels;
	float				size, fit, zoom;
	long				rgb;
	int					num_counters, num_rows, num_buff, num_risk, players, spectators, hidden, count;
	int					scale, w, h, left, top, x, y, i, j, len, list_w, list_h, rank, view_w, view_h;

	Q_strncpy (title, COM_Parse (s), sizeof(title)-1);
	Q_strncpy (subtitle, COM_Parse (s), sizeof(subtitle)-1);
	subcolor = COM_Parse (s)[0];
	count = atoi (COM_Parse (s));
	for (i = num_counters = 0; i < count; i++)
	{
		Q_strncpy (token, COM_Parse (s), sizeof(token)-1);
		if (num_counters >= SCORE_MAX_COUNTERS || SCR_InvFields (token, f, 5) < 5)
			continue;
		counters[num_counters].icon = f[0][0];
		Q_strncpy (counters[num_counters].label, f[1], sizeof(counters[num_counters].label)-1);
		Q_strncpy (counters[num_counters].value, f[2], sizeof(counters[num_counters].value)-1);
		counters[num_counters].fill = atoi (f[3]);
		counters[num_counters].max = atoi (f[4]);
		num_counters++;
	}
	Q_strncpy (buff, COM_Parse (s), sizeof(buff)-1);
	Q_strncpy (risk, COM_Parse (s), sizeof(risk)-1);
	players = atoi (COM_Parse (s));
	spectators = atoi (COM_Parse (s));
	hidden = atoi (COM_Parse (s));
	count = atoi (COM_Parse (s));
	for (i = num_rows = 0; i < count; i++)
	{
		Q_strncpy (token, COM_Parse (s), sizeof(token)-1);
		if (num_rows >= SCORE_MAX_ROWS || SCR_InvFields (token, f, 9) < 9)
			continue;
		r = &rows[num_rows++];
		r->client = atoi (f[0]);
		Q_strncpy (r->flags, f[1], sizeof(r->flags)-1);
		r->level = atoi (f[2]);
		Q_strncpy (r->classname, f[3], sizeof(r->classname)-1);
		rgb = strtol (f[4], NULL, 16);
		r->tint[0] = ((rgb >> 8) & 15) / 15.0f;
		r->tint[1] = ((rgb >> 4) & 15) / 15.0f;
		r->tint[2] = (rgb & 15) / 15.0f;
		Q_strncpy (r->score, f[5], sizeof(r->score)-1);
		r->frags = atoi (f[6]);
		r->spree = atoi (f[7]);
		r->ping = atoi (f[8]);
	}
	num_buff = SCR_ScoreWrap (buff, SCORE_MOD_CHARS, buff_lines, 2);
	num_risk = SCR_ScoreWrap (risk, SCORE_MOD_CHARS, risk_lines, 2);

	// its height in units: the title, the counters, the buffs and risks, the columns, the
	// list and the footer
	h = 42;
	if (num_counters)
		h += SCORE_CHIP_H + 6;
	if (num_buff + num_risk)
		h += (num_buff + num_risk) * 10 + 4 + 6;
	h += 12 + (num_rows ? num_rows : 1) * SCORE_ROW + 4 + 6 + 16 + 10;

	// as big as the panel (SCR_InvScale), while it fits
	size = scr_invscale->value;
	if (size <= 0)
		size = viddef.height / 480.0f;
	fit = (float)viddef.width / (SCORE_WIDTH + 16);
	if (size > fit)
		size = fit;
	fit = (float)viddef.height / (h + 16);
	if (size > fit)
		size = fit;
	if (size < 1 || !vre.DrawPicRegion)
		size = 1;
	scale = (int)size;
	zoom = size / scale;
	scr_zoom = zoom;
	view_w = (int)(viddef.width / zoom);
	view_h = (int)(viddef.height / zoom);

	// centered, a little under the top, up when it is too long
	w = SCORE_WIDTH * scale;
	h *= scale;
	left = (view_w - w) / 2;
	top = view_h / 10;
	if (top + h > view_h - 8 * scale)
		top = view_h - 8 * scale - h;
	if (top < 4)
		top = 4;

	SCR_InvPanel (left, top, w, h, scale);
	SCR_InvTitle (left, top, w, scale, title);
	len = (int)strlen (subtitle);
	SCR_InvText (left + (w - len * 8 * scale) / 2, top + 24 * scale, scale, subtitle, SCR_InvColor (subcolor));
	SCR_InvTitleRule (left, top + 35 * scale, w, 100, scale);
	y = top + 42 * scale;

	x = left + SCORE_LIST_X * scale;
	list_w = w - 2 * SCORE_LIST_X * scale;

	// the counters side by side, centered; without their labels when they don't fit
	if (num_counters)
	{
		for (labels = true; ; labels = false)
		{
			len = 6 * (num_counters - 1);
			for (i = 0; i < num_counters; i++)
				len += SCR_ScoreChipWidth (&counters[i], labels);
			if (len <= SCORE_WIDTH - 2 * SCORE_LIST_X || !labels)
				break;
		}
		j = left + (w - len * scale) / 2;
		for (i = 0; i < num_counters; i++)
		{
			SCR_ScoreChip (&counters[i], j, y, scale, labels);
			j += (SCR_ScoreChipWidth (&counters[i], labels) + 6) * scale;
		}
		y += (SCORE_CHIP_H + 6) * scale;
	}

	// the forge map's buffs and risks
	if (num_buff + num_risk)
	{
		SCR_InvBox (x, y, list_w, ((num_buff + num_risk) * 10 + 4) * scale, scale, false);
		j = y + 3 * scale;
		for (i = 0; i < num_buff; i++, j += 10 * scale)
		{
			if (!i)
				SCR_InvText (x + 5 * scale, j, scale, "Buff", buff_color);
			SCR_InvText (x + SCORE_MOD_X * scale, j, scale, buff_lines[i], buff_text);
		}
		for (i = 0; i < num_risk; i++, j += 10 * scale)
		{
			if (!i)
				SCR_InvText (x + 5 * scale, j, scale, "Risk", risk_color);
			SCR_InvText (x + SCORE_MOD_X * scale, j, scale, risk_lines[i], risk_text);
		}
		y += ((num_buff + num_risk) * 10 + 4 + 6) * scale;
	}

	// the columns' names over the list
	SCR_ScoreTextRight (left + SCORE_RANK_R * scale, y, scale, "#", head_color);
	SCR_InvText (left + SCORE_NAME_X * scale, y, scale, "Player", head_color);
	SCR_InvText (left + (SCORE_LEVEL_X + SCORE_LEVEL_W / 2 - 8) * scale, y, scale, "Lv", head_color);
	SCR_InvText (left + SCORE_CLASS_X * scale, y, scale, "Class", head_color);
	SCR_ScoreTextRight (left + SCORE_SCORE_R * scale, y, scale, "Score", head_color);
	SCR_ScoreTextRight (left + SCORE_FRAGS_R * scale, y, scale, "Frags", head_color);
	SCR_ScoreTextRight (left + SCORE_SPREE_R * scale, y, scale, "Spree", head_color);
	SCR_ScoreTextRight (left + SCORE_PING_R * scale, y, scale, "Ping", head_color);
	y += 12 * scale;

	list_h = ((num_rows ? num_rows : 1) * SCORE_ROW + 4) * scale;
	SCR_InvBox (x, y, list_w, list_h, scale, false);
	if (!num_rows)
		SCR_InvText (left + SCORE_NAME_X * scale, y + 4 * scale, scale, "Nobody is playing", score_dim);
	for (i = rank = 0; i < num_rows; i++)
	{
		j = !strchr (rows[i].flags, 's');
		if (j)
			rank++;
		SCR_ScoreRow (&rows[i], j ? rank : 0, i, left, x, y + 2 * scale + i * SCORE_ROW * scale, list_w, scale,
			!j && i && !strchr (rows[i - 1].flags, 's'));
	}
	y += list_h + 6 * scale;

	// how many are playing and watching, and those that didn't fit
	SCR_InvFooter (x, y, list_w, scale, "", score_text);
	j = x + 4 * scale;
	if (SCR_TreeIcon (TALENTICON_PLAYERS, j, y + scale, 14 * scale, score_label))
		j += 16 * scale;
	Com_sprintf (text, sizeof(text), "%d player%s", players, (players == 1) ? "" : "s");
	SCR_InvText (j, y + 4 * scale, scale, text, score_text);
	j += ((int)strlen (text) + 2) * 8 * scale;
	if (spectators)
	{
		Com_sprintf (text, sizeof(text), "%d spectator%s", spectators, (spectators == 1) ? "" : "s");
		SCR_InvText (j, y + 4 * scale, scale, text, score_label);
	}
	if (hidden)
	{
		Com_sprintf (text, sizeof(text), "+%d more", hidden);
		SCR_ScoreTextRight (x + list_w - 4 * scale, y + 4 * scale, scale, text, score_label);
	}

	scr_zoom = 1;
}

/*
================
SCR_DrawListPanel

"vlist" (vrx_client 8, Panel_ListLayout in menu_panel.c): a menu of the game
drawn in the panel under its tabs, as the Strogg Forge's are: its title on
the frame and its lines in a sunken list, the ones that can be picked as rows
the mouse points at, with the model of the line in a cell (turning while it
is selected) and the line in its rarity color; the others as headings and
text. A mark in a corner of the list says there are more lines over or under
it. The tooltip goes beside the panel.

"vlist selected close title above below count row... tooltip": selected and
close are lines of the menu; a row is "line:kind:color:renderfx:model:value:
max:text", kind s a line that can be picked, h green and c white centered, g
green, r green right, y yellow, t text, b blank, p a bar of value out of max
with its label (a material of a recipe: gold once there is enough, red
before). The game picks the rows that fit LIST_HEIGHT with the heights drawn
here (Panel_ListRowHeight).
================
*/
#define LIST_X				14
#define LIST_Y				32
#define LIST_W				292
#define LIST_HEIGHT			194		// PANEL_LIST_HEIGHT in the game

static void SCR_DrawListPanel (const char **s)
{
	static const float	head_color[4] = {0.95f, 0.80f, 0.42f, 1.0f};
	static const float	text_color[4] = {0.80f, 0.79f, 0.76f, 1.0f};
	static const float	green_color[4] = {0.90f, 0.78f, 0.45f, 1.0f};
	static const float	yellow_color[4] = {1.0f, 0.88f, 0.30f, 1.0f};
	static const float	row_color[4] = {0.90f, 0.88f, 0.84f, 1.0f};
	static const float	cell_top[4] = {0.02f, 0.02f, 0.06f, 0.92f};
	static const float	cell_bottom[4] = {0.04f, 0.04f, 0.12f, 0.92f};
	static const float	short_color[4] = {1.0f, 0.42f, 0.36f, 1.0f};
	char				title[64], tip[MAX_TOKEN_CHARS], token[MAX_QPATH + 160], model[MAX_QPATH], *f[8], *text;
	char				amount[32];
	const float			*color;
	int					selected, close, above, below, count, scale, left, top, i, x, y, w, h, line, len, tx, cell;
	int					value, max, bx;
	int					ay = 0, ah = 0;

	selected = atoi (COM_Parse (s));
	close = atoi (COM_Parse (s));
	Q_strncpy (title, COM_Parse (s), sizeof(title)-1);
	above = atoi (COM_Parse (s));
	below = atoi (COM_Parse (s));
	count = atoi (COM_Parse (s));

	SCR_InvFrame (INV_KIND_LIST, title, selected, close);
	scale = inv.scale;
	left = inv.left;
	top = inv.top;
	x = left + LIST_X * scale;
	w = LIST_W * scale;
	y = top + LIST_Y * scale;
	SCR_InvBox (x - 2 * scale, y - 2 * scale, w + 4 * scale, (LIST_HEIGHT + 4) * scale, scale, false);

	for (i = 0; i < count; i++)
	{
		Q_strncpy (token, COM_Parse (s), sizeof(token)-1);
		if (SCR_InvFields (token, f, 8) < 8)
			continue;
		line = atoi (f[0]);
		text = f[7];
		model[0] = 0;
		if (f[4][0] && strchr (f[4], '.'))
			Q_strncpy (model, f[4], sizeof(model)-1);
		else if (f[4][0])
			Com_sprintf (model, sizeof(model), "models/%s/tris.md2", f[4]);

		// a bar: its model, its label, how far it goes and the amount
		if (f[1][0] == 'p')
		{
			value = atoi (f[5]);
			max = atoi (f[6]);
			h = (model[0] ? 22 : 14) * scale;
			tx = x + 25 * scale;		// in line with the labels of the bars with a model
			if (model[0])
			{
				cell = h - 4 * scale;
				SCR_FillRGBA (x + 2 * scale, y + 2 * scale, cell, cell, cell_top, cell_bottom, 0);
				SCR_DrawBevel (x + 2 * scale, y + 2 * scale, cell, cell, false);
				SCR_DrawItemModel (model, x + 3 * scale, y + 3 * scale, cell - 2 * scale, cell - 2 * scale,
					INV_MODEL_YAW, atoi (f[3]));
				tx = x + cell + 7 * scale;
			}
			Com_sprintf (amount, sizeof(amount), "%d/%d", value, max);
			len = (int)strlen (amount);
			SCR_InvText (x + w - (len * 8 + 4) * scale, y + (h - 8 * scale) / 2, scale, amount,
				value >= max ? inv_gold : short_color);
			bx = x + w - (7 * 8 + 8 + 60) * scale;
			SCR_InvBar (bx, y + (h - 6 * scale) / 2, 60 * scale, 6 * scale, value, max);
			len = (bx - 6 * scale - tx) / (8 * scale);
			if (len >= 0 && (int)strlen (text) > len)
				text[len] = 0;
			SCR_InvText (tx, y + (h - 8 * scale) / 2, scale, text,
				(f[2][0] && f[2][0] != '-') ? SCR_InvColor (f[2][0]) : text_color);
			y += h;
			continue;
		}

		// a line that can be picked: a row, with the model of the line in a cell
		if (f[1][0] == 's')
		{
			h = (model[0] ? 22 : 12) * scale;
			SCR_InvRow (x, y, w, h, i, line == selected);
			tx = x + 5 * scale;
			if (model[0])
			{
				cell = h - 4 * scale;
				SCR_FillRGBA (x + 2 * scale, y + 2 * scale, cell, cell, cell_top, cell_bottom, 0);
				SCR_DrawBevel (x + 2 * scale, y + 2 * scale, cell, cell, false);
				SCR_DrawItemModel (model, x + 3 * scale, y + 3 * scale, cell - 2 * scale, cell - 2 * scale,
					SCR_InvModelYaw (line == selected), atoi (f[3]));
				tx = x + cell + 7 * scale;
			}
			// cut to the row
			len = (x + w - 4 * scale - tx) / (8 * scale);
			if (len >= 0 && (int)strlen (text) > len)
				text[len] = 0;
			color = (f[2][0] && f[2][0] != '-') ? SCR_InvColor (f[2][0]) : row_color;
			SCR_InvText (tx, y + (h - 8 * scale) / 2, scale, text, color);
			SCR_InvHit (x, y, w, h, 0, line);
			if (line == selected)
			{
				SCR_InvSelectFrame (x, y, w, h, scale, false);
				ay = y;
				ah = h;
			}
			y += h;
			continue;
		}

		if (f[1][0] == 'b')
		{
			y += 5 * scale;
			continue;
		}

		// headings and text, cut to the list
		len = (w - 8 * scale) / (8 * scale);
		if ((int)strlen (text) > len)
			text[len] = 0;
		len = (int)strlen (text) * 8 * scale;
		switch (f[1][0])
		{
		case 'h':
			SCR_InvText (x + (w - len) / 2, y + scale, scale, text, head_color);
			break;
		case 'c':
			SCR_InvText (x + (w - len) / 2, y + scale, scale, text, text_color);
			break;
		case 'g':
			SCR_InvText (x + 5 * scale, y + scale, scale, text, green_color);
			break;
		case 'r':
			SCR_InvText (x + w - 5 * scale - len, y + scale, scale, text, green_color);
			break;
		case 'y':
			SCR_InvText (x + 5 * scale, y + scale, scale, text, yellow_color);
			break;
		default:
			SCR_InvText (x + 5 * scale, y + scale, scale, text, text_color);
			break;
		}
		y += 10 * scale;
	}
	Q_strncpy (tip, COM_Parse (s), sizeof(tip)-1);

	// more lines over or under the ones shown
	if (above)
		SCR_InvText (x + w - 10 * scale, top + LIST_Y * scale, scale, "^", head_color);
	if (below)
		SCR_InvText (x + w - 10 * scale, top + (LIST_Y + LIST_HEIGHT - 9) * scale, scale, "v", head_color);

	if (ah && tip[0])
		SCR_InvTooltip (tip, left, ay, INV_WIDTH * scale, ah, scale, true);
}

/*
================
Vortex panel mouse

While a panel or a menu is up in the game the mouse moves a cursor instead of
the view and its first button clicks instead of its binding. The panels keep
the elements they draw (SCR_InvHit), the menus their lines; the game gets
"vhover space index id" when the cursor goes onto one and "vclick space index
id" when one is clicked (Panel_Mouse in menu_panel.c), id being the "vmenuid"
of the layout they were drawn from. An item of the inventory clicks when the
button comes up; dragged onto another slot it sends "vdrag from to id"
instead (InventoryDrag in item_menu.c). The wheel moves the cursor of a list
or a menu a line (invnext, invprev). scr_invmouse scales the cursor's speed,
0 leaves the mouse to the view.
================
*/
#define INV_HOVER_MS		50		// vhover at most this often
#define INV_DRAG_PIXELS		4		// a press on an item drags it past this, times the scale

static void SCR_InvMenuId (int id)
{
	inv.menu_id = id;
}

static void SCR_InvMenuButtons (qboolean on)
{
	inv.buttons = on;
}

// a menu was drawn (SCR_DrawMenuPanel): true when its lines go to the mouse
static qboolean SCR_InvMenuFrame (void)
{
	if (menupanel.drawn != cls.realtime)
		return false;
	inv.kind = INV_KIND_MENU;
	inv.num_hits = 0;
	inv.num_slots = 0;
	inv.scale = SCR_InvScale (&inv.zoom);
	// menus aren't zoomed: the cursor and the lines go in screen pixels
	inv.zoom = 1;
	inv.view_w = viddef.width;
	inv.view_h = viddef.height;
	inv.framed = cls.realtime;
	return true;
}

// the line of the menu at y, across the panel
static void SCR_InvMenuLine (int y, int line)
{
	SCR_InvHit (menupanel.left + 3, y, menupanel.right - menupanel.left - 6, 8, 2, line);
}

// the arrow, its tip at the top left: '#' its edge, '.' inside
static const char *inv_cursor[] =
{
	"#",
	"##",
	"#.#",
	"#..#",
	"#...#",
	"#....#",
	"#.....#",
	"#......#",
	"#.......#",
	"#........#",
	"#.....#####",
	"#..#..#",
	"#.# #..#",
	"##  #..#",
	"#    #..#",
	"     #..#",
	"      ##"
};

// only with a "vmenuid": servers without it (menus of vrx_client 5) would say vhover in the chat
static qboolean SCR_InvMouseActive (void)
{
	return scr_invmouse->value > 0 && cls.key_dest == key_game && cls.state == ca_active
		&& cl.frame.playerstate.stats[STAT_LAYOUTS] && inv.menu_id
		&& inv.framed && (int)(cls.realtime - inv.framed) < 250;
}

static void SCR_InvPlaceCursor (void)
{
	if (!inv.cursor_placed)
	{
		inv.cursor_x = viddef.width * 0.5f;
		inv.cursor_y = viddef.height * 0.5f;
		inv.cursor_placed = true;
	}
	inv.cursor_x = (inv.cursor_x < 0) ? 0 : (inv.cursor_x > viddef.width - 1) ? viddef.width - 1 : inv.cursor_x;
	inv.cursor_y = (inv.cursor_y < 0) ? 0 : (inv.cursor_y > viddef.height - 1) ? viddef.height - 1 : inv.cursor_y;
}

// the element under the cursor, the last one drawn on top
static const invhit_t *SCR_InvHitAt (void)
{
	const invhit_t	*hit;
	float			zoom = (inv.zoom > 0) ? inv.zoom : 1;
	int				i, x = (int)(inv.cursor_x / zoom), y = (int)(inv.cursor_y / zoom);

	for (i = inv.num_hits - 1; i >= 0; i--)
	{
		hit = &inv.hits[i];
		if (x >= hit->x && x < hit->x + hit->w && y >= hit->y && y < hit->y + hit->h)
			return hit;
	}
	return NULL;
}

static int SCR_InvHitKey (const invhit_t *hit)
{
	return hit ? inv.kind * 10000 + hit->space * 1000 + hit->index : -1;
}

// a slot of the inventory, which an item can be dropped on
static qboolean SCR_InvSlotHit (const invhit_t *hit)
{
	return hit && (inv.kind == INV_KIND_ITEMS || inv.kind == INV_KIND_STASH) && hit->space == 0
		&& hit->index >= 0 && hit->index < inv.num_slots;
}

// the item dragged can go to that slot: another one, on the shared stash's grid of the other side
static qboolean SCR_InvDropHit (const invhit_t *hit)
{
	return SCR_InvSlotHit (hit) && hit->index != inv.press_index
		&& (!inv.drag_own || (hit->index >= inv.drag_own) != (inv.press_index >= inv.drag_own));
}

// mouse movement, before the view gets it: true when the panel took it
qboolean SCR_InvMouseMove (float mx, float my)
{
	float	dx, dy;

	if (!SCR_InvMouseActive ())
		return false;

	SCR_InvPlaceCursor ();
	inv.cursor_x += mx * scr_invmouse->value;
	inv.cursor_y += my * scr_invmouse->value;
	SCR_InvPlaceCursor ();
	if (FLOAT_NE_ZERO (mx) || FLOAT_NE_ZERO (my))
		inv.moved = true;

	// a press on an item becomes a drag once the cursor leaves where it was
	if (inv.pressing && !inv.dragging)
	{
		dx = inv.cursor_x - inv.press_x;
		dy = inv.cursor_y - inv.press_y;
		if (dx * dx + dy * dy > INV_DRAG_PIXELS * INV_DRAG_PIXELS * inv.scale * inv.scale)
			inv.dragging = true;
	}
	return true;
}

// the first mouse button went down in the game: true when the panel took it. A press on
// an item waits for the release (SCR_InvMouseRelease): it may be dragged. With shift, and the
// right button (button 2), the game does something else with it (vrx_client 25, Panel_Mouse).
qboolean SCR_InvMouseClick (int button)
{
	const invhit_t	*hit;

	if (!SCR_InvMouseActive ())
		return false;
	// the text menus have only the first
	if (button && inv.kind == INV_KIND_MENU)
		return button == 1 ? SCR_InvMouseClick (0) : false;

	SCR_InvPlaceCursor ();
	hit = SCR_InvHitAt ();
	// a game that doesn't know the others would take them as the first
	if (button && !inv.buttons)
		return button == 1 ? SCR_InvMouseClick (0) : true;
	if (button)
	{
		if (hit && hit->index >= 0 && !inv.dragging)
			Cbuf_AddText (va ("cmd vclick %d %d %d %d\n", hit->space, hit->index, inv.menu_id, button));
		return true;
	}
	// outside the item popup drawn last it is a click on its x
	if (!hit && inv.kind == INV_KIND_ITEMS && inv.popup_framed == inv.framed)
		Cbuf_AddText (va ("cmd vclick 0 %d %d\n", inv.popup_close, inv.menu_id));
	// an element of index -1 only takes the click (the popup's box)
	if (hit && hit->index >= 0)
	{
		if (SCR_InvSlotHit (hit) && inv.slots[hit->index].color)
		{
			inv.pressing = true;
			inv.dragging = false;
			inv.press_index = hit->index;
			inv.press_menu = inv.menu_id;
			inv.press_x = inv.cursor_x;
			inv.press_y = inv.cursor_y;
			inv.drag_slot = inv.slots[hit->index];
		}
		else
			Cbuf_AddText (va ("cmd vclick %d %d %d\n", hit->space, hit->index, inv.menu_id));
		inv.hover = SCR_InvHitKey (hit);
		inv.hover_pending = false;
	}
	return true;
}

// the wheel turned a notch down (dir 1) or up (-1) in the game: true when the panel took it.
// A list moves its cursor a line, as the keys do (the game scrolls it to the cursor).
qboolean SCR_InvMouseWheel (int dir)
{
	int	page = (dir > 0) ? inv.page_next : inv.page_prev;

	if (!SCR_InvMouseActive ())
		return false;
	// the panels with pages turn them, the others keep the wheel from changing weapons under them
	if (inv.kind != INV_KIND_LIST && inv.kind != INV_KIND_MENU)
	{
		if (page >= 0)
			Cbuf_AddText (va ("cmd vclick 0 %d %d\n", page, inv.menu_id));
		return true;
	}
	Cbuf_AddText (dir > 0 ? "invnext\n" : "invprev\n");
	return true;
}

// the first mouse button came up: a press on an item ends as its click, or dropped on
// another slot
void SCR_InvMouseRelease (void)
{
	const invhit_t	*hit;
	qboolean		dragged = inv.dragging;

	if (!inv.pressing)
		return;
	inv.pressing = inv.dragging = false;
	if (!SCR_InvMouseActive () || (inv.kind != INV_KIND_ITEMS && inv.kind != INV_KIND_STASH))
		return;

	if (!dragged)
	{
		Cbuf_AddText (va ("cmd vclick 0 %d %d\n", inv.press_index, inv.press_menu));
		return;
	}
	SCR_InvPlaceCursor ();
	hit = SCR_InvHitAt ();
	if (SCR_InvDropHit (hit))
		Cbuf_AddText (va ("cmd vdrag %d %d %d\n", inv.press_index, hit->index, inv.press_menu));
}

static void SCR_InvCursor (int x, int y, int scale)
{
	static const float	shadow[4] = {0.0f, 0.0f, 0.0f, 0.45f};
	static const float	edge[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	static const float	fill[4] = {1.0f, 0.92f, 0.70f, 1.0f};
	const char			*row;
	int					pass, r, c, end;

	// its shadow, then itself
	for (pass = 0; pass < 2; pass++)
	{
		for (r = 0; r < (int)(sizeof(inv_cursor) / sizeof(inv_cursor[0])); r++)
		{
			row = inv_cursor[r];
			for (c = 0; row[c]; c = end)
			{
				for (end = c + 1; row[end] == row[c]; end++)
					;
				if (row[c] == ' ')
					continue;
				if (!pass)
					SCR_FillRGBA (x + (c + 1) * scale, y + (r + 1) * scale, (end - c) * scale, scale, shadow, NULL, -1);
				else
					SCR_FillRGBA (x + c * scale, y + r * scale, (end - c) * scale, scale,
						(row[c] == '#') ? edge : fill, NULL, (row[c] == '#') ? 0 : 15);
			}
		}
	}

	SCR_AddDirtyPoint (x, y);
	SCR_AddDirtyPoint (x + 12 * scale, y + 18 * scale);
}

// the panel's arrow at x,y, for the console's tabs
void SCR_DrawCursor (int x, int y)
{
	SCR_InvCursor (x, y, viddef.height >= 960 ? 2 : 1);
}

// after the layout: the element the cursor went onto goes to the game, and the cursor over all
static void SCR_InvMouseFrame (void)
{
	static const float	hover_edge[4] = {0.95f, 0.90f, 0.78f, 0.55f};
	const invhit_t	*hit;
	int				key, size, x, y;

	if (inv.framed != cls.realtime || !SCR_InvMouseActive ())
		return;

	// onto the same element again counts once the panel is back; a press doesn't last
	// past its panel
	if ((int)(cls.realtime - inv.mouse_framed) > 250)
	{
		inv.hover = -1;
		inv.hover_pending = false;
		inv.moved = false;
		inv.pressing = inv.dragging = false;
	}
	if (inv.kind != INV_KIND_ITEMS && inv.kind != INV_KIND_STASH)
		inv.pressing = inv.dragging = false;
	inv.mouse_framed = cls.realtime;

	SCR_InvPlaceCursor ();
	// while an item is held the selection stays (its tooltip is hidden)
	if (inv.moved && !inv.pressing)
	{
		// the cursor only takes the selection from the keys by moving
		inv.moved = false;
		hit = SCR_InvHitAt ();
		key = SCR_InvHitKey (hit);
		if (key != inv.hover)
		{
			inv.hover = key;
			inv.hover_pending = (hit != NULL && hit->index >= 0);
			if (hit)
			{
				inv.hover_space = hit->space;
				inv.hover_index = hit->index;
				inv.hover_menu = inv.menu_id;
			}
		}
	}
	if (inv.hover_pending && (int)(cls.realtime - inv.hover_sent) >= INV_HOVER_MS)
	{
		Cbuf_AddText (va ("cmd vhover %d %d %d\n", inv.hover_space, inv.hover_index, inv.hover_menu));
		inv.hover_pending = false;
		inv.hover_sent = cls.realtime;
	}

	// what the cursor is on lights up at once: the selection itself comes back from the game, up
	// to a server frame and the ping later
	if (!inv.dragging && (hit = SCR_InvHitAt ()) != NULL && hit->index >= 0)
		SCR_InvBorder (hit->x, hit->y, hit->w, hit->h, 1, hover_edge);

	// the item being dragged, at the cursor, and the slot it would go to; zoomed as the panel
	x = (int)(inv.cursor_x / inv.zoom);
	y = (int)(inv.cursor_y / inv.zoom);
	if (inv.dragging)
	{
		size = (INV_CELL - 6) * inv.scale;
		hit = SCR_InvHitAt ();
		if (SCR_InvDropHit (hit))
			SCR_InvSelectFrame (hit->x, hit->y, hit->w, hit->h, inv.scale, false);
		SCR_DrawItemModel (inv.drag_slot.model, x - size / 2, y - size / 2, size, size,
			SCR_InvModelYaw (true), inv.drag_slot.renderfx);
	}

	// in whole pixels of the screen: zoomed, its one pixel rows leave gaps
	size = (int)(inv.scale * inv.zoom + 0.5f);
	scr_zoom = 1;
	SCR_InvCursor ((int)inv.cursor_x, (int)inv.cursor_y, size > 0 ? size : 1);
	scr_zoom = inv.zoom;
}

// a center print while a panel is up: in a strip of its own over the bottom of the panel, where the
// game's letters over the panel's couldn't be read. False without a panel.
static qboolean SCR_InvNotice (const char *text)
{
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	static const float	back_top[4] = {0.24f, 0.17f, 0.07f, 0.97f};
	static const float	back_bottom[4] = {0.12f, 0.08f, 0.03f, 0.97f};
	const char			*p, *end;
	char				line[64];
	int					scale = inv.scale, lines = 0, longest = 0, x, y, w, h, len;

	if (!inv.framed || (int)(cls.realtime - inv.framed) > 250 || inv.kind == INV_KIND_MENU
		|| !cl.frame.playerstate.stats[STAT_LAYOUTS])
		return false;

	for (p = text; *p; p = *end ? end + 1 : end)
	{
		end = strchr (p, '\n');
		if (!end)
			end = p + strlen (p);
		if (longest < (int)(end - p))
			longest = (int)(end - p);
		if (end > p)
			lines++;
	}
	if (!lines)
		return true;

	scr_zoom = inv.zoom;
	w = (longest * 8 + 20) * scale;
	h = (lines * 11 + 9) * scale;
	x = inv.left + (((inv.kind == INV_KIND_CLASS) ? 520 : INV_WIDTH) * scale - w) / 2;
	y = inv.top + 200 * scale - h;
	SCR_FillRGBA (x + 3 * scale, y + 3 * scale, w, h, back_bottom, NULL, -1);
	SCR_FillRGBA (x, y, w, h, back_top, back_bottom, 0);
	SCR_InvBorder (x, y, w, h, 1, outline);
	SCR_InvBorder (x + scale, y + scale, w - 2 * scale, h - 2 * scale, 1, inv_steel_value);
	y += 5 * scale;
	for (p = text; *p; p = *end ? end + 1 : end)
	{
		end = strchr (p, '\n');
		if (!end)
			end = p + strlen (p);
		if (end == p)
			continue;
		Com_sprintf (line, sizeof(line), "%.*s", (int)(end - p), p);
		len = (int)strlen (line);
		SCR_InvText (x + (w - len * 8 * scale) / 2, y, scale, line, SCR_InvColor ('w'));
		y += 11 * scale;
	}
	scr_zoom = 1;
	return true;
}

/*
================
Target and player frames

Bars, portrait boxes and colors shared by SCR_DrawPlayerFrame and
SCR_DrawTargetFrame.
================
*/
#define TARGETBAR_WIDTH		96
#define TARGETBAR_HEIGHT	8
#define TARGETFRAME_ROW		12

// Quake 2 palette indexes
#define TARGETCOLOR_BORDER	0x00
#define TARGETCOLOR_BACK	0x2e
#define TARGETCOLOR_TRACK	0x04
#define TARGETCOLOR_GREEN	0xd2
#define TARGETCOLOR_YELLOW	0xde
#define TARGETCOLOR_RED		0xf0
#define TARGETCOLOR_SHIELD	0xf1
#define TARGETCOLOR_MANA	0x74
#define TARGETCOLOR_AMMO	0xdc
#define TARGETCOLOR_POWER	0xd0

static void SCR_DrawTargetBar (int x, int y, int width, int pct, int color, const char *text)
{
	re.DrawFill (x - 1, y - 1, width + 2, TARGETBAR_HEIGHT + 2, TARGETCOLOR_BORDER);
	re.DrawFill (x, y, width, TARGETBAR_HEIGHT, TARGETCOLOR_TRACK);
	if (pct > 0)
		re.DrawFill (x, y, width * pct / 100, TARGETBAR_HEIGHT, color);

	DrawString (x + width + 5, y, text);
}

static int SCR_HealthBarColor (int pct)
{
	if (pct > 50)
		return TARGETCOLOR_GREEN;
	if (pct > 25)
		return TARGETCOLOR_YELLOW;
	return TARGETCOLOR_RED;
}

// black border and dark background behind a portrait
static void SCR_DrawPortraitBox (int x, int y, int w, int h)
{
	re.DrawFill (x - 1, y - 1, w + 2, h + 2, TARGETCOLOR_BORDER);
	re.DrawFill (x, y, w, h, TARGETCOLOR_BACK);
}

/*
================
SCR_DrawPlayerFrame

Player frame, bottom left, drawn instead of the health/ammo/armor/mana
numbers when the server knows this client (vrx_client 4, the statusbar it
sends leaves them out): health, shield, mana and ammo bars of the player's
body (the piloted monster for player-monsters), and the equipped weapon
swaying at the bottom center, where the classic HUD had its icon (xv 148,
yb -50) but bigger. Health, ammo and mana come from the usual stats; max
health, shield and the weapon from stats 49-52, the weapon as "pickup
model\nicon" in the configstring of stat 52, max mana from stat 56 (0 = no
mana bar, also from servers that don't send it), max ammo from stat 57 (0 =
just the number). While the power armor is on, a row with its cells under the
shield: PLAYERCELLS_ON + max cells in stat 42 (older servers send an armor
icon there, without the flag), the cells in STAT_ARMOR. The bars stack
from the top, so without shield the mana bar takes its row. Each bar has the
pickup model it stands for left of it (health pack, body armor, power screen,
power cube, the ammo box of the stock ammo icons, see SCR_AmmoModel) as a 3D
icon (SCR_DrawItemIcon). The health row flashes red
when the body is hurt (SCR_PlayerHurtFlash). Over the bars, the tech the
player holds (stat 62, "pickup model\nname\nicon"): its ring facing the
viewer and its name in the ring's color (SCR_DrawTechRow).
Returns the right edge (0 when not drawn) so the target frame keeps clear.
================
*/
#define STAT_PLAYER_MAXCELLS	42
#define PLAYERCELLS_ON			0x4000
#define STAT_PLAYER_MAXHEALTH	49
#define STAT_PLAYER_SHIELD		50
#define STAT_PLAYER_MAXSHIELD	51
#define STAT_WEAPON_INFO		52

#define STAT_PLAYER_HURT		55
#define STAT_PLAYER_MAXMANA		56
#define STAT_PLAYER_MAXAMMO		57
#define STAT_PLAYER_TECH		62
#define STAT_MANA				28		// power cubes

#define PLAYERBAR_WIDTH		80
#define PLAYERFRAME_ROW		18
#define PLAYERICON_SIZE		22		// bar icons, centered on their row (they overlap the next a bit)
#define WEAPONICON_WIDTH	80		// the weapon, bottom center
#define WEAPONICON_HEIGHT	40
#define WEAPONICON_BOTTOM	10		// pixels left under it
#define HURTFLASH_TIME		600		// ms the red flash behind the health row takes to fade

#define HEALTH_MODEL		"models/items/healing/large/tris.md2"
#define ARMOR_MODEL			"models/items/armor/body/tris.md2"
#define POWER_MODEL			"models/items/armor/screen/tris.md2"
#define MANA_MODEL			"models/items/keys/power/tris.md2"

/*
================
SCR_AmmoModel

Ammo box model for the stock ammo icons the server sends in STAT_AMMO_ICON
("a_cells" ...), NULL for any other icon, which is drawn as a picture.
================
*/
static const char *SCR_AmmoModel (const char *icon)
{
	static const char *const	ammo[] = {"shells", "bullets", "cells", "rockets", "grenades", "slugs"};
	static char		path[MAX_QPATH];
	int				i;

	if (Q_strncasecmp (icon, "a_", 2))
		return NULL;

	for (i = 0; i < (int)(sizeof(ammo) / sizeof(ammo[0])); i++)
	{
		if (!Q_stricmp (icon + 2, ammo[i]))
		{
			Com_sprintf (path, sizeof(path), "models/items/ammo/%s/medium/tris.md2", ammo[i]);
			return path;
		}
	}
	return NULL;
}

/*
================
SCR_DrawPlayerBar

One row of the player frame: the model the bar stands for (or pic when there
is no model), the bar and "value/max" after it. color -1 goes from green to
red as the bar empties (health), mana, ammo and the power armor's cells fill
with a blue, an amber and a teal gradient, the ammo bar blinks red at 5 or
less and the cells at 10% or less. With no max there is only the number.
Returns the right edge of the text.
================
*/
static int SCR_DrawPlayerBar (int x, int y, const char *model, const char *pic, float yaw,
	int value, int max_value, int color)
{
	static const float	mana_top[4] = {0.35f, 0.62f, 1.0f, 1.0f};
	static const float	mana_bottom[4] = {0.08f, 0.20f, 0.70f, 1.0f};
	static const float	ammo_top[4] = {1.0f, 0.72f, 0.18f, 1.0f};
	static const float	ammo_bottom[4] = {0.72f, 0.38f, 0.02f, 1.0f};
	static const float	power_top[4] = {0.40f, 1.0f, 0.82f, 1.0f};
	static const float	power_bottom[4] = {0.04f, 0.52f, 0.40f, 1.0f};
	const float	*top, *bottom;
	char	text[32];
	int		pct, icon_y;
	qboolean	low;

	icon_y = y + (PLAYERFRAME_ROW - PLAYERICON_SIZE) / 2;
	if ((!model || !SCR_DrawItemIcon (model, x, icon_y, PLAYERICON_SIZE, yaw, 0)) && pic && pic[0])
		re.DrawStretchPic (x, icon_y, PLAYERICON_SIZE, PLAYERICON_SIZE, (char *)pic);
	x += PLAYERICON_SIZE + 3;
	y += (PLAYERFRAME_ROW - TARGETBAR_HEIGHT) / 2;

	// dead bodies go below 0 health
	if (value < 0)
		value = 0;

	if (max_value <= 0)
	{
		Com_sprintf (text, sizeof(text), "%i", value);
		DrawString (x, y, text);
		return x + (int)strlen (text) * 8;
	}

	pct = value * 100 / max_value;
	if (pct > 100)
		pct = 100;

	Com_sprintf (text, sizeof(text), "%i/%i", value, max_value);
	if (color == TARGETCOLOR_MANA || color == TARGETCOLOR_AMMO || color == TARGETCOLOR_POWER)
	{
		if (color == TARGETCOLOR_MANA)
		{
			top = mana_top;
			bottom = mana_bottom;
			low = false;
		}
		else if (color == TARGETCOLOR_AMMO)
		{
			top = ammo_top;
			bottom = ammo_bottom;
			low = value <= 5;
		}
		else
		{
			top = power_top;
			bottom = power_bottom;
			low = pct <= 10;
		}

		if (low && ((cl.frame.serverframe >> 2) & 1))
			SCR_DrawTargetBar (x, y, PLAYERBAR_WIDTH, 100, TARGETCOLOR_RED, text);
		else
			SCR_DrawTargetBar (x, y, PLAYERBAR_WIDTH, 0, 0, text);
		SCR_FillRGBA (x, y, PLAYERBAR_WIDTH * pct / 100, TARGETBAR_HEIGHT, top, bottom, color);
	}
	else
		SCR_DrawTargetBar (x, y, PLAYERBAR_WIDTH, pct, color < 0 ? SCR_HealthBarColor (pct) : color, text);

	return x + PLAYERBAR_WIDTH + 5 + (int)strlen (text) * 8;
}

/*
================
SCR_DrawTechRow

The held tech over the player frame's bars: its pickup model as a 3D icon,
facing the viewer (the rings stand across x), or its icon without the model,
and its name tinted like the ring (the CTF icons tech1-4: resistance blue,
strength green, haste orange, regeneration red). Returns the right edge of
the name.
================
*/
static int SCR_DrawTechRow (int x, int y, const char *model, const char *name, const char *icon)
{
	static const float	resistance[4] = {0.55f, 0.72f, 1.0f, 1.0f};
	static const float	strength[4] = {0.50f, 1.0f, 0.38f, 1.0f};
	static const float	haste[4] = {1.0f, 0.70f, 0.20f, 1.0f};
	static const float	regeneration[4] = {1.0f, 0.42f, 0.36f, 1.0f};
	// the techs of 2026-11-04 borrow the rings and icons of the first four (a color shell
	// over the ring in the world), so they go by name, in the color of their shell
	static const float	bounty[4] = {1.0f, 0.85f, 0.25f, 1.0f};
	static const float	dynamo[4] = {0.35f, 0.95f, 1.0f, 1.0f};
	static const float	uplink[4] = {0.82f, 0.50f, 1.0f, 1.0f};
	static const float	feedback[4] = {1.0f, 0.22f, 0.30f, 1.0f};
	static const float	other[4] = {1.0f, 1.0f, 1.0f, 1.0f};
	const float	*color;
	int			icon_y;

	icon_y = y + (PLAYERFRAME_ROW - PLAYERICON_SIZE) / 2;
	if ((!model[0] || !SCR_DrawItemIcon (model, x, icon_y, PLAYERICON_SIZE, 180, 0)) && icon[0])
		re.DrawStretchPic (x, icon_y, PLAYERICON_SIZE, PLAYERICON_SIZE, (char *)icon);
	x += PLAYERICON_SIZE + 3;

	if (!Q_stricmp (name, "Bounty"))
		color = bounty;
	else if (!Q_stricmp (name, "Dynamo"))
		color = dynamo;
	else if (!Q_stricmp (name, "Uplink"))
		color = uplink;
	else if (!Q_stricmp (name, "Lifeline"))
		color = other;		// white, like its shell
	else if (!Q_stricmp (name, "Feedback"))
		color = feedback;
	else if (!Q_stricmp (icon, "tech1"))
		color = resistance;
	else if (!Q_stricmp (icon, "tech2"))
		color = strength;
	else if (!Q_stricmp (icon, "tech3"))
		color = haste;
	else if (!Q_stricmp (icon, "tech4"))
		color = regeneration;
	else
		color = other;

	SCR_InvText (x, y + (PLAYERFRAME_ROW - 8) / 2, 1, name, color);
	return x + (int)strlen (name) * 8;
}

/*
================
SCR_PlayerHurtFlash

Strength (0-1) of the red flash behind the health row. It starts when
the server's damage counter (stat 55, mod 32768) goes up, or the health of
the same body goes down (damage to a piloted monster isn't counted), and is
stronger the bigger the hit is next to max health.
================
*/
static float SCR_PlayerHurtFlash (int health, int max_health)
{
	static int		last_body, last_hurt, last_health;
	static uint32	start;
	static float	strength;
	int				body, hurt, lost;
	float			now, hit;

	body = cl.frame.playerstate.stats[STAT_PLAYER_ENT];
	hurt = cl.frame.playerstate.stats[STAT_PLAYER_HURT];

	now = strength * (1 - (int)(cls.realtime - start) / (float)HURTFLASH_TIME);
	if (now < 0)
		now = 0;

	// a new body (respawn, morph, chasing someone else) is no hit
	if (body == last_body)
	{
		lost = (hurt - last_hurt) & 32767;
		if (lost > 16384)
			lost = 0;
		if (last_health - health > lost)
			lost = last_health - health;

		if (lost > 0)
		{
			hit = 0.45f + 0.55f * lost * 4.0f / max_health;
			if (hit > 1)
				hit = 1;
			if (hit > now)
			{
				strength = now = hit;
				start = cls.realtime;
			}
		}
	}

	last_body = body;
	last_hurt = hurt;
	last_health = health;
	return now;
}

static int SCR_DrawPlayerFrame (void)
{
	static float	flash_top[4] = {0.90f, 0.06f, 0.02f, 0};
	static float	flash_bottom[4] = {0.40f, 0.0f, 0.0f, 0};
	float	flash;
	char	weapon[96], tech[96];
	char	*icon, *tech_name, *tech_icon;
	const char	*ammo_pic;
	int		x, y, top, height, right, rows, edge, wx, wy;
	int		health, max_health, shield, max_shield, cells, max_cells, mana, max_mana, ammo, max_ammo;
	int		index, value;

	max_health = cl.frame.playerstate.stats[STAT_PLAYER_MAXHEALTH];
	if (max_health <= 0)
		return 0;

	health = cl.frame.playerstate.stats[STAT_HEALTH];
	shield = cl.frame.playerstate.stats[STAT_PLAYER_SHIELD];
	max_shield = cl.frame.playerstate.stats[STAT_PLAYER_MAXSHIELD];
	cells = cl.frame.playerstate.stats[STAT_ARMOR];
	value = cl.frame.playerstate.stats[STAT_PLAYER_MAXCELLS];
	max_cells = (value & PLAYERCELLS_ON) ? value & (PLAYERCELLS_ON - 1) : 0;
	mana = cl.frame.playerstate.stats[STAT_MANA];
	max_mana = cl.frame.playerstate.stats[STAT_PLAYER_MAXMANA];

	weapon[0] = 0;
	icon = weapon;
	index = cl.frame.playerstate.stats[STAT_WEAPON_INFO];
	if (index > 0 && index < MAX_CONFIGSTRINGS)
	{
		Q_strncpy (weapon, cl.configstrings[index], sizeof(weapon)-1);
		icon = strchr (weapon, '\n');
		if (icon)
			*icon++ = 0;
		else
			icon = weapon + strlen (weapon);
	}

	ammo = cl.frame.playerstate.stats[STAT_AMMO];
	max_ammo = cl.frame.playerstate.stats[STAT_PLAYER_MAXAMMO];
	ammo_pic = NULL;
	value = cl.frame.playerstate.stats[STAT_AMMO_ICON];
	if (value > 0 && value < MAX_IMAGES && cl.configstrings[CS_IMAGES+value][0])
		ammo_pic = cl.configstrings[CS_IMAGES+value];
	// the server sends an empty cells icon for weapons and modes without ammo
	if (max_ammo <= 0 && ammo <= 0)
		ammo_pic = NULL;

	if (!weapon[0] && !icon[0])
		index = 0;		// morphed: no weapon

	// held tech: "model\nname\nicon"
	tech[0] = 0;
	tech_name = tech_icon = tech;
	value = cl.frame.playerstate.stats[STAT_PLAYER_TECH];
	if (value > 0 && value < MAX_CONFIGSTRINGS)
	{
		Q_strncpy (tech, cl.configstrings[value], sizeof(tech)-1);
		tech_name = strchr (tech, '\n');
		if (tech_name)
		{
			*tech_name++ = 0;
			tech_icon = strchr (tech_name, '\n');
			if (tech_icon)
				*tech_icon++ = 0;
			else
				tech_icon = tech_name + strlen (tech_name);
		}
		else
			tech_name = tech_icon = tech + strlen (tech);
	}

	// the tech, health, shield, power armor, mana and ammo bars, those there are
	rows = (tech_name[0] != 0) + 1 + (max_shield > 0) + (max_cells > 0) + (max_mana > 0) + (ammo_pic != NULL);
	height = rows * PLAYERFRAME_ROW;

	x = 4;
	top = viddef.height - 4 - height;

	y = top;
	right = 0;
	if (tech_name[0])
	{
		right = SCR_DrawTechRow (x, y, tech, tech_name, tech_icon);
		y += PLAYERFRAME_ROW;
	}

	// a band behind the health icon and bar
	flash = SCR_PlayerHurtFlash (health, max_health);
	if (flash > 0)
	{
		flash_top[3] = flash_bottom[3] = flash * 0.7f;
		SCR_FillRGBA (x - 2, y, PLAYERICON_SIZE + 3 + PLAYERBAR_WIDTH + 4, PLAYERFRAME_ROW, flash_top, flash_bottom,
			flash > 0.4f ? TARGETCOLOR_RED : -1);
	}

	edge = SCR_DrawPlayerBar (x, y, HEALTH_MODEL, NULL, 210, health, max_health, -1);
	if (right < edge)
		right = edge;

	if (max_shield > 0)
	{
		y += PLAYERFRAME_ROW;
		edge = SCR_DrawPlayerBar (x, y, ARMOR_MODEL, NULL, 180, shield, max_shield, TARGETCOLOR_SHIELD);
		if (right < edge)
			right = edge;
	}

	if (max_cells > 0)
	{
		y += PLAYERFRAME_ROW;
		edge = SCR_DrawPlayerBar (x, y, POWER_MODEL, "i_powerscreen", 180, cells, max_cells, TARGETCOLOR_POWER);
		if (right < edge)
			right = edge;
	}

	if (max_mana > 0)
	{
		y += PLAYERFRAME_ROW;
		edge = SCR_DrawPlayerBar (x, y, MANA_MODEL, NULL, 210, mana, max_mana, TARGETCOLOR_MANA);
		if (right < edge)
			right = edge;
	}

	if (ammo_pic)
	{
		y += PLAYERFRAME_ROW;
		edge = SCR_DrawPlayerBar (x, y, SCR_AmmoModel (ammo_pic), ammo_pic, 210, ammo, max_ammo, TARGETCOLOR_AMMO);
		if (right < edge)
			right = edge;
	}

	// weapon: pickup model, or its icon when it has none
	if (index > 0)
	{
		wx = (viddef.width - WEAPONICON_WIDTH) / 2;
		wy = viddef.height - WEAPONICON_BOTTOM - WEAPONICON_HEIGHT;
		if (!SCR_DrawItemModel (weapon, wx, wy, WEAPONICON_WIDTH, WEAPONICON_HEIGHT, ITEMMODEL_SWAY, 0) && icon[0])
			re.DrawStretchPic (wx + (WEAPONICON_WIDTH - 32) / 2, wy + (WEAPONICON_HEIGHT - 32) / 2, 32, 32, icon);
		SCR_AddDirtyPoint (wx, wy);
		SCR_AddDirtyPoint (wx + WEAPONICON_WIDTH - 1, wy + WEAPONICON_HEIGHT - 1);
	}

	// the first icon sticks out over the top
	SCR_AddDirtyPoint (0, top - (PLAYERICON_SIZE - PLAYERFRAME_ROW) / 2);
	SCR_AddDirtyPoint (right, viddef.height - 1);

	return right;
}

/*
================
SCR_DrawSummonHUD

Vortex: the player's summons (svc_vrx_summons, vrx_client 14, G_UpdateSummonHUD
in p_hud.c), on the left of the screen. Each one is its 3D model, animated as
in the world and seen a little from above, with a green health bar to its
right, a blue armor bar under it when it has armor and an amber ammo bar when
it has ammo (sentries, the autocannon). The spores (beside their model) and the
auras on the player are lines of text. The server sends the whole list every
frame and it goes when that stops; older servers send lines of text in stats
32-39 instead (SCR_DrawSummonText).
================
*/
#define	MAX_SUMMONS			8		// the server sends up to MAX_SUMMON_HUD (8)
#define	SUMMON_TIMEOUT		300		// ms the list stays without news from the server
#define	SUMMON_MODEL		28		// the model's square
#define	SUMMON_ROW			30		// a row with a model or bars
#define	SUMMON_TEXT_ROW		10		// a line of text with no model
#define	SUMMON_BAR_WIDTH	40
#define	SUMMON_BAR_HEIGHT	4
#define	SUMMON_BAR_GAP		2		// the dark edges of two bars touch
#define	SUMMON_PITCH		15		// degrees the view looks down on the models
#define	SUMMON_YAW			150		// facing the viewer in 3/4, as the target frame's portrait

static summoninfo_t	summons[MAX_SUMMONS], old_summons[MAX_SUMMONS];
static int			num_summons, num_old_summons;
static int			summons_time;	// cls.realtime of the last list

void SCR_ClearSummons (void)
{
	memcpy (old_summons, summons, sizeof(summons));
	num_old_summons = num_summons;
	num_summons = 0;
	summons_time = cls.realtime;
}

void SCR_AddSummon (const summoninfo_t *summon)
{
	summoninfo_t	*s;
	int				i;

	if (num_summons == MAX_SUMMONS)
		return;

	s = &summons[num_summons++];
	*s = *summon;

	// it goes on from its frame in the last list, as entities do between server frames
	s->oldframe = s->frame;
	if (s->flags & SUMMON_TEXT)
		return;
	for (i = 0; i < num_old_summons; i++)
	{
		if (old_summons[i].entnum == s->entnum && old_summons[i].modelindex == s->modelindex)
		{
			s->oldframe = old_summons[i].frame;
			break;
		}
	}
}

// bounds of frame 0 of a model in the map's list; brush models (*n) have no file
static qboolean SCR_SummonBounds (int modelindex, vec3_t center, vec3_t half)
{
	const char	*path;

	if (modelindex <= 0 || modelindex >= MAX_MODELS || !cl.model_draw[modelindex])
		return false;
	path = cl.configstrings[CS_MODELS + modelindex];
	if (!path[0] || path[0] == '*')
		return false;
	return SCR_ModelBounds (path, center, half);
}

// the summon's model, with its part under it, framed in a size x size box
static void SCR_DrawSummonModel (const summoninfo_t *s, int x, int y, int size)
{
	entity_t	ents[2];
	vec3_t		center, half, part_center, part_half, mins, maxs;
	float		tan_fov, sp, cp, sy, cy, across, deep, up, dist, ahead, below;
	int			i, num_ents;

	if (!SCR_SummonBounds (s->modelindex, center, half))
		return;

	memset (ents, 0, sizeof(ents));
	ents[0].model = cl.model_draw[s->modelindex];
	ents[0].skinnum = s->skinnum;
	ents[0].frame = s->frame;
	ents[0].oldframe = s->oldframe;
	ents[0].backlerp = 1.0f - cl.lerpfrac;
	ents[0].flags = RF_FULLBRIGHT;
	num_ents = 1;

	for (i = 0; i < 3; i++)
	{
		mins[i] = center[i] - half[i];
		maxs[i] = center[i] + half[i];
	}

	// the part stands part_height under the model's origin, both are framed
	if ((s->flags & SUMMON_PART) && SCR_SummonBounds (s->part_modelindex, part_center, part_half))
	{
		part_center[2] -= s->part_height;
		for (i = 0; i < 3; i++)
		{
			if (mins[i] > part_center[i] - part_half[i])
				mins[i] = part_center[i] - part_half[i];
			if (maxs[i] < part_center[i] + part_half[i])
				maxs[i] = part_center[i] + part_half[i];
		}
		ents[1].model = cl.model_draw[s->part_modelindex];
		ents[1].flags = RF_FULLBRIGHT;
		num_ents = 2;
	}

	for (i = 0; i < 3; i++)
	{
		center[i] = (mins[i] + maxs[i]) * 0.5f;
		half[i] = (maxs[i] - mins[i]) * 0.5f;
	}

	// far enough for the wider of the side across and the height seen from
	// the near edge, as SCR_DrawItemIcon, with room for the animation
	tan_fov = (float)tan (PORTRAIT_FOV * 0.5f * M_PI / 180.0f);
	sp = (float)sin (SUMMON_PITCH * M_PI / 180.0f);
	cp = (float)cos (SUMMON_PITCH * M_PI / 180.0f);
	sy = (float)sin (SUMMON_YAW * M_PI / 180.0f);
	cy = (float)cos (SUMMON_YAW * M_PI / 180.0f);
	across = half[0] * (float)fabs (sy) + half[1] * (float)fabs (cy);
	deep = half[0] * (float)fabs (cy) + half[1] * (float)fabs (sy);
	up = half[2] * cp + deep * sp;
	dist = ((across > up ? across : up) / tan_fov + deep * cp + half[2] * sp) * 1.1f;
	ahead = dist * cp;
	below = dist * sp;

	// both turn around the model's origin, placed so the rotated center lands on the view axis
	ents[0].origin[0] = ahead - (center[0] * cy - center[1] * sy);
	ents[0].origin[1] = -(center[0] * sy + center[1] * cy);
	ents[0].origin[2] = -below - center[2];
	ents[0].angles[1] = SUMMON_YAW;
	VectorCopy (ents[0].origin, ents[0].oldorigin);
	if (num_ents == 2)
	{
		VectorCopy (ents[0].origin, ents[1].origin);
		ents[1].origin[2] -= s->part_height;
		VectorCopy (ents[1].origin, ents[1].oldorigin);
		ents[1].angles[1] = SUMMON_YAW;
	}

	SCR_RenderHUDEntities (ents, num_ents, x, y, size, size, SUMMON_PITCH);
}

// a thin bar on a dark band; renderers without DrawFillRGBA get palette colors
static void SCR_DrawSummonBar (int x, int y, int pct, const float *top, const float *bottom, int fallback)
{
	static const float	back[4] = {0.0f, 0.0f, 0.0f, 0.7f};

	SCR_FillRGBA (x - 1, y - 1, SUMMON_BAR_WIDTH + 2, SUMMON_BAR_HEIGHT + 2, back, NULL, TARGETCOLOR_BORDER);
	if (pct > 0)
		SCR_FillRGBA (x, y, (SUMMON_BAR_WIDTH * pct + 99) / 100, SUMMON_BAR_HEIGHT, top, bottom, fallback);
}

static int SCR_SummonRow (const summoninfo_t *s)
{
	return (s->modelindex || !(s->flags & SUMMON_TEXT)) ? SUMMON_ROW : SUMMON_TEXT_ROW;
}

void SCR_DrawSummonHUD (void)
{
	static const float	health_top[4] = {0.45f, 1.0f, 0.40f, 1.0f};
	static const float	health_bottom[4] = {0.10f, 0.62f, 0.12f, 1.0f};
	static const float	armor_top[4] = {0.40f, 0.72f, 1.0f, 1.0f};
	static const float	armor_bottom[4] = {0.08f, 0.28f, 0.85f, 1.0f};
	static const float	ammo_top[4] = {1.0f, 0.72f, 0.18f, 1.0f};
	static const float	ammo_bottom[4] = {0.72f, 0.38f, 0.02f, 1.0f};
	const summoninfo_t	*s;
	int		i, x, y, by, row, bars, top, height, right, edge;

	if (!num_summons || (int)(cls.realtime - summons_time) > SUMMON_TIMEOUT)
	{
		SCR_DrawSummonText ();
		return;
	}

	height = 0;
	for (i = 0; i < num_summons; i++)
		height += SCR_SummonRow (&summons[i]);

	// models at the left edge, bars and text right of them
	x = 4 + SUMMON_MODEL + 3;
	top = y = (viddef.height - height) / 2;
	right = x + SUMMON_BAR_WIDTH;
	for (i = 0; i < num_summons; i++)
	{
		s = &summons[i];
		row = SCR_SummonRow (s);
		if (s->modelindex)
			SCR_DrawSummonModel (s, 4, y + (row - SUMMON_MODEL) / 2, SUMMON_MODEL);

		if (s->flags & SUMMON_TEXT)
		{
			DrawString (x, y + (row - 8) / 2, s->text);
			edge = x + (int)strlen (s->text) * 8;
			if (right < edge)
				right = edge;
		}
		else
		{
			bars = 1 + ((s->flags & SUMMON_ARMOR) != 0) + ((s->flags & SUMMON_AMMO) != 0);
			by = y + (row - bars * SUMMON_BAR_HEIGHT - (bars - 1) * SUMMON_BAR_GAP) / 2;
			SCR_DrawSummonBar (x, by, s->health, health_top, health_bottom, TARGETCOLOR_GREEN);
			if (s->flags & SUMMON_ARMOR)
			{
				by += SUMMON_BAR_HEIGHT + SUMMON_BAR_GAP;
				SCR_DrawSummonBar (x, by, s->armor, armor_top, armor_bottom, TARGETCOLOR_SHIELD);
			}
			if (s->flags & SUMMON_AMMO)
			{
				by += SUMMON_BAR_HEIGHT + SUMMON_BAR_GAP;
				SCR_DrawSummonBar (x, by, s->ammo, ammo_top, ammo_bottom, TARGETCOLOR_AMMO);
			}
		}
		y += row;
	}

	SCR_AddDirtyPoint (0, top);
	SCR_AddDirtyPoint (right, top + height - 1);
}

/*
================
SCR_DrawTargetFrame

Target frame for the ID target, drawn instead of the old one-line ID string
when the server knows this client (vrx_client 2): the name above a 3D
portrait, health and shield bars to its right and the type resists under
them. Bar fills come in stats 45/46 and the texts in the configstring of
stat 47, "name\nhealth\nshield\ntype resists" (it may span several slots).
keep_clear_x is the player frame's right edge.
================
*/
#define STAT_ID_HEALTHBAR	45
#define STAT_ID_SHIELDBAR	46
#define STAT_ID_INFO		47

void SCR_DrawTargetFrame (int keep_clear_x)
{
	char	info[256];
	char	*line[4];
	char	*p;
	int		i, index, n, rows;
	int		x, y, left, top, height, size;
	int		health, shield;

	index = cl.frame.playerstate.stats[STAT_ID_INFO];
	if (index <= 0 || index >= MAX_CONFIGSTRINGS)
		return;

	Q_strncpy (info, cl.configstrings[index], sizeof(info)-1);
	if (!info[0])
		return;

	line[0] = info;
	n = 1;
	for (p = info; *p && n < 4; p++)
	{
		if (*p == '\n')
		{
			*p = 0;
			line[n++] = p + 1;
		}
	}
	for (i = n; i < 4; i++)
		line[i] = "";

	health = cl.frame.playerstate.stats[STAT_ID_HEALTHBAR];
	shield = cl.frame.playerstate.stats[STAT_ID_SHIELDBAR];

	size = 0;
	if (scr_targetmodel->intvalue)
	{
		size = scr_targetmodel_size->intvalue;
		if (size < 24)
			size = 24;
		else if (size > 128)
			size = 128;
	}

	rows = 1;
	if (shield)
		rows++;
	if (line[3][0])
		rows++;

	height = rows * TARGETFRAME_ROW;
	if (height < size)
		height = size;

	// where the old ID string started ("xv 0") unless the player frame reaches
	// there; bottom kept clear of the spectator / vote strings (yb -58, yb -60)
	left = viddef.width / 2 - 160;
	if (left < keep_clear_x + 12)
		left = keep_clear_x + 12;
	x = left;
	top = viddef.height - 62 - height;

	DrawString (x, top - 10, line[0]);

	if (size)
	{
		SCR_DrawPortraitBox (x, top, size, size);
		SCR_DrawCapturedModel (&cl_targetmodel, x, top, size, scr_targetmodel->intvalue);
		x += size + 6;
	}

	// bars centered against the portrait
	y = top + (height - rows * TARGETFRAME_ROW) / 2 + 2;

	SCR_DrawTargetBar (x, y, TARGETBAR_WIDTH, health, SCR_HealthBarColor (health), line[1]);
	y += TARGETFRAME_ROW;

	if (shield)
	{
		SCR_DrawTargetBar (x, y, TARGETBAR_WIDTH, shield, TARGETCOLOR_SHIELD, line[2]);
		y += TARGETFRAME_ROW;
	}

	if (line[3][0])
		DrawString (x, y, line[3]);

	SCR_AddDirtyPoint (left, top - 10);
	SCR_AddDirtyPoint (x + TARGETBAR_WIDTH + 5 + 8*16, top + height);
}

/*
================
Floating damage numbers

The server (vrx_client 3) sends the damage this player dealt, one entry per
target and server frame, at the point of impact. Each number pops out of the
target like a spark, Diablo style: launched up and to a random side, pulled
back down by gravity and faded out. Drawn with the dmgfont atlas when the
renderer has DrawPicRegion and the pic is installed, else with conchars.

From vrx_client 13 also what the player itself got (DMGNUM_ON_SELF), drawn on
its own character and only in third person, each kind along its own curve so
they never pile up on the body: the health gained (green, "+") rises from the
shoulders and bends to the left, the armor (blue, "+") the same to the right,
the damage taken (red) drops from the waist and bends to the left. Numbers of
a kind that come close together take a steeper or a flatter curve in turn.

From vrx_client 16 a hit that missed entirely (Ghost, Second Chance, ghostly
or high level monsters) says "DODGE" instead (DMGNUM_DODGE): on the target
like a number, or on the player's own character, darting off to the right of
its waist.

With scr_damagenumbers_merge (seconds) the hits on one target are added up
per kind for that long and shown as one number, bigger numbers instead of a
spray of small ones; a killing blow shows its sum at once.
================
*/
#include "cl_dmgfont.h"

#define MAX_DMGNUMS			64		// the oldest is replaced when full
#define DMGNUM_LIFE			900		// ms
#define DMGNUM_CRIT_LIFE	1200
#define DMGNUM_GAIN_LIFE	1300	// health and armor gained
#define DMGNUM_FADE			0.4f	// last part of the life spent fading out
#define DMGNUM_POP			120		// ms to shrink from the spawn size
#define DMGNUM_POP_SCALE	1.8f
#define DMGNUM_CRIT_SCALE	1.35f
#define DMGNUM_MINION_SCALE	0.75f
#define DMGNUM_SELF_SCALE	0.85f	// on the player's own character, close to the camera
#define DMGNUM_SELF_HEIGHT	20		// gains start over the player's origin: about the shoulders
#define DMGNUM_SELF_TAKEN_HEIGHT	4	// and the damage taken about the waist
#define DMGNUM_SELF_LIFE	1100	// damage taken
#define DMGNUM_SELF_POP_SCALE	1.35f	// drawn over the character, pops less
#define DMGNUM_SELF_BURST	600		// ms: a number this close to the last of its kind takes the next curve
#define DMGNUM_DODGE_SCALE	0.8f	// a whole word, smaller than the numbers
#define DMGNUM_GRAVITY		8.0f	// digit heights per second squared

typedef struct
{
	vec3_t	origin;
	int		start;		// cls.realtime, 0 = free
	int		life;
	int		flags;
	float	x0, y0;		// start, digit heights from the projected point
	float	vx, vy;		// launch speed, digit heights per second
	float	ax, ay;		// pull (gravity for the sparks), digit heights per second squared
	char	text[8];
} dmgnum_t;

// the player's own numbers, in digit heights (screen y grows down)
typedef struct
{
	int		flag;
	float	x0, y0, vx, vy, ax, ay;
	float	lane_y;		// a burst also starts this much higher and lower in turn
} selfpath_t;

static const selfpath_t selfpaths[] =
{
	{DMGNUM_DODGE,	 2.6f,  0.0f,	 4.5f, -0.8f,	-3.0f,  0.4f,	1.1f},	// darts off to the right (before TAKEN, it has both)
	{DMGNUM_HEAL,	-0.9f, -0.2f,	-0.5f, -3.6f,	-5.0f,  1.8f,	0},		// up, then left
	{DMGNUM_ARMOR,	 0.9f, -0.2f,	 0.5f, -3.6f,	 5.0f,  1.8f,	0},		// up, then right
	{DMGNUM_TAKEN,	 0.3f,  0.4f,	-0.6f,  3.2f,	-5.5f, -1.6f,	0},		// down, then left
};
#define NUM_SELFPATHS	(int)(sizeof(selfpaths) / sizeof(selfpaths[0]))

// the main curve, a steeper one and a flatter one
static const float	selfnum_spread[3] = {1.0f, 0.72f, 1.4f};
static const float	selfnum_lane_y[3] = {0, -1.0f, 1.0f};
static int			selfnum_lane[NUM_SELFPATHS], selfnum_time[NUM_SELFPATHS];

static dmgnum_t	dmgnums[MAX_DMGNUMS];
static int		dmgnum_next;
static int		dmgfont_state;	// 0 = not checked yet, 1 = installed, -1 = missing

/*
The color of each kind is a cvar (scr_dmgcolor_*, the damage numbers menu):
a name from the palette, "#rrggbb", or "r g b" from 0 to 255 (or 0 to 1).
Anything else draws the kind's default.
*/
const dmgkind_t dmgkinds[DMGKIND_COUNT] =
{
	{"scr_dmgcolor_damage",	"your damage",	"gold",		"1234"},
	{"scr_dmgcolor_crit",	"critical",		"orange",	"2.5K"},
	{"scr_dmgcolor_summon",	"your summons",	"silver",	"87"},
	{"scr_dmgcolor_taken",	"damage taken",	"red",		"56"},
	{"scr_dmgcolor_heal",	"health",		"green",	"+120"},
	{"scr_dmgcolor_armor",	"armor",		"blue",		"+45"},
	{"scr_dmgcolor_dodge",	"dodge",		"ghost",	"DODGE"},
};

// the palette: these names and their colors, in the same order
const char *dmgcolor_names[] =
{
	"white", "silver", "ghost", "gold", "yellow", "orange", "red", "crimson",
	"pink", "magenta", "purple", "blue", "cobalt", "cyan", "teal", "green", "lime",
	NULL
};

static const float dmgcolor_rgb[][3] =
{
	{1.0f, 1.0f, 1.0f},		// white
	{0.85f, 0.85f, 0.85f},	// silver
	{0.85f, 0.88f, 1.0f},	// ghost
	{1.0f, 0.86f, 0.30f},	// gold
	{1.0f, 1.0f, 0.25f},	// yellow
	{1.0f, 0.55f, 0.12f},	// orange
	{1.0f, 0.22f, 0.18f},	// red
	{0.85f, 0.06f, 0.15f},	// crimson
	{1.0f, 0.45f, 0.75f},	// pink
	{1.0f, 0.25f, 1.0f},	// magenta
	{0.68f, 0.40f, 1.0f},	// purple
	{0.4f, 0.75f, 1.0f},	// blue
	{0.25f, 0.45f, 1.0f},	// cobalt
	{0.30f, 1.0f, 1.0f},	// cyan
	{0.20f, 0.85f, 0.70f},	// teal
	{0.35f, 1.0f, 0.40f},	// green
	{0.70f, 1.0f, 0.20f},	// lime
};

// the cvars as last parsed
static struct
{
	char	string[64];
	float	rgb[3];
	int		parsed;
} dmgcolor_cache[DMGKIND_COUNT];

static int SCR_DamageColorIndex (const char *s)
{
	int		i;

	for (i = 0; dmgcolor_names[i]; i++)
		if (!Q_stricmp (s, dmgcolor_names[i]))
			return i;

	return -1;
}

qboolean SCR_IsDamageColorName (const char *s)
{
	return SCR_DamageColorIndex (s) >= 0;
}

static qboolean SCR_ParseDamageColor (const char *s, float *rgb)
{
	unsigned	v;
	float		c[3];
	int			i, bytes;

	while (*s == ' ')
		s++;

	i = SCR_DamageColorIndex (s);
	if (i >= 0)
	{
		VectorCopy (dmgcolor_rgb[i], rgb);
		return true;
	}

	if (*s == '#')
		s++;
	if (strlen (s) == 6 && strspn (s, "0123456789abcdefABCDEF") == 6)
	{
		v = (unsigned)strtoul (s, NULL, 16);
		rgb[0] = ((v >> 16) & 255) / 255.0f;
		rgb[1] = ((v >> 8) & 255) / 255.0f;
		rgb[2] = (v & 255) / 255.0f;
		return true;
	}

	if (sscanf (s, "%f %f %f", &c[0], &c[1], &c[2]) == 3)
	{
		// 0-255 unless all of them fit 0-1
		bytes = (c[0] > 1 || c[1] > 1 || c[2] > 1);
		for (i = 0; i < 3; i++)
		{
			rgb[i] = bytes ? c[i] / 255.0f : c[i];
			rgb[i] = (rgb[i] < 0) ? 0 : (rgb[i] > 1) ? 1 : rgb[i];
		}
		return true;
	}

	return false;
}

static void SCR_DamageColor (int kind, float *rgb)
{
	const char	*s = scr_dmgcolor[kind]->string;

	if (!dmgcolor_cache[kind].parsed || strcmp (dmgcolor_cache[kind].string, s))
	{
		Q_strncpy (dmgcolor_cache[kind].string, s, sizeof(dmgcolor_cache[kind].string) - 1);
		if (!SCR_ParseDamageColor (s, dmgcolor_cache[kind].rgb))
			SCR_ParseDamageColor (dmgkinds[kind].color, dmgcolor_cache[kind].rgb);
		dmgcolor_cache[kind].parsed = 1;
	}

	VectorCopy (dmgcolor_cache[kind].rgb, rgb);
}

static int SCR_DamageKind (int flags)
{
	if (flags & DMGNUM_DODGE)
		return DMGKIND_DODGE;
	if (flags & DMGNUM_TAKEN)
		return DMGKIND_TAKEN;
	if (flags & DMGNUM_HEAL)
		return DMGKIND_HEAL;
	if (flags & DMGNUM_ARMOR)
		return DMGKIND_ARMOR;
	if (flags & DMGNUM_CRIT)
		return DMGKIND_CRIT;
	if (flags & DMGNUM_MINION)
		return DMGKIND_SUMMON;
	return DMGKIND_DAMAGE;
}

// 1234, 12.3K, 123K, 1.2M ...
static void SCR_FormatDamage (int damage, char *out, size_t size)
{
	double	v;
	char	suffix;

	if (damage < 10000)
	{
		Com_sprintf (out, size, "%d", damage);
		return;
	}

	if (damage < 999500)
	{
		v = damage / 1e3;
		suffix = 'K';
	}
	else if (damage < 999500000)
	{
		v = damage / 1e6;
		suffix = 'M';
	}
	else
	{
		v = damage / 1e9;
		suffix = 'B';
	}

	Com_sprintf (out, size, v < 99.95 ? "%.1f%c" : "%.0f%c", v, suffix);
}

static void SCR_SpawnDamageNumber (const vec3_t origin, int damage, int flags)
{
	dmgnum_t	*d;

	d = &dmgnums[dmgnum_next];
	dmgnum_next = (dmgnum_next + 1) % MAX_DMGNUMS;

	VectorCopy (origin, d->origin);
	d->start = cls.realtime;
	d->flags = flags;

	if (flags & DMGNUM_ON_SELF)
	{
		const selfpath_t	*p;
		float				f;
		int					k;

		for (k = 0; k < NUM_SELFPATHS - 1 && !(flags & selfpaths[k].flag); k++)
			;
		p = &selfpaths[k];

		// a burst fans out: each number turns sooner or later than the last
		if (cls.realtime - selfnum_time[k] > DMGNUM_SELF_BURST)
			selfnum_lane[k] = 0;
		else
			selfnum_lane[k] = (selfnum_lane[k] + 1) % 3;
		selfnum_time[k] = cls.realtime;
		f = selfnum_spread[selfnum_lane[k]] * (0.92f + 0.16f * random());

		d->x0 = p->x0 + 0.3f * (2 * random() - 1);
		d->y0 = p->y0 + 0.2f * (2 * random() - 1) + p->lane_y * selfnum_lane_y[selfnum_lane[k]];
		d->vx = p->vx;
		d->vy = p->vy / f;
		d->ax = p->ax * f;
		d->ay = p->ay;

		if (flags & DMGNUM_DODGE)
		{
			d->life = DMGNUM_SELF_LIFE;
			Q_strncpy (d->text, "DODGE", sizeof(d->text) - 1);
		}
		else if (flags & DMGNUM_TAKEN)
		{
			d->life = DMGNUM_SELF_LIFE;
			SCR_FormatDamage (damage, d->text, sizeof(d->text));
		}
		else
		{
			d->life = DMGNUM_GAIN_LIFE;
			d->text[0] = '+';
			SCR_FormatDamage (damage, d->text + 1, sizeof(d->text) - 1);
		}
		return;
	}

	d->life = (flags & DMGNUM_CRIT) ? DMGNUM_CRIT_LIFE : DMGNUM_LIFE;
	d->x0 = d->y0 = 0;
	d->vx = (1.0f + random()) * (random() < 0.5f ? -1.0f : 1.0f);
	d->vy = -(3.0f + random());
	d->ax = 0;
	d->ay = DMGNUM_GRAVITY;
	if (flags & DMGNUM_CRIT)
	{
		d->vx *= 1.3f;
		d->vy *= 1.25f;
	}

	if (flags & DMGNUM_DODGE)
		Q_strncpy (d->text, "DODGE", sizeof(d->text) - 1);
	else
		SCR_FormatDamage (damage, d->text, sizeof(d->text));
}

#define MAX_DMGMERGE		32
#define DMGMERGE_MAX_TIME	2000	// ms
#define DMGMERGE_NEAR		64		// without the target's number, hits this close are the same target

// hits being added up (scr_damagenumbers_merge): one per target and kind
typedef struct
{
	vec3_t	origin;		// the last hit's
	int		start;		// cls.realtime of the first, 0 = free
	int		entnum;		// 0 when the server doesn't say
	int		kind;		// DMGKIND_*
	int		flags;		// all of the hits'
	int		damage;
} dmgmerge_t;

static dmgmerge_t	dmgmerges[MAX_DMGMERGE];

static int SCR_DamageMergeTime (void)
{
	int		msec = (int)(scr_damagenumbers_merge->value * 1000);

	return (msec < 0) ? 0 : (msec > DMGMERGE_MAX_TIME) ? DMGMERGE_MAX_TIME : msec;
}

static void SCR_FlushDamageMerge (dmgmerge_t *m)
{
	SCR_SpawnDamageNumber (m->origin, m->damage, m->flags);
	m->start = 0;
}

// the sums whose time is up go out as numbers (all of them with merging off); ones
// long overdue (the numbers were off, a map was loading) are dropped instead
static void SCR_RunDamageMerges (void)
{
	dmgmerge_t	*m;
	int			i, age, window = SCR_DamageMergeTime ();

	for (i = 0, m = dmgmerges; i < MAX_DMGMERGE; i++, m++)
	{
		if (!m->start)
			continue;
		age = cls.realtime - m->start;
		if (age > window + 500)
			m->start = 0;
		else if (age >= window)
			SCR_FlushDamageMerge (m);
	}
}

void SCR_AddDamageNumber (const vec3_t origin, int damage, int flags, int entnum)
{
	dmgmerge_t	*m, *slot;
	vec3_t		delta;
	int			i, kind;

	if (!scr_damagenumbers->intvalue || damage <= 0)
		return;
	if ((flags & DMGNUM_ON_SELF) && !scr_damagenumbers_self->intvalue)
		return;

	kind = SCR_DamageKind (flags);
	if (!SCR_DamageMergeTime () || kind == DMGKIND_DODGE)
	{
		SCR_SpawnDamageNumber (origin, damage, flags);
		return;
	}

	// the target's open sum of this kind (the player's own kinds are only the player's)
	slot = NULL;
	for (i = 0, m = dmgmerges; i < MAX_DMGMERGE; i++, m++)
	{
		if (!m->start)
		{
			if (!slot || slot->start)
				slot = m;
			continue;
		}
		if (!slot || (slot->start && m->start < slot->start))
			slot = m;		// a free one, else the oldest

		if (m->kind != kind)
			continue;
		if (!(flags & DMGNUM_ON_SELF))
		{
			if (entnum || m->entnum)
			{
				if (m->entnum != entnum)
					continue;
			}
			else
			{
				VectorSubtract (m->origin, origin, delta);
				if (DotProduct (delta, delta) > DMGMERGE_NEAR * DMGMERGE_NEAR)
					continue;
			}
		}

		m->damage += damage;
		m->flags |= flags;
		VectorCopy (origin, m->origin);
		if (flags & DMGNUM_KILL)
			SCR_FlushDamageMerge (m);
		return;
	}

	// a killing blow with nothing added up shows as it is
	if (flags & DMGNUM_KILL)
	{
		SCR_SpawnDamageNumber (origin, damage, flags);
		return;
	}

	// all full: the oldest goes out early
	if (slot->start)
		SCR_FlushDamageMerge (slot);

	VectorCopy (origin, slot->origin);
	slot->start = cls.realtime;
	slot->entnum = entnum;
	slot->kind = kind;
	slot->flags = flags;
	slot->damage = damage;
}

static const dmgglyph_t *SCR_DamageGlyph (char c)
{
	int		i;

	for (i = 0; i < (int)(sizeof(dmgfont_glyphs) / sizeof(dmgfont_glyphs[0])); i++)
		if (dmgfont_glyphs[i].c == c)
			return &dmgfont_glyphs[i];

	return NULL;
}

// text centered on x,y, digits height pixels tall
static void SCR_DrawDamageText (float x, float y, float height, const char *text, const float *color)
{
	const dmgglyph_t	*g;
	const char			*s;
	float				scale, width, pen, top;

	scale = height / DMGFONT_DIGIT;

	width = 0;
	for (s = text; *s; s++)
		if ((g = SCR_DamageGlyph (*s)) != NULL)
			width += g->advance;

	pen = x - width * scale * 0.5f;
	top = y - DMGFONT_CELL * scale * 0.5f;

	for (s = text; *s; s++)
	{
		if ((g = SCR_DamageGlyph (*s)) == NULL)
			continue;

		vre.DrawPicRegion (pen + g->xoff * scale, top, g->w * scale, DMGFONT_CELL * scale,
			(float)g->x / DMGFONT_WIDTH, (float)g->y / DMGFONT_HEIGHT,
			(float)(g->x + g->w) / DMGFONT_WIDTH, (float)(g->y + DMGFONT_CELL) / DMGFONT_HEIGHT,
			color, DMGFONT_PIC);

		pen += g->advance * scale;
	}
}

// the damage numbers' font is installed and can be drawn (SCR_DrawDamageText)
static qboolean SCR_DamageFont (void)
{
	int		w, h;

	if (!dmgfont_state)
	{
		re.DrawGetPicSize (&w, &h, DMGFONT_PIC);
		dmgfont_state = (w > 0) ? 1 : -1;
		if (dmgfont_state < 0)
			Com_DPrintf ("Damage numbers: %s not found, using the console font\n", DMGFONT_PIC + 1);
	}
	return dmgfont_state > 0 && vre.DrawPicRegion;
}

// a kind's sample number centered on x,y in its color (the damage numbers menu)
void SCR_DrawDamageSample (int x, int y, int height, int kind)
{
	float	color[4];

	if (kind < 0 || kind >= DMGKIND_COUNT)
		return;

	SCR_DamageColor (kind, color);
	color[3] = 1;
	if (SCR_DamageFont ())
		SCR_DrawDamageText ((float)x, (float)y, (float)height, dmgkinds[kind].sample, color);
	else
		DrawString (x - (int)strlen (dmgkinds[kind].sample) * 4, y - 4, dmgkinds[kind].sample);
}

void SCR_DrawDamageNumbers (void)
{
	extern cvar_t	*cl_thirdperson;
	dmgnum_t	*d;
	vec3_t		origin, delta;
	float		color[4];
	float		tanx, tany, base, size, dist;
	float		x, y, t, frac;
	int			i, msec;
	qboolean	font;

	if (!scr_damagenumbers->intvalue || cls.state != ca_active || !cl.refresh_prepped)
		return;

	SCR_RunDamageMerges ();
	font = SCR_DamageFont ();

	tanx = (float)tan (cl.refdef.fov_x * M_PI / 360.0);
	tany = (float)tan (cl.refdef.fov_y * M_PI / 360.0);

	base = viddef.height / 26.0f * scr_damagenumbers_scale->value;

	for (i = 0, d = dmgnums; i < MAX_DMGNUMS; i++, d++)
	{
		if (!d->start)
			continue;

		msec = cls.realtime - d->start;
		if (msec < 0 || msec >= d->life)
		{
			d->start = 0;
			continue;
		}

		// the player's own numbers follow its character, seen only from behind it
		if (d->flags & DMGNUM_ON_SELF)
		{
			if (!cl_thirdperson->intvalue)
				continue;
			VectorCopy (cl.smoothed_origin, origin);
			origin[2] += (d->flags & DMGNUM_TAKEN) ? DMGNUM_SELF_TAKEN_HEIGHT : DMGNUM_SELF_HEIGHT;
		}
		else
			VectorCopy (d->origin, origin);

		// project the point of impact
		VectorSubtract (origin, cl.refdef.vieworg, delta);
		dist = DotProduct (delta, cl.v_forward);
		if (dist < 4)
			continue;

		x = cl.refdef.x + cl.refdef.width * 0.5f * (1 + DotProduct (delta, cl.v_right) / (dist * tanx));
		y = cl.refdef.y + cl.refdef.height * 0.5f * (1 - DotProduct (delta, cl.v_up) / (dist * tany));

		size = base;
		if (d->flags & DMGNUM_ON_SELF)
			size *= DMGNUM_SELF_SCALE;
		else if (d->flags & DMGNUM_CRIT)
			size *= DMGNUM_CRIT_SCALE;
		else if (d->flags & DMGNUM_MINION)
			size *= DMGNUM_MINION_SCALE;
		if (d->flags & DMGNUM_DODGE)
			size *= DMGNUM_DODGE_SCALE;

		// far away targets get somewhat smaller numbers
		if (dist > 384)
			size *= (dist < 640) ? 384 / dist : 0.6f;

		// spark arc, or the curve of the player's own kind
		t = msec * 0.001f;
		x += (d->x0 + d->vx * t + 0.5f * d->ax * t * t) * size;
		y += (d->y0 + d->vy * t + 0.5f * d->ay * t * t) * size;

		// the character stands near the bottom edge: its numbers stay on the screen
		if (d->flags & DMGNUM_ON_SELF)
		{
			if (y > cl.refdef.y + cl.refdef.height - size * 0.6f)
				y = cl.refdef.y + cl.refdef.height - size * 0.6f;
			if (y < cl.refdef.y + size * 0.6f)
				y = cl.refdef.y + size * 0.6f;
		}

		if (x < cl.refdef.x || x > cl.refdef.x + cl.refdef.width ||
			y < cl.refdef.y || y > cl.refdef.y + cl.refdef.height)
			continue;

		// pops in big and settles
		if (msec < DMGNUM_POP)
			size *= 1 + (((d->flags & DMGNUM_ON_SELF) ? DMGNUM_SELF_POP_SCALE : DMGNUM_POP_SCALE) - 1) * (1 - (float)msec / DMGNUM_POP);

		frac = (float)msec / d->life;
		color[3] = (frac < 1 - DMGNUM_FADE) ? 1 : (1 - frac) / DMGNUM_FADE;

		SCR_DamageColor (SCR_DamageKind (d->flags), color);

		if (font)
			SCR_DrawDamageText (x, y, size, d->text, color);
		else
			DrawString ((int)x - (int)strlen (d->text) * 4, (int)y - 4, d->text);
	}
}

/*
================
SCR_DrawMarkers

Vortex: the monsters to hunt (svc_vrx_marker, vrx_client 12, INV_SendMarkers
in invasion.c): the cursed monsters of invasion, whose aura drains everyone
around them through walls (a purple skull), the vanguard, whose death ends
the wave (a green crosshair), and from vrx_client 15 the bosses of every mode
(a bigger horned skull, red, with a bar of its health). An icon over each one,
drawn over the world so it shows through walls, with how far it is under it;
off the screen it waits at the edge with an arrow toward the monster. Inside a
cursed aura it pulses red. The server sends the whole list every frame, the
markers go when it stops coming.
================
*/
#define	MAX_MARKERS		8		// the server sends up to MAX_VRX_MARKERS (8)
#define	MARKER_TIMEOUT	300		// ms the markers stay without news from the server
#define	MARKER_UNITS	32.0f	// map units in a meter, for the distance
#define	MARKER_BOSS_TALENT	131	// PARENT_OF_HELL (Talents.h): its cell is lorc/daemon-skull, the boss's icon

typedef struct
{
	int		entnum;
	vec3_t	point;		// the top of its box
	int		flags;
	int		health;		// a boss's, in percent
} marker_t;

static marker_t	markers[MAX_MARKERS];
static int		num_markers;
static int		markers_time;	// cls.realtime of the last list

void SCR_ClearMarkers (void)
{
	num_markers = 0;
	markers_time = cls.realtime;
}

void SCR_AddMarker (int entnum, const vec3_t point, int flags, int health)
{
	marker_t	*m;

	if (num_markers == MAX_MARKERS)
		return;

	m = &markers[num_markers++];
	m->entnum = entnum;
	VectorCopy (point, m->point);
	m->flags = flags;
	m->health = health;
}

// a triangle len pixels long with its tip at x,y, pointing out of the screen
// through edge (0 left, 1 right, 2 top, 3 bottom)
static void SCR_MarkerArrow (int x, int y, int len, int edge, const float *rgba)
{
	int	i;

	for (i = 0; i < len; i++)
	{
		switch (edge)
		{
		case 0:		SCR_FillRGBA (x + i, y - i, 1, 2 * i + 1, rgba, NULL, -1);	break;
		case 1:		SCR_FillRGBA (x - i, y - i, 1, 2 * i + 1, rgba, NULL, -1);	break;
		case 2:		SCR_FillRGBA (x - i, y + i, 2 * i + 1, 1, rgba, NULL, -1);	break;
		default:	SCR_FillRGBA (x - i, y - i, 2 * i + 1, 1, rgba, NULL, -1);	break;
		}
	}
}

void SCR_DrawMarkers (void)
{
	static const float	cursed[3] = {0.80f, 0.30f, 1.00f};	// the purple of its shell
	static const float	aura[3] = {1.00f, 0.15f, 0.25f};
	static const float	vanguard[3] = {0.30f, 1.00f, 0.45f};	// the green of its shell
	static const float	boss[3] = {1.00f, 0.32f, 0.12f};
	static const float	shadow[4] = {0.0f, 0.0f, 0.0f, 0.8f};
	static const float	track[4] = {0.15f, 0.04f, 0.02f, 0.85f};
	const marker_t		*m;
	const centity_t		*cent;
	vec3_t				pos, delta;
	float				color[4], tanx, tany, halfw, halfh, fwd, dx, dy, kx, ky, pulse;
	int					i, size, isize, icon, cell, tsize, len, drop, bar, barw, x, y, edge;
	char				text[16];

	if (!scr_markers->intvalue || cls.state != ca_active || !cl.refresh_prepped
		|| !num_markers || cls.realtime - markers_time > MARKER_TIMEOUT)
		return;

	tanx = (float)tan (cl.refdef.fov_x * M_PI / 360.0);
	tany = (float)tan (cl.refdef.fov_y * M_PI / 360.0);

	size = viddef.height / 24;
	if (size < 16)
		size = 16;
	tsize = size * 3 / 8;
	if (tsize < 8)
		tsize = 8;
	len = size / 3;
	drop = (size >= 32) ? 2 : 1;

	// backwards: the bosses come first, so they end up on top
	for (i = num_markers - 1; i >= 0; i--)
	{
		m = &markers[i];

		// a boss: a bigger icon and its health bar between it and the distance
		if (m->flags & VRXMARK_BOSS)
		{
			isize = size * 4 / 3;
			bar = (size >= 32) ? 7 : 6;	// its frame, 2 pixels to the distance
		}
		else
		{
			isize = size;
			bar = 0;
		}

		// the icon, its arrow and what goes under it stay on the screen
		halfw = cl.refdef.width * 0.5f - isize;
		halfh = cl.refdef.height * 0.5f - isize - bar - tsize;

		// where the monster is drawn, when it is in the frame: smoother than the server's point
		VectorCopy (m->point, pos);
		if (m->entnum > 0 && m->entnum < MAX_EDICTS)
		{
			cent = &cl_entities[m->entnum];
			if (cent->serverframe == cl.frame.serverframe)
			{
				VectorSubtract (m->point, cent->current.origin, delta);
				VectorAdd (cent->lerp_origin, delta, pos);
			}
		}

		VectorSubtract (pos, cl.refdef.vieworg, delta);
		Com_sprintf (text, sizeof(text), "%dm", (int)(VectorLength (delta) / MARKER_UNITS + 0.5f));

		fwd = DotProduct (delta, cl.v_forward);
		dx = DotProduct (delta, cl.v_right);
		dy = -DotProduct (delta, cl.v_up);
		edge = -1;
		if (fwd > 4)
		{
			dx *= cl.refdef.width * 0.5f / (fwd * tanx);
			dy *= cl.refdef.height * 0.5f / (fwd * tany);
		}
		else
		{
			// behind the player: on the bottom edge, or on the side it is
			dy = (float)fabs (dy) + 1;
		}

		// off the screen: to the edge, along the way to it
		if (fwd <= 4 || dx < -halfw || dx > halfw || dy < -halfh || dy > halfh)
		{
			kx = (dx != 0) ? halfw / (float)fabs (dx) : 1e9f;
			ky = (dy != 0) ? halfh / (float)fabs (dy) : 1e9f;
			if (kx < ky)
			{
				dx *= kx;
				dy *= kx;
				edge = (dx < 0) ? 0 : 1;
			}
			else
			{
				dx *= ky;
				dy *= ky;
				edge = (dy < 0) ? 2 : 3;
			}
		}

		x = (int)(cl.refdef.x + cl.refdef.width * 0.5f + dx);
		y = (int)(cl.refdef.y + cl.refdef.height * 0.5f + dy);

		// inside a cursed aura: a fast pulse from purple to red, and a bit bigger
		icon = isize;
		cell = TALENTICON_MONSTERS;
		if (m->flags & VRXMARK_BOSS)
		{
			VectorCopy (boss, color);
			color[3] = 1.0f;
			cell = SCR_TalentIconCell (MARKER_BOSS_TALENT);
		}
		else if (m->flags & VRXMARK_VANGUARD)
		{
			VectorCopy (vanguard, color);
			color[3] = 0.9f;
			cell = TALENTICON_FRAGS;
		}
		else if (m->flags & VRXMARK_INRANGE)
		{
			pulse = 0.5f + 0.5f * (float)sin (cls.realtime * 0.012f);
			color[0] = cursed[0] + (aura[0] - cursed[0]) * pulse;
			color[1] = cursed[1] + (aura[1] - cursed[1]) * pulse;
			color[2] = cursed[2] + (aura[2] - cursed[2]) * pulse;
			color[3] = 1.0f;
			icon = (int)(size * (1 + 0.15f * pulse));
		}
		else
		{
			VectorCopy (cursed, color);
			color[3] = 0.9f;
		}

		if (SCR_TreeIcon (cell, x - icon / 2 + drop, y - icon / 2 + drop, icon, shadow))
			SCR_TreeIcon (cell, x - icon / 2, y - icon / 2, icon, color);
		else
			SCR_FillRGBA (x - isize / 4, y - isize / 4, isize / 2, isize / 2, color, NULL, -1);

		// the boss's health: a dark frame, the track, what it has left
		if (bar)
		{
			barw = isize * 3 / 4;
			SCR_FillRGBA (x - barw / 2, y + isize / 2, barw, bar - 2, shadow, NULL, -1);
			SCR_FillRGBA (x - barw / 2 + 1, y + isize / 2 + 1, barw - 2, bar - 4, track, NULL, -1);
			SCR_FillRGBA (x - barw / 2 + 1, y + isize / 2 + 1, (barw - 2) * m->health / 100, bar - 4, color, NULL, -1);
		}

		SCR_InvTextSize (x - (int)strlen (text) * tsize / 2, y + isize / 2 + bar + 1, tsize, text, color);

		switch (edge)
		{
		case 0:	SCR_MarkerArrow (x - isize / 2 - len, y, len, 0, color);						break;
		case 1:	SCR_MarkerArrow (x + isize / 2 + len, y, len, 1, color);						break;
		case 2:	SCR_MarkerArrow (x, y - isize / 2 - len, len, 2, color);						break;
		case 3:	SCR_MarkerArrow (x, y + isize / 2 + bar + tsize + len + 1, len, 3, color);	break;
		}
	}
}

/*
================
SCR_DrawBowCharge

Vortex: the bow's draw (STAT_BOW_CHARGE, vrx_client 21, Bow_ChargeStat in
p_rogue.c), as two arcs of segments either side of the crosshair, like the
limbs of the bow, that fill from the bottom with the % of a full charge's damage
the arrow would do now. Steel blue while drawing, cyan once fully drawn (held,
it charges), and fully charged white and pulsing, a ring bursting out of the
crosshair when it gets there (the server also sounds a chime then).
================
*/
#define STAT_BOW_CHARGE			63
#define BOWCHARGE_DRAWN			128
#define BOWCHARGE_SEGMENTS		8		// a side
#define BOWCHARGE_ARC			55.0f	// degrees above and below the crosshair's line
#define BOWCHARGE_FLASH			300		// ms the ring of a full charge takes to fade out
#define BOWCHARGE_FLASH_DOTS	24

extern cvar_t	*scr_crosshair_x, *scr_crosshair_y;

static void SCR_DrawBowCharge (void)
{
	static const float	track[4] = {0.02f, 0.04f, 0.07f, 0.6f};
	static const float	drawing[4] = {0.35f, 0.62f, 0.90f, 0.95f};
	static const float	charging[4] = {0.30f, 0.88f, 1.00f, 1.00f};
	static int			full_time;		// cls.realtime it got fully charged, 0 = it isn't
	int					value = cl.frame.playerstate.stats[STAT_BOW_CHARGE];
	int					pct, side, i, size, cx, cy, x, y, elapsed;
	float				scale, radius, lit, amount, angle, pulse, f, r;
	float				color[4], glow[4];
	qboolean			full;

	if (value <= 0)
	{
		full_time = 0;
		return;
	}

	pct = value & ~BOWCHARGE_DRAWN;
	if (pct > 100)
		pct = 100;
	full = pct >= 100 && (value & BOWCHARGE_DRAWN);
	if (!full)
		full_time = 0;
	else if (!full_time)
		full_time = cls.realtime ? cls.realtime : 1;

	scale = viddef.height / 480.0f;
	if (scale < 1)
		scale = 1;
	size = (int)(2.5f * scale + 0.5f);
	if (size < 2)
		size = 2;
	radius = 15 * scale;
	if (crosshair->intvalue && crosshair_pic[0] && radius < crosshair_width * 0.5f + 5 * scale)
		radius = crosshair_width * 0.5f + 5 * scale;
	V_CrosshairOffset (&x, &y);	// round the crosshair, in third person too
	cx = scr_vrect.x + scr_vrect.width / 2 + scr_crosshair_x->intvalue + x;
	cy = scr_vrect.y + scr_vrect.height / 2 + scr_crosshair_y->intvalue + y;

	if (full)
	{
		pulse = 0.5f + 0.5f * (float)sin (cls.realtime * 0.019);	// 3 a second
		color[0] = 0.80f + 0.20f * pulse;
		color[1] = 0.95f;
		color[2] = 1.00f;
		color[3] = 1.00f;
		glow[0] = 0.30f;
		glow[1] = 0.80f;
		glow[2] = 1.00f;
		glow[3] = 0.20f + 0.25f * pulse;
	}
	else
		memcpy (color, (value & BOWCHARGE_DRAWN) ? charging : drawing, sizeof(color));

	lit = pct * BOWCHARGE_SEGMENTS / 100.0f;
	for (side = -1; side <= 1; side += 2)
	{
		for (i = 0; i < BOWCHARGE_SEGMENTS; i++)
		{
			angle = (-BOWCHARGE_ARC + 2 * BOWCHARGE_ARC * i / (BOWCHARGE_SEGMENTS - 1)) * (float)M_PI / 180.0f;
			x = cx + (int)(side * cos (angle) * radius) - size / 2;
			y = cy - (int)(sin (angle) * radius) - size / 2;

			if (full)
				SCR_FillRGBA (x - size / 2, y - size / 2, size * 2, size * 2, glow, NULL, -1);
			SCR_FillRGBA (x, y, size, size, track, NULL, -1);

			amount = lit - i;
			if (amount <= 0)
				continue;
			if (amount < 1)
			{
				float part[4];

				memcpy (part, color, sizeof(part));
				part[3] *= amount;
				SCR_FillRGBA (x, y, size, size, part, NULL, -1);
			}
			else
				SCR_FillRGBA (x, y, size, size, color, NULL, full ? 15 : 0xf1);
		}
	}

	// the ring of a full charge
	if (full && (elapsed = cls.realtime - full_time) < BOWCHARGE_FLASH)
	{
		f = (float)elapsed / BOWCHARGE_FLASH;
		r = radius + 14 * scale * f;
		glow[0] = 0.70f;
		glow[1] = 0.95f;
		glow[2] = 1.00f;
		glow[3] = 0.85f * (1 - f);
		for (i = 0; i < BOWCHARGE_FLASH_DOTS; i++)
		{
			angle = 2 * (float)M_PI * i / BOWCHARGE_FLASH_DOTS;
			x = cx + (int)(cos (angle) * r) - size / 2;
			y = cy - (int)(sin (angle) * r) - size / 2;
			SCR_FillRGBA (x, y, size, size, glow, NULL, -1);
		}
	}
}

/*
================
SCR_TrackXP

The experience gained since the last call, from the level (stat 41) and the
"progress range" of stat 54, counted when those numbers change: on a new level,
the rest of the old one plus the progress in the new one. The numbers are an
unreliable configstring and can come a packet after the level, so a new level
waits for them. The gains go into XPRATE_SLOTS slots of XPRATE_SLOT ms for the
experience per minute (SCR_XPPerMinute). A level that goes down (another
character), XPRATE_IDLE without numbers (spectating, away) or a new map
(SCR_ResetRates) starts the count over.
================
*/
#define XPRATE_SLOT		10000	// ms
#define XPRATE_SLOTS	30		// the last 5 minutes
#define XPRATE_MIN		60000	// ms the rate is counted over at least, so the first kills don't read as a lot per minute
#define XPRATE_IDLE		60000

static int		xp_slot_gain[XPRATE_SLOTS];
static uint32	xp_slot_num[XPRATE_SLOTS];	// cls.realtime / XPRATE_SLOT of the gains in that slot
static uint32	xp_rate_start, xp_seen_time;

static int SCR_TrackXP (int level, int progress, int range)
{
	static int	last_level, last_progress, last_range;
	uint32		slot;
	int			gain, i;

	if (!xp_rate_start || level < last_level || (int)(cls.realtime - xp_seen_time) > XPRATE_IDLE)
	{
		memset (xp_slot_gain, 0, sizeof(xp_slot_gain));
		xp_rate_start = xp_seen_time = cls.realtime;
		last_level = level;
		last_progress = progress;
		last_range = range;
		return 0;
	}
	xp_seen_time = cls.realtime;

	if (progress == last_progress && range == last_range)
		return 0;

	if (level > last_level)
		gain = last_range - last_progress + progress;
	else if (progress > last_progress)
		gain = progress - last_progress;
	else
		gain = 0;
	last_level = level;
	last_progress = progress;
	last_range = range;
	if (gain <= 0)
		return 0;

	slot = cls.realtime / XPRATE_SLOT;
	i = slot % XPRATE_SLOTS;
	if (xp_slot_num[i] != slot)
	{
		xp_slot_num[i] = slot;
		xp_slot_gain[i] = 0;
	}
	xp_slot_gain[i] += gain;
	return gain;
}

/*
================
SCR_XPPerMinute

The experience gained per minute over the last XPRATE_SLOTS slots, or since
the count started if that is shorter (XPRATE_MIN at least).
================
*/
static int SCR_XPPerMinute (void)
{
	uint32	slot = cls.realtime / XPRATE_SLOT;
	int		i, sum = 0, msec, window;

	for (i = 0; i < XPRATE_SLOTS; i++)
		if (slot - xp_slot_num[i] < XPRATE_SLOTS)
			sum += xp_slot_gain[i];

	msec = (int)(cls.realtime - xp_rate_start);
	window = (XPRATE_SLOTS - 1) * XPRATE_SLOT + (int)(cls.realtime % XPRATE_SLOT);
	if (msec > window)
		msec = window;
	if (msec < XPRATE_MIN)
		msec = XPRATE_MIN;
	return (int)((double)sum * 60000 / msec);
}

/*
================
SCR_AddDamageDealt

Damage the player and its summons dealt (svc_vrx_damage: the hits of the
floating numbers, counted with those off too), for the damage per second of the
character plate: DPS_SLOTS slots of DPS_SLOT ms. A hit after the whole window
without any, or the first on a new map (SCR_ResetRates), starts a new fight,
the rate is counted from it.
================
*/
#define DPS_SLOT	500		// ms
#define DPS_SLOTS	10		// the last 5 seconds
#define DPS_MIN		1000	// ms the rate is counted over at least, so the first hit doesn't read as a lot per second

static int		dps_slot_damage[DPS_SLOTS];
static uint32	dps_slot_num[DPS_SLOTS];	// cls.realtime / DPS_SLOT of the damage in that slot
static uint32	dps_fight_start, dps_last_hit;
static int		dps_shown;					// what SCR_DrawDPSLine shows, read every DPS_REFRESH ms
static uint32	dps_shown_time;

void SCR_AddDamageDealt (int damage, int flags)
{
	uint32	slot;
	int		i;

	if (damage <= 0 || (flags & (DMGNUM_ON_SELF | DMGNUM_DODGE)))
		return;

	if (!dps_last_hit || (int)(cls.realtime - dps_last_hit) > DPS_SLOTS * DPS_SLOT)
		dps_fight_start = cls.realtime;
	dps_last_hit = cls.realtime;

	slot = cls.realtime / DPS_SLOT;
	i = slot % DPS_SLOTS;
	if (dps_slot_num[i] != slot)
	{
		dps_slot_num[i] = slot;
		dps_slot_damage[i] = 0;
	}
	dps_slot_damage[i] += damage;
}

/*
================
SCR_DamagePerSecond

The damage dealt per second over the last DPS_SLOTS slots, or since the fight
started if that is shorter (DPS_MIN at least); 0 with no hits in them.
================
*/
static int SCR_DamagePerSecond (void)
{
	uint32	slot = cls.realtime / DPS_SLOT;
	int		i, sum = 0, msec, window;

	for (i = 0; i < DPS_SLOTS; i++)
		if (slot - dps_slot_num[i] < DPS_SLOTS)
			sum += dps_slot_damage[i];
	if (sum <= 0)
		return 0;

	msec = (int)(cls.realtime - dps_fight_start);
	window = (DPS_SLOTS - 1) * DPS_SLOT + (int)(cls.realtime % DPS_SLOT);
	if (msec > window)
		msec = window;
	if (msec < DPS_MIN)
		msec = DPS_MIN;
	return (int)((double)sum * 1000 / msec);
}

/*
================
SCR_ResetRates

On a new map (CL_ParseServerData): the experience per minute and the damage
per second start over, nothing of the last map counts.
================
*/
void SCR_ResetRates (void)
{
	memset (xp_slot_gain, 0, sizeof(xp_slot_gain));
	xp_rate_start = 0;	// SCR_TrackXP takes the next numbers as the start

	memset (dps_slot_damage, 0, sizeof(dps_slot_damage));
	dps_last_hit = 0;
	dps_shown = 0;
	dps_shown_time = 0;
}

/*
================
SCR_DrawXPLine

A line of the character plate ending at right, y its top: a dim label and
a value in color, in the order given.
================
*/
static void SCR_DrawXPLine (int right, int y, const char *first, const float *first_color,
	const char *second, const float *second_color)
{
	int x;

	x = right - (int)(strlen (first) + strlen (second)) * 8;
	SCR_InvText (x, y, 1, first, first_color);
	SCR_InvText (x + (int)strlen (first) * 8, y, 1, second, second_color);
}

/*
================
SCR_DrawXPFrame

The experience bar, x,y its top left. A Vortex server that knows this client
(vrx_client 4) sends the experience of this level as numbers, "progress
range" in the configstring of stat 54 (range 0 = max level): the bar fills
smoothly, the part just gained shows ahead of the fill, the gains of the last
kills add up beside it and a new level flashes the bar gold. Under the
character plate (plate) the numbers go under the bar on its right, without the
percent ('%' in conchars reads as an X), then the experience per minute and
the time to the next level at that rate; else the percent goes after the bar
and the numbers under it on the left. Returns the bottom of what it drew, 0
without the numbers.
================
*/
#define STAT_EQUIPPED	0		// configstring index: "E:n/4 S:n/7 M:n/max", runes equipped, in the stash, maps
#define STAT_XPBAR	40
#define STAT_LEVEL	41
#define STAT_XP_INFO	54
#define STAT_HUD_PLATE	61		// not 0 = the character plate

#define XPBAR_WIDTH		112
#define XPBAR_HEIGHT	8
#define XPGAIN_TIME		1500	// ms the gain stays beside the bar after the last one
#define XPLEVEL_TIME	1200	// ms the level up flash takes to fade

static uint32	xp_level_time;	// cls.realtime of the last new level, flashes the bar

static int SCR_DrawXPFrame (int x, int y, int width, qboolean plate)
{
	static const float	border[4] = {0.0f, 0.0f, 0.0f, 0.90f};
	static const float	track[4] = {0.05f, 0.03f, 0.08f, 0.75f};
	static const float	fill_top[4] = {0.78f, 0.48f, 1.0f, 0.95f};
	static const float	fill_bottom[4] = {0.32f, 0.08f, 0.58f, 0.95f};
	static const float	gained[4] = {1.0f, 0.92f, 1.0f, 0.55f};
	static const float	max_top[4] = {1.0f, 0.85f, 0.35f, 0.95f};
	static const float	max_bottom[4] = {0.55f, 0.35f, 0.05f, 0.95f};
	static const float	numbers[4] = {0.80f, 0.74f, 0.88f, 1.0f};
	static const float	dim[4] = {0.58f, 0.56f, 0.66f, 1.0f};
	static const float	eta_color[4] = {1.0f, 0.86f, 0.50f, 1.0f};
	static const float	gain_color[4] = {0.90f, 0.72f, 1.0f, 1.0f};
	static float		flash[4] = {1.0f, 0.85f, 0.30f, 0};
	static int			last_level, gain;
	static uint32		gain_time;
	static float		shown;
	int					index, level, progress, range, msec, rate, minutes, bottom, new_gain;
	float				target, step;
	char				text[32], amount[16], total[16];

	index = cl.frame.playerstate.stats[STAT_XP_INFO];
	if (index <= 0 || index >= MAX_CONFIGSTRINGS)
		return 0;
	if (sscanf (cl.configstrings[index], "%d %d", &progress, &range) != 2)
		return 0;

	level = cl.frame.playerstate.stats[STAT_LEVEL];
	target = 1;
	if (range > 0)
		target = (float)progress / range;
	if (target < 0)
		target = 0;
	else if (target > 1)
		target = 1;

	// a new level starts filling from empty; gains add up while one is shown
	if (level != last_level)
	{
		if (last_level && level > last_level)
		{
			xp_level_time = cls.realtime;
			shown = 0;
		}
		else
			shown = target;
		last_level = level;
	}
	new_gain = SCR_TrackXP (level, progress, range);
	if (new_gain > 0)
	{
		if ((int)(cls.realtime - gain_time) > XPGAIN_TIME)
			gain = 0;
		gain += new_gain;
		gain_time = cls.realtime;
	}

	if (shown > target)
		shown = target;
	else
	{
		step = (target - shown) * cls.frametime * 4.0f + cls.frametime * 0.05f;
		shown += step;
		if (shown > target)
			shown = target;
	}

	SCR_FillRGBA (x - 1, y - 1, width + 2, XPBAR_HEIGHT + 2, border, NULL, TARGETCOLOR_BORDER);
	SCR_FillRGBA (x, y, width, XPBAR_HEIGHT, track, NULL, TARGETCOLOR_TRACK);
	if (range > 0)
	{
		SCR_FillRGBA (x, y, (int)(width * target), XPBAR_HEIGHT, gained, NULL, -1);
		SCR_FillRGBA (x, y, (int)(width * shown), XPBAR_HEIGHT, fill_top, fill_bottom, TARGETCOLOR_SHIELD);
	}
	else
		SCR_FillRGBA (x, y, width, XPBAR_HEIGHT, max_top, max_bottom, TARGETCOLOR_YELLOW);

	msec = (int)(cls.realtime - xp_level_time);
	if (xp_level_time && msec < XPLEVEL_TIME)
	{
		flash[3] = 1 - (float)msec / XPLEVEL_TIME;
		SCR_FillRGBA (x - 1, y - 1, width + 2, XPBAR_HEIGHT + 2, flash, NULL, -1);
	}

	bottom = y + XPBAR_HEIGHT + 3 + 8;
	if (plate)
	{
		if (range > 0)
		{
			SCR_InvThousands (progress, amount, sizeof(amount));
			SCR_InvThousands (range, total, sizeof(total));
			Com_sprintf (text, sizeof(text), "%s / %s XP", amount, total);
			SCR_InvText (x + width - (int)strlen (text) * 8, y + XPBAR_HEIGHT + 3, 1, text, numbers);

			// at this rate, the minutes to the next level, rounded up
			rate = SCR_XPPerMinute ();
			SCR_InvThousands (rate, amount, sizeof(amount));
			SCR_DrawXPLine (x + width, bottom + 2, amount, numbers, " XP/min", dim);
			bottom += 2 + 8;

			if (rate > 0)
			{
				minutes = (range - progress + rate - 1) / rate;
				if (minutes < 60)
					Com_sprintf (text, sizeof(text), "~%dm", minutes);
				else if (minutes < 100 * 60)
					Com_sprintf (text, sizeof(text), "~%dh %02dm", minutes / 60, minutes % 60);
				else
					Com_sprintf (text, sizeof(text), "99h+");
			}
			else
				Com_sprintf (text, sizeof(text), "--");
			SCR_DrawXPLine (x + width, bottom + 2, "Level up in ", dim, text, eta_color);
			bottom += 2 + 8;
		}
		else
			SCR_InvText (x + width - 9 * 8, y + XPBAR_HEIGHT + 3, 1, "MAX LEVEL", max_top);
	}
	else if (range > 0)
	{
		Com_sprintf (text, sizeof(text), "%i%%", (int)(target * 100));
		DrawString (x + width + 4, y, text);
		Com_sprintf (text, sizeof(text), "%i/%i", progress, range);
		DrawString (x, y + XPBAR_HEIGHT + 3, text);
	}
	else
		DrawString (x + width + 4, y, "MAX");

	if (gain > 0 && (int)(cls.realtime - gain_time) < XPGAIN_TIME)
	{
		Com_sprintf (text, sizeof(text), "+%i", gain);
		if (plate)
			SCR_InvText (x - 6 - (int)strlen (text) * 8, y, 1, text, gain_color);
		else
			DrawAltString (x - 6 - (int)strlen (text) * 8, y, text);
	}

	SCR_AddDirtyPoint (x - 6 - 8*8, y - 1);
	SCR_AddDirtyPoint (viddef.width - 1, bottom);
	return bottom;
}

/*
================
SCR_DrawDPSLine

Under the experience lines of the character plate, ending at right, y the
bottom of what is above: the damage per second (SCR_DamagePerSecond), read
every DPS_REFRESH ms so it doesn't flicker, in orange while there is any.
Returns its bottom.
================
*/
#define DPS_REFRESH		250		// ms

static int SCR_DrawDPSLine (int right, int y)
{
	static const float	dps_color[4] = {1.0f, 0.60f, 0.40f, 1.0f};
	static const float	dim[4] = {0.58f, 0.56f, 0.66f, 1.0f};
	char				amount[16];

	if (!dps_shown_time || (int)(cls.realtime - dps_shown_time) >= DPS_REFRESH)
	{
		dps_shown = SCR_DamagePerSecond ();
		dps_shown_time = cls.realtime;
	}

	SCR_InvThousands (dps_shown, amount, sizeof(amount));
	SCR_DrawXPLine (right, y + 2, amount, dps_shown > 0 ? dps_color : dim, " DPS", dim);

	SCR_AddDirtyPoint (right - 16 * 8, y + 2);
	SCR_AddDirtyPoint (right - 1, y + 2 + 8);
	return y + 2 + 8;
}

/*
================
SCR_DrawPlateRow

A row under the experience bar, x,y its top left: a mark on its left, the
model of a panel tab (SCR_DrawItemIcon), a number in color and what it is.
flash (0-1) lights the row up in flash_rgb.
================
*/
#define POINTS_ROW			18
#define POINTS_ICON			22		// as the player frame's, overlapping the next row a bit
#define POINTS_FLASH_TIME	1500	// ms the flash of a new point takes to fade

static void SCR_DrawPlateRow (int x, int y, int width, int tab, const char *number, const char *label,
	const float *mark, const float *color, const float *label_color, float flash, const float *flash_rgb)
{
	float	flash_top[4], flash_bottom[4];
	int		tx;

	if (flash > 0)
	{
		VectorCopy (flash_rgb, flash_top);
		VectorCopy (flash_rgb, flash_bottom);
		flash_top[3] = 0.55f * flash;
		flash_bottom[3] = flash_top[3] * 0.3f;
		SCR_FillRGBA (x - 2, y, width, POINTS_ROW, flash_top, flash_bottom, -1);
	}

	SCR_FillRGBA (x - 2, y + 2, 2, POINTS_ROW - 4, mark, NULL, TARGETCOLOR_AMMO);
	SCR_DrawItemIcon (inv_tabs[tab].model, x + 2, y + (POINTS_ROW - POINTS_ICON) / 2, POINTS_ICON, 210,
		inv_tabs[tab].renderfx);

	tx = x + 2 + POINTS_ICON + 3;
	SCR_InvText (tx, y + (POINTS_ROW - 8) / 2, 1, number, color);
	tx += ((int)strlen (number) + 1) * 8;
	SCR_InvText (tx, y + (POINTS_ROW - 8) / 2, 1, label, label_color);

	SCR_AddDirtyPoint (x - 2, y - (POINTS_ICON - POINTS_ROW) / 2);
	SCR_AddDirtyPoint (x - 2 + width, y + POINTS_ROW + (POINTS_ICON - POINTS_ROW) / 2);
}

/*
================
SCR_DrawSpendPoints

The points the player has to spend (stats 58-60, SCR_TabPoints) under the XP
bar, from x,y: a row for each kind there are points of, with the model of its
panel tab, an amber mark and the count, pulsing. A row flashes when its count
goes up (a new level). Returns the top of the next row.
================
*/
static int SCR_DrawSpendPoints (int x, int y, int width)
{
	static const char	*labels[3] = {"Ability", "Weapon", "Talent"};
	static const float	label_color[4] = {0.80f, 0.79f, 0.76f, 1.0f};
	static const float	flash_rgb[3] = {1.0f, 0.75f, 0.25f};
	static int			last[3];
	static uint32		flash_time[3];
	float				pulse, mark[4], count[4], flash;
	char				number[16], text[32];
	int					i, points;

	pulse = SCR_PointsPulse ();
	for (i = 0; i < 3; i++)
	{
		points = SCR_TabPoints (i + 1);
		if (points > last[i])
			flash_time[i] = cls.realtime;
		last[i] = points;
		if (points <= 0)
			continue;

		flash = 1 - (float)(int)(cls.realtime - flash_time[i]) / POINTS_FLASH_TIME;

		mark[0] = 1.0f;
		mark[1] = 0.62f + 0.2f * pulse;
		mark[2] = 0.15f;
		mark[3] = 0.65f + 0.35f * pulse;

		// the count from amber to light gold, then what it is for
		count[0] = 1.0f;
		count[1] = 0.70f + 0.22f * pulse;
		count[2] = 0.25f + 0.40f * pulse;
		count[3] = 1.0f;
		Com_sprintf (number, sizeof(number), "%d", points);
		Com_sprintf (text, sizeof(text), "%s %s", labels[i], points == 1 ? "pt" : "pts");
		SCR_DrawPlateRow (x, y, width, i + 1, number, text, mark, count, label_color, flash, flash_rgb);
		y += POINTS_ROW;
	}
	return y;
}

/*
================
SCR_DrawStashWarnings

Under the points of the character plate, from x,y: a red row when the stash
(the 7 slots under the equipped runes) or the map stash is full, from the
"E:n/4 S:n/7 M:n/max" of stat 0, so a drop or a new map isn't lost unseen.
The row flashes when it fills up.
================
*/
static void SCR_DrawStashWarnings (int x, int y, int width)
{
	static const float	label_color[4] = {1.0f, 0.62f, 0.56f, 1.0f};
	static const float	flash_rgb[3] = {1.0f, 0.15f, 0.10f};
	static const char	*labels[2] = {"Stash full", "Map stash full"};
	static const int	tabs[2] = {0, 4};	// the inventory, the Strogg Forge, where maps are made
	static qboolean		was_full[2];
	static uint32		flash_time[2];
	float				pulse, mark[4], count[4], flash;
	char				number[16];
	int					index, i, used[2], max[2], equipped, slots;

	index = cl.frame.playerstate.stats[STAT_EQUIPPED];
	if (index <= 0 || index >= MAX_CONFIGSTRINGS)
		return;
	if (sscanf (cl.configstrings[index], "E:%d/%d S:%d/%d M:%d/%d", &equipped, &slots,
		&used[0], &max[0], &used[1], &max[1]) != 6)
		return;

	pulse = SCR_PointsPulse ();
	for (i = 0; i < 2; i++)
	{
		if (max[i] <= 0 || used[i] < max[i])
		{
			was_full[i] = false;
			continue;
		}
		if (!was_full[i])
			flash_time[i] = cls.realtime;
		was_full[i] = true;

		flash = 1 - (float)(int)(cls.realtime - flash_time[i]) / POINTS_FLASH_TIME;

		mark[0] = 1.0f;
		mark[1] = mark[2] = 0.18f + 0.12f * pulse;
		mark[3] = 0.65f + 0.35f * pulse;
		count[0] = 1.0f;
		count[1] = count[2] = 0.30f + 0.25f * pulse;
		count[3] = 1.0f;
		Com_sprintf (number, sizeof(number), "%d/%d", used[i], max[i]);
		SCR_DrawPlateRow (x, y, width, tabs[i], number, labels[i], mark, count, label_color, flash, flash_rgb);
		y += POINTS_ROW;
	}
}

/*
================
SCR_DrawActionBar

Vortex: the action bar (svc_vrx_actionbar, vrx_client 22, G_UpdateActionBar in
action_bar.c), Diablo's skill buttons at the bottom of the screen, on both
sides of the weapon: a square for each ability or talent the player uses by a
command, its icon painted in the colors of its kind (cl_abilityicons.h, made by
gen_ability_icons.py), the key that runs it top left and its cooldown, a shade
that drains down from the top as it comes
back, with the seconds left. The cooldown every ability shares (ability_delay)
shades them all, its seconds on the square whose command set it. A square
flashes when it can be used again, and they all go red while no ability can
be used (amnesia, frozen).

scr_actionbar 1 shows the squares with a key and the ones cooling down (all of
them while none has a key), 2 all of them, 0 none; scr_actionbar_size is the
side of a square. The squares come when they change and the cooldowns every
server frame while there is any; between them the client counts down itself.
================
*/
#include "cl_abilityicons.h"

#define ACTIONBAR_MAX			32		// the server sends up to ACTIONBAR_MAX (32)
#define ACTIONBAR_GAP			3		// between two squares
#define ACTIONBAR_WEAPON_GAP	8		// from the weapon in the middle (WEAPONICON_WIDTH)
#define ACTIONBAR_RIGHT_CLEAR	56		// the "Kills" counter, bottom right
#define ACTIONBAR_MIN_SIZE		16
#define ACTIONBAR_KEYS_MS		1000	// the keys are looked up again this often (a bind in the console)
#define ACTIONBAR_FLASH_MS		450		// the flash of a square ready again
#define ACTIONBAR_FLASH_MIN		800		// shorter cooldowns end without it (1 s ones come as 0.9: a server frame went)
#define ACTIONBAR_NUMBER_MIN	800		// the shared cooldown shows its seconds when it is this long
#define ACTIONBAR_DRIFT			250		// ms of difference with the server's count that are the network's

typedef struct
{
	uint32	until;		// cls.realtime it ends, 0 none
	int		length;		// ms it took from the start, for the shade
	uint32	ready;		// cls.realtime it ended, for the flash; 0 none
} actiontimer_t;

typedef struct
{
	int				id;			// an ability's, ACTIONBAR_TALENT + a talent's
	char			keys[64];	// the commands its keys run, ';' between them
	int				key;		// the first key that runs one, -1 none
	actiontimer_t	cooldown;	// its own
	qboolean		seen;		// in the last cooldowns
} actionslot_t;

static struct
{
	actionslot_t	slots[ACTIONBAR_MAX], old[ACTIONBAR_MAX];
	int				count, num_old;
	actiontimer_t	global;		// the cooldown every ability shares
	int				global_from;	// the id it came from, -1 not known
	int				flags;		// ACTIONBAR_SILENCED
	uint32			keys_time;	// cls.realtime the keys were looked up, 0 now
	int				atlas;		// the icons: 0 not looked up, 1 there, -1 missing
} actionbar = {{{0}}, {{0}}, 0, 0, {0, 0, 0}, -1};

static actionslot_t *SCR_ActionSlot (int id)
{
	int	i;

	for (i = 0; i < actionbar.count; i++)
	{
		if (actionbar.slots[i].id == id)
			return &actionbar.slots[i];
	}
	return NULL;
}

void SCR_ActionBarReset (void)
{
	int	atlas = actionbar.atlas;

	memset (&actionbar, 0, sizeof(actionbar));
	actionbar.global_from = -1;
	actionbar.atlas = atlas;
}

void SCR_ActionBarClear (void)
{
	memcpy (actionbar.old, actionbar.slots, sizeof(actionbar.old));
	actionbar.num_old = actionbar.count;
	actionbar.count = 0;
	actionbar.keys_time = 0;
}

void SCR_ActionBarAdd (int id, const char *keys)
{
	actionslot_t	*s;
	int				i;

	if (actionbar.count == ACTIONBAR_MAX)
		return;

	s = &actionbar.slots[actionbar.count++];
	memset (s, 0, sizeof(*s));
	// a square that was there keeps its cooldown
	for (i = 0; i < actionbar.num_old; i++)
	{
		if (actionbar.old[i].id == id)
		{
			*s = actionbar.old[i];
			break;
		}
	}
	s->id = id;
	Q_strncpy (s->keys, keys, sizeof(s->keys)-1);
	s->key = -1;
}

// the cooldown is over at when; a long one flashes its square, or the one it came from
static void SCR_ActionTimerEnd (actiontimer_t *t, uint32 when)
{
	actionslot_t	*s;

	if (t->length >= ACTIONBAR_FLASH_MIN)
	{
		t->ready = when;
		if (t == &actionbar.global && (s = SCR_ActionSlot (actionbar.global_from)) != NULL && !s->cooldown.until)
			s->cooldown.ready = when;
	}
	t->until = 0;
}

// the server says it has tenths left (0 over): a new one, or more than the network's
// drift away from the client's count, starts the count again
static void SCR_ActionTimer (actiontimer_t *t, int tenths)
{
	uint32	end;
	int		diff;

	if (tenths <= 0)
	{
		if (t->until)
			SCR_ActionTimerEnd (t, cls.realtime);
		return;
	}

	end = cls.realtime + tenths * 100;
	if (!t->until || (int)(t->until - cls.realtime) <= 0)
	{
		t->until = end;
		t->length = tenths * 100;
		t->ready = 0;
		return;
	}
	diff = (int)(end - t->until);
	if (diff > ACTIONBAR_DRIFT)
	{
		t->until = end;
		t->length = tenths * 100;
	}
	else if (diff < -ACTIONBAR_DRIFT)
		t->until = end;
}

// ms left, by the client's own count
static int SCR_ActionTimerLeft (actiontimer_t *t)
{
	int	left;

	if (!t->until)
		return 0;
	left = (int)(t->until - cls.realtime);
	if (left > 0)
		return left;
	SCR_ActionTimerEnd (t, t->until);
	return 0;
}

void SCR_ActionBarTimes (int flags, int global, int from)
{
	int	i;

	actionbar.flags = flags;
	// the one it came from stays to its end, for its flash
	if (global > 0)
		actionbar.global_from = from;
	SCR_ActionTimer (&actionbar.global, global);
	for (i = 0; i < actionbar.count; i++)
		actionbar.slots[i].seen = false;
}

void SCR_ActionBarCooldown (int id, int tenths)
{
	actionslot_t	*s = SCR_ActionSlot (id);

	if (!s)
		return;
	SCR_ActionTimer (&s->cooldown, tenths);
	s->seen = true;
}

// the ones the server no longer sends are over
void SCR_ActionBarTimesDone (void)
{
	int	i;

	for (i = 0; i < actionbar.count; i++)
	{
		if (!actionbar.slots[i].seen && actionbar.slots[i].cooldown.until)
			SCR_ActionTimer (&actionbar.slots[i].cooldown, 0);
	}
}

// binding runs want (normalized, len long), alone or chained with ';', or with more
// after it ("autocannon auto" runs "autocannon")
static qboolean SCR_ActionBindingRuns (const char *binding, const char *want, int len)
{
	char		part[64];
	const char	*end;

	if (!binding || !binding[0])
		return false;
	for (;;)
	{
		end = strchr (binding, ';');
		SCR_BindNormalize (binding, end ? (int)(end - binding) : (int)strlen (binding), part, sizeof(part));
		if (!strncmp (part, want, len) && (!part[len] || part[len] == ' '))
			return true;
		if (!end)
			return false;
		binding = end + 1;
	}
}

// the first key that runs the first of the commands of keys that has one, -1 none
static int SCR_ActionKey (const char *keys)
{
	char		want[64];
	const char	*end;
	int			i, len;

	for (;;)
	{
		end = strchr (keys, ';');
		SCR_BindNormalize (keys, end ? (int)(end - keys) : (int)strlen (keys), want, sizeof(want));
		len = (int)strlen (want);
		for (i = 1; len && i < 256; i++)
		{
			if (SCR_ActionBindingRuns (keybindings[i], want, len))
				return i;
		}
		if (!end)
			return -1;
		keys = end + 1;
	}
}

// the name of key in the corner of a square: three letters at most
static void SCR_ActionKeyName (int key, char *out)
{
	static const char	*names[][2] =
	{
		{"MOUSE1", "M1"}, {"MOUSE2", "M2"}, {"MOUSE3", "M3"}, {"MOUSE4", "M4"}, {"MOUSE5", "M5"},
		{"MWHEELUP", "WU"}, {"MWHEELDOWN", "WD"}, {"SHIFT", "SH"}, {"CTRL", "CT"}, {"SPACE", "SP"},
		{"ENTER", "ENT"}, {"BACKSPACE", "BS"}, {"ESCAPE", "ESC"}, {"UPARROW", "UP"},
		{"DOWNARROW", "DN"}, {"LEFTARROW", "LT"}, {"RIGHTARROW", "RT"}, {"PGUP", "PU"},
		{"PGDN", "PD"}, {"HOME", "HM"}, {"PAUSE", "PS"}, {"SEMICOLON", ";"}
	};
	const char			*name = Key_KeynumToString (key);
	int					i, n = 0;

	for (i = 0; i < (int)(sizeof(names) / sizeof(names[0])); i++)
	{
		if (!Q_stricmp (name, names[i][0]))
		{
			name = names[i][1];
			break;
		}
	}
	// the keypad's: "KP_5" is K5
	if (!Q_strncasecmp (name, "KP_", 3))
	{
		out[n++] = 'K';
		name += 3;
	}
	for (; *name && n < 3; name++)
		out[n++] = (*name >= 'a' && *name <= 'z') ? *name + 'A' - 'a' : *name;
	out[n] = 0;
}

static const abilityicon_t *SCR_ActionIcon (int id)
{
	int	i;

	for (i = 0; i < (int)(sizeof(abilityicons) / sizeof(abilityicons[0])); i++)
	{
		if (abilityicons[i].id == id)
			return &abilityicons[i];
	}
	return NULL;
}

// the icon of a square, painted to its edges; its command's first letters without the icons
// the cell of the action bar's icon of ability id (if cell isn't NULL) and the key that uses it (""
// none, if key isn't NULL); false when it has no icon, or for the key when it isn't on the bar
static qboolean SCR_AbilityLook (int id, int *cell, char *key)
{
	const abilityicon_t	*icon = SCR_ActionIcon (id);
	actionslot_t		*slot;
	int					k;

	if (cell)
	{
		if (!icon)
			return false;
		*cell = icon->cell;
	}
	if (key)
	{
		key[0] = 0;
		if ((slot = SCR_ActionSlot (id)) == NULL)
			return false;
		// the bar looks its keys up while it is drawn
		k = scr_actionbar->value ? slot->key : SCR_ActionKey (slot->keys);
		if (k >= 0)
			SCR_ActionKeyName (k, key);
	}
	return true;
}

// a cell of the action bar's atlas in its own colors, bright 1; false without the atlas
static qboolean SCR_AbilityIcon (int cell, int x, int y, int size, float bright)
{
	float	rgba[4], st, tt;
	int		w, h;

	if (!actionbar.atlas)
	{
		re.DrawGetPicSize (&w, &h, ABILITYICONS_PIC);
		actionbar.atlas = (w > 0 && vre.DrawPicRegion) ? 1 : -1;
	}
	if (actionbar.atlas < 0)
		return false;
	rgba[0] = rgba[1] = rgba[2] = bright;
	rgba[3] = 1.0f;
	st = (float)(cell % ABILITYICONS_COLS * ABILITYICONS_CELL) / ABILITYICONS_WIDTH;
	tt = (float)(cell / ABILITYICONS_COLS * ABILITYICONS_CELL) / ABILITYICONS_HEIGHT;
	SCR_PicRegion ((float)x, (float)y, (float)size, (float)size, st, tt,
		st + (float)ABILITYICONS_CELL / ABILITYICONS_WIDTH, tt + (float)ABILITYICONS_CELL / ABILITYICONS_HEIGHT,
		rgba, ABILITYICONS_PIC);
	return true;
}

static void SCR_DrawActionIcon (const actionslot_t *s, int x, int y, int size, float bright)
{
	static const float		letters[4] = {0.80f, 0.70f, 0.47f, 1.0f};
	const abilityicon_t		*icon = SCR_ActionIcon (s->id);
	char					text[3];
	const char				*c;
	int						n, px;

	// painted in its own colors, only darker while it cannot be used
	if (icon && SCR_AbilityIcon (icon->cell, x, y, size, bright))
		return;

	c = s->keys;
	if (*c == '+')
		c++;
	for (n = 0; n < 2 && c[n] && c[n] != ';' && c[n] != ' '; n++)
		text[n] = (c[n] >= 'a' && c[n] <= 'z') ? c[n] + 'A' - 'a' : c[n];
	text[n] = 0;
	px = size / 3;
	SCR_InvTextSize (x + (size - (int)strlen (text) * px) / 2, y + (size - px) / 2, px, text, letters);
}

// seconds left as the square says them: tenths under 3, whole ones after
static void SCR_ActionSeconds (int ms, char *out, int size)
{
	if (ms < 3000)
		Com_sprintf (out, size, "%d.%d", ms / 1000, (ms % 1000) / 100);
	else
		Com_sprintf (out, size, "%d", (ms + 999) / 1000);
}

static void SCR_DrawActionSlot (actionslot_t *s, int x, int y, int size, int global_left)
{
	static const float	outline[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	static const float	back_top[4] = {0.17f, 0.19f, 0.23f, 0.95f};
	static const float	back_bottom[4] = {0.05f, 0.06f, 0.08f, 0.95f};
	static const float	shade[4] = {0.0f, 0.0f, 0.0f, 0.66f};
	static const float	shade_edge[4] = {0.55f, 0.85f, 1.0f, 0.85f};
	static const float	silenced[4] = {0.60f, 0.02f, 0.02f, 0.50f};
	static const float	key_color[4] = {1.0f, 0.85f, 0.45f, 1.0f};
	static const float	number_color[4] = {1.0f, 1.0f, 1.0f, 1.0f};
	const abilityicon_t	*icon;
	float				flash[4], ring[4], frac;
	char				text[16];
	int					left, length, h, i, since, px;
	qboolean			number;

	SCR_FillRGBA (x - 1, y - 1, size + 2, size + 2, outline, NULL, 0);
	SCR_FillRGBA (x, y, size, size, back_top, back_bottom, 0x04);

	// its own cooldown, or the shared one when it is longer: its seconds only on the square it came from
	left = SCR_ActionTimerLeft (&s->cooldown);
	length = s->cooldown.length;
	number = (left > 0);
	if (global_left > left)
	{
		left = global_left;
		length = actionbar.global.length;
		number = (s->id == actionbar.global_from && length >= ACTIONBAR_NUMBER_MIN);
	}

	SCR_DrawActionIcon (s, x + 1, y + 1, size - 2, (left > 0 || (actionbar.flags & ACTIONBAR_SILENCED)) ? 0.55f : 1.0f);
	SCR_DrawBevel (x, y, size, size, true);

	if (left > 0 && length > 0)
	{
		frac = (float)left / length;
		if (frac > 1)
			frac = 1;
		h = (int)(size * frac + 0.999f);
		SCR_FillRGBA (x, y, size, h, shade, NULL, 0);
		if (h < size)
			SCR_FillRGBA (x, y + h, size, 1, shade_edge, NULL, -1);
		if (number)
		{
			SCR_ActionSeconds (left, text, sizeof(text));
			if (SCR_DamageFont ())
				SCR_DrawDamageText (x + size * 0.5f, y + size * 0.55f, size * 0.42f, text, number_color);
			else
				DrawString (x + (size - (int)strlen (text) * 8) / 2, y + (size - 8) / 2, text);
		}
	}

	if (actionbar.flags & ACTIONBAR_SILENCED)
		SCR_FillRGBA (x, y, size, size, silenced, NULL, -1);

	if (s->key >= 0)
	{
		SCR_ActionKeyName (s->key, text);
		px = size / 4;
		if (px < 6)
			px = 6;
		else if (px > 10)
			px = 10;
		SCR_InvTextSize (x + 2, y + 2, px, text, key_color);
	}

	// ready again: a white flash and a ring of its color, fading
	since = s->cooldown.ready ? (int)(cls.realtime - s->cooldown.ready) : ACTIONBAR_FLASH_MS;
	if (since >= 0 && since < ACTIONBAR_FLASH_MS)
	{
		frac = 1.0f - (float)since / ACTIONBAR_FLASH_MS;
		flash[0] = flash[1] = flash[2] = 1.0f;
		flash[3] = 0.45f * frac;
		SCR_FillRGBA (x, y, size, size, flash, NULL, -1);
		icon = SCR_ActionIcon (s->id);
		for (i = 0; i < 3; i++)
		{
			ring[0] = icon ? icon->tint[0] / 255.0f : 1.0f;
			ring[1] = icon ? icon->tint[1] / 255.0f : 1.0f;
			ring[2] = icon ? icon->tint[2] / 255.0f : 1.0f;
			ring[3] = frac * (0.90f - 0.30f * i);
			SCR_InvBorder (x - 1 - i, y - 1 - i, size + 2 + 2 * i, size + 2 + 2 * i, 1, ring);
		}
	}
	else if (since >= ACTIONBAR_FLASH_MS)
		s->cooldown.ready = 0;
}

// the plate a group of squares stands on, lit on top as the minichat's box
static void SCR_DrawActionPlate (int x, int y, int w, int h)
{
	static const float	back_top[4] = {0.03f, 0.05f, 0.07f, 0.55f};
	static const float	back_bottom[4] = {0.01f, 0.02f, 0.03f, 0.75f};
	static const float	edge[4] = {0.30f, 0.42f, 0.50f, 0.70f};
	static const float	accent[4] = {0.55f, 0.75f, 0.85f, 0.95f};

	SCR_FillRGBA (x, y, w, h, back_top, back_bottom, -1);
	SCR_FillRGBA (x, y + h - 1, w, 1, edge, NULL, -1);
	SCR_FillRGBA (x, y + 1, 1, h - 2, edge, NULL, -1);
	SCR_FillRGBA (x + w - 1, y + 1, 1, h - 2, edge, NULL, -1);
	SCR_FillRGBA (x, y, w, 1, accent, NULL, -1);
	SCR_FillRGBA (x, y + 1, 8, 1, accent, NULL, -1);
	SCR_FillRGBA (x + w - 8, y + 1, 8, 1, accent, NULL, -1);
}

// keep_clear_x: the player frame's right edge
static void SCR_DrawActionBar (int keep_clear_x)
{
	actionslot_t	*s;
	int				shown[ACTIONBAR_MAX];
	int				mode, i, n, stable, num_left, num_right, size, fit, room, global_left;
	int				x, y, left_x, right_x, width;
	qboolean		any_key;

	mode = scr_actionbar->intvalue;
	if (mode <= 0 || !actionbar.count || cl.frame.playerstate.stats[STAT_PLAYER_MAXHEALTH] <= 0)
		return;

	// the keys again now and then: binds made in the console, on the key binds tab
	if (!actionbar.keys_time || (int)(cls.realtime - actionbar.keys_time) > ACTIONBAR_KEYS_MS)
	{
		for (i = 0; i < actionbar.count; i++)
			actionbar.slots[i].key = SCR_ActionKey (actionbar.slots[i].keys);
		actionbar.keys_time = cls.realtime ? cls.realtime : 1;
	}

	global_left = SCR_ActionTimerLeft (&actionbar.global);

	// the ones with a key in their order, then those cooling down without one (they come and go
	// at the end of the right side); every one of them with 2, or without any key at all
	any_key = false;
	for (i = 0; i < actionbar.count; i++)
	{
		if (actionbar.slots[i].key >= 0)
			any_key = true;
	}
	n = 0;
	for (i = 0; i < actionbar.count; i++)
	{
		if (mode >= 2 || !any_key || actionbar.slots[i].key >= 0)
			shown[n++] = i;
	}
	stable = n;
	for (i = 0; i < actionbar.count && mode < 2 && any_key; i++)
	{
		s = &actionbar.slots[i];
		if (s->key < 0 && (SCR_ActionTimerLeft (&s->cooldown) > 0 || s->cooldown.ready))
			shown[n++] = i;
	}
	if (!n)
		return;

	// half of them on the left of the weapon, the rest on its right
	num_left = stable / 2;
	num_right = stable - num_left;
	left_x = viddef.width / 2 - WEAPONICON_WIDTH / 2 - ACTIONBAR_WEAPON_GAP;
	right_x = viddef.width / 2 + WEAPONICON_WIDTH / 2 + ACTIONBAR_WEAPON_GAP;

	// as big as they fit between the player frame and the weapon, the weapon and the right edge
	size = scr_actionbar_size->intvalue;
	if (size > 64)
		size = 64;
	if (num_left)
	{
		room = left_x - 3 - (keep_clear_x + 8);
		fit = (room + ACTIONBAR_GAP) / num_left - ACTIONBAR_GAP;
		if (size > fit)
			size = fit;
	}
	if (num_right)
	{
		room = viddef.width - ACTIONBAR_RIGHT_CLEAR - right_x - 3;
		fit = (room + ACTIONBAR_GAP) / num_right - ACTIONBAR_GAP;
		if (size > fit)
			size = fit;
	}
	if (size < ACTIONBAR_MIN_SIZE)
		size = ACTIONBAR_MIN_SIZE;

	y = viddef.height - WEAPONICON_BOTTOM - size;

	if (num_left)
	{
		width = num_left * (size + ACTIONBAR_GAP) - ACTIONBAR_GAP;
		x = left_x - width;
		SCR_DrawActionPlate (x - 4, y - 4, width + 8, size + 8);
		SCR_AddDirtyPoint (x - 4, y - 4);
		for (i = 0; i < num_left; i++, x += size + ACTIONBAR_GAP)
			SCR_DrawActionSlot (&actionbar.slots[shown[i]], x, y, size, global_left);
	}
	else
		SCR_AddDirtyPoint (right_x - 4, y - 4);

	width = (n - num_left) * (size + ACTIONBAR_GAP) - ACTIONBAR_GAP;
	x = right_x;
	SCR_DrawActionPlate (x - 4, y - 4, width + 8, size + 8);
	for (i = num_left; i < n; i++, x += size + ACTIONBAR_GAP)
		SCR_DrawActionSlot (&actionbar.slots[shown[i]], x, y, size, global_left);
	SCR_AddDirtyPoint (right_x + width + 4, viddef.height - 1);
}

/*
================
SCR_DrawCharPlate

The character plate, top right, when the server says this client draws it
(stat 61, vrx_client 17; its statusbar then leaves out the "Mode:", class and
equipped/stash lines): the experience bar with its numbers, the experience per
minute and the time to the next level under it, then (playing) the damage per
second, the points to spend and a warning when a stash is full.
================
*/
#define PLATE_WIDTH		172
#define PLATE_MARGIN	6		// from the right edge of the screen
#define PLATE_TOP		6

static void SCR_DrawCharPlate (void)
{
	qboolean	playing;
	int			x, y;

	x = viddef.width - PLATE_MARGIN - PLATE_WIDTH;
	playing = cl.frame.playerstate.stats[STAT_PLAYER_MAXHEALTH] > 0;
	y = SCR_DrawXPFrame (x, PLATE_TOP, PLATE_WIDTH, true);
	if (!y)
		y = PLATE_TOP;
	else if (playing)
		y = SCR_DrawDPSLine (x + PLATE_WIDTH, y);
	y += 6;
	if (playing)
		y = SCR_DrawSpendPoints (x, y, PLATE_WIDTH);
	SCR_DrawStashWarnings (x, y, PLATE_WIDTH);
}

/*
================
SCR_DrawXPBar

Top right: the character plate when the server says this client draws it
(SCR_DrawCharPlate). Else the experience bar (SCR_DrawXPFrame) under the
"Mode:", class and equipped/stash lines of the statusbar, or the server's text
bar from the configstring of stat 40, and under it the points to spend, only
with the player frame (stat 49), so spectators and other servers' stats show
nothing.
================
*/
void SCR_DrawXPBar (void)
{
	int index;
	int x, y;

	index = cl.frame.playerstate.stats[STAT_HUD_PLATE];
	if (index > 0 && index < MAX_CONFIGSTRINGS)
	{
		SCR_DrawCharPlate ();
		return;
	}

	x = viddef.width - 150;
	y = 33;
	if (!SCR_DrawXPFrame (x, y, XPBAR_WIDTH, false))
	{
		index = cl.frame.playerstate.stats[STAT_XPBAR];
		// Position: top-right, below equipped line (matches xr -150, yt 32)
		if (index > 0 && index < MAX_CONFIGSTRINGS && cl.configstrings[index][0])
			DrawString (x, 32, cl.configstrings[index]);
	}

	if (cl.frame.playerstate.stats[STAT_PLAYER_MAXHEALTH] > 0)
		SCR_DrawSpendPoints (x, y + XPBAR_HEIGHT + 14, 150);
}


/*
================
SCR_DrawLayout

================
*/
#define	STAT_LAYOUTS		13

void SCR_DrawLayout (void)
{
	if (CL_PanelDraw ())
		return;
	if (!cl.frame.playerstate.stats[STAT_LAYOUTS])
		return;
	inv.menu_id = 0;
	// a panel's frame zooms it (SCR_InvFrame), its tabs, its tooltip and the cursor over it
	SCR_ExecuteLayoutString (cl.layout);
	scr_zoom = (inv.framed == cls.realtime) ? inv.zoom : 1;
	SCR_InvDrawTooltip ();
	SCR_InvMouseFrame ();
	scr_zoom = 1;
}

//=======================================================

/*
==================
SCR_UpdateScreen

This is called every frame, and can also be called explicitly to flush
text to the screen.
==================
*/
void SCR_UpdateScreen (void)
{
	int	frame_right;
#ifdef CL_STEREO_SUPPORT
	int i;
	int numframes;
	float separation[2] = { 0, 0 };
#endif

	// if the screen is disabled (loading plaque is up, or vid mode changing)
	// do nothing at all
	if (cls.disable_screen)
	{
		if ((unsigned)(Sys_Milliseconds() - cls.disable_screen) > 120000)
		{
			cls.disable_screen = 0;
			Com_Printf ("Loading plaque timed out.\n", LOG_CLIENT);
		}
		return;
	}

	if (!scr_initialized || !con.initialized)
		return;				// not initialized yet

	/*
	** range check cl_camera_separation so we don't inadvertently fry someone's
	** brain
	*/
#ifdef CL_STEREO_SUPPORT
	if ( cl_stereo_separation->value > 1.0f )
		Cvar_SetValue( "cl_stereo_separation", 1.0 );
	else if (FLOAT_LT_ZERO(cl_stereo_separation->value))
		Cvar_SetValue( "cl_stereo_separation", 0.0 );

	if ( cl_stereo->intvalue )
	{
		numframes = 2;
		separation[0] = -cl_stereo_separation->value / 2;
		separation[1] =  cl_stereo_separation->value / 2;
	}		
	else
	{
		separation[0] = 0;
		separation[1] = 0;
		numframes = 1;
	}
#endif

#ifdef CL_STEREO_SUPPORT
	for ( i = 0; i < numframes; i++ )
	{
		re.BeginFrame( separation[i] );
#else
		re.BeginFrame( 0 );
#endif

		//r1: only update console during load
		if (!cl.refresh_prepped)
		{
			if (CL_PanelTestScreen ())
			{
				re.EndFrame();
				return;
			}
			if (cls.key_dest != key_menu)
				SCR_DrawConsole ();
			M_Draw ();
			re.EndFrame();
			return;
		}

		if (scr_draw_loading == 2)
		{	//  loading plaque over black screen
			int		w, h;

			re.CinematicSetPalette(NULL);
			scr_draw_loading = 0;
			re.DrawGetPicSize (&w, &h, "loading");
			re.DrawPic ((viddef.width-w)/2, (viddef.height-h)/2, "loading");
//			re.EndFrame();
//			return;
		} 
		// if a cinematic is supposed to be running, handle menus
		// and console specially
#ifdef CINEMATICS
		else if (cl.cinematictime > 0)
		{
			if (cls.key_dest == key_menu)
			{
				if (cl.cinematicpalette_active)
				{
					re.CinematicSetPalette(NULL);
					cl.cinematicpalette_active = false;
				}
				M_Draw ();
//				re.EndFrame();
//				return;
			}
			else if (cls.key_dest == key_console)
			{
				if (cl.cinematicpalette_active)
				{
					re.CinematicSetPalette(NULL);
					cl.cinematicpalette_active = false;
				}
				SCR_DrawConsole ();
//				re.EndFrame();
//				return;
			}
			else
			{
				SCR_DrawCinematic();
//				re.EndFrame();
//				return;
			}
		}
#endif
		else 
		{

#ifdef CINEMATICS
			// make sure the game palette is active
			if (cl.cinematicpalette_active)
			{
				re.CinematicSetPalette(NULL);
				cl.cinematicpalette_active = false;
			}
#endif
			// do 3D refresh drawing, and then update the screen
			SCR_CalcVrect ();

			// clear any dirty part of the background
			SCR_TileClear ();

#ifdef CL_STEREO_SUPPORT
			V_RenderView ( separation[i] );
#else
			V_RenderView ();
#endif

			if (scr_timegraph->intvalue)
				SCR_DebugGraph (cls.frametime*300, (int)(cls.frametime*300));

			if (scr_debuggraph->intvalue || scr_timegraph->intvalue || scr_netgraph->intvalue || scr_sizegraph->intvalue)
				SCR_DrawDebugGraph ();

			SCR_DrawDamageNumbers ();
			SCR_DrawMarkers ();
			SCR_DrawBowCharge ();
			SCR_DrawStats ();
			frame_right = SCR_DrawPlayerFrame ();
			SCR_DrawTargetFrame (frame_right);
			SCR_DrawActionBar (frame_right);
			SCR_DrawSummonHUD ();
			SCR_DrawXPBar ();
			Con_DrawMiniChat (false);
			SCR_DrawLootToasts ();
			// not under a menu: the panel, the scoreboard and the big letters would mix with its own
			// (they come back with "Resume")
			if (cls.key_dest != key_menu)
			{
				if ((cl.frame.playerstate.stats[STAT_LAYOUTS] & 1) || CL_PanelUp ())
					SCR_DrawLayout ();
				if (cl.frame.playerstate.stats[STAT_LAYOUTS] & 2)
					CL_DrawInventory ();
			}

			SCR_DrawNet ();
			if (cls.key_dest != key_menu)
				SCR_CheckDrawCenterString ();

			SCR_DrawPause ();

			SCR_DrawConsole ();
			Con_DrawMiniChat (true);

			if (scr_chathud->intvalue)
				SCR_DrawChatHud ();

			M_Draw ();

			SCR_DrawLoading ();
		}
#ifdef CL_STEREO_SUPPORT
	}
#endif
	re.EndFrame();
}
