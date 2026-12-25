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
// console.c

#include "client.h"
#include "cl_panel.h"
#include <time.h>

extern	int		keydown[];

console_t	con;
console_t	con_chat;
console_t	con_game;

cvar_t		*con_notifytime;
cvar_t		*con_tabs;
cvar_t		*scr_minichat;
cvar_t		*scr_minichat_lines;
cvar_t		*scr_minichat_time;

static qboolean Con_MiniChatOn (void);

/*
==============================================================================

TABS

With con_tabs the console shows one of two buffers at full width, picked
with the tab buttons on top: chat (LOG_CHAT prints) or everything else.
con keeps all of it for con_tabs 0, the notify lines and condump.

==============================================================================
*/

enum {CONTAB_CHAT, CONTAB_GAME, CONTAB_COUNT};

#define	CONTAB_Y		2		// the tab bar, screen pixels
#define	CONTAB_H		14
#define	CONTAB_TEXT_Y	(CONTAB_Y + CONTAB_H + 4)	// text rows stay below this

static const char	*con_tabnames[CONTAB_COUNT] = {"CHAT", "GAME"};

static struct
{
	int			current;			// CONTAB_*
	int			chatunread;			// chat messages since the chat tab was shown
	int			x[CONTAB_COUNT], w[CONTAB_COUNT];	// as drawn last
	unsigned	drawn;				// cls.realtime of that, 0 = not drawn
} contabs = {CONTAB_GAME};

// the mouse over the console: the system cursor's spot while the game lets it go
// (windowed), else our own arrow moved by the game's mouse input (fullscreen)
static struct
{
	float		x, y;
	qboolean	placed;
	unsigned	moved;				// cls.realtime of the last relative move, 0 = none
} conmouse;

static qboolean Con_HasTabs (void)
{
	return con_tabs && con_tabs->intvalue;
}

// the buffer the console shows (and PgUp/PgDn/wheel scroll)
console_t *Con_Shown (void)
{
	if (!Con_HasTabs ())
		return &con;

	return contabs.current == CONTAB_CHAT ? &con_chat : &con_game;
}

static void Con_SetTab (int tab)
{
	contabs.current = tab;
	if (tab == CONTAB_CHAT)
		contabs.chatunread = 0;
}

void Con_NextTab (void)
{
	Con_SetTab ((contabs.current + 1) % CONTAB_COUNT);
}

// contab [chat|game]: without an argument the next tab
static void Con_Tab_f (void)
{
	int		i;

	if (Cmd_Argc () < 2)
	{
		Con_NextTab ();
		return;
	}

	for (i = 0; i < CONTAB_COUNT; i++)
	{
		if (!Q_stricmp (Cmd_Argv (1), con_tabnames[i]))
		{
			Con_SetTab (i);
			return;
		}
	}

	Com_Printf ("Usage: contab [chat|game]\n", LOG_GENERAL);
}

// the tab under x,y as drawn last, -1 for none
static int Con_TabAt (int x, int y)
{
	int		i;

	if (!contabs.drawn || (int)(cls.realtime - contabs.drawn) > 250
		|| y < CONTAB_Y || y >= CONTAB_Y + CONTAB_H)
		return -1;

	for (i = 0; i < CONTAB_COUNT; i++)
		if (x >= contabs.x[i] && x < contabs.x[i] + contabs.w[i])
			return i;

	return -1;
}

void Con_MouseSet (int x, int y)
{
	conmouse.x = (float)x;
	conmouse.y = (float)y;
	conmouse.placed = true;
	conmouse.moved = 0;
}

// the game's mouse input while the console is down: true when taken
qboolean Con_MouseMove (float mx, float my)
{
	if (cls.key_dest != key_console)
		return false;

	if (!conmouse.placed)
	{
		conmouse.x = viddef.width * 0.5f;
		conmouse.y = viddef.height * 0.25f;
		conmouse.placed = true;
	}

	conmouse.x += mx;
	conmouse.y += my;
	conmouse.x = (conmouse.x < 0) ? 0 : (conmouse.x > viddef.width - 1) ? viddef.width - 1 : conmouse.x;
	conmouse.y = (conmouse.y < 0) ? 0 : (conmouse.y > viddef.height - 1) ? viddef.height - 1 : conmouse.y;
	conmouse.moved = cls.realtime | 1;
	return true;
}

// the first mouse button went down with the console down: true when a tab took it
qboolean Con_MouseClick (void)
{
	int		tab;

	if (cls.key_dest != key_console || !conmouse.placed)
		return false;

	tab = Con_TabAt ((int)conmouse.x, (int)conmouse.y);
	if (tab < 0)
		return false;

	Con_SetTab (tab);
	return true;
}

// conchars text tinted by rgba (the white half of the font); plain without DrawPicRegion
static void Con_DrawTinted (int x, int y, const char *s, const float *rgba)
{
	float	s1, t1;
	int		c;

	for (; *s; s++, x += 8)
	{
		c = *s & 255;
		if (!vre.DrawPicRegion)
		{
			re.DrawChar (x, y, c);
			continue;
		}
		if ((c & 127) == ' ')
			continue;
		s1 = (c & 15) * 0.0625f;
		t1 = (c >> 4) * 0.0625f;
		vre.DrawPicRegion ((float)x, (float)y, 8, 8, s1, t1, s1 + 0.0625f, t1 + 0.0625f, rgba, (char *)"conchars");
	}
}

static void Con_Fill (int x, int y, int w, int h, const float *top, const float *bottom, int fallback)
{
	if (w <= 0 || h <= 0)
		return;

	if (vre.DrawFillRGBA)
		vre.DrawFillRGBA (x, y, w, h, top, bottom);
	else if (fallback >= 0)
		re.DrawFill (x, y, w, h, fallback);
}

/*
================
Con_DrawTabs

The tab buttons on top of the console and a line under them that the
current one opens into; chat waiting in the other tab turns it amber
================
*/
static void Con_DrawTabs (void)
{
	static const float	on_top[4] = {0.40f, 0.41f, 0.26f, 0.95f};
	static const float	on_bottom[4] = {0.24f, 0.25f, 0.15f, 0.95f};
	static const float	off_top[4] = {0.13f, 0.13f, 0.09f, 0.85f};
	static const float	off_bottom[4] = {0.07f, 0.07f, 0.05f, 0.85f};
	static const float	hover_top[4] = {0.28f, 0.28f, 0.18f, 0.9f};
	static const float	hover_bottom[4] = {0.17f, 0.17f, 0.11f, 0.9f};
	static const float	alert_top[4] = {0.42f, 0.28f, 0.06f, 0.95f};
	static const float	alert_bottom[4] = {0.24f, 0.15f, 0.03f, 0.95f};
	static const float	edge_on[4] = {0.76f, 0.70f, 0.50f, 1.0f};
	static const float	edge_off[4] = {0.42f, 0.40f, 0.28f, 0.8f};
	static const float	text_on[4] = {0.97f, 0.95f, 0.88f, 1.0f};
	static const float	text_off[4] = {0.68f, 0.66f, 0.54f, 1.0f};
	static const float	text_count[4] = {1.0f, 0.80f, 0.35f, 1.0f};
	static const float	text_hint[4] = {0.50f, 0.49f, 0.38f, 1.0f};
	char				count[16];
	const float			*top, *bottom, *edge;
	int					i, x, right, hover, line_y = CONTAB_Y + CONTAB_H - 1;

	// the buttons' places first, the hover needs them
	count[0] = 0;
	if (contabs.chatunread && contabs.current != CONTAB_CHAT)
		Com_sprintf (count, sizeof(count), " %d", contabs.chatunread > 99 ? 99 : contabs.chatunread);

	for (i = 0, x = 8; i < CONTAB_COUNT; i++)
	{
		contabs.x[i] = x;
		contabs.w[i] = ((int)strlen (con_tabnames[i]) + 2 + (i == CONTAB_CHAT ? (int)strlen (count) : 0)) << 3;
		x += contabs.w[i] + 4;
	}
	contabs.drawn = cls.realtime | 1;

	hover = conmouse.placed ? Con_TabAt ((int)conmouse.x, (int)conmouse.y) : -1;

	for (i = 0; i < CONTAB_COUNT; i++)
	{
		x = contabs.x[i];
		if (i == contabs.current)
			top = on_top, bottom = on_bottom, edge = edge_on;
		else if (i == CONTAB_CHAT && count[0])
			top = alert_top, bottom = alert_bottom, edge = edge_off;
		else if (i == hover)
			top = hover_top, bottom = hover_bottom, edge = edge_off;
		else
			top = off_top, bottom = off_bottom, edge = edge_off;

		Con_Fill (x, CONTAB_Y, contabs.w[i], CONTAB_H, top, bottom, i == contabs.current ? 4 : -1);
		Con_Fill (x, CONTAB_Y, contabs.w[i], 1, edge, NULL, -1);
		Con_Fill (x, CONTAB_Y, 1, CONTAB_H, edge, NULL, -1);
		Con_Fill (x + contabs.w[i] - 1, CONTAB_Y, 1, CONTAB_H, edge, NULL, -1);

		Con_DrawTinted (x + 8, CONTAB_Y + 3, con_tabnames[i], i == contabs.current ? text_on : text_off);
		if (i == CONTAB_CHAT && count[0])
			Con_DrawTinted (x + 8 + ((int)strlen (con_tabnames[i]) << 3), CONTAB_Y + 3, count, text_count);
	}

	x = contabs.x[CONTAB_COUNT - 1] + contabs.w[CONTAB_COUNT - 1] + 8;
	Con_DrawTinted (x, CONTAB_Y + 3, "ctrl+tab", text_hint);

	// the line under them, open below the current tab
	x = contabs.x[contabs.current];
	right = x + contabs.w[contabs.current] - 1;
	Con_Fill (8, line_y, x + 1 - 8, 1, edge_on, NULL, -1);
	Con_Fill (right, line_y, viddef.width - 8 - right, 1, edge_on, NULL, -1);
}

extern	char	key_lines[32][MAXCMDLINE];
extern	int		edit_line;
extern	int		key_linepos;
		

void DrawString (int x, int y, const char *s)
{
	//r1: don't draw if obscured
	if (viddef.height * scr_conlines > y)
		return;

	while (*s)
	{
		re.DrawChar (x, y, *s);
		x+=8;
		s++;
	}
}

void DrawAltString (int x, int y, const char *s)
{
	//r1: don't draw if obscured
	if (viddef.height * scr_conlines > y)
		return;

	while (*s)
	{
		re.DrawChar (x, y, *s ^ 0x80);
		x+=8;
		s++;
	}
}


void Key_ClearTyping (void)
{
	key_lines[edit_line][1] = 0;	// clear any typing
	key_linepos = 1;
}

/*
================
Con_ToggleConsole_f
================
*/
void Con_ToggleConsole_f (void)
{
	SCR_EndLoadingPlaque ();	// get rid of loading plaque

	//r1: fucking annoying.
	/*if (cl.attractloop)
	{
		cl.attractloop = false;
		Cmd_ExecuteString ("disconnect\n");
		return;
	}*/

	if (cls.state == ca_disconnected)
	{	// start the demo loop again

		//r1: fucking annoying.
		//Cbuf_AddText ("d1\n");

		// between the console and the menu
		Key_ClearTyping ();
		if (cls.key_dest == key_console)
			M_Menu_Main_f ();
		else
			cls.key_dest = key_console;
		return;
	}

	Key_ClearTyping ();
	Con_ClearNotify ();

	if (cls.key_dest == key_console)
	{
		M_ForceMenuOff ();
		//if (chat_bufferlen)
		//	cls.key_dest = key_message;
		//Cvar_Set ("paused", "0");
	}
	else
	{
		M_ForceMenuOff ();
		cls.key_dest = key_console;	

		/*if (Cvar_VariableValue ("maxclients") == 1 
			&& Com_ServerState ())
			Cvar_Set ("paused", "1");*/
	}
}

/*
================
Con_ToggleChat_f
================
*/
void Con_ToggleChat_f (void)
{
	Key_ClearTyping ();

	if (cls.key_dest == key_console)
	{
		if (cls.state == ca_active)
		{
			M_ForceMenuOff ();
			cls.key_dest = key_game;
		}
	}
	else
		cls.key_dest = key_console;
	
	Con_ClearNotify ();
}

/*
================
Con_Clear_f
================
*/
static void Con_Clear_f (void)
{
	memset (con.text, ' ', sizeof(con.text));
	memset (con_chat.text, ' ', sizeof(con_chat.text));
	memset (con_game.text, ' ', sizeof(con_game.text));
}

						
/*
================
Con_Dump_f

Save the console contents out to a file
================
*/
static void Con_Dump_f (void)
{
	int		l, x;
	char	*line;
	FILE	*f;
	char	buffer[1024];
	char	name[MAX_OSPATH];

	if (Cmd_Argc() != 2)
	{
		Com_Printf ("usage: condump <filename>\n", LOG_CLIENT);
		return;
	}

	//r1: consolidate condumps to their own dir
	Com_sprintf (name, sizeof(name), "%s/condumps/%s.txt", FS_Gamedir(), Cmd_Argv(1));

	if (strstr (Cmd_Argv(1), "..") || strchr (Cmd_Argv(1), '/') || strchr (Cmd_Argv(1), '\\') )
	{
		Com_Printf ("Illegal filename.\n", LOG_CLIENT);
		return;
	}

	FS_CreatePath (name);
	f = fopen (name, "w");
	if (!f)
	{
		Com_Printf ("ERROR: couldn't open.\n", LOG_CLIENT);
		return;
	}

	//r1: save some basic infos
	if (cls.state == ca_active) {
		time_t timet;
		time(&timet);
		fprintf (f, "%s on server %s, map %s.\n-----------------\n", ctime (&timet), cls.servername, cl.configstrings[CS_MODELS+1] + 5);
	}

	// skip empty lines
	for (l = con.current - con.totallines + 1 ; l <= con.current ; l++)
	{
		line = con.text + (l%con.totallines)*con.linewidth;
		for (x=0 ; x<con.linewidth ; x++)
			if (line[x] != ' ')
				break;
		if (x != con.linewidth)
			break;
	}

	// write the remaining lines
	buffer[con.linewidth] = 0;
	for ( ; l <= con.current ; l++)
	{
		line = con.text + (l%con.totallines)*con.linewidth;
		strncpy (buffer, line, con.linewidth);
		for (x=con.linewidth-1 ; x>=0 ; x--)
		{
			if (buffer[x] == ' ')
				buffer[x] = 0;
			else
				break;
		}
		for (x=0; buffer[x]; x++)
			buffer[x] &= 0x7f;

		fprintf (f, "%s\n", buffer);
	}

	Com_Printf ("Dumped console text to %s.\n", LOG_CLIENT, name);

	fclose (f);
}

						
/*
================
Con_ClearNotify
================
*/
void Con_ClearNotify (void)
{
	/*int		i;
	
	for (i=0 ; i<NUM_CON_TIMES ; i++)
		con.times[i] = 0;*/
	memset (&con.times, 0, sizeof (con.times));
	memset (&con_chat.times, 0, sizeof (con_chat.times));
	memset (&con_game.times, 0, sizeof (con_game.times));
}

						
/*
================
Con_MessageMode_f
================
*/
static void Con_MessageMode_f (void)
{
	if (cls.state != ca_active)
		return;

	chat_mode = CHAT_MODE_PUBLIC;

	if (!chat_bufferlen && Cmd_Argc() > 1)
	{
		Q_strncpy (chat_buffer[chat_curbuffer], Cmd_Args(), sizeof(chat_buffer[chat_curbuffer])-2);
		if (chat_buffer[chat_curbuffer][0])
		{
			strcat (chat_buffer[chat_curbuffer], " ");
			chat_bufferlen = (int)strlen(chat_buffer[chat_curbuffer]);
			chat_cursorpos = chat_bufferlen;
		}
	}

	cls.key_dest = key_message;
}

/*
================
Con_MessageMode2_f
================
*/
static void Con_MessageMode2_f (void)
{
	if (cls.state != ca_active)
		return;

	chat_mode = CHAT_MODE_TEAM;

	if (!chat_bufferlen && Cmd_Argc() > 1)
	{
		Q_strncpy (chat_buffer[chat_curbuffer], Cmd_Args(), sizeof(chat_buffer[chat_curbuffer])-2);
		if (chat_buffer[chat_curbuffer][0])
		{
			strcat (chat_buffer[chat_curbuffer], " ");
			chat_bufferlen = (int)strlen(chat_buffer[chat_curbuffer]);
			chat_cursorpos = chat_bufferlen;
		}
	}

	cls.key_dest = key_message;
}

static void Con_MessageModex_f (void)
{
	if (cls.state != ca_active)
		return;

	if (Cmd_Argc() < 2)
	{
		Com_Printf ("Usage: messagemodex prompt [default]\n", LOG_GENERAL);
		return;
	}

	chat_mode = CHAT_MODE_CUSTOM;

	strncpy (chat_custom_prompt, Cmd_Argv(1), sizeof(chat_custom_prompt)-3);
	strcpy (chat_custom_cmd, chat_custom_prompt);
	strcat (chat_custom_prompt, ": ");

	if (!chat_bufferlen && Cmd_Argc() > 2)
	{
		Q_strncpy (chat_buffer[chat_curbuffer], Cmd_Args2(2), sizeof(chat_buffer[chat_curbuffer])-2);
		if (chat_buffer[chat_curbuffer][0])
		{
			strcat (chat_buffer[chat_curbuffer], " ");
			chat_bufferlen = (int)strlen(chat_buffer[chat_curbuffer]);
			chat_cursorpos = chat_bufferlen;
		}
	}

	cls.key_dest = key_message;
}

static void Con_Resize (console_t *c, int width)
{
	char	tbuf[CON_TEXTSIZE];
	int		i, j, oldwidth, oldtotallines, numlines, numchars;

	oldwidth = c->linewidth;
	c->linewidth = width;
	oldtotallines = c->totallines;
	c->totallines = CON_TEXTSIZE / c->linewidth;
	numlines = oldtotallines;

	if (c->totallines < numlines)
		numlines = c->totallines;

	numchars = oldwidth;

	if (c->linewidth < numchars)
		numchars = c->linewidth;

	memcpy (tbuf, c->text, CON_TEXTSIZE);
	memset (c->text, ' ', CON_TEXTSIZE);

	for (i=0 ; i<numlines ; i++)
	{
		for (j=0 ; j<numchars ; j++)
		{
			c->text[(c->totallines - 1 - i) * c->linewidth + j] =
					tbuf[((c->current - i + oldtotallines) %
							oldtotallines) * oldwidth + j];
		}
	}
}

static void Con_SetWidth (console_t *c, int width)
{
	if (width == c->linewidth)
		return;

	if (c->linewidth < 1)		// first time, nothing to keep
	{
		c->linewidth = width;
		c->totallines = CON_TEXTSIZE / c->linewidth;
		memset (c->text, ' ', CON_TEXTSIZE);
	}
	else
		Con_Resize (c, width);

	c->current = c->totallines - 1;
	c->display = c->current;
}

/*
================
Con_CheckResize

If the line width has changed, reformat the buffer.
================
*/
void Con_CheckResize (void)
{
	int		width;

	width = (viddef.width >> 3) - 2;

	if (width < 1)			// video hasn't been initialized yet
		width = 38;

	if (width != con.linewidth && con.linewidth > 0)
		Con_ClearNotify ();

	Con_SetWidth (&con, width);
	Con_SetWidth (&con_chat, width);
	Con_SetWidth (&con_game, width);
}


/*
================
Con_Init
================
*/
void Con_Init (void)
{
	con.linewidth = -1;
	con_chat.linewidth = -1;
	con_game.linewidth = -1;

	Con_CheckResize ();
	
	Com_Printf ("Console initialized.\n", LOG_CLIENT);

	cls.key_dest = key_console;

//
// register our commands
//
	con_notifytime = Cvar_Get ("con_notifytime", "3", 0);
	con_tabs = Cvar_Get ("con_tabs", "1", CVAR_ARCHIVE);
	scr_minichat = Cvar_Get ("scr_minichat", "1", CVAR_ARCHIVE);
	scr_minichat_lines = Cvar_Get ("scr_minichat_lines", "8", CVAR_ARCHIVE);
	scr_minichat_time = Cvar_Get ("scr_minichat_time", "15", CVAR_ARCHIVE);

	Cmd_AddCommand ("toggleconsole", Con_ToggleConsole_f);
	Cmd_AddCommand ("togglechat", Con_ToggleChat_f);
	Cmd_AddCommand ("messagemode", Con_MessageMode_f);
	Cmd_AddCommand ("messagemode2", Con_MessageMode2_f);
	Cmd_AddCommand ("messagemodex", Con_MessageModex_f);
	Cmd_AddCommand ("clear", Con_Clear_f);
	Cmd_AddCommand ("condump", Con_Dump_f);
	Cmd_AddCommand ("contab", Con_Tab_f);
	con.initialized = true;
}


/*
===============
Con_Linefeed
===============
*/
static void Con_Linefeed (console_t *c)
{
	c->x = 0;
	if (c->display == c->current)
		c->display++;
	c->current++;
	memset (&c->text[(c->current%c->totallines)*c->linewidth]
	, ' ', c->linewidth);
}

static void Con_PrintTo (console_t *cn, const char *txt, int mask)
{
	int		y;
	int		c, l;

	while ( (c = *txt) != 0 )
	{
	// count word length
		for (l=0 ; l< cn->linewidth ; l++)
			if ( txt[l] <= ' ')
				break;

	// word wrap
		if (l != cn->linewidth && (cn->x + l > cn->linewidth) )
			cn->x = 0;

		txt++;

		if (cn->cr)
		{
			cn->current--;
			cn->cr = false;
		}

		
		if (!cn->x)
		{
			Con_Linefeed (cn);
		// mark time for transparent overlay
			if (cn->current >= 0)
				cn->times[cn->current % NUM_CON_TIMES] = cls.realtime;
		}

		switch (c)
		{
		case '\n':
			cn->x = 0;
			break;

		case '\r':
			cn->x = 0;
			cn->cr = 1;
			break;

		default:	// display character and advance
			y = cn->current % cn->totallines;
			cn->text[y*cn->linewidth+cn->x] = (char)(c | mask | con.ormask);
			cn->x++;
			if (cn->x >= cn->linewidth)
				cn->x = 0;
			break;
		}
		
	}
}

/*
================
Con_PrintEx

Handles cursor positioning, line wrapping, etc
All console printing must go through this in order to be logged to disk
If no console is visible, the text will appear at the top of the game window
Every line goes to the full console; chat (LOG_CHAT) also to the chat tab,
the rest to the game tab
================
*/
void Con_PrintEx (const char *txt, qboolean chat)
{
	int		mask;

	if (!con.initialized)
		return;

	if (txt[0] == 1 || txt[0] == 2)
	{
		mask = 128;		// go to colored text
		txt++;
	}
	else
		mask = 0;

	Con_PrintTo (&con, txt, mask);
	Con_PrintTo (chat ? &con_chat : &con_game, txt, mask);

	if (chat && Con_HasTabs () && contabs.current != CONTAB_CHAT)
		contabs.chatunread++;
}

void Con_Print (const char *txt)
{
	Con_PrintEx (txt, false);
}


/*
==============
Con_CenteredPrint
==============
*/
/*void Con_CenteredPrint (char *text)
{
	int		l;
	char	buffer[1024];

	l = strlen(text);
	l = (con.linewidth-l)/2;
	if (l < 0)
		l = 0;
	memset (buffer, ' ', l);
	strcpy (buffer+l, text);
	strcat (buffer, "\n");
	Con_Print (buffer);
}*/

/*
==============================================================================

DRAWING

==============================================================================
*/


/*
================
Con_DrawInput

The input line scrolls horizontally if typing goes beyond the right edge
================
*/
static void Con_DrawInput (void)
{
	int		linepos;
	int		length;
	int		i;
	char	*text;

	if (cls.key_dest == key_menu)
		return;
	if (cls.key_dest != key_console && cls.state == ca_active)
		return;		// don't draw anything (always draw if not active)

	text = key_lines[edit_line];
	
// add the cursor frame
	//text[key_linepos] = 10+((int)(cls.realtime>>8)&1);
	
// fill out remainder with spaces
	//for (i=key_linepos+1 ; i< con.linewidth ; i++)
	//	text[i] = ' ';
		
//	prestep if horizontally scrolling
	if (key_linepos + 1  >= con.linewidth)
	{
		linepos = con.linewidth;
		text += 1 + key_linepos - con.linewidth;
	}
	else
	{
		linepos = key_linepos + 1;
	}
		
// draw it
	//y = con.vislines-16;

	length = (int)strlen (text);

	for (i=0 ; i<length; i++)
		re.DrawChar ( (i+1)<<3, con.vislines - 22, text[i]);

	if (((int)(cls.realtime>>8)&1))
		re.DrawChar ( (linepos)<<3, con.vislines - 21, '_');

// remove cursor
	//key_lines[edit_line][key_linepos] = 0;
}


/*
================
Con_DrawNotify

Draws the last few lines of output transparently over the game top; with
the minichat the chat and the typing go there, so this shows the rest
================
*/
void Con_DrawNotify (void)
{
	console_t	*c = Con_MiniChatOn () ? &con_game : &con;
	int		x, v;
	const char	*text;
	int		i;
	int		time, room;
	char	*s;

	v = 0;
	i = c->current-NUM_CON_TIMES+1;
	// over a panel only the last lines that fit
	room = CL_PanelRoom () - (cls.key_dest == key_message);
	if (room < NUM_CON_TIMES)
		i = c->current - room + 1;
	for ( ; i<=c->current ; i++)
	{
		if (i < 0)
			continue;
		time = c->times[i % NUM_CON_TIMES];
		if (time == 0)
			continue;
		time = cls.realtime - time;
		if (time > con_notifytime->intvalue*1000)
			continue;
		text = c->text + (i % c->totallines)*c->linewidth;

		for (x = 0 ; x < c->linewidth ; x++)
			re.DrawChar ( (x+1)<<3, v, text[x]);

		v += 8;
	}


	if (cls.key_dest == key_message && !Con_MiniChatOn ())
	{
		int		cursorpos;
		int		maxwidth;
		int		skip = 0;

		switch (chat_mode)
		{
			case CHAT_MODE_PUBLIC:
				DrawString (8, v, "say:");
				skip = 5;
				break;
			case CHAT_MODE_TEAM:
				DrawString (8, v, "say_team:");
				skip = 11;
				break;
			case CHAT_MODE_CUSTOM:
				DrawString (8, v, chat_custom_prompt);
				skip = (int)strlen (chat_custom_prompt)+1;
				break;
		}

		s = chat_buffer[chat_curbuffer];

		maxwidth =  (viddef.width>>3);

		if (chat_cursorpos > maxwidth-(skip+1))
		{
			s += chat_cursorpos - (maxwidth-(skip+1));
			cursorpos = maxwidth-1;
		}
		else
		{
			cursorpos = chat_cursorpos + skip;
		}

		x = 0;
		while(s[x])
		{
			re.DrawChar ( (x+skip)<<3, v, s[x]);
			x++;
		}

		if (((cls.realtime>>8)&1))
			re.DrawChar ( (cursorpos)<<3, v+1, '_');
		v += 8;
	}
	
	if (v)
	{
		SCR_AddDirtyPoint (0,0);
		SCR_AddDirtyPoint (viddef.width-1, v);
	}
}

/*
==============================================================================

MINICHAT

The chat (PRINT_CHAT from the server) in a box at the bottom right, over the
"Kills" counter, instead of in the notify lines at the top. scr_minichat 1
fades each message scr_minichat_time seconds after it came, 2 keeps the box
up. Typing (messagemode) shows the whole box with the input line under it,
and PgUp/PgDn or the wheel go back through what scrolled off.

==============================================================================
*/

#define	MINICHAT_MESSAGES	64
#define	MINICHAT_TEXT		256
#define	MINICHAT_WRAP		16		// rows one message can take
#define	MINICHAT_ROWS		256		// rows looked at while scrolling back
#define	MINICHAT_ROW_H		10
#define	MINICHAT_PAD		4
#define	MINICHAT_BOTTOM		64		// screen bottom to the box, clear of "Kills" (yb -56)
#define	MINICHAT_FADE		1000	// ms a message takes to fade out

enum {MINICHAT_GAME, MINICHAT_PLAYER, MINICHAT_SELF};

static struct
{
	char		text[MINICHAT_MESSAGES][MINICHAT_TEXT];
	int			speaker[MINICHAT_MESSAGES];		// chars of "name: " in front, 0 for none
	int			kind[MINICHAT_MESSAGES];		// MINICHAT_*
	unsigned	time[MINICHAT_MESSAGES];		// cls.realtime it came
	int			count;							// messages so far; the next goes to count % MINICHAT_MESSAGES
	int			scroll;							// rows back from the newest while typing
	int			maxscroll;						// as far back as the last draw had rows for
} minichat;

typedef struct
{
	int		msg;			// minichat slot
	int		start, len;		// chars of its text
	int		indent;			// a wrapped row: one char in
	float	alpha;
} minichatrow_t;

static qboolean Con_MiniChatOn (void)
{
	return scr_minichat && scr_minichat->intvalue > 0;
}

static int Con_MiniChatLines (void)
{
	int		lines = scr_minichat_lines->intvalue;

	return (lines < 3) ? 3 : (lines > 20) ? 20 : lines;
}

// "name: " in front of a chat line (after any title or team): its length with the ": ", 0 for none
static int Con_MiniChatSpeaker (const char *text)
{
	const char	*p = strstr (text, ": ");

	if (!p || p == text || p - text > 48)
		return 0;

	return (int)(p - text) + 2;
}

// our own name, whole, in the speaker part
static qboolean Con_MiniChatIsSelf (const char *text, int speaker)
{
	const char	*name = Cvar_VariableString ("name");
	const char	*p;
	char		who[64], before, after;
	int			len = (int)strlen (name);

	if (!len || speaker < 3)
		return false;

	Q_strncpy (who, text, (speaker - 2 < (int)sizeof(who) - 1) ? speaker - 2 : (int)sizeof(who) - 1);
	for (p = strstr (who, name); p; p = strstr (p + 1, name))
	{
		before = (p == who) ? ' ' : p[-1];
		after = p[len];
		if ((before == ' ' || before == '(') && (!after || after == ')'))
			return true;
	}

	return false;
}

/*
================
Con_AddMiniChat

A chat print as the client got it, one message per line
================
*/
void Con_AddMiniChat (const char *txt)
{
	char	*text;
	int		i, n, len;

	if (txt[0] == 1 || txt[0] == 2)
		txt++;

	while (*txt)
	{
		for (n = 0; txt[n] && txt[n] != '\n'; n++)
			;

		i = minichat.count % MINICHAT_MESSAGES;
		text = minichat.text[i];
		len = (n < MINICHAT_TEXT - 1) ? n : MINICHAT_TEXT - 1;
		memcpy (text, txt, len);
		text[len] = 0;

		txt += n;
		if (*txt == '\n')
			txt++;

		for (n = 0; n < len; n++)
			if ((text[n] & 127) == '\r' || (text[n] & 127) == '\t')
				text[n] = ' ';
		while (len && text[len - 1] == ' ')
			text[--len] = 0;
		if (!len)
			continue;

		minichat.speaker[i] = Con_MiniChatSpeaker (text);
		if (!minichat.speaker[i])
			minichat.kind[i] = MINICHAT_GAME;
		else if (Con_MiniChatIsSelf (text, minichat.speaker[i]))
			minichat.kind[i] = MINICHAT_SELF;
		else
			minichat.kind[i] = MINICHAT_PLAYER;
		minichat.time[i] = cls.realtime;
		minichat.count++;
	}
}

// a message cut in rows of cols chars at the spaces (rows after the first are a char shorter)
static int Con_MiniChatWrap (const char *text, int cols, int *start, int *len)
{
	int		n, pos, width, cut, textlen = (int)strlen (text);

	for (n = 0, pos = 0; pos < textlen && n < MINICHAT_WRAP; n++)
	{
		width = n ? cols - 1 : cols;
		start[n] = pos;
		if (textlen - pos <= width)
		{
			len[n] = textlen - pos;
			return n + 1;
		}

		for (cut = pos + width; cut > pos && text[cut] != ' '; cut--)
			;
		if (cut == pos)
			cut = pos + width;		// a word longer than the row
		len[n] = cut - pos;

		for (pos = cut; text[pos] == ' '; pos++)
			;
	}

	return n;
}

// conchars text with a drop shadow, tinted by rgba (the white half of the font)
static void Con_MiniChatText (int x, int y, const char *s, int len, const float *rgba)
{
	float	shadow[4], s1, t1;
	int		i, c;

	shadow[0] = shadow[1] = shadow[2] = 0;
	shadow[3] = 0.8f * rgba[3];

	for (i = 0; i < len; i++, x += 8)
	{
		if (!vre.DrawPicRegion)
		{
			re.DrawChar (x, y, s[i]);
			continue;
		}
		c = s[i] & 127;
		if (c == ' ')
			continue;
		s1 = (c & 15) * 0.0625f;
		t1 = (c >> 4) * 0.0625f;
		vre.DrawPicRegion ((float)(x + 1), (float)(y + 1), 8, 8, s1, t1, s1 + 0.0625f, t1 + 0.0625f, shadow, (char *)"conchars");
		vre.DrawPicRegion ((float)x, (float)y, 8, 8, s1, t1, s1 + 0.0625f, t1 + 0.0625f, rgba, (char *)"conchars");
	}
}

static void Con_MiniChatColor (float *out, const float *rgba, float alpha)
{
	out[0] = rgba[0];
	out[1] = rgba[1];
	out[2] = rgba[2];
	out[3] = rgba[3] * alpha;
}

// the input line at the bottom of the box: the prompt and as much of the typing as fits
static void Con_MiniChatInput (int x, int y, int cols, const float *prompt_color, const float *text_color)
{
	const char	*prompt, *s;
	int			skip, room, cursor, len;

	switch (chat_mode)
	{
	case CHAT_MODE_TEAM:
		prompt = "team: ";
		break;
	case CHAT_MODE_CUSTOM:
		prompt = chat_custom_prompt;
		break;
	default:
		prompt = "say: ";
		break;
	}

	skip = (int)strlen (prompt);
	if (skip > cols / 2)
		skip = cols / 2;
	Con_MiniChatText (x, y, prompt, skip, prompt_color);

	// the cursor stays in sight
	room = cols - skip - 1;
	s = chat_buffer[chat_curbuffer];
	cursor = chat_cursorpos;
	if (cursor > room)
	{
		s += cursor - room;
		cursor = room;
	}
	len = (int)strlen (s);
	if (len > room + 1)
		len = room + 1;
	Con_MiniChatText (x + (skip << 3), y, s, len, text_color);

	if ((cls.realtime >> 8) & 1)
		Con_MiniChatText (x + ((skip + cursor) << 3), y + 1, "_", 1, text_color);
}

/*
================
Con_DrawMiniChat

Called before the panels (typing false) and again over everything (typing
true): the box is drawn by the call that matches cls.key_dest, so the input
line is never under a menu
================
*/
void Con_DrawMiniChat (qboolean typing)
{
	static minichatrow_t	rows[MINICHAT_ROWS];
	static const float		back_top[4] = {0.07f, 0.075f, 0.05f, 0.55f};
	static const float		back_bottom[4] = {0.03f, 0.03f, 0.02f, 0.75f};
	static const float		edge[4] = {0.42f, 0.40f, 0.28f, 0.70f};
	static const float		accent[4] = {0.76f, 0.70f, 0.50f, 0.95f};
	static const float		edge_scrolled[4] = {1.0f, 0.80f, 0.35f, 0.95f};
	static const float		color_name[4] = {0.86f, 0.78f, 0.54f, 1.0f};
	static const float		color_self[4] = {0.62f, 0.85f, 0.42f, 1.0f};
	static const float		color_text[4] = {0.95f, 0.93f, 0.86f, 1.0f};
	static const float		color_game[4] = {1.0f, 0.80f, 0.35f, 1.0f};
	const minichatrow_t		*row;
	const float				*name_color, *text_color;
	float	fade, alpha, top[4], bottom[4], line[4], rgba[4];
	int		start[MINICHAT_WRAP], len[MINICHAT_WRAP];
	int		mode, lines, cols, limit, nrows, shown, boxrows, input_h;
	int		m, i, n, r, k, x, y, w, h, tx, ty, names;
	unsigned	life, age;

	if (cls.key_dest != key_message)
		minichat.scroll = 0;

	if (!Con_MiniChatOn () || (cls.key_dest == key_message) != typing)
		return;

	mode = scr_minichat->intvalue;
	lines = Con_MiniChatLines ();
	cols = (viddef.width / 3) >> 3;
	cols = (cols < 24) ? 24 : (cols > 48) ? 48 : cols;
	life = (scr_minichat_time->value > 0) ? (unsigned)(scr_minichat_time->value * 1000) : 0;

	// the rows, newest (bottom) first; faded messages end it, the older ones went before
	limit = typing ? MINICHAT_ROWS : lines;
	nrows = 0;
	for (m = minichat.count - 1; m >= 0 && m >= minichat.count - MINICHAT_MESSAGES && nrows < limit; m--)
	{
		i = m % MINICHAT_MESSAGES;
		alpha = 1;
		if (!typing && mode == 1 && life)
		{
			age = cls.realtime - minichat.time[i];
			if (age >= life)
				break;
			if (life - age < MINICHAT_FADE)
				alpha = (life - age) / (float)MINICHAT_FADE;
		}

		n = Con_MiniChatWrap (minichat.text[i], cols, start, len);
		for (r = n - 1; r >= 0 && nrows < limit; r--, nrows++)
		{
			rows[nrows].msg = i;
			rows[nrows].start = start[r];
			rows[nrows].len = len[r];
			rows[nrows].indent = (r > 0);
			rows[nrows].alpha = alpha;
		}
	}

	minichat.maxscroll = (nrows > lines) ? nrows - lines : 0;
	if (minichat.scroll > minichat.maxscroll)
		minichat.scroll = minichat.maxscroll;

	shown = nrows - minichat.scroll;
	if (shown > lines)
		shown = lines;
	boxrows = (typing || mode >= 2) ? lines : shown;
	if (!boxrows)
		return;

	// the box, as faded as its newest row
	fade = nrows ? rows[0].alpha : 1;
	input_h = typing ? MINICHAT_ROW_H + 4 : 0;
	w = cols * 8 + 2 * MINICHAT_PAD;
	h = boxrows * MINICHAT_ROW_H + 2 * MINICHAT_PAD + input_h;
	x = viddef.width - 8 - w;
	y = viddef.height - MINICHAT_BOTTOM - h;
	if (y < 0)
		y = 0;

	Con_MiniChatColor (top, back_top, fade);
	Con_MiniChatColor (bottom, back_bottom, fade);
	Con_Fill (x, y, w, h, top, bottom, -1);
	Con_MiniChatColor (line, edge, fade);
	Con_Fill (x, y + h - 1, w, 1, line, NULL, -1);
	Con_Fill (x, y + 1, 1, h - 2, line, NULL, -1);
	Con_Fill (x + w - 1, y + 1, 1, h - 2, line, NULL, -1);
	// a lit rim on top, thicker at the corners
	Con_MiniChatColor (line, accent, fade);
	Con_Fill (x, y, w, 1, line, NULL, -1);
	Con_Fill (x, y + 1, 12, 1, line, NULL, -1);
	Con_Fill (x + w - 12, y + 1, 12, 1, line, NULL, -1);

	// the rows, bottom aligned over the input line
	for (k = 0; k < shown; k++)
	{
		row = &rows[minichat.scroll + shown - 1 - k];
		i = row->msg;
		tx = x + MINICHAT_PAD + (row->indent << 3);
		ty = y + MINICHAT_PAD + (boxrows - shown + k) * MINICHAT_ROW_H + 1;

		switch (minichat.kind[i])
		{
		case MINICHAT_SELF:
			name_color = color_self;
			text_color = color_text;
			break;
		case MINICHAT_PLAYER:
			name_color = color_name;
			text_color = color_text;
			break;
		default:
			name_color = text_color = color_game;
			break;
		}

		// the speaker's part of this row in its color, then the rest
		names = minichat.speaker[i] - row->start;
		names = (names < 0) ? 0 : (names > row->len) ? row->len : names;
		if (names)
		{
			Con_MiniChatColor (rgba, name_color, row->alpha);
			Con_MiniChatText (tx, ty, minichat.text[i] + row->start, names, rgba);
		}
		Con_MiniChatColor (rgba, text_color, row->alpha);
		Con_MiniChatText (tx + (names << 3), ty, minichat.text[i] + row->start + names, row->len - names, rgba);
	}

	if (typing)
	{
		ty = y + h - input_h;
		// amber while scrolled back from the newest
		Con_Fill (x + 2, ty, w - 4, 1, minichat.scroll ? edge_scrolled : edge, NULL, -1);
		Con_MiniChatInput (x + MINICHAT_PAD, ty + 4, cols, color_name, color_text);
	}

	SCR_AddDirtyPoint (x, y);
	SCR_AddDirtyPoint (x + w - 1, y + h - 1);
}

// PgUp/PgDn and the wheel while typing go through the minichat: true when taken
qboolean Con_MiniChatScroll (int key)
{
	int		page;

	if (!Con_MiniChatOn ())
		return false;

	page = Con_MiniChatLines () - 1;
	switch (key)
	{
	case K_PGUP:
	case K_KP_PGUP:
		minichat.scroll += page;
		break;
	case K_MWHEELUP:
		minichat.scroll += 2;
		break;
	case K_PGDN:
	case K_KP_PGDN:
		minichat.scroll -= page;
		break;
	case K_MWHEELDOWN:
		minichat.scroll -= 2;
		break;
	default:
		return false;
	}

	if (minichat.scroll > minichat.maxscroll)
		minichat.scroll = minichat.maxscroll;
	if (minichat.scroll < 0)
		minichat.scroll = 0;
	return true;
}

/*
================
Con_DrawPane

Draws a buffer from the bottom row y up
================
*/
static void Con_DrawPane (console_t *c, int y, int rows)
{
	int		i, x, row;
	char	*text;

// draw from the bottom up
	if (c->display != c->current)
	{
	// draw arrows to show the buffer is backscrolled
		for (x=0 ; x<c->linewidth ; x+=4)
			re.DrawChar ( (x+1)<<3, y, '^');

		y -= 8;
		rows--;
	}

	row = c->display;
	for (i=0 ; i<rows ; i++, y-=8, row--)
	{
		if (row < 0)
			break;
		if (c->current - row >= c->totallines)
			break;		// past scrollback wrap point

		text = c->text + (row % c->totallines)*c->linewidth;

		for (x=0 ; x<c->linewidth ; x++)
			re.DrawChar ( (x+1)<<3, y, text[x]);
	}
}

/*
================
Con_DrawConsole

Draws the console with the solid background
================
*/
void Con_DrawConsole (float frac)
{
	int				i, j, x, y, n, len, offset;
	int				rows;
	char			*text;
	int				lines;
	char			version[48];
	char			dlbar[1024];

	time_t			t;
	struct tm		*today;

	lines = (int)(viddef.height * frac);

	if (lines <= 0)
		return;

	if (lines > viddef.height)
		lines = viddef.height;

// draw the background
	{
		static const float	white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
		static const float	ground[4] = {0.07f, 0.075f, 0.055f, 1.0f};
		float				w = (float)viddef.width, h = w * 0.5f;
		int					pw, ph;

		// ours is twice as wide as high: it covers the console, cut at the sides, without stretching
		re.DrawGetPicSize (&pw, &ph, "/pics/ui/conback.jpg");
		if (pw > 0 && vre.DrawPicRegion && vre.DrawFillRGBA)
		{
			if (h < viddef.height)
			{
				h = (float)viddef.height;
				w = h * 2;
			}
			vre.DrawFillRGBA (0, 0, viddef.width, lines, ground, NULL);
			vre.DrawPicRegion ((viddef.width - w) * 0.5f, lines - h, w, h, 0, 0, 1, 1, white, "/pics/ui/conback.jpg");
		}
		else
			re.DrawStretchPic (0, lines - viddef.height, viddef.width, viddef.height, "conback");
	}
	SCR_AddDirtyPoint (0,0);
	SCR_AddDirtyPoint (viddef.width-1,lines-1);

	len = (int)strlen(key_lines[edit_line]);

	i = Com_sprintf (version, sizeof(version), MOD_NAME " " MOD_VERSION);

	if (len >= (viddef.width * 0.125f) - (i+2))
		offset = 20;
	else
		offset = 0;

	for (x=i-1; x>=0 ; x--)
		re.DrawChar (viddef.width-2-(i*8)+x*8, lines-12-offset, 128 + version[x] );

	t = time (NULL);
	today = localtime(&t);

	i = (int)strftime (version, sizeof(version), "%H:%M:%S", today);
	for (x=0 ; x<i ; x++)
		re.DrawChar (viddef.width-66+x*8, lines-22-offset, 128 + version[x] );

// draw the text
	con.vislines = lines;
	
#if 0
	rows = (lines-8)>>3;		// rows of text to draw

	y = lines - 24;
#else
	rows = (lines-22)>>3;		// rows of text to draw

	y = lines - 30;
#endif

	contabs.drawn = 0;
	if (Con_HasTabs () && y >= CONTAB_TEXT_Y + 8)
	{
		Con_DrawTabs ();
		rows = ((y - CONTAB_TEXT_Y) >> 3) + 1;
	}

	Con_DrawPane (Con_Shown (), y, rows);

//ZOID
	// draw the download bar
	// figure out width
	if (cls.downloadname[0] && (cls.download || cls.downloadposition))
	{
		if ((text = strrchr(cls.downloadname, '/')) != NULL)
			text++;
		else
			text = cls.downloadname;

		x = con.linewidth - ((con.linewidth * 7) / 40);
		y = x - (int)strlen(text) - 20;
		i = con.linewidth/3;
		if (strlen(text) > i) {
			y = x - i - 11;
			Q_strncpy(dlbar, text, i);
			strcat(dlbar, "...");
		} else
			strcpy(dlbar, text);
		strcat(dlbar, ": ");
		i = (int)strlen(dlbar);
		dlbar[i++] = '\x80';
		// where's the dot go?
		if (cls.downloadpercent == 0)
			n = 0;
		else
			n = y * cls.downloadpercent / 100;
			
		for (j = 0; j < y; j++)
			if (j == n)
				dlbar[i++] = '\x83';
			else
				dlbar[i++] = '\x81';
		dlbar[i++] = '\x82';

		if (cls.download)
			cls.downloadposition = ftell (cls.download);

		sprintf (dlbar + i, " %02d%% (%.02f KB)", cls.downloadpercent, (float)cls.downloadposition / 1024.0);

		j = (int)strlen(dlbar);

		// draw it
		y = con.vislines-12;
		for (i = 0; i < j; i++)
			re.DrawChar ( (i+1)<<3, y, dlbar[i]);
	}
//ZOID

// draw the input prompt, user text, and cursor if desired
	Con_DrawInput ();

	// our own arrow while the game holds the mouse
	if (conmouse.moved && (int)(cls.realtime - conmouse.moved) < 250 && conmouse.y < lines)
		SCR_DrawCursor ((int)conmouse.x, (int)conmouse.y);
}


