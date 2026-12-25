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
// menu.c -- the pages of the menu: main, play, soldier, options, the questions over them and what
// shows while connecting. The items and the mouse are qmenu.c, the video page win32/vid_menu.c.

#include "client.h"
#include "qmenu.h"
#include "cl_servers.h"

const char	*menu_in_sound = "misc/menu1.wav";
const char	*menu_move_sound = "misc/menu2.wav";
const char	*menu_out_sound = "misc/menu3.wav";

/*
===============================================================================

THE OPEN PAGES

===============================================================================
*/

#define MAX_MENU_DEPTH	8

static menu_t	*m_stack[MAX_MENU_DEPTH];
static int		m_depth;
static qboolean	m_entersound;		// after drawing a frame, so loading the pictures doesn't cut it
static qboolean	m_mouse;			// the last thing used was the mouse
static float	m_px = -1, m_py = -1;

static menu_t	main_menu, play_menu, soldier_menu, options_menu, connect_menu, question_menu;
static void		M_Menu_Play_f (void);
extern menu_t	video_menu;

void M_PushMenu (menu_t *menu)
{
	int	i;

	// what was left open when the game took the keys
	if (cls.key_dest != key_menu)
		m_depth = 0;

	// one that is already open: back to it
	for (i = 0; i < m_depth; i++)
		if (m_stack[i] == menu)
			m_depth = i;

	if (m_depth == MAX_MENU_DEPTH)
		m_depth--;
	m_stack[m_depth++] = menu;
	menu->notice = NULL;
	Menu_Build (menu);

	if (cls.key_dest != key_menu)
		Key_ClearStates ();
	cls.key_dest = key_menu;
	m_entersound = true;
	if (m_mouse)
		m_px = -1;		// what is under it now is chosen
}

void M_ForceMenuOff (void)
{
	m_depth = 0;
	cls.key_dest = key_game;
	Key_ClearStates ();
}

void M_PopMenu (void)
{
	S_StartLocalSound ((char *)menu_out_sound);
	if (--m_depth <= 0)
	{
		M_ForceMenuOff ();
		return;
	}
	m_stack[m_depth - 1]->hot = -1;
	if (m_mouse)
		m_px = -1;
}

static qboolean M_InGame (void)
{
	return cls.state == ca_active && cl.refresh_prepped;
}

/*
================
M_Tabs

A row of tabs over the content of a page, "open" lit
================
*/
void M_Tabs (menu_t *menu, const char **names, int open, void (*action) (menuitem_t *item))
{
	menuitem_t	*item;
	float		w, x = 0;
	int			i, count;

	for (count = 0; names[count]; count++)
		;
	w = (menu->w - (count - 1) * 3) / count;
	if (w > 104)
		w = 104;
	menu->tabs = count;
	for (i = 0; i < count; i++, x += w + 3)
	{
		item = Menu_Add (menu, MI_TAB, names[i], x, -UI_TABS_HEIGHT, w, UI_TABS_HEIGHT);
		item->id = i;
		item->action = action;
		if (i == open)
			item->flags |= MIF_ACTIVE;
	}
}

/*
===============================================================================

BACKGROUND

===============================================================================
*/

#define BACK_LEFT	"/pics/ui/menu_left.jpg"		// a picture of 2 x 1 in two halves: 1024 is the most a texture has
#define BACK_RIGHT	"/pics/ui/menu_right.jpg"
#define BACK_ASPECT	(2032.0f / 1024.0f)

static void M_Background (float dark)
{
	static const float	top[4] = {0.16f, 0.17f, 0.12f, 1.0f};
	static const float	bottom[4] = {0.05f, 0.055f, 0.04f, 1.0f};
	float	shade[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	static const float	full[4] = {1.0f, 1.0f, 1.0f, 1.0f};
	const float			px = 1.0f / 1024;		// a pixel of the pictures
	float	w = UI_CanvasWidth (), h = UI_CanvasHeight (), pw, ph, x, y;

	// it covers the screen: what doesn't fit is cut from the sides, more from the right
	ph = h;
	pw = ph * BACK_ASPECT;
	if (pw < w)
	{
		pw = w;
		ph = pw / BACK_ASPECT;
	}
	x = -(pw - w) * 0.5f;
	y = -(ph - h) * 0.5f;

	UI_Fill (0, 0, w, h, top, bottom);
	// they overlap: the left one ends 8 columns before its edge and the right one starts 8 after
	UI_PicRegion (x, y, pw * 0.5f, ph, px, px, 1.0f - 8 * px, 1.0f - px, full, BACK_LEFT);
	UI_PicRegion (x + pw * 0.5f, y, pw * 0.5f, ph, 8 * px, px, 1.0f - px, 1.0f - px, full, BACK_RIGHT);

	if (dark > 0)
	{
		shade[3] = dark;
		UI_Fill (0, 0, w, h, shade, NULL);
	}
}

/*
===============================================================================

QUESTIONS AND MESSAGES

===============================================================================
*/

static struct
{
	char		title[64], text[512];
	const char	*yes_text, *no_text;
	void		(*yes) (void);
	void		(*no) (void);
	unsigned	until;				// cls.realtime of the "no" by itself, 0 = never
	char		no_label[48];
} question;

static void Question_Answer (void (*answer) (void))
{
	M_PopMenu ();
	if (answer)
		answer ();
}

static void Question_Yes (menuitem_t *item)
{
	Question_Answer (question.yes);
}

static void Question_No (menuitem_t *item)
{
	Question_Answer (question.no);
}

static qboolean Question_Close (menu_t *menu)
{
	Question_Answer (question.no);
	return false;
}

static void Question_Build (menu_t *menu)
{
	menuitem_t	*item;
	float		text, w = 120, x;

	UI_BeginScreen (MENU_HEIGHT);
	text = UI_Paragraph (UIF_BODY, UI_TEXT, 0, 0, menu->w - 24, 11.5f, NULL, question.text);
	UI_End ();

	menu->title = question.title;
	menu->h = text + 50;

	if (text < 12)		// one line looks better in the middle
	{
		item = Menu_Add (menu, MI_TEXT, question.text, 12, 12, menu->w - 24, text);
		item->flags |= MIF_CENTER;
	}
	else
		Menu_Add (menu, MI_NOTE, question.text, 12, 12, menu->w - 24, text);

	x = question.no_text ? menu->w * 0.5f - w - 4 : (menu->w - w) * 0.5f;
	item = Menu_Add (menu, MI_BUTTON, question.yes_text, x, menu->h - 28, w, 19);
	item->action = Question_Yes;
	if (question.no_text)
	{
		item = Menu_Add (menu, MI_BUTTON, question.no_label, menu->w * 0.5f + 4, menu->h - 28, w, 19);
		item->action = Question_No;
	}
}

static void Question_Frame (menu_t *menu)
{
	int	left;

	if (!question.no_text)
		return;
	if (!question.until)
	{
		Q_strncpy (question.no_label, question.no_text, sizeof(question.no_label) - 1);
		return;
	}
	left = (int)(question.until - cls.realtime);
	Com_sprintf (question.no_label, sizeof(question.no_label), "%s (%i)", question.no_text, (left > 0) ? left / 1000 + 1 : 0);
	if (left <= 0)
	{
		question.until = 0;
		Cbuf_AddText ("menu_no\n");		// not in the middle of drawing it
	}
}

static void Question_No_f (void)
{
	if (cls.key_dest == key_menu && m_depth && m_stack[m_depth - 1] == &question_menu)
		Question_Answer (question.no);
}

// the game closes: a question that answers itself (does the screen look right?) won't be able to
void M_Shutdown (void)
{
	if (question.until && m_depth && m_stack[m_depth - 1] == &question_menu && question.no)
	{
		question.until = 0;
		question.no ();
	}
}

static menu_t question_menu =
{
	.w = 280, .h = 80, .window = true, .overlay = true,
	.build = Question_Build, .frame = Question_Frame, .close = Question_Close
};

void M_Confirm (const char *title, const char *text, const char *yes_text, const char *no_text,
	void (*yes) (void), void (*no) (void), int seconds)
{
	Q_strncpy (question.title, title, sizeof(question.title) - 1);
	Q_strncpy (question.text, text, sizeof(question.text) - 1);
	question.yes_text = yes_text;
	question.no_text = no_text;
	question.yes = yes;
	question.no = no;
	question.until = seconds ? cls.realtime + seconds * 1000 : 0;
	question.no_label[0] = 0;
	if (no_text)
		Q_strncpy (question.no_label, no_text, sizeof(question.no_label) - 1);
	M_PushMenu (&question_menu);
	// the safe answer is the one ENTER gives
	if (no_text && question_menu.nitems)
		question_menu.cursor = question_menu.nitems - 1;
}

void M_Message (const char *title, const char *text)
{
	M_Confirm (title, text, "OK", NULL, NULL, NULL, 0);
}

/*
===============================================================================

MAIN MENU

===============================================================================
*/

enum {MAIN_RESUME, MAIN_PLAY, MAIN_SOLDIER, MAIN_OPTIONS, MAIN_VIDEO, MAIN_DISCONNECT, MAIN_QUIT};

static void M_QuitNow (void)
{
	Cbuf_AddText ("quit\n");
}

static void M_DisconnectNow (void)
{
	Cbuf_AddText ("disconnect\n");
}

void M_Menu_Quit_f (void)
{
	M_Confirm ("Quit", M_InGame () ? "Leave the server and quit the game?" : "Quit the game?", "Quit", "Cancel", M_QuitNow, NULL, 0);
}

static void Main_Action (menuitem_t *item)
{
	switch (item->id)
	{
	case MAIN_RESUME:		M_ForceMenuOff (); break;
	case MAIN_PLAY:			M_Menu_Play_f (); break;
	case MAIN_SOLDIER:
		// playing, it is his sheet; the name and the password are a button of it
		if (CL_PanelServer ())
		{
			M_ForceMenuOff ();
			Cbuf_AddText ("soldier show\n");
		}
		else
			M_PushMenu (&soldier_menu);
		break;
	case MAIN_OPTIONS:		M_PushMenu (&options_menu); break;
	case MAIN_VIDEO:		M_PushMenu (&video_menu); break;
	case MAIN_DISCONNECT:
		M_Confirm ("Disconnect", "Leave this server?", "Disconnect", "Cancel", M_DisconnectNow, NULL, 0);
		break;
	case MAIN_QUIT:			M_Menu_Quit_f (); break;
	}
}

static void Main_DrawButton (menuitem_t *item, float x, float y, int state)
{
	static const float	plate[4] = {0.04f, 0.045f, 0.03f, 0.62f};
	static const float	plate_end[4] = {0.04f, 0.045f, 0.03f, 0.42f};
	static const float	lit[4] = {0.80f, 0.71f, 0.47f, 0.94f};
	static const float	lit_end[4] = {0.66f, 0.57f, 0.36f, 0.94f};
	qboolean			on = (state & (UIS_HOVER | UIS_SELECTED)) != 0;
	float				push = (state & UIS_PRESSED) ? 1.0f : 0.0f, cap = UI_CapHeight (UIF_STENCIL, 19);

	UI_Fill (x, y, item->w, item->h, on ? lit : plate, on ? lit_end : plate_end);
	UI_Fill (x, y, 3, item->h, on ? ui_ink : ui_khaki, NULL);
	UI_Text (UIF_STENCIL, 19, x + 14 + push, y + (item->h - cap) * 0.5f + push, UI_LEFT, on ? ui_ink : ui_khaki, item->text);
}

static void Main_Build (menu_t *menu)
{
	static const struct
	{
		int			id;
		const char	*text;
		qboolean	in_game, out;
	} lines[] =
	{
		{MAIN_RESUME,		"Resume",		true,	false},
		{MAIN_PLAY,			"Play",			false,	true},
		{MAIN_SOLDIER,		"Soldier",		true,	true},
		{MAIN_OPTIONS,		"Options",		true,	true},
		{MAIN_VIDEO,		"Video",		true,	true},
		{MAIN_DISCONNECT,	"Disconnect",	true,	false},
		{MAIN_QUIT,			"Quit",			true,	true},
	};
	qboolean	connected = cls.state >= ca_connected;
	menuitem_t	*item;
	float		y = connected ? 122.0f : 136.0f;
	int			i;

	for (i = 0; i < (int)(sizeof(lines) / sizeof(lines[0])); i++)
	{
		if (connected ? !lines[i].in_game : !lines[i].out)
			continue;
		item = Menu_Add (menu, MI_BUTTON, lines[i].text, 34, y, 172, 26);
		item->id = lines[i].id;
		item->action = Main_Action;
		item->draw = Main_DrawButton;
		y += 31;
	}
}

static const char *M_ServerName (void);

static void M_LineAt (float y, const char *text, const float *color)
{
	UI_Text (UIF_BODY, UI_TEXT, UI_CanvasWidth () - 14, y, UI_RIGHT, color, text);
}

static void Main_Draw (menu_t *menu, float x, float y)
{
	const char			*name = Cvar_VariableString ("name"), *map;

	// the name of the mod, on what is behind
	UI_TextFit (UIF_STENCIL, 40, 33, 40, UI_LEFT, UI_CanvasWidth () - 66, ui_khaki, MOD_NAME);
	UI_Text (UIF_BODY, UI_TEXT, 35, 78, UI_LEFT, ui_text, MOD_TAGLINE);

	if (cls.state >= ca_connected)
	{
		map = cl.configstrings[CS_MODELS + 1];
		if (!Q_strncasecmp ((char *)map, "maps/", 5))
			map += 5;
		M_LineAt (MENU_HEIGHT - 31, va ("Playing on %s", M_ServerName ()), ui_text);
		M_LineAt (MENU_HEIGHT - 18, va ("Map %.*s", (int)strcspn (map, "."), map), ui_dim);
	}
	else
	{
		UI_Text (UIF_BODY, UI_TEXT, 35, MENU_HEIGHT - 18, UI_LEFT, ui_dim, "Version " MOD_VERSION);
		M_LineAt (MENU_HEIGHT - 31, va ("Playing as %s", name), ui_text);
		if (Cvar_VariableString ("soldier_pw")[0])
			M_LineAt (MENU_HEIGHT - 18, "Progress saved with your password", ui_dim);
		else
			M_LineAt (MENU_HEIGHT - 18, "No password: your progress is not saved", ui_gold);
	}
}

static qboolean Main_Key (menu_t *menu, int key)
{
	if (cls.state >= ca_connected || (key != K_ESCAPE && key != K_MOUSE2))
		return false;
	// there is nothing behind it to go back to
	if (key == K_ESCAPE)
		M_Menu_Quit_f ();
	return true;
}

static menu_t main_menu = {.title = "Main", .full = true, .build = Main_Build, .draw = Main_Draw, .key = Main_Key};

void M_Menu_Main_f (void)
{
	M_PushMenu (&main_menu);
}

/*
===============================================================================

PLAY: the servers

===============================================================================
*/

#define ROW_HEIGHT		17.0f
#define PLAY_WIDTH		456.0f
#define LIST_TOP		15.0f
#define LIST_HEIGHT		(ROW_HEIGHT * 8)

// the columns, from the left edge of a row
#define COL_MAP			168
#define COL_MODE		240
#define COL_PLAYERS		362		// right edges
#define COL_PING		398
#define COL_JOIN		406

static char	play_chosen[64];		// the address of the lit server
static char	play_address[64];		// the field
static int	play_rows;				// servers in the page

static server_t *Play_Chosen (void)
{
	int	i;

	for (i = 0; i < num_servers; i++)
		if (!strcmp (servers[i].address, play_chosen))
			return &servers[i];
	return num_servers ? &servers[0] : NULL;
}

static void Play_Join (menuitem_t *item)
{
	server_t	*s = (item->id >= 0 && item->id < num_servers) ? &servers[item->id] : Play_Chosen ();

	if (!s || s->state == SRV_LOOKUP || s->state == SRV_BAD)
	{
		Menu_Notice (&play_menu, "That address does not exist");
		return;
	}
	Q_strncpy (play_chosen, s->address, sizeof(play_chosen) - 1);
	Cbuf_AddText (va ("connect %s\n", NET_AdrToString (&s->adr)));
}

static qboolean Play_ClickRow (menuitem_t *item, int button, float x, float y)
{
	static unsigned	last;
	static int		last_id;

	if (button)
		return false;
	Q_strncpy (play_chosen, servers[item->id].address, sizeof(play_chosen) - 1);
	if (item->id == last_id && (int)(cls.realtime - last) < 400)
		Play_Join (item);
	last = cls.realtime;
	last_id = item->id;
	return true;
}

static void Play_DrawRow (menuitem_t *item, float x, float y, int state)
{
	const server_t	*s = &servers[item->id];
	const float		*color = ui_text;
	float			ty = y + (item->h - UI_CapHeight (UIF_BODY, UI_TEXT)) * 0.5f;

	if (item->id >= num_servers)
		return;
	if (s == Play_Chosen ())
		state |= UIS_ACTIVE;
	UI_Row (x, y, item->w, item->h, state & ~UIS_SELECTED, "", NULL);
	if (state & UIS_SELECTED)
		UI_Border (x, y, item->w, item->h, 0.75f, ui_gold);
	if (state & (UIS_ACTIVE | UIS_HOVER | UIS_SELECTED))
		color = ui_white;

	switch (s->state)
	{
	case SRV_ALIVE:
		UI_TextFit (UIF_BODY, UI_TEXT, x + 7, ty, UI_LEFT, COL_MAP - 14, color, s->name);
		UI_TextFit (UIF_BODY, UI_TEXT, x + COL_MAP, ty, UI_LEFT, COL_MODE - COL_MAP - 6, color, s->map);
		UI_TextFit (UIF_BODY, UI_TEXT, x + COL_MODE, ty, UI_LEFT, COL_PLAYERS - COL_MODE - 34, color, s->mode);
		UI_Text (UIF_BODY, UI_TEXT, x + COL_PLAYERS, ty, UI_RIGHT,
			(s->players >= s->maxplayers) ? ui_red : s->players ? ui_green : ui_dim, va ("%i/%i", s->players, s->maxplayers));
		UI_Text (UIF_BODY, UI_TEXT, x + COL_PING, ty, UI_RIGHT,
			(s->ping < 80) ? ui_green : (s->ping < 160) ? ui_yellow : ui_red, va ("%i", s->ping));
		break;

	case SRV_SILENT:
		UI_TextFit (UIF_BODY, UI_TEXT, x + 7, ty, UI_LEFT, COL_MAP - 14, ui_dim, s->address);
		UI_Text (UIF_BODY, UI_TEXT, x + COL_MAP, ty, UI_LEFT, ui_red, "No answer");
		break;

	case SRV_BAD:
		UI_TextFit (UIF_BODY, UI_TEXT, x + 7, ty, UI_LEFT, COL_MAP - 14, ui_dim, s->address);
		UI_Text (UIF_BODY, UI_TEXT, x + COL_MAP, ty, UI_LEFT, ui_red, "Address not found");
		break;

	default:
		UI_TextFit (UIF_BODY, UI_TEXT, x + 7, ty, UI_LEFT, COL_MAP - 14, ui_dim, s->address);
		UI_Text (UIF_BODY, UI_TEXT, x + COL_MAP, ty, UI_LEFT, ui_dim, va ("Asking%.*s", 1 + (cls.realtime / 300) % 3, "..."));
		break;
	}
}

static void Play_Refresh (menuitem_t *item)
{
	int	i;

	Servers_Refresh ();
	for (i = 0; i < num_servers; i++)
		if (servers[i].state != SRV_BAD && servers[i].state != SRV_LOOKUP)
			servers[i].state = SRV_ASKING;
	Menu_Notice (&play_menu, "Asking the servers and the local network...");
}

static void Play_Add (menuitem_t *item)
{
	char	error[96] = "";
	int		i;

	// the letters go on to the field, to correct it or to add another
	for (i = 0; i < play_menu.nitems; i++)
		if (play_menu.items[i].type == MI_FIELD)
			play_menu.focus = play_menu.cursor = i;

	if (!Servers_Add (play_address, error, sizeof(error)))
	{
		Menu_Notice (&play_menu, error);
		return;
	}
	Q_strncpy (play_chosen, servers[num_servers - 1].address, sizeof(play_chosen) - 1);
	play_address[0] = 0;
	Menu_Notice (&play_menu, "Added to your list");
}

static void Play_Remove (menuitem_t *item)
{
	server_t	*s = Play_Chosen ();

	if (!s || !s->own)
	{
		Menu_Notice (&play_menu, "Only servers you added can be removed");
		return;
	}
	Servers_Remove (s);
	Menu_Notice (&play_menu, "Removed from your list");
}

static void Play_Back (menuitem_t *item)
{
	Menu_Close (item->menu);
}

static void Play_Build (menu_t *menu)
{
	menuitem_t	*item;
	float		y;
	int			i;

	menu->sx = 0;
	menu->sy = LIST_TOP;
	menu->sw = menu->w;
	menu->sh = LIST_HEIGHT;
	menu->line = ROW_HEIGHT;
	menu->tall = num_servers * ROW_HEIGHT;
	play_rows = num_servers;

	for (i = 0; i < num_servers; i++)
	{
		item = Menu_Add (menu, MI_ROW, "", 0, i * ROW_HEIGHT, menu->w - 9, ROW_HEIGHT - 1);
		item->flags |= MIF_SCROLL;
		item->id = i;
		item->draw = Play_DrawRow;
		item->click = Play_ClickRow;
		item->action = Play_Join;
		item->help = "Double click or ENTER to join";

		item = Menu_Add (menu, MI_BUTTON, "Join", COL_JOIN, i * ROW_HEIGHT, menu->w - 10 - COL_JOIN, ROW_HEIGHT - 1);
		item->flags |= MIF_SCROLL | MIF_GOLD;
		item->id = i;
		item->action = Play_Join;
		item->help = "Join this server";
	}

	y = menu->h - MENU_HELP - 44;
	item = Menu_Add (menu, MI_FIELD, "Add a server by address", 0, y, 356, 17);
	item->buffer = play_address;
	item->size = sizeof(play_address);
	item->action = Play_Add;
	item->help = "Its IP or name, and its port: 200.1.2.3:27910";
	item = Menu_Add (menu, MI_BUTTON, "Add", 362, y, menu->w - 362, 17);
	item->action = Play_Add;

	y += 23;
	item = Menu_Add (menu, MI_BUTTON, "Join", 0, y, 108, 19);
	item->id = -1;
	item->flags |= MIF_GOLD;
	item->action = Play_Join;
	item->help = "Join the selected server";
	item = Menu_Add (menu, MI_BUTTON, "Refresh", 116, y, 108, 19);
	item->action = Play_Refresh;
	item->help = "Ask every server again and look for games in the local network";
	item = Menu_Add (menu, MI_BUTTON, "Remove", 232, y, 108, 19);
	item->action = Play_Remove;
	item->help = "Remove a server you added";
	item = Menu_Add (menu, MI_BUTTON, "Back", 348, y, 108, 19);
	item->action = Play_Back;
}

static void Play_Draw (menu_t *menu, float x, float y)
{
	static const float	*head = ui_dim;
	const server_t		*s = Play_Chosen ();
	char				line[1200], more[32];
	float				top = y + LIST_TOP + LIST_HEIGHT + 4, h = 46;
	int					i, len;

	UI_Text (UIF_BODY, UI_TEXT, x + 7, y + 2, UI_LEFT, head, "Server");
	UI_Text (UIF_BODY, UI_TEXT, x + COL_MAP, y + 2, UI_LEFT, head, "Map");
	UI_Text (UIF_BODY, UI_TEXT, x + COL_MODE, y + 2, UI_LEFT, head, "Mode");
	UI_Text (UIF_BODY, UI_TEXT, x + COL_PLAYERS, y + 2, UI_RIGHT, head, "Players");
	UI_Text (UIF_BODY, UI_TEXT, x + COL_PING, y + 2, UI_RIGHT, head, "Ping");
	UI_Inset (x, y + LIST_TOP, menu->w - 8, LIST_HEIGHT);

	// the lit one, with who is there
	UI_Inset (x, top, menu->w, h);
	if (!s)
	{
		UI_Text (UIF_BODY, UI_TEXT, x + 8, top + 7, UI_LEFT, ui_dim, "There are no servers on the list: add one below.");
		return;
	}
	UI_TextFit (UIF_BOLD, UI_TEXT, x + 8, top + 6, UI_LEFT, menu->w - 170, ui_gold, (s->state == SRV_ALIVE) ? s->name : s->address);
	UI_TextFit (UIF_BODY, UI_TEXT, x + menu->w - 8, top + 6, UI_RIGHT, 150, ui_dim,
		s->lan ? "In your local network" : s->own ? "Added by you" : "");

	line[0] = 0;
	switch (s->state)
	{
	case SRV_ALIVE:
		if (!s->num_list)
			strcpy (line, s->bots ? "Only bots are playing. Be the first." : "Nobody is playing. Be the first.");
		// two lines of names, and how many don't fit
		for (i = 0; i < s->num_list; i++)
		{
			len = (int)strlen (line);
			strcat (line, va ("%s%s %i", i ? ", " : "", s->list[i].name, s->list[i].score));
			Com_sprintf (more, sizeof(more), " and %i more", s->players - i);
			strcat (line, more);
			if (UI_Paragraph (UIF_BODY, UI_TEXT, 0, 0, menu->w - 16, 11.5f, NULL, line) > 11.5f * 2.5f)
			{
				strcpy (line + len, more);
				break;
			}
			line[strlen (line) - strlen (more)] = 0;
		}
		break;
	case SRV_SILENT:
		strcpy (line, "No answer: the server is off, or the address or port is wrong. It will be asked again.");
		break;
	case SRV_BAD:
		strcpy (line, "This name could not be found. Check the spelling, or your internet connection.");
		break;
	default:
		strcpy (line, "Waiting for its answer...");
		break;
	}
	UI_Paragraph (UIF_BODY, UI_TEXT, x + 8, top + 18.5f, menu->w - 16, 11.5f, (s->state == SRV_SILENT || s->state == SRV_BAD) ? ui_red : ui_text, line);
}

static void Play_Frame (menu_t *menu)
{
	const menuitem_t	*item;
	static int			last_cursor;

	Servers_Frame ();

	// more or fewer of them: somebody answered in the local network
	if (num_servers != play_rows)
		Menu_Rebuild (menu);

	// the keys light the server they are on; the mouse needs a click
	if (!m_mouse && menu->cursor != last_cursor && menu->cursor >= 0 && menu->cursor < menu->nitems)
	{
		item = &menu->items[menu->cursor];
		if (item->type == MI_ROW && item->id < num_servers)
			Q_strncpy (play_chosen, servers[item->id].address, sizeof(play_chosen) - 1);
	}
	last_cursor = menu->cursor;
}

static menu_t play_menu =
{
	.title = "Play", .w = PLAY_WIDTH, .h = LIST_TOP + LIST_HEIGHT + 4 + 46 + 5 + 44 + MENU_HELP, .window = true, .split = 0.4f,
	.build = Play_Build, .draw = Play_Draw, .frame = Play_Frame
};

static void M_Menu_Play_f (void)
{
	const server_t	*s;
	int				i;

	if (!num_servers)
		Servers_Refresh ();
	M_PushMenu (&play_menu);

	// on the one that was lit the last time
	s = Play_Chosen ();
	for (i = 0; s && i < play_menu.nitems; i++)
		if (play_menu.items[i].type == MI_ROW && play_menu.items[i].id == (int)(s - servers))
			play_menu.cursor = i;
}

/*
===============================================================================

SOLDIER: who the player is

===============================================================================
*/

static char	soldier_name[16];		// the game keeps 15 letters
static char	soldier_password[32];
static char	soldier_server[128];	// where he was going when he was asked who he is, see M_AskSoldier

static const char *hand_names[] = {"Right hand", "Left hand", "Hidden", NULL};

static qboolean Soldier_Save (void)
{
	qboolean	changed = false;
	char		*p;

	// no spaces round it, they would be another soldier
	for (p = soldier_name + strlen (soldier_name); p > soldier_name && p[-1] == ' '; )
		*--p = 0;
	for (p = soldier_name; *p == ' '; p++)
		;
	if (p != soldier_name)
		memmove (soldier_name, p, strlen (p) + 1);
	if (!soldier_name[0])
	{
		Menu_Notice (&soldier_menu, "Your soldier needs a name");
		return false;
	}

	if (strcmp (soldier_name, Cvar_VariableString ("name")))
	{
		Cvar_Set ("name", soldier_name);
		changed = true;
	}
	if (strcmp (soldier_password, Cvar_VariableString ("soldier_pw")))
	{
		Cvar_Set ("soldier_pw", soldier_password);
		changed = true;
	}
	if (changed)
		CL_WriteConfiguration ();
	return true;
}

static void M_ReconnectNow (void)
{
	M_ForceMenuOff ();
	Cbuf_AddText ("reconnect\n");
}

static void Soldier_Leave (menu_t *menu)
{
	char	name[sizeof(soldier_name)], password[sizeof(soldier_password)];

	Q_strncpy (name, Cvar_VariableString ("name"), sizeof(name) - 1);
	Q_strncpy (password, Cvar_VariableString ("soldier_pw"), sizeof(password) - 1);
	if (!Soldier_Save ())
		return;

	if (soldier_server[0])
	{
		char	server[sizeof(soldier_server)];

		strcpy (server, soldier_server);
		soldier_server[0] = 0;
		M_ForceMenuOff ();
		Cbuf_AddText (va ("connect \"%s\"\n", server));
		return;
	}

	M_PopMenu ();
	// the game reads the soldier when he comes in
	if (cls.state == ca_active && (strcmp (name, soldier_name) || strcmp (password, soldier_password)))
		M_Confirm ("Soldier", "The server loads your soldier when you join. Reconnect now to play with this one?",
			"Reconnect", "Later", M_ReconnectNow, NULL, 0);
}

static qboolean Soldier_Close (menu_t *menu)
{
	Soldier_Leave (menu);
	return false;
}

static void Soldier_Done (menuitem_t *item)
{
	Soldier_Leave (item->menu);
}

static void Soldier_Undo (menuitem_t *item)
{
	Q_strncpy (soldier_name, Cvar_VariableString ("name"), sizeof(soldier_name) - 1);
	Q_strncpy (soldier_password, Cvar_VariableString ("soldier_pw"), sizeof(soldier_password) - 1);
	Menu_Notice (item->menu, "Nothing changed");
}

static void Soldier_Build (menu_t *menu)
{
	menuitem_t	*item;
	float		w = menu->w, y = 4;

	Q_strncpy (soldier_name, Cvar_VariableString ("name"), sizeof(soldier_name) - 1);
	Q_strncpy (soldier_password, Cvar_VariableString ("soldier_pw"), sizeof(soldier_password) - 1);

	item = Menu_Add (menu, MI_FIELD, "Name", 0, y, w, MENU_OPTION_HEIGHT);
	item->buffer = soldier_name;
	item->size = sizeof(soldier_name);
	item->cursor = (int)strlen (soldier_name);
	item->help = "What other players see, up to 15 letters";
	y += 20;
	item = Menu_Add (menu, MI_FIELD, "Password", 0, y, w, MENU_OPTION_HEIGHT);
	item->buffer = soldier_password;
	item->size = sizeof(soldier_password);
	item->flags |= MIF_PASSWORD | MIF_SIMPLE;
	item->cursor = (int)strlen (soldier_password);
	item->help = "Letters and numbers only";
	y += 24;

	item = Menu_Note (menu, "The first player who joins with a name and a password owns that name, its level and its skills. "
		"Without a password you play as a guest and nothing is saved.", 6, y, w - 12);
	y += item->h + 5;
	item = Menu_Note (menu, "The password is sent to the server without encryption and kept in your config.cfg. "
		"Do not use one that you use anywhere else.", 6, y, w - 12);
	item->color = ui_gold;
	y += item->h + 6;

	Menu_List (menu, "hand", "Weapon", "How you see your own weapon", 0, y, w, hand_names, NULL);
	y += 20;

	menu->h = y + 8 + 21 + MENU_HELP;
	y += 8;
	item = Menu_Add (menu, MI_BUTTON, soldier_server[0] ? "Save and play" : "Save", w * 0.5f - 124, y, 120, 19);
	item->flags |= MIF_GOLD;
	item->action = Soldier_Done;
	item = Menu_Add (menu, MI_BUTTON, "Undo", w * 0.5f + 4, y, 120, 19);
	item->action = Soldier_Undo;
}

static menu_t soldier_menu =
{
	.title = "Soldier", .w = 360, .h = 200, .window = true, .split = 0.36f,
	.build = Soldier_Build, .close = Soldier_Close
};

static void M_Menu_Soldier_f (void)
{
	soldier_server[0] = 0;
	M_PushMenu (&soldier_menu);
}

// from connect: the first time, whoever has no password is asked who he is before he comes in. He would play as "Soldier123",
// and nothing of him would be saved. Only once: he can go on without one. False: nothing to ask
qboolean M_AskSoldier (const char *server)
{
	cvar_t	*asked = Cvar_Get ("soldier_asked", "0", CVAR_ARCHIVE);

	if (asked->intvalue || Cvar_VariableString ("soldier_pw")[0])
		return false;
	Cvar_Set ("soldier_asked", "1");
	M_ForceMenuOff ();
	Q_strncpy (soldier_server, server, sizeof(soldier_server) - 1);
	M_PushMenu (&soldier_menu);
	return true;
}

/*
===============================================================================

OPTIONS: keys

===============================================================================
*/

typedef struct
{
	const char	*command;		// NULL: a title
	const char	*text;
	const char	*help;
} keyaction_t;

static const keyaction_t key_actions[] =
{
	{NULL,				"Moving"},
	{"+forward",		"Forward"},
	{"+back",			"Back"},
	{"+moveleft",		"Left"},
	{"+moveright",		"Right"},
	{"+moveup",			"Jump",					"And swim up"},
	{"stance",			"Crouch, crawl, stand",	"Each press changes your stance. The lower you are, the better you aim"},
	{"+speed",			"Walk",					"Hold it to walk: your steps make less noise"},

	{NULL,				"Fighting"},
	{"+attack",			"Fire"},
	{"use weapon",		"Aim",					"Look down the sights, or through the scope"},
	{"reload",			"Reload"},
	{"use weapon1",		"Main weapon"},
	{"use weapon2",		"Sidearm",				"Only the classes that carry one"},
	{"use melee",		"Knife"},
	{"arty",			"Bayonet, mounted gun",	"Fix the bayonet, or use the machine gun next to you"},

	{NULL,				"Soldier"},
	{"bandage",			"Bandage",				"Stops the bleeding"},
	{"mine",			"Lay a mine"},
	{"wire",			"Lay barbed wire"},
	{"mud",				"Dig mud"},
	{"hedgehog",		"Place a hedgehog"},
	{"c4",				"Plant a TNT charge",	"On the wall in front of you, or on the floor"},
	{"detonate",		"Set off the charges",	"All of yours that are near enough"},
	{"beartrap",		"Set a bear trap"},
	{"fakebag",			"Drop a trap bag",		"It looks like the bag of a dead player"},
	{"smoke",			"Throw a smoke grenade"},

	{NULL,				"Panels"},
	{"soldier",			"Soldier",				"Your level, your experience and what you have"},
	{"dday_menu_class",	"Class"},
	{"skills",			"Skills and weapon"},
	{"gear",			"Gear",					"What you wear and your backpack"},
	{"talents",			"Talents"},
	{"dday_menu_team",	"Teams"},
	{"dday_menu_main",	"Game menu"},
	{"help",			"Scoreboard"},
	{"vote",			"Vote for a map",		"The maps of the server"},
	{"observer",		"Spectate"},

	{NULL,				"Communication"},
	{"messagemode",		"Chat"},
	{"messagemode2",	"Team chat"},
	{"vote yes",		"Vote yes"},
	{"vote no",			"Vote no"},
	{"mm",				"Shout: medic!"},
	{"aa",				"Shout: yes"},
	{"bb",				"Shout: no"},
	{"vv",				"Shout: thanks"},
	{"cc",				"Shout: cover me"},
	{"kk",				"Shout: follow me"},
	{"zz",				"Shout: move out"},
	{"gg",				"Shout: attack"},
	{"hh",				"Shout: retreat"},
	{"ee",				"Shout: left"},
	{"ff",				"Shout: right"},
	{"jj",				"Shout: incoming"},
	{"ss",				"Shout: grenade"},
	{"ll",				"Shout: sniper"},
	{"dd",				"Shout: help"},
	{"qq",				"Shout: cease fire"},
	{"ww",				"Shout: joke"},

	{NULL,				"Other"},
	{"screenshot",		"Screenshot",			"Saved in the scrnshot folder"},
	{"toggleconsole",	"Console",				"The key above TAB always opens it"},
};

#define NUM_KEY_ACTIONS	((int)(sizeof(key_actions) / sizeof(key_actions[0])))
#define KEYS_TOP		0.0f
#define KEYS_LINES		14

static int	bind_action = -1;		// waiting for a key for this one
static int	bind_slot;				// 0 or 1: the key it takes the place of

// the first two keys of a command, -1 = none
static void Keys_Of (const char *command, int *keys)
{
	int	i, n = 0;

	keys[0] = keys[1] = -1;
	for (i = 0; i < 256 && n < 2; i++)
		if (keybindings[i] && !Q_stricmp (keybindings[i], (char *)command))
			keys[n++] = i;
}

// the name of a key for a person
static const char *Keys_Name (int key)
{
	static const struct
	{
		const char	*name, *shown;
	} known[] =
	{
		{"MOUSE1", "LEFT CLICK"}, {"MOUSE2", "RIGHT CLICK"}, {"MOUSE3", "MIDDLE CLICK"}, {"MOUSE4", "MOUSE 4"}, {"MOUSE5", "MOUSE 5"},
		{"MWHEELUP", "WHEEL UP"}, {"MWHEELDOWN", "WHEEL DOWN"}, {"UPARROW", "UP"}, {"DOWNARROW", "DOWN"}, {"LEFTARROW", "LEFT"},
		{"RIGHTARROW", "RIGHT"}, {"PGUP", "PAGE UP"}, {"PGDN", "PAGE DOWN"}, {"INS", "INSERT"}, {"DEL", "DELETE"},
		{"KP_PLUS", "PAD +"}, {"KP_MINUS", "PAD -"}, {"KP_SLASH", "PAD /"}, {"KP_ENTER", "PAD ENTER"}, {"KP_INS", "PAD 0"},
		{"KP_DEL", "PAD ."}, {"KP_END", "PAD 1"}, {"KP_DOWNARROW", "PAD 2"}, {"KP_PGDN", "PAD 3"}, {"KP_LEFTARROW", "PAD 4"},
		{"KP_5", "PAD 5"}, {"KP_RIGHTARROW", "PAD 6"}, {"KP_HOME", "PAD 7"}, {"KP_UPARROW", "PAD 8"}, {"KP_PGUP", "PAD 9"},
		{"SEMICOLON", ";"}
	};
	static char	letter[2];
	const char	*name = Key_KeynumToString (key);
	int			i;

	for (i = 0; i < (int)(sizeof(known) / sizeof(known[0])); i++)
		if (!strcmp (known[i].name, name))
			return known[i].shown;
	if (!name[1])
	{
		letter[0] = (char)toupper (name[0]);
		return letter;
	}
	return name;
}

static const char *Keys_ActionName (const char *command)
{
	int	i;

	for (i = 0; i < NUM_KEY_ACTIONS; i++)
		if (key_actions[i].command && !Q_stricmp ((char *)key_actions[i].command, (char *)command))
			return key_actions[i].text;
	return command;
}

// where the two keys of a row are
static float Keys_SlotX (const menuitem_t *item, int slot)
{
	return item->w - 2 * 104 - 2 + slot * 105;
}

// without a key for it something is missing; the shouts and the rest are a matter of taste
static qboolean Keys_Matters (int action)
{
	int	i, titles = 0;

	for (i = 0; i < action; i++)
		if (!key_actions[i].command)
			titles++;
	return titles <= 4;
}

static void Keys_DrawRow (menuitem_t *item, float x, float y, int state)
{
	static const float	cap_top[4] = {0.72f, 0.67f, 0.50f, 1.0f};
	static const float	cap_bottom[4] = {0.52f, 0.47f, 0.33f, 1.0f};
	const keyaction_t	*a = &key_actions[item->id];
	float				sx, px, py, ux, uy, cap = UI_CapHeight (UIF_BOLD, 10);
	int					keys[2], slot;
	qboolean			over;

	UI_Row (x, y, item->w, item->h, state, a->text, NULL);
	Keys_Of (a->command, keys);
	IN_PointerPos (&px, &py);
	UI_ToCanvas (px, py, &ux, &uy);

	for (slot = 0; slot < 2; slot++)
	{
		sx = x + Keys_SlotX (item, slot);
		over = (state & UIS_HOVER) && ux >= sx && ux < sx + 104;
		if (bind_action == item->id && bind_slot == slot)
		{
			UI_Fill (sx, y + 1, 103, item->h - 2, ((cls.realtime >> 8) & 1) ? ui_gold : ui_khaki, NULL);
			UI_TextFit (UIF_BOLD, 10, sx + 51.5f, y + (item->h - cap) * 0.5f, UI_CENTER, 98, ui_ink, "press a key");
			continue;
		}
		if (keys[slot] < 0)
		{
			if (over)
			{
				UI_Inset (sx, y + 1.5f, 103, item->h - 3);
				UI_Border (sx, y + 1.5f, 103, item->h - 3, 0, ui_khaki);
			}
			UI_Text (UIF_BODY, UI_TEXT, sx + 51.5f, y + (item->h - UI_CapHeight (UIF_BODY, UI_TEXT)) * 0.5f, UI_CENTER,
				over ? ui_khaki : (slot || !Keys_Matters (item->id)) ? ui_dim : ui_red, over ? "add a key" : slot ? "-" : "no key");
			continue;
		}
		UI_Fill (sx, y + 1.5f, 103, item->h - 3, cap_top, cap_bottom);
		UI_Border (sx, y + 1.5f, 103, item->h - 3, 0, over ? ui_white : ui_ink);
		UI_TextFit (UIF_BOLD, 10, sx + 51.5f, y + (item->h - cap) * 0.5f, UI_CENTER, 98, ui_ink, Keys_Name (keys[slot]));
	}
}

static void Keys_Wait (int action, int slot)
{
	int	keys[2];

	Keys_Of (key_actions[action].command, keys);
	// the first one that is free, before the second
	if (slot == 1 && keys[0] < 0)
		slot = 0;
	bind_action = action;
	bind_slot = slot;
}

static void Keys_Clear (int action, int slot)
{
	int	keys[2];

	Keys_Of (key_actions[action].command, keys);
	if (keys[slot] >= 0)
		Key_SetBinding (keys[slot], "");
}

static qboolean Keys_Click (menuitem_t *item, int button, float x, float y)
{
	int	slot;

	for (slot = 0; slot < 2; slot++)
	{
		if (x < Keys_SlotX (item, slot) || x >= Keys_SlotX (item, slot) + 104)
			continue;
		if (button)
		{
			int	keys[2];

			Keys_Of (key_actions[item->id].command, keys);
			if (keys[slot] < 0)
				return false;
			Keys_Clear (item->id, slot);
		}
		else
			Keys_Wait (item->id, slot);
		return true;
	}
	return false;
}

static void Keys_Enter (menuitem_t *item)
{
	int	keys[2];

	Keys_Of (key_actions[item->id].command, keys);
	Keys_Wait (item->id, (keys[0] >= 0 && keys[1] < 0) ? 1 : 0);
}

/*
================
M_BindKeyEvent

The page waits for a key: it gets the next one that goes down, whatever it does elsewhere. ESC leaves
it as it was, and the key over TAB is always the console's
================
*/
qboolean M_BindKeyEvent (int key)
{
	const keyaction_t	*a;
	int					keys[2];

	if (bind_action < 0)
		return false;
	if (cls.key_dest != key_menu || !m_depth || m_stack[m_depth - 1] != &options_menu)
	{
		bind_action = -1;
		return false;
	}

	a = &key_actions[bind_action];
	if (key == K_ESCAPE)
		;
	else if (key == '`' || key == '~')
		Menu_Notice (&options_menu, "That key always opens the console");
	else
	{
		Keys_Of (a->command, keys);
		if (keybindings[key] && keybindings[key][0] && Q_stricmp (keybindings[key], (char *)a->command))
			Menu_Notice (&options_menu, va ("%s was: %s. Now it is: %s", Keys_Name (key), Keys_ActionName (keybindings[key]), a->text));
		if (keys[bind_slot] >= 0 && keys[bind_slot] != key)
			Key_SetBinding (keys[bind_slot], "");
		Key_SetBinding (key, (char *)a->command);
		S_StartLocalSound ((char *)menu_in_sound);
	}
	bind_action = -1;
	return true;
}

static void Keys_ResetNow (void)
{
	CL_DefaultBinds ();
	Menu_Notice (&options_menu, "Default keys restored");
}

static void Keys_Reset (menuitem_t *item)
{
	M_Confirm ("Keys", "Go back to the default keys? Your changes will be lost.", "Reset", "Cancel", Keys_ResetNow, NULL, 0);
}

static void Options_BuildKeys (menu_t *menu)
{
	menuitem_t	*item;
	int			i;

	menu->sx = 0;
	menu->sy = KEYS_TOP;
	menu->sw = menu->w;
	menu->line = 16.0f;
	menu->sh = KEYS_LINES * menu->line;
	menu->tall = (float)NUM_KEY_ACTIONS * menu->line;

	for (i = 0; i < NUM_KEY_ACTIONS; i++)
	{
		if (!key_actions[i].command)
		{
			item = Menu_Add (menu, MI_HEADER, key_actions[i].text, 0, i * menu->line, menu->w - 10, menu->line);
			item->flags |= MIF_SCROLL;
			continue;
		}
		item = Menu_Add (menu, MI_ROW, key_actions[i].text, 0, i * menu->line, menu->w - 9, menu->line - 1);
		item->flags |= MIF_SCROLL;
		item->id = i;
		item->draw = Keys_DrawRow;
		item->click = Keys_Click;
		item->action = Keys_Enter;
		item->help = key_actions[i].help ? key_actions[i].help : "Click a key to change it, right click to clear it";
	}

	item = Menu_Add (menu, MI_BUTTON, "Default keys", menu->w - 130, menu->h - MENU_HELP - 20, 130, 18);
	item->action = Keys_Reset;
	item->help = "Every key as in a new installation";
}

static qboolean Keys_Key (menu_t *menu, int key)
{
	const menuitem_t	*item;

	if ((key != K_DEL && key != K_BACKSPACE) || menu->cursor < 0 || menu->cursor >= menu->nitems)
		return false;
	item = &menu->items[menu->cursor];
	if (item->type != MI_ROW)
		return false;
	// the last one first
	Keys_Clear (item->id, 1);
	Keys_Clear (item->id, 0);
	return true;
}

/*
===============================================================================

OPTIONS: mouse, sound, game

===============================================================================
*/

static int	options_tab;

static void Mouse_Invert (menuitem_t *item)
{
	float	pitch = (float)fabs (Cvar_VariableValue ("m_pitch"));

	if (!pitch)
		pitch = 0.022f;
	Cvar_SetValue ("m_pitch", item->value ? -pitch : pitch);
}

static void Options_BuildMouse (menu_t *menu)
{
	static const char	*input_names[] = {"Windows", "DirectInput", "DirectInput, immediate", NULL};
	menuitem_t			*item;
	float				w = menu->w, y = 6;

	item = Menu_Slider (menu, "sensitivity", "Sensitivity", "Only for the view: the pointer of the menus moves as in Windows", 0, y, w, 0.05f, 20, 0.05f, "%.2f", 1);
	y += 20;
	item = Menu_Check (menu, "m_pitch", "Invert mouse", "Push the mouse to look down", 0, y, w);
	item->value = (Cvar_VariableValue ("m_pitch") < 0) ? 1.0f : 0.0f;
	item->change = Mouse_Invert;
	y += 20;
	Menu_Check (menu, "m_filter", "Smoothing", "Softer movement, with a little delay", 0, y, w);
	y += 20;
	Menu_Check (menu, "m_fixaccel", "Ignore Windows acceleration", "The same movement of your hand always turns the same", 0, y, w);
	y += 20;
	Menu_List (menu, "m_directinput", "Input", "Try DirectInput if the mouse jumps or feels wrong", 0, y, w, input_names, NULL);
}

static void Sound_Restart (menuitem_t *item)
{
	Cvar_Set (item->cvar, item->values[(int)item->value]);
	Cbuf_AddText ("snd_restart\n");
}

static void Options_BuildSound (menu_t *menu)
{
	static const char	*khz_names[] = {"Low, 11 kHz", "Medium, 22 kHz", "High, 44 kHz", NULL};
	static const char	*khz_values[] = {"11", "22", "44", NULL};
	menuitem_t			*item;
	float				w = menu->w, y = 6;

	Menu_Slider (menu, "s_volume", "Volume", NULL, 0, y, w, 0, 1, 0.01f, "%.0f%%", 100);
	y += 20;
	item = Menu_List (menu, "s_khz", "Quality", NULL, 0, y, w, khz_names, khz_values);
	item->change = Sound_Restart;
	y += 20;
	y += 6;
	if (!Cvar_VariableValue ("s_initsound"))
	{
		item = Menu_Add (menu, MI_NOTE, "This game started without sound (s_initsound 0).", 6, y, w - 12, 12);
		item->color = ui_red;
	}
}

static void Game_ResetNow (void)
{
	CL_DefaultCvars ();
	Menu_Rebuild (&options_menu);
	Menu_Notice (&options_menu, "Default options restored");
}

static void Game_Reset (menuitem_t *item)
{
	M_Confirm ("Options", "Go back to the default options of mouse, sound, game and video? "
		"Your name, password, keys and resolution stay as they are.", "Reset", "Cancel", Game_ResetNow, NULL, 0);
}

static void Game_Console (menuitem_t *item)
{
	M_ForceMenuOff ();
	Key_ClearTyping ();
	Con_ClearNotify ();
	cls.key_dest = key_console;
}

static void Options_BuildGame (menu_t *menu)
{
	static const char	*chat_names[] = {"Top of the screen", "Chat box, fades", "Chat box, always", NULL};
	menuitem_t			*item;
	float				w = menu->w, y = 6;

	Menu_Check (menu, "cl_run", "Always run", "Hold the walk key to walk", 0, y, w);
	y += 20;
	Menu_List (menu, "scr_minichat", "Chat", "Where messages from other players appear", 0, y, w, chat_names, NULL);
	y += 20;
	Menu_Check (menu, "cl_autorecord", "Record demos", "One for each map, in the demos folder", 0, y, w);
	y += 20;
	Menu_Check (menu, "allow_download", "Download missing files", "Maps, models and sounds the server has and you do not", 0, y, w);
	y += 30;
	item = Menu_Add (menu, MI_BUTTON, "Default options", 0, y, 150, 19);
	item->action = Game_Reset;
	item->help = "Mouse, sound, game and video, but not the keys";
	item = Menu_Add (menu, MI_BUTTON, "Open console", 158, y, 150, 19);
	item->action = Game_Console;
	item->help = "To type commands. The key above TAB opens it too";
}

static void Options_Tab (menuitem_t *item)
{
	int	tab = item->id;

	bind_action = -1;
	options_tab = tab;
	Menu_Build (&options_menu);
	options_menu.cursor = tab;		// the arrows go on along the tabs
	if (m_mouse)
		m_px = -1;
}

static void Options_Build (menu_t *menu)
{
	static const char	*tabs[] = {"Keys", "Mouse", "Sound", "Game", NULL};

	menu->sh = 0;
	menu->key = NULL;
	menu->split = 0.46f;
	bind_action = -1;
	M_Tabs (menu, tabs, options_tab, Options_Tab);
	switch (options_tab)
	{
	case 0:
		menu->key = Keys_Key;
		Options_BuildKeys (menu);
		break;
	case 1:		Options_BuildMouse (menu); break;
	case 2:		Options_BuildSound (menu); break;
	default:	Options_BuildGame (menu); break;
	}
}

static qboolean Options_Close (menu_t *menu)
{
	CL_WriteConfiguration ();		// also if the game dies later
	return true;
}

static menu_t options_menu =
{
	.title = "Options", .w = 430, .h = KEYS_LINES * 16 + 24 + MENU_HELP, .window = true, .tabs = 4,
	.build = Options_Build, .close = Options_Close
};

static void M_Menu_Options_f (void)
{
	M_PushMenu (&options_menu);
}

static void M_Menu_Keys_f (void)
{
	options_tab = 0;
	M_PushMenu (&options_menu);
}

static void M_Menu_Video_f (void)
{
	M_PushMenu (&video_menu);
}

/*
===============================================================================

CONNECTING

From the click on Join until the map is on the screen: a page with a button to give up while the
server doesn't answer, and the same picture without it while the map loads. If the server closes the
door, the main menu says why.

===============================================================================
*/

static char		connect_said[256];		// by the server
static unsigned	connect_since;
static qboolean	connect_from_play;		// give up: back to the list
static char		drop_reason[512];
static char		server_print[256];
static int		server_print_time;		// curtime

// letters only, on one line
static void M_CleanText (char *out, int size, const char *in)
{
	int	c, n = 0;

	for (; *in && n < size - 1; in++)
	{
		c = *in & 127;
		if (c < ' ')
			c = ' ';
		if (c == ' ' && (!n || out[n - 1] == ' '))
			continue;
		out[n++] = (char)c;
	}
	while (n && out[n - 1] == ' ')
		n--;
	out[n] = 0;
}

void M_ConnectMessage (const char *text)
{
	M_CleanText (connect_said, sizeof(connect_said), text);
}

void M_DropReason (const char *text)
{
	M_CleanText (drop_reason, sizeof(drop_reason), text);
}

// what the server printed: if it closes the connection right after it, that is why
void M_ServerPrint (const char *text)
{
	static const char	*reasons[] = {"kick", "bann", "dropped", "disconnect", "shut", "restart", "password", "idle"};
	int					i;

	// not a death that happened just then
	for (i = 0; i < (int)(sizeof(reasons) / sizeof(reasons[0])); i++)
		if (strstr (text, reasons[i]))
			break;
	if (i == (int)(sizeof(reasons) / sizeof(reasons[0])))
		return;
	M_CleanText (server_print, sizeof(server_print), text);
	server_print_time = curtime;
}

// the server closed the connection
void M_ServerDropped (void)
{
	if (server_print[0] && (int)(curtime - server_print_time) < 700)
		M_DropReason (server_print);
	else
		M_DropReason ("The server closed the connection.");
}

static const char *M_ServerName (void)
{
	int	i;

	for (i = 0; i < num_servers; i++)
		if (servers[i].state == SRV_ALIVE && !strcmp (NET_AdrToString (&servers[i].adr), cls.servername))
			return servers[i].name;
	return cls.servername;
}

static void Connect_Text (float x, float y, float w)
{
	const char	*map, *file;
	char		line[300];
	int			waited = (int)(cls.realtime - connect_since) / 1000;

	UI_TextFit (UIF_STENCIL, 15, x + w * 0.5f, y + 8, UI_CENTER, w - 16, ui_khaki, M_ServerName ());

	if (cls.state == ca_connecting || cls.state == ca_disconnected)
	{
		if (connect_said[0])
			UI_Paragraph (UIF_BODY, UI_TEXT, x + 10, y + 30, w - 20, 11.5f, ui_gold, va ("The server says: %s", connect_said));
		else if (waited < 4)
			UI_Text (UIF_BODY, UI_TEXT, x + w * 0.5f, y + 32, UI_CENTER, ui_text, va ("Waiting for the server%.*s", 1 + (cls.realtime / 300) % 3, "..."));
		else
			UI_Paragraph (UIF_BODY, UI_TEXT, x + 10, y + 30, w - 20, 11.5f, ui_red,
				va ("No answer for %i seconds. The server may be off, or the address wrong. Still trying...", waited));
		return;
	}

	if (cls.downloadname[0])
	{
		file = strrchr (cls.downloadname, '/');
		UI_TextFit (UIF_BODY, UI_TEXT, x + w * 0.5f, y + 28, UI_CENTER, w - 20, ui_text,
			va ("Downloading %s", file ? file + 1 : cls.downloadname));
		UI_Bar (x + 30, y + 42, w - 60, 8, cls.downloadpercent / 100.0f, ui_gold);
		return;
	}

	map = cl.configstrings[CS_MODELS + 1];
	if (!Q_strncasecmp ((char *)map, "maps/", 5))
		Com_sprintf (line, sizeof(line), "Loading the map %.*s", (int)strcspn (map + 5, "."), map + 5);
	else
		strcpy (line, "Connected");
	UI_Text (UIF_BODY, UI_TEXT, x + w * 0.5f, y + 32, UI_CENTER, ui_text, line);
}

static void Connect_Cancel (menuitem_t *item)
{
	Cbuf_AddText ("disconnect\n");
}

static qboolean Connect_Close (menu_t *menu)
{
	Cbuf_AddText ("disconnect\n");
	return false;
}

static void Connect_Build (menu_t *menu)
{
	menuitem_t	*item = Menu_Add (menu, MI_BUTTON, "Cancel", menu->w * 0.5f - 60, menu->h - 25, 120, 19);

	item->action = Connect_Cancel;
}

static void Connect_Draw (menu_t *menu, float x, float y)
{
	Connect_Text (x, y, menu->w);
}

static menu_t connect_menu =
{
	.title = "Connecting", .w = 300, .h = 88, .window = true,
	.build = Connect_Build, .draw = Connect_Draw, .close = Connect_Close
};

// "connect" and "reconnect", from the menu or the console
void M_Connecting (void)
{
	extern qboolean	q2_initialized;

	int	i;

	connect_said[0] = 0;
	drop_reason[0] = 0;
	connect_since = cls.realtime;
	connect_from_play = false;
	for (i = 0; i < m_depth && cls.key_dest == key_menu; i++)
		if (m_stack[i] == &play_menu)
			connect_from_play = true;

	// typed in the console: there it goes on
	if (cls.key_dest == key_console && q2_initialized)
		return;
	M_PushMenu (&connect_menu);
}

// what the game shows while it connects, in the place of the console: true if it did
qboolean M_DrawConnecting (void)
{
	float	w = connect_menu.w, h = 62, x, y;

	if (cls.key_dest == key_console || cls.state < ca_connecting)
		return false;

	connect_from_play = false;		// it let him in

	SCR_DirtyScreen ();
	UI_BeginScreen (MENU_HEIGHT);
	M_Background (0.35f);
	x = (float)floor ((UI_CanvasWidth () - w) * 0.5f);
	y = (float)floor ((MENU_HEIGHT - h) * 0.5f);
	UI_Window (x, y, w, h, 0, "Connecting", "");
	Connect_Text (x, y, w);
	UI_End ();
	return true;
}

// the client is out of a server, whatever the reason (CL_Drop)
void M_Disconnected (void)
{
	M_Menu_Main_f ();
	if (connect_from_play)
		M_Menu_Play_f ();
	connect_from_play = false;
	if (drop_reason[0])
		M_Message ("Disconnected", drop_reason);
	drop_reason[0] = 0;
}

/*
===============================================================================

THE MENU

===============================================================================
*/

void M_Init (void)
{
	Servers_Init ();

	Cmd_AddCommand ("menu_main", M_Menu_Main_f);
	Cmd_AddCommand ("menu_play", M_Menu_Play_f);
	Cmd_AddCommand ("menu_joinserver", M_Menu_Play_f);
	Cmd_AddCommand ("menu_multiplayer", M_Menu_Play_f);
	Cmd_AddCommand ("menu_soldier", M_Menu_Soldier_f);
	Cmd_AddCommand ("menu_playerconfig", M_Menu_Soldier_f);		// the menu of the game asks for it
	Cmd_AddCommand ("menu_options", M_Menu_Options_f);
	Cmd_AddCommand ("menu_keys", M_Menu_Keys_f);
	Cmd_AddCommand ("menu_video", M_Menu_Video_f);
	Cmd_AddCommand ("menu_color", M_Menu_Color_f);
	Cmd_AddCommand ("menu_quit", M_Menu_Quit_f);
	Cmd_AddCommand ("menu_no", Question_No_f);
}

void M_Draw (void)
{
	static const float	dark[4] = {0.02f, 0.025f, 0.015f, 0.66f};
	static const float	veil[4] = {0.0f, 0.0f, 0.0f, 0.5f};
	menu_t				*top;
	float				px, py;
	int					i, first;

	// out of a game there is always a menu; the console closes over it
	if (cls.state == ca_disconnected && cls.key_dest == key_game)
		M_Menu_Main_f ();
	if (cls.key_dest != key_menu || !m_depth)
		return;

	// repaint everything next frame
	SCR_DirtyScreen ();

	UI_BeginScreen (MENU_HEIGHT);
	top = m_stack[m_depth - 1];
	for (first = m_depth - 1; first > 0 && m_stack[first]->overlay; first--)
		;

	if (!M_InGame ())
		M_Background (m_stack[first]->full ? 0 : 0.35f);
	else if (!m_stack[first]->clear)
		UI_Fill (0, 0, UI_CanvasWidth (), MENU_HEIGHT, dark, NULL);

	for (i = first; i < m_depth; i++)
	{
		if (i > first)
			UI_Fill (0, 0, UI_CanvasWidth (), MENU_HEIGHT, veil, NULL);
		Menu_Draw (m_stack[i], i == m_depth - 1);
	}

	if (IN_PointerPos (&px, &py))
	{
		if (px != m_px || py != m_py)
		{
			// where it was when the menu opened isn't a movement
			if (m_px >= 0)
				m_mouse = true;
			if (m_mouse)
				Menu_Pointer (top, px, py);
			m_px = px;
			m_py = py;
		}
		UI_Pointer (px, py);
	}
	UI_End ();

	if (m_entersound)
	{
		S_StartLocalSound ((char *)menu_in_sound);
		m_entersound = false;
	}
}

void M_Keydown (int key)
{
	const char	*sound;

	if (!m_depth)
		return;
	m_mouse = (key >= K_MOUSE1 && key <= K_MOUSE3) || key == K_MWHEELUP || key == K_MWHEELDOWN;

	sound = Menu_Key (m_stack[m_depth - 1], key);
	// a held arrow repeats about 30 times a second, one tick in four is enough
	if (!sound || (key_repeats[key] > 1 && (key_repeats[key] & 3) != 1))
		return;
	S_StartLocalSound ((char *)sound);
}

void M_KeyUp (int key)
{
	const char	*sound;

	if (!m_depth || cls.key_dest != key_menu)
		return;
	if ((sound = Menu_KeyUp (m_stack[m_depth - 1], key)) != NULL)
		S_StartLocalSound ((char *)sound);
}
