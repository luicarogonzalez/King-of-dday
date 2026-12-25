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
/*
cl_panel.c -- the game's panels, with the mouse

The game describes a panel in the layout with pieces (texts, buttons, rows; docs/PANELES.md in the
mod); this draws them with cl_ui.c, lights up what is under the mouse and says "pclick id n part"
when something is clicked. The layout comes from the network: everything it says is checked, what
can't be understood is left out, and nothing in it can stop the client.
*/

#include "client.h"
#include "cl_panel.h"

#define MAX_PANEL_TEXT		1536	// as cl.layout; the game never sends more than 1280
#define MAX_PANEL_POOL		4096	// the texts with their {commands} changed to keys
#define MAX_PANEL_ITEMS		256
#define MAX_PANEL_NUMBER	200		// elements go from 0 to 199
#define MAX_PANEL_HITS		(MAX_PANEL_ITEMS * 2 + 1)

#define PANEL_MIN_WIDTH		64
#define PANEL_MIN_HEIGHT	32
#define PANEL_MAX_WIDTH		480
#define PANEL_MAX_HEIGHT	270

#define PANEL_GRACE			200		// ms a new panel ignores clicks: whoever was shooting didn't mean it
#define PANEL_PRESS			140		// ms a click shows
#define PANEL_HOLD			450		// ms until - and + repeat while the button is down
#define PANEL_REPEAT		130
#define PANEL_HOVER			100		// ms on an element with FLAG_TELL until the game is told
#define PANEL_HOVER_NEXT	200		// and at most this often
#define PANEL_CLOSING		500		// ms the game has to close a panel; ESC on one that stays opens the main menu

#define PART_ELEMENT		0
#define PART_MINUS			1
#define PART_PLUS			2

#define FLAG_MINUS			8		// of a row of points: its buttons work
#define FLAG_PLUS			16
#define FLAG_TELL			32		// the game wants to know when the pointer stays on it

#define MAX_GRID_CELLS		40		// of an inventory
#define MAX_GRID_MODELS		10

#define HIT_CLOSE			-2		// the x of the window

typedef struct
{
	char		kind;			// its letter in the layout
	int			n;
	int			x, y, w, h;
	int			value, max;
	int			flags;
	char		color, side;
	const char	*text, *text2, *text3;	// I: once cut in squares, text is the model and side its mark
} panelitem_t;

typedef struct
{
	float		x, y, w, h;
	int			n, part;
	qboolean	works;			// a click does something
} panelhit_t;

static struct
{
	// what the game sent
	char		source[MAX_PANEL_TEXT];
	char		text[MAX_PANEL_TEXT];	// the same, cut in tokens
	char		pool[MAX_PANEL_POOL];
	int			pool_used;
	uint32		bindings;				// key_bindings_changed when it was read
	qboolean	parsed, valid;
	int			id, w, h, sel;
	const char	*title, *right;
	panelitem_t	items[MAX_PANEL_ITEMS];
	int			num_items;
	const char	*help[MAX_PANEL_NUMBER];
	int			num_tabs;
	const char	*models[MAX_GRID_MODELS];	// of the last I that said them

	// on the screen
	uint32		drawn, opened;			// cls.realtime of the last frame, and of the first
	float		scale, left, top;		// its canvas in the screen: UI_ToCanvas of the last frame
	float		cw, ch;					// size of the canvas
	panelhit_t	hits[MAX_PANEL_HITS];
	int			num_hits;

	// mouse
	float		px, py;					// pixels of the screen
	qboolean	pointer;				// IN_PointerPos had it
	qboolean	mouse;					// moved after the last key: its element shows its help
	qboolean	keyed;					// or a key did, and the chosen one shows it
	int			press_n, press_part;
	uint32		press_time;
	int			hover_id, hover_n;		// the element under the pointer, and of which panel
	uint32		hover_time;				// since when
	qboolean	hover_tell;				// the game may have to know
	uint32		hover_sent;
	uint32		closing;				// when ESC asked the game to close it
	qboolean	hold;
	uint32		hold_next;

	qboolean	server;					// this server has sent one: it is a game with panels

	// panel_test
	qboolean	test;
	char		test_text[MAX_PANEL_TEXT];
} panel;

/*
===============================================================================

READING

===============================================================================
*/

enum {TOK_END, TOK_WORD, TOK_TEXT};

static char	*tok_next;		// what is left of panel.text
static char	*tok_text;
static int	tok_type;

// the next token, ended in its place. A quote that never closes ends the layout: it was cut.
static void Panel_Token (void)
{
	char	*s = tok_next;

	while (*s && (byte)*s <= ' ')
		s++;
	tok_text = s;
	if (!*s)
	{
		tok_type = TOK_END;
		tok_next = s;
		return;
	}
	if (*s == '"')
	{
		tok_text = ++s;
		while (*s && *s != '"')
			s++;
		if (!*s)
		{
			tok_type = TOK_END;
			tok_text = tok_next = s;
			return;
		}
		*s = 0;
		tok_next = s + 1;
		tok_type = TOK_TEXT;
		return;
	}
	while ((byte)*s > ' ')
		s++;
	tok_next = *s ? s + 1 : s;
	*s = 0;
	tok_type = TOK_WORD;
}

static qboolean Panel_Number (const char *s, int *out)
{
	qboolean	minus = (*s == '-');
	int			value = 0;

	if (minus)
		s++;
	if (!*s)
		return false;
	for (; *s; s++)
	{
		if (*s < '0' || *s > '9')
			return false;
		if (value < 100000000)
			value = value * 10 + (*s - '0');
	}
	*out = minus ? -value : value;
	return true;
}

// binding runs command: itself or one of several, alone or with "cmd" before
static qboolean Panel_BindingRuns (const char *binding, const char *command, int len)
{
	const char	*end;

	while (*binding)
	{
		while (*binding == ' ' || *binding == ';')
			binding++;
		if (!Q_strncasecmp (binding, "cmd ", 4))
			for (binding += 4; *binding == ' '; binding++)
				;
		for (end = binding; *end && *end != ';'; end++)
			;
		while (end > binding && end[-1] == ' ')
			end--;
		if ((int)(end - binding) == len && !Q_strncasecmp (binding, command, len))
			return true;
		binding = end;
		while (*binding && *binding != ';')
			binding++;
	}
	return false;
}

// the key that runs a command, in capitals and standing out, or the command
static void Panel_KeyName (const char *command, int len, char *out, int size)
{
	int		i;

	for (i = 0; i < 256; i++)
		if (keybindings[i] && Panel_BindingRuns (keybindings[i], command, len))
			break;
	if (i < 256)
		Com_sprintf (out, size, "%s", Key_KeynumToString (i));
	else
		Com_sprintf (out, size, "%.*s", len, command);
	if (i < 256)
		for (; *out; out++)
			*out = (char)(toupper (*out) | 128);	// in the other color
}

// text with each {command} changed to its key, for what isn't a panel
void CL_PanelKeys (const char *in, char *out, int size)
{
	const char	*end;
	char		key[32], *start = out;

	for (; *in && out - start < size - 1; in++)
	{
		if (*in == '{' && (end = strchr (in, '}')) != NULL && end - in <= 32)
		{
			Panel_KeyName (in + 1, (int)(end - in) - 1, key, sizeof(key));
			if ((int)(out - start) + (int)strlen (key) >= size)
				break;
			strcpy (out, key);
			out += strlen (key);
			in = end;
			continue;
		}
		*out++ = *in;
	}
	*out = 0;
}

// a text as it is shown: "\n" is a new line where there can be one, {command} its key
static const char *Panel_String (char *s, qboolean lines)
{
	char	*in, *out, *end, key[32];
	char	*start = panel.pool + panel.pool_used;
	int		left = MAX_PANEL_POOL - panel.pool_used - 1;

	for (in = out = s; *in; in++)
	{
		if (in[0] == '\\' && in[1] == 'n')
		{
			*out++ = lines ? '\n' : ' ';
			in++;
		}
		else if (*in == '\n' || *in == '\r' || *in == '\t')
			*out++ = (*in == '\n' && lines) ? '\n' : ' ';
		else
			*out++ = *in;
	}
	*out = 0;
	if (!strchr (s, '{'))
		return s;

	for (in = s, out = start; *in; in++)
	{
		if (*in == '{' && (end = strchr (in, '}')) != NULL && end - in <= 32)
		{
			Panel_KeyName (in + 1, (int)(end - in) - 1, key, sizeof(key));
			if ((int)(out - start) + (int)strlen (key) >= left)
				return s;
			strcpy (out, key);
			out += strlen (key);
			in = end;
			continue;
		}
		if (out - start >= left)
			return s;		// no more room: as it came
		*out++ = *in;
	}
	*out = 0;
	panel.pool_used += (int)(out - start) + 1;
	return start;
}

// the fields of each piece: n its number, x y w h, v value, m max, f flags, c color, s side, 1-3 texts
static const struct
{
	char		kind;
	const char	*fields;
} panel_kinds[] =
{
	{'T', "nf1"},
	{'B', "nxywhf1"},
	{'R', "nxywhf12"},
	{'P', "nxywvmf12"},
	{'C', "nxywhf123"},
	{'I', "nxywhvf12"},		// w its columns, h the side of a square, v from one to the next
	{'t', "xycs1"},
	{'w', "xywc1"},
	{'b', "xywhvmc"},
	{'i', "xywh1"},
	{'m', "xywhf1"},
	{'s', "xywh12"},
	{'H', "xywhv1"},		// v the part of the body that killed him
	{'v', "xyw1"},
	{'k', "xywc1"},			// w is what goes from line to line
	{'l', "xyw"},
	{'g', "xywh"},
	{'q', "n1"}
};

static int Panel_Clamp (int v, int min, int max)
{
	return (v < min) ? min : (v > max) ? max : v;
}

// the fields of a piece from the current token on; false at the first that can't be one, which is
// left as the current token
static qboolean Panel_Fields (const char *fields, panelitem_t *it)
{
	const char	*text;
	int			number;

	for (; *fields; fields++)
	{
		if (strchr ("123", *fields))
		{
			if (tok_type != TOK_TEXT)
				return false;
			text = Panel_String (tok_text, it->kind == 'w' || it->kind == 'q' || it->kind == 'v' || it->kind == 'k');
			if (*fields == '1')
				it->text = text;
			else if (*fields == '2')
				it->text2 = text;
			else
				it->text3 = text;
			Panel_Token ();
			continue;
		}
		if (tok_type != TOK_WORD)
			return false;
		if (*fields == 'c' || *fields == 's')
		{
			if (tok_text[1] || (tok_text[0] >= '0' && tok_text[0] <= '9'))
				return false;
			if (*fields == 'c')
				it->color = tok_text[0];
			else
				it->side = tok_text[0];
			Panel_Token ();
			continue;
		}
		if (!Panel_Number (tok_text, &number))
			return false;
		switch (*fields)
		{
		case 'n':	it->n = number;	break;
		case 'x':	it->x = Panel_Clamp (number, -9999, 9999);	break;
		case 'y':	it->y = Panel_Clamp (number, -9999, 9999);	break;
		case 'w':	it->w = Panel_Clamp (number, 0, 9999);	break;
		case 'h':	it->h = Panel_Clamp (number, 0, 9999);	break;
		case 'v':	it->value = number;	break;
		case 'm':	it->max = number;	break;
		case 'f':	it->flags = number;	break;
		}
		Panel_Token ();
	}
	return true;
}

// a box inside the panel; false if there is nothing of it left
static qboolean Panel_ClipBox (panelitem_t *it)
{
	int	x2 = it->x + it->w, y2 = it->y + it->h;

	it->x = Panel_Clamp (it->x, 0, panel.w);
	it->y = Panel_Clamp (it->y, 0, panel.h);
	it->w = Panel_Clamp (x2, 0, panel.w) - it->x;
	it->h = Panel_Clamp (y2, 0, panel.h) - it->y;
	return it->w >= 2 && it->h >= 2;
}

// a path the game may ask the renderer for: files of the game's folders, nothing else
static qboolean Panel_SafePath (const char *s)
{
	const char	*p;

	if (!s[0] || s[0] == '/' || strlen (s) >= MAX_QPATH - 12 || strstr (s, ".."))
		return false;
	for (p = s; *p; p++)
		if (!(*p >= 'a' && *p <= 'z') && !(*p >= 'A' && *p <= 'Z') && !(*p >= '0' && *p <= '9')
			&& *p != '_' && *p != '-' && *p != '/' && *p != '.')
			return false;
	return true;
}

static qboolean Panel_CheckItem (panelitem_t *it)
{
	if (strchr ("TBRPCIq", it->kind) && (it->n < 0 || it->n >= MAX_PANEL_NUMBER))
		return false;

	switch (it->kind)
	{
	case 'P':
		it->h = 14;
		it->max = Panel_Clamp (it->max, 0, 9999);
		it->value = Panel_Clamp (it->value, 0, 9999);
		return Panel_ClipBox (it);
	case 'B':
	case 'R':
	case 'C':
	case 'g':
	case 'm':
	case 'b':
	case 'H':
		return Panel_ClipBox (it);
	case 'i':
		return Panel_SafePath (it->text) && Panel_ClipBox (it);
	case 's':
		// the game may not know yet how he looks
		if (it->text2[0] && !Panel_SafePath (it->text2))
			it->text2 = "";
		if (it->text[0] && !Panel_SafePath (it->text))
			it->text = "";
		return Panel_ClipBox (it);
	case 'k':
		it->w = Panel_Clamp (it->w, 4, 200);
		return it->x >= 0 && it->x < panel.w && it->y >= 0 && it->y <= panel.h - 5 && it->text[0] != 0;
	case 'v':
		if (it->x < 0 || it->x > panel.w - 16 || it->y < 0 || it->y > panel.h - 5)
			return false;
		it->w = Panel_Clamp (it->w, 16, panel.w - it->x);
		return it->text[0] != 0;
	case 'l':
		it->h = 2;
		return Panel_ClipBox (it);
	case 't':
	case 'w':
		if (it->x < 0 || it->x > panel.w || it->y < 0 || it->y > panel.h - 5)
			return false;
		if (it->kind == 'w')
			it->w = Panel_Clamp (it->w, 16, panel.w - it->x);
		return it->text[0] != 0;
	case 'q':
		panel.help[it->n] = it->text;
		return false;		// nothing to draw
	}
	return true;
}

// the squares of an inventory, an element each: three letters say its model, its color and its mark
static void Panel_AddGrid (const panelitem_t *grid)
{
	panelitem_t	it;
	const char	*cell = grid->text2;
	char		*s;
	int			i, columns = Panel_Clamp (grid->w, 1, MAX_GRID_CELLS), side = Panel_Clamp (grid->h, 8, 100);
	int			step = Panel_Clamp (grid->value, side, 200);

	if (grid->text[0])
	{
		// each name ends where the | was: the text is ours
		memset ((void *)panel.models, 0, sizeof(panel.models));
		for (i = 0, s = (char *)grid->text; s && i < MAX_GRID_MODELS; i++)
		{
			panel.models[i] = s;
			s = strchr (s, '|');
			if (s)
				*s++ = 0;
		}
	}

	for (i = 0; i < MAX_GRID_CELLS && cell[0] && cell[1] && cell[2] && panel.num_items < MAX_PANEL_ITEMS; i++, cell += 3)
	{
		memset (&it, 0, sizeof(it));
		it.kind = 'I';
		it.n = grid->n + i;
		it.x = grid->x + (i % columns) * step;
		it.y = grid->y + (i / columns) * step;
		it.w = it.h = side;
		it.flags = grid->flags;
		it.text = it.text2 = it.text3 = "";
		if (cell[0] >= '0' && cell[0] <= '9' && panel.models[cell[0] - '0'])
			it.text = panel.models[cell[0] - '0'];
		else
			it.n = -1;		// an empty one: nothing to press
		it.color = cell[1];
		it.side = cell[2];
		if (it.n >= MAX_PANEL_NUMBER || !Panel_ClipBox (&it))
			continue;
		panel.items[panel.num_items++] = it;
	}
}

static void Panel_Parse (const char *layout)
{
	panelitem_t	it;
	int			head[4], i;

	Q_strncpy (panel.source, layout, sizeof(panel.source) - 1);
	memcpy (panel.text, panel.source, sizeof(panel.text));
	panel.text[sizeof(panel.text) - 1] = 0;
	panel.parsed = true;
	panel.valid = false;
	panel.bindings = key_bindings_changed;
	panel.pool_used = 0;
	panel.num_items = 0;
	panel.num_tabs = 0;
	memset ((void *)panel.models, 0, sizeof(panel.models));
	memset ((void *)panel.help, 0, sizeof(panel.help));

	tok_next = panel.text;
	Panel_Token ();
	if (tok_type != TOK_WORD || strcmp (tok_text, "dpanel"))
		return;
	Panel_Token ();
	for (i = 0; i < 4; i++)
	{
		if (tok_type != TOK_WORD || !Panel_Number (tok_text, &head[i]))
			return;
		Panel_Token ();
	}
	if (tok_type != TOK_TEXT)
		return;
	panel.title = Panel_String (tok_text, false);
	panel.right = "";
	Panel_Token ();
	if (tok_type == TOK_TEXT)
	{
		panel.right = Panel_String (tok_text, false);
		Panel_Token ();
	}
	panel.id = head[0];
	panel.w = Panel_Clamp (head[1], PANEL_MIN_WIDTH, PANEL_MAX_WIDTH);
	panel.h = Panel_Clamp (head[2], PANEL_MIN_HEIGHT, PANEL_MAX_HEIGHT);
	panel.sel = head[3];
	panel.valid = true;
	if (!panel.test)
		panel.server = true;

	while (tok_type != TOK_END && panel.num_items < MAX_PANEL_ITEMS)
	{
		// anything else until the next letter it knows is of a newer game
		for (i = 0; i < (int)(sizeof(panel_kinds) / sizeof(panel_kinds[0])); i++)
			if (tok_type == TOK_WORD && !tok_text[1] && tok_text[0] == panel_kinds[i].kind)
				break;
		Panel_Token ();
		if (i == (int)(sizeof(panel_kinds) / sizeof(panel_kinds[0])))
			continue;

		memset (&it, 0, sizeof(it));
		it.kind = panel_kinds[i].kind;
		it.n = -1;
		it.text = it.text2 = it.text3 = "";
		if (!Panel_Fields (panel_kinds[i].fields, &it) || !Panel_CheckItem (&it))
			continue;
		if (it.kind == 'I')
		{
			Panel_AddGrid (&it);
			continue;
		}
		if (it.kind == 'T')
			panel.num_tabs++;
		panel.items[panel.num_items++] = it;
	}
}

/*
===============================================================================

STATE

===============================================================================
*/

static qboolean Panel_IsPanel (const char *layout)
{
	while (*layout && (byte)*layout <= ' ')
		layout++;
	return !strncmp (layout, "dpanel", 6) && (byte)layout[6] <= ' ';
}

// the panel there is now, read; false without one
static qboolean Panel_Current (void)
{
	const char	*layout;

	if (panel.test)
		layout = panel.test_text;
	else
	{
		if (cls.state != ca_active || !cl.refresh_prepped || !(cl.frame.playerstate.stats[STAT_LAYOUTS] & 1))
			return false;
		layout = cl.layout;
		if (!Panel_IsPanel (layout))
			return false;
	}
	if (!panel.parsed || panel.bindings != key_bindings_changed
		|| strncmp (layout, panel.source, sizeof(panel.source) - 1))
		Panel_Parse (layout);
	return panel.valid;
}

qboolean CL_PanelUp (void)
{
	return Panel_Current ();
}

qboolean CL_PanelWantsPointer (void)
{
	return (cls.key_dest == key_game || cls.key_dest == key_message) && Panel_Current ();
}

static panelitem_t *Panel_Find (int n)
{
	int	i;

	for (i = 0; i < panel.num_items; i++)
		if (panel.items[i].n == n && strchr ("TBRPCI", panel.items[i].kind))
			return &panel.items[i];
	return NULL;
}

// the element the keys chose is a row of points
static qboolean Panel_OnPoints (void)
{
	const panelitem_t	*it = Panel_Find (panel.sel);

	return it && it->kind == 'P';
}

// or a square of an inventory whose piece can be thrown away
static qboolean Panel_OnSquare (void)
{
	const panelitem_t	*it = Panel_Find (panel.sel);

	return it && it->kind == 'I' && (it->flags & FLAG_MINUS);
}

// panel_test has no game behind: what it would do, so the drawing can be seen moving
static void Panel_TestCommand (const char *cmd)
{
	panelitem_t	*it;
	int			i, id, n, part, step;

	Com_Printf ("panel: %s\n", LOG_CLIENT, cmd);
	if (!strcmp (cmd, "putaway"))
	{
		panel.test = false;
		if (cls.state != ca_active)
			cls.key_dest = key_console;
		return;
	}

	if (sscanf (cmd, "phover %d %d", &id, &n) == 2)
	{
		panel.sel = n;
		return;
	}
	n = panel.sel;
	part = !strcmp (cmd, "invdrop") ? PART_MINUS : PART_PLUS;
	step = !strcmp (cmd, "invnext") ? 1 : !strcmp (cmd, "invprev") ? -1 : 0;
	if (step)
	{
		for (i = 0; i < MAX_PANEL_NUMBER; i++)
		{
			n = (n + step + MAX_PANEL_NUMBER) % MAX_PANEL_NUMBER;
			it = Panel_Find (n);
			if (it && it->kind != 'T' && !(it->flags & UIS_DISABLED))
				break;
		}
		if (i < MAX_PANEL_NUMBER)
			panel.sel = n;
		return;
	}
	if (sscanf (cmd, "pclick %d %d %d", &id, &n, &part) == 3 && part == PART_ELEMENT)
		part = -1;
	it = Panel_Find (n);
	if (!it)
		return;
	if (it->kind == 'T')
	{
		for (i = 0; i < panel.num_items; i++)
			if (panel.items[i].kind == 'T')
				panel.items[i].flags &= ~UIS_ACTIVE;
		it->flags |= UIS_ACTIVE;
		return;
	}
	panel.sel = n;
	if (it->kind != 'P' || part < 0)
		return;
	it->value = Panel_Clamp (it->value + ((part == PART_PLUS) ? 1 : -1), 0, it->max);
	it->flags = (it->flags & ~(FLAG_MINUS | FLAG_PLUS)) | ((it->value > 0) ? FLAG_MINUS : 0)
		| ((it->value < it->max) ? FLAG_PLUS : 0);
}

// "cmd" sends it even if the player has an alias of that name
static void Panel_Send (const char *cmd)
{
	if (panel.test)
		Panel_TestCommand (cmd);
	else
		Cbuf_AddText (va ("cmd %s\n", cmd));
}

static void Panel_Click (int n, int part)
{
	panel.press_n = n;
	panel.press_part = part;
	panel.press_time = cls.realtime;
	S_StartLocalSound ("misc/menu2.wav");
	Panel_Send (va ("pclick %d %d %d", panel.id, n, part));
}

/*
===============================================================================

MOUSE AND KEYS

===============================================================================
*/

static void Panel_AddHit (float x, float y, float w, float h, int n, int part, qboolean works)
{
	panelhit_t	*hit;

	if (panel.num_hits >= MAX_PANEL_HITS)
		return;
	hit = &panel.hits[panel.num_hits++];
	hit->x = x;
	hit->y = y;
	hit->w = w;
	hit->h = h;
	hit->n = n;
	hit->part = part;
	hit->works = works;
}

// what is under the pointer, the last drawn is on top
static const panelhit_t *Panel_HitAt (void)
{
	const panelhit_t	*hit;
	float				x, y;
	int					i;

	if (!panel.pointer || panel.scale <= 0)
		return NULL;
	x = (panel.px - panel.left) / panel.scale;
	y = (panel.py - panel.top) / panel.scale;
	for (i = panel.num_hits - 1; i >= 0; i--)
	{
		hit = &panel.hits[i];
		if (x >= hit->x && x < hit->x + hit->w && y >= hit->y && y < hit->y + hit->h)
			return hit;
	}
	return NULL;
}

static void Panel_Pointer (void)
{
	float		x = 0, y = 0;
	qboolean	had = panel.pointer;

	panel.pointer = CL_PanelWantsPointer () && IN_PointerPos (&x, &y);
	if (!panel.pointer)
		return;
	if (x != panel.px || y != panel.py)
	{
		panel.px = x;
		panel.py = y;
		// the first place it has when the panel opens isn't a movement
		if (had)
		{
			panel.mouse = true;
			panel.keyed = false;
		}
	}
}

static void Panel_MouseButton (qboolean right)
{
	const panelhit_t	*hit;
	const panelitem_t	*it;
	float				x, y;

	Panel_Pointer ();
	if (!panel.pointer || (uint32)(cls.realtime - panel.opened) < PANEL_GRACE)
		return;
	panel.mouse = true;
	panel.keyed = false;

	hit = Panel_HitAt ();
	if (!hit)
	{
		x = (panel.px - panel.left) / panel.scale;
		y = (panel.py - panel.top) / panel.scale;
		if (!right && (x < 0 || y < 0 || x > panel.cw || y > panel.ch))
			Panel_Send ("putaway");
		return;
	}
	if (hit->n == HIT_CLOSE)
	{
		if (!right)
			Panel_Send ("putaway");
		return;
	}
	if (right)
	{
		// the right button on a row of points takes one, wherever on it; on a square, what the game says
		it = Panel_Find (hit->n);
		if (it && (it->kind == 'P' || it->kind == 'I') && (it->flags & FLAG_MINUS) && !(it->flags & UIS_DISABLED))
			Panel_Click (hit->n, PART_MINUS);
		return;
	}
	if (!hit->works)
		return;
	panel.hold = (hit->part != PART_ELEMENT);
	panel.hold_next = cls.realtime + PANEL_HOLD;
	Panel_Click (hit->n, hit->part);
}

// the button stays down on a - or a +
static void Panel_Hold (void)
{
	const panelhit_t	*hit;

	if (!panel.hold || (int)(cls.realtime - panel.hold_next) < 0)
		return;
	hit = Panel_HitAt ();
	if (!hit || hit->n != panel.press_n || hit->part != panel.press_part || !hit->works)
	{
		panel.hold = false;
		return;
	}
	panel.hold_next = cls.realtime + PANEL_REPEAT;
	Panel_Click (hit->n, hit->part);
}

// the pointer stays on an element the game wants to know of: it shows more about it. Only once, and
// only for the mouse moving onto it: the keys and the wheel choose another under a still pointer.
static void Panel_Hover (const panelhit_t *over)
{
	const panelitem_t	*it;
	int					n = (panel.mouse && panel.pointer && over) ? over->n : -1;

	if (n != panel.hover_n || panel.id != panel.hover_id)
	{
		panel.hover_id = panel.id;
		panel.hover_n = n;
		panel.hover_time = cls.realtime;
		panel.hover_tell = true;
	}
	if (!panel.hover_tell || n < 0 || (uint32)(cls.realtime - panel.hover_time) < PANEL_HOVER
		|| (uint32)(cls.realtime - panel.hover_sent) < PANEL_HOVER_NEXT)
		return;
	panel.hover_tell = false;
	it = Panel_Find (n);
	if (!it || !(it->flags & FLAG_TELL) || (it->flags & UIS_DISABLED) || n == panel.sel)
		return;
	panel.hover_sent = cls.realtime;
	Panel_Send (va ("phover %d %d", panel.id, n));
}

// the tab beside the open one
static void Panel_NextTab (int step)
{
	const panelitem_t	*tabs[MAX_PANEL_ITEMS];
	int					i, num = 0, open = 0;

	for (i = 0; i < panel.num_items; i++)
		if (panel.items[i].kind == 'T')
		{
			if (panel.items[i].flags & UIS_ACTIVE)
				open = num;
			tabs[num++] = &panel.items[i];
		}
	for (i = open + step; i >= 0 && i < num; i += step)
		if (!(tabs[i]->flags & UIS_DISABLED))
		{
			Panel_Click (tabs[i]->n, PART_ELEMENT);
			return;
		}
}

qboolean CL_PanelKey (int key)
{
	const char	*cmd = NULL;

	if (!Panel_Current ())
		return false;

	switch (key)
	{
	case K_MOUSE1:
		Panel_MouseButton (false);
		return true;
	case K_MOUSE2:
		Panel_MouseButton (true);
		return true;
	case K_MOUSE3:
		return true;
	case K_ESCAPE:
		// the game doesn't close this one, or opens it again (the class of who just came in): if it
		// is still there since the last time, the main menu, or there would be no way out
		if (!panel.test && panel.closing && (int)(panel.closing - panel.opened) >= 0)
		{
			if ((uint32)(cls.realtime - panel.closing) < PANEL_CLOSING)
				return true;		// too soon to know
			panel.closing = 0;
			M_Menu_Main_f ();
			return true;
		}
		panel.closing = cls.realtime;
		cmd = "putaway";
		break;
	case K_UPARROW:
	case K_KP_UPARROW:
	case K_MWHEELUP:
		cmd = "invprev";
		break;
	case K_DOWNARROW:
	case K_KP_DOWNARROW:
	case K_MWHEELDOWN:
		cmd = "invnext";
		break;
	case K_ENTER:
	case K_KP_ENTER:
		cmd = "invuse";
		break;
	case K_RIGHTARROW:
	case K_KP_RIGHTARROW:
		if (!Panel_OnPoints ())
			return true;
		cmd = "invuse";
		break;
	case K_LEFTARROW:
	case K_KP_LEFTARROW:
	case K_BACKSPACE:
	case K_DEL:
	case K_KP_DEL:
		if (!Panel_OnPoints () && (key == K_LEFTARROW || key == K_KP_LEFTARROW || !Panel_OnSquare ()))
			return true;
		cmd = "invdrop";
		break;
	case K_PGUP:
	case K_KP_PGUP:
		Panel_NextTab (-1);
		return true;
	case K_PGDN:
	case K_KP_PGDN:
		Panel_NextTab (1);
		return true;
	default:
		return false;		// the player keeps walking and talking
	}

	// they choose: what is under the pointer has to be entered again to count
	panel.hover_tell = false;
	// the wheel only looks: the pointer stays where it is
	if (key != K_MWHEELUP && key != K_MWHEELDOWN)
	{
		panel.keyed = true;
		panel.mouse = false;
	}
	Panel_Send (cmd);
	return true;
}

void CL_PanelKeyUp (int key)
{
	if (key == K_MOUSE1)
		panel.hold = false;
}

/*
===============================================================================

DRAWING

===============================================================================
*/

#define PAD_X			5		// from the edge of the window's canvas to the content
#define PAD_Y			5
#define POINT_BUTTON	12		// - and +
#define POINT_STEP		7		// a square and its gap

// where the tabs are and what the mouse can touch. wx, wy, ww: the window's content, cx, cy the panel's
static void Panel_Layout (float wx, float wy, float ww, float cx, float cy, float tabs)
{
	panelitem_t	*it;
	float		natural[MAX_PANEL_ITEMS], total = 0, extra, x, bx, by, bs;
	int			i, num = 0;

	panel.num_hits = 0;
	UI_CloseRect (wx, wy, ww, tabs, &bx, &by, &bs);
	Panel_AddHit (bx, by, bs, bs, HIT_CLOSE, PART_ELEMENT, true);

	for (i = 0, it = panel.items; i < panel.num_items; i++, it++)
		if (it->kind == 'T')
		{
			natural[num] = UI_TextWidth (UIF_BOLD, UI_TEXT, it->text) + 14;
			total += natural[num++] + 2;
		}
	// all across the panel, but not much wider than their names
	extra = num ? (ww + 2 - total) / num : 0;
	if (extra > 40)
		extra = 40;
	x = wx;
	num = 0;
	for (i = 0, it = panel.items; i < panel.num_items; i++, it++)
	{
		if (it->kind == 'T')
		{
			// too many: all the same
			it->w = (int)(((extra < 0) ? (ww + 2) / panel.num_tabs - 2 : natural[num] + extra) * 16);
			it->x = (int)(x * 16);
			x += it->w / 16.0f + 2;
			num++;
			if (it->w > 0)
				Panel_AddHit (it->x / 16.0f, wy - tabs, it->w / 16.0f, tabs, it->n, PART_ELEMENT,
					!(it->flags & UIS_DISABLED));
			continue;
		}
		if (!strchr ("BRPCI", it->kind) || it->n < 0)
			continue;
		Panel_AddHit (cx + it->x, cy + it->y, (float)it->w, (float)it->h, it->n, PART_ELEMENT,
			!(it->flags & UIS_DISABLED));
		if (it->kind == 'P')
		{
			Panel_AddHit (cx + it->x + it->w - 2 * POINT_BUTTON - 3, cy + it->y, POINT_BUTTON + 1, (float)it->h,
				it->n, PART_MINUS, (it->flags & FLAG_MINUS) && !(it->flags & UIS_DISABLED));
			Panel_AddHit (cx + it->x + it->w - POINT_BUTTON - 1, cy + it->y, POINT_BUTTON + 1, (float)it->h,
				it->n, PART_PLUS, (it->flags & FLAG_PLUS) && !(it->flags & UIS_DISABLED));
		}
	}
}

static qboolean Panel_Pressed (int n, int part)
{
	return panel.press_n == n && panel.press_part == part && panel.press_time
		&& (uint32)(cls.realtime - panel.press_time) < PANEL_PRESS;
}

// a - or a + of a row of points
static void Panel_PointButton (const panelitem_t *it, float x, float y, int part, qboolean works, const panelhit_t *over)
{
	const float	*color;
	int			state = works ? 0 : UIS_DISABLED;
	float		mid = POINT_BUTTON * 0.5f, t = 1.6f, len = 6;

	if (works && over && over->n == it->n && over->part == part)
		state |= UIS_HOVER;
	if (works && Panel_Pressed (it->n, part))
		state |= UIS_PRESSED;
	UI_Button (x, y, POINT_BUTTON, POINT_BUTTON, state, "");
	color = !works ? ui_dim : (state & UIS_HOVER) ? ui_white : (part == PART_PLUS) ? ui_gold : ui_text;
	UI_Fill (x + mid - len * 0.5f, y + mid - t * 0.5f, len, t, color, NULL);
	if (part == PART_PLUS)
		UI_Fill (x + mid - t * 0.5f, y + mid - len * 0.5f, t, len, color, NULL);
}

// a square of a row of points
static void Panel_Point (float x, float y, qboolean full, qboolean off)
{
	static const float	hole[4] = {0.0f, 0.0f, 0.0f, 0.55f};
	static const float	edge[4] = {0.55f, 0.53f, 0.40f, 0.55f};
	static const float	light[4] = {1.0f, 1.0f, 0.9f, 0.45f};
	static const float	low[4] = {0.62f, 0.44f, 0.13f, 1.0f};
	static const float	off_low[4] = {0.36f, 0.35f, 0.28f, 1.0f};
	const float			w = POINT_STEP - 1.6f, h = 7.6f;

	if (!full)
	{
		UI_Fill (x, y, w, h, hole, NULL);
		UI_Border (x, y, w, h, 0, edge);
		return;
	}
	UI_Fill (x, y, w, h, off ? ui_dim : ui_gold, off ? off_low : low);
	UI_Fill (x, y, w, UI_Pixel (), light, NULL);
}

static void Panel_DrawPoints (const panelitem_t *it, float x, float y, int state, const panelhit_t *over)
{
	float		w = (float)it->w, cap = UI_CapHeight (UIF_BODY, UI_TEXT), text_y = y + (it->h - cap) * 0.5f;
	float		value_x = x + w - 2 * POINT_BUTTON - 9, value_w, name_w, px;
	const float	*color = (state & UIS_DISABLED) ? ui_dim : (state & UIS_GOLD) ? ui_gold : ui_white;
	char		count[32];
	int			i;

	UI_Row (x, y, w, (float)it->h, state & ~UIS_GOLD, "", "");

	// the squares start at the same place in every row of the same width
	name_w = w * 0.30f;
	px = x + name_w + 4;
	value_w = it->text2[0] ? UI_TextWidth (UIF_BODY, UI_TEXT, it->text2) : 0;
	if (value_w > w * 0.4f)
		value_w = w * 0.4f;
	UI_TextFit (UIF_BOLD, UI_TEXT, x + 6, text_y, UI_LEFT, name_w - 6, color, it->text);

	if (it->max > 0 && px + it->max * POINT_STEP + 4 <= value_x - value_w)
	{
		for (i = 0; i < it->max; i++)
			Panel_Point (px + i * POINT_STEP, y + (it->h - 7.6f) * 0.5f, i < it->value, (state & UIS_DISABLED) != 0);
	}
	else if (it->max > 0)
	{
		Com_sprintf (count, sizeof(count), "%d/%d", it->value, it->max);
		UI_Text (UIF_BOLD, UI_TEXT, px, text_y, UI_LEFT, (state & UIS_DISABLED) ? ui_dim : ui_gold, count);
	}
	if (value_w > 0)
		UI_TextFit (UIF_BODY, UI_TEXT, value_x, text_y, UI_RIGHT, value_w + 0.1f,
			(state & UIS_DISABLED) ? ui_dim : ui_text, it->text2);

	Panel_PointButton (it, x + w - 2 * POINT_BUTTON - 3, y + (it->h - POINT_BUTTON) * 0.5f, PART_MINUS,
		(it->flags & FLAG_MINUS) && !(it->flags & UIS_DISABLED), over);
	Panel_PointButton (it, x + w - POINT_BUTTON - 1, y + (it->h - POINT_BUTTON) * 0.5f, PART_PLUS,
		(it->flags & FLAG_PLUS) && !(it->flags & UIS_DISABLED), over);
}

// "weapons/usa/g_m1" or a whole path ending in .md2, and "|skin"
static qboolean Panel_Model (float x, float y, float w, float h, const char *text)
{
	char	model[MAX_QPATH * 2], *skin;

	if (strlen (text) >= MAX_QPATH * 2 - 1)
		return false;
	strcpy (model, text);
	skin = strchr (model, '|');
	if (skin)
	{
		*skin++ = 0;
		if (!Panel_SafePath (skin))
			skin = NULL;
	}
	if (!Panel_SafePath (model))
		return false;
	if (strlen (model) < 5 || Q_stricmp (model + strlen (model) - 4, ".md2"))
	{
		if (strlen (model) >= MAX_QPATH - 20)
			return false;
		return UI_Model (x, y, w, h, va ("models/%s/tris.md2", model), skin ? skin : "", UI_ModelYaw ());
	}
	return UI_Model (x, y, w, h, model, skin ? skin : "", UI_ModelYaw ());
}

static void Panel_DrawCard (const panelitem_t *it, float x, float y, int state)
{
	const float	*color = (state & UIS_DISABLED) ? ui_dim : (state & UIS_GOLD) ? ui_gold : ui_white;
	float		w = (float)it->w, h = (float)it->h;
	qboolean	lit = (state & (UIS_HOVER | UIS_SELECTED | UIS_ACTIVE)) && !(state & UIS_DISABLED);

	UI_Card (x, y, w, h, state);
	if (w > h * 1.9f)
	{
		// a wide one has the model at the left
		UI_Photo (x + 3, y + 3, h - 6, h - 6, lit);
		Panel_Model (x + 4, y + 4, h - 8, h - 8, it->text3);
		UI_TextFit (UIF_BOLD, UI_TEXT, x + h + 4, y + h * 0.5f - 10, UI_LEFT, w - h - 8, color, it->text);
		UI_TextFit (UIF_BODY, UI_TEXT, x + h + 4, y + h * 0.5f + 2, UI_LEFT, w - h - 8, ui_text, it->text2);
		return;
	}
	if (h > 44)
	{
		UI_Photo (x + 3, y + 3, w - 6, h - 30, lit);
		Panel_Model (x + 4, y + 4, w - 8, h - 32, it->text3);
	}
	UI_TextFit (UIF_BOLD, UI_TEXT, x + w * 0.5f, y + h - 23.5f, UI_CENTER, w - 6, color, it->text);
	UI_TextFit (UIF_BODY, UI_TEXT, x + w * 0.5f, y + h - 12.5f, UI_CENTER, w - 6,
		(state & UIS_DISABLED) ? ui_dim : ui_text, it->text2);
}

// a square of an inventory: what is in it, framed in the color of its quality. An empty one is only the hole
static void Panel_DrawSquare (const panelitem_t *it, float x, float y, int state)
{
	static const float	hole[4] = {0.10f, 0.11f, 0.07f, 0.80f};
	static const float	shade[4] = {0.13f, 0.14f, 0.09f, 0.78f};
	static const float	clear[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	float				w = (float)it->w, tint[4], a;
	const float			*color = UI_ColorCode (it->color);
	qboolean			lit = (state & (UIS_HOVER | UIS_SELECTED)) != 0;
	int					i;

	if (!it->text[0])
	{
		UI_Inset (x, y, w, w);
		return;
	}
	if (it->side == '-')
	{
		// he has none: how it looks, in the shadow
		UI_Photo (x, y, w, w, false);
		UI_SetModelYaw (UI_SQUARE_YAW);
		Panel_Model (x + 3, y + 3, w - 6, w - 6, it->text);
		UI_SetModelYaw (-1);
		UI_Fill (x, y, w, w, lit ? hole : shade, NULL);
	}
	else
	{
		UI_Photo (x, y, w, w, lit);
		memcpy (tint, color, sizeof(tint));
		tint[3] = 0.42f;
		UI_Fill (x + 1, y + w * 0.45f, w - 2, w * 0.55f - 1, clear, tint);
		if (!lit)
			UI_SetModelYaw (UI_SQUARE_YAW);		// only the one he looks at turns
		Panel_Model (x + 3, y + 3, w - 6, w - 6, it->text);
		UI_SetModelYaw (-1);
		UI_Border (x, y, w, w, lit ? 1.4f : 1.0f, color);
	}
	if (state & UIS_SELECTED)
		UI_Border (x, y, w, w, 0.75f, ui_white);

	if (it->side == '+')
	{
		// an arrow up, in the corner
		for (i = 0; i < 5; i++)
		{
			a = (float)i;
			UI_Fill (x + w - 8 - a, y + 3 + a, 1 + 2 * a, 1, UI_ColorCode ('g'), NULL);
		}
		UI_Fill (x + w - 9, y + 8, 3, 4, UI_ColorCode ('g'), NULL);
	}
}

// a line for each "name|value"; the ones that are nothing yet, darker
static void Panel_DrawValues (const panelitem_t *it, float x, float y)
{
	const char	*s = it->text, *bar;
	char		line[96];
	float		top = y - it->y, w = (float)it->w, taken;
	int			len;
	qboolean	none;

	for (; *s && y < top + panel.h - 4; y += 10, s += len + (s[len] != 0))
	{
		len = (int)strcspn (s, "\n");
		Com_sprintf (line, sizeof(line), "%.*s", len, s);
		bar = strchr (line, '|');
		taken = 0;
		none = false;
		if (bar)
		{
			line[bar - line] = 0;
			bar++;
			none = !strcmp (bar, "0") || !strcmp (bar, "-");
			taken = UI_TextWidth (UIF_BODY, UI_TEXT, bar) + 5;
			UI_TextFit (UIF_BODY, UI_TEXT, x + w, y - 0.4f, UI_RIGHT, w, none ? ui_dim : ui_white, bar);
		}
		if (w - taken > 8)
			UI_TextFit (UIF_BODY, UI_TEXT, x, y - 0.4f, UI_LEFT, w - taken, none ? ui_dim : ui_text, line);
	}
}

static void Panel_DrawColumn (const panelitem_t *it, float x, float y)
{
	const char	*s = it->text;
	char		line[96];
	float		top = y - it->y;
	int			len;

	for (; *s && y < top + panel.h - 4; y += it->w, s += len + (s[len] != 0))
	{
		len = (int)strcspn (s, "\n");
		Com_sprintf (line, sizeof(line), "%.*s", len, s);
		if (line[0])
			UI_TextFit (UIF_BODY, UI_TEXT, x, y - 0.4f, UI_LEFT, (float)(panel.w - it->x), UI_ColorCode (it->color), line);
	}
}

// a soldier with what each part of his body took: "head|chest|stomach|legs|feet", empty for what is whole
static void Panel_DrawBody (const panelitem_t *it, float x, float y)
{
	static const struct
	{
		const char	*pic;
		float		middle;		// where its line goes to, 0-1 of the height and of the width
		float		side;
	} parts[] =
	{
		{"/pics/ui/body_head.png", 0.085f, 0.62f},
		{"/pics/ui/body_chest.png", 0.27f, 0.72f},
		{"/pics/ui/body_stomach.png", 0.43f, 0.64f},
		{"/pics/ui/body_legs.png", 0.65f, 0.66f},
		{"/pics/ui/body_feet.png", 0.955f, 0.72f}
	};
	static const float	whole[4] = {0.47f, 0.47f, 0.36f, 1.0f};
	static const float	hurt[4] = {0.90f, 0.56f, 0.24f, 1.0f};
	static const float	killed[4] = {0.92f, 0.22f, 0.15f, 1.0f};
	static const float	glow[4] = {1.0f, 0.48f, 0.36f, 1.0f};
	const char	*s = it->text;
	char		line[48];
	float		h = (float)it->h, w = h * 0.5f, ly, lx, pulse, rgba[4];
	int			i, k, len;

	pulse = 0.5f + 0.5f * (float)sin ((cls.realtime % 900) * (2 * M_PI) / 900);
	for (i = 0; i < (int)(sizeof(parts) / sizeof(parts[0])); i++, s += len + (s[len] != 0))
	{
		len = (int)strcspn (s, "|");
		Com_sprintf (line, sizeof(line), "%.*s", len, s);
		memcpy (rgba, line[0] ? hurt : whole, sizeof(rgba));
		if (i == it->value)
			for (k = 0; k < 3; k++)
				rgba[k] = killed[k] + (glow[k] - killed[k]) * pulse;
		UI_Pic (x, y, w, h, rgba, parts[i].pic);
		if (!line[0])
			continue;
		ly = y + h * parts[i].middle;
		lx = x + w * parts[i].side;
		UI_Fill (lx, ly, x + w + 1 - lx, UI_Pixel (), rgba, NULL);
		UI_TextFit (UIF_BOLD, UI_TEXT, x + w + 3, ly - UI_CapHeight (UIF_BOLD, UI_TEXT) * 0.5f, UI_LEFT, it->w - w - 3,
			(i == it->value) ? ui_red : ui_white, line);
	}
}

static void Panel_DrawItem (const panelitem_t *it, float cx, float cy, float tabs, const panelhit_t *over)
{
	float	x = cx + it->x, y = cy + it->y, w = (float)it->w, h = (float)it->h, room;
	int		state = it->flags & (UIS_ACTIVE | UIS_DISABLED | UIS_GOLD);
	int		side;

	if (it->n >= 0 && !(state & UIS_DISABLED))
	{
		if (panel.mouse && over && over->n == it->n)
			state |= UIS_HOVER;
		if (Panel_Pressed (it->n, PART_ELEMENT))
			state |= UIS_PRESSED;
	}
	if (it->n >= 0 && it->n == panel.sel)
		state |= UIS_SELECTED;

	switch (it->kind)
	{
	case 'T':
		UI_Tab (it->x / 16.0f, cy - PAD_Y - tabs, it->w / 16.0f, tabs, state, it->text);
		break;
	case 'B':
		UI_Button (x, y, w, h, state, it->text);
		break;
	case 'R':
		UI_Row (x, y, w, h, state, it->text, it->text2);
		break;
	case 'P':
		Panel_DrawPoints (it, x, y, state, over);
		break;
	case 'C':
		Panel_DrawCard (it, x, y, state);
		break;
	case 'I':
		Panel_DrawSquare (it, x, y, state);
		break;
	case 't':
		side = (it->side == 'c') ? UI_CENTER : (it->side == 'r') ? UI_RIGHT : UI_LEFT;
		room = (float)((side == UI_LEFT) ? panel.w - it->x : (side == UI_RIGHT) ? it->x
			: 2 * ((it->x < panel.w - it->x) ? it->x : panel.w - it->x));
		UI_TextFit ((it->color == 'o') ? UIF_BOLD : UIF_BODY, UI_TEXT, x, y - 0.4f, side, room,
			UI_ColorCode (it->color), it->text);
		break;
	case 'w':
		// what doesn't fit in the panel isn't drawn (cl_ui.c only stops at the canvas's end)
		UI_Paragraph (UIF_BODY, UI_TEXT, x, y - 0.4f, w, 10, UI_ColorCode (it->color), it->text);
		break;
	case 'b':
		UI_Bar (x, y, w, h, (it->max > 0) ? (float)it->value / it->max : 0, UI_ColorCode (it->color));
		break;
	case 'i':
		UI_Pic (x, y, w, h, NULL, it->text);
		break;
	case 'm':
		UI_Photo (x, y, w, h, true);
		Panel_Model (x + 1, y + 1, w - 2, h - 2, it->text);
		break;
	case 's':
		UI_Photo (x, y, w, h, true);
		if (it->text[0])
			UI_Soldier (x + 1, y + 1, w - 2, h - 2, it->text, it->text2);
		break;
	case 'H':
		Panel_DrawBody (it, x, y);
		break;
	case 'v':
		Panel_DrawValues (it, x, y);
		break;
	case 'k':
		Panel_DrawColumn (it, x, y);
		break;
	case 'l':
		UI_Line (x, y, w);
		break;
	case 'g':
		UI_Inset (x, y, w, h);
		break;
	}
}

// the help of the element under the mouse, or of the one the keys chose
static void Panel_DrawHelp (float cx, float cy, float tabs, const panelhit_t *over)
{
	const panelitem_t	*it;
	int					n = -1;

	if (panel.mouse && over)
		n = over->n;
	else if (panel.keyed)
		n = panel.sel;
	if (n < 0 || n >= MAX_PANEL_NUMBER || !panel.help[n] || !panel.help[n][0])
		return;
	it = Panel_Find (n);
	if (!it)
		return;
	if (it->kind == 'T')
		UI_Tooltip (it->x / 16.0f, cy - PAD_Y - tabs, it->w / 16.0f, tabs, panel.help[n]);
	else
		UI_Tooltip (cx + it->x, cy + it->y, (float)it->w, (float)it->h, panel.help[n]);
}

extern const char *SCR_CenterText (uint32 since);

static void Panel_Draw (void)
{
	const panelhit_t	*over;
	int					i;
	float				tabs, wx, wy, ww, wh, cx, cy, bx, by, bs;

	// it was not there a moment ago
	if (!panel.drawn || (uint32)(cls.realtime - panel.drawn) > 400)
	{
		panel.opened = cls.realtime;
		panel.mouse = panel.keyed = panel.hold = panel.pointer = false;
		panel.press_time = 0;
	}
	panel.drawn = cls.realtime;

	tabs = panel.num_tabs ? (float)UI_TABS_HEIGHT : 0.0f;
	wx = UI_WINDOW_SIDE;
	wy = UI_WINDOW_TOP + tabs;
	ww = panel.w + 2.0f * PAD_X;
	wh = panel.h + 2.0f * PAD_Y;
	cx = wx + PAD_X;
	cy = wy + PAD_Y;
	panel.cw = ww + 2 * UI_WINDOW_SIDE;
	panel.ch = wy + wh + UI_WINDOW_BOTTOM;
	panel.scale = UI_Begin (panel.cw, panel.ch, 0.85f);
	UI_ToScreen (0, 0, &panel.left, &panel.top);

	Panel_Layout (wx, wy, ww, cx, cy, tabs);
	Panel_Pointer ();
	Panel_Hold ();
	over = Panel_HitAt ();
	Panel_Hover (over);

	UI_Window (wx, wy, ww, wh, tabs, panel.title, panel.right);
	UI_CloseRect (wx, wy, ww, tabs, &bx, &by, &bs);
	UI_CloseButton (bx, by, bs, (panel.mouse && over && over->n == HIT_CLOSE) ? UIS_HOVER : 0);
	for (i = 0; i < panel.num_items; i++)
		Panel_DrawItem (&panel.items[i], cx, cy, tabs, over);

	Panel_DrawHelp (cx, cy, tabs, over);
	// what the game says while it is open; what it said before is of something else
	if (cls.state == ca_active)
		UI_Notice (panel.ch - 5, SCR_CenterText (panel.opened));
	if (panel.pointer)
		UI_Pointer (panel.px, panel.py);
	UI_End ();
}

int CL_PanelRoom (void)
{
	int	w, h, lines;

	if (!Panel_Current () || (uint32)(cls.realtime - panel.drawn) > 400)
		return 999;
	UI_ScreenSize (&w, &h);
	if (h < 1)
		return 999;
	// viddef is the screen divided by gl_hudscale
	lines = (int)(panel.top * viddef.height / h) / 8;
	return (lines < 1) ? 1 : lines;
}

qboolean CL_PanelDraw (void)
{
	if (!Panel_Current ())
	{
		// a panel that can't be read isn't shown as the old layouts either
		return cls.state == ca_active && Panel_IsPanel (cl.layout);
	}
	Panel_Draw ();
	return true;
}

/*
================
panel_test

"panel_test file": shows the layout of a text file of the game's folder; without a file closes it.
Works without a game too, on a plain screen; what the panel would tell the game goes to the console.
================
*/
qboolean CL_PanelTestScreen (void)
{
	static const float	top[4] = {0.30f, 0.33f, 0.34f, 1.0f};
	static const float	bottom[4] = {0.16f, 0.17f, 0.14f, 1.0f};

	if (!panel.test || cls.key_dest == key_console || cls.key_dest == key_menu)
		return false;
	UI_BeginScreen (100);
	UI_Fill (0, 0, UI_CanvasWidth (), 100, top, bottom);
	UI_End ();
	return CL_PanelDraw ();
}

static void Panel_Test_f (void)
{
	byte	*buf;
	int		len;

	panel.test = false;
	panel.parsed = false;
	if (Cmd_Argc () < 2)
	{
		Com_Printf ("usage: panel_test <file>\n", LOG_CLIENT);
		return;
	}
	len = FS_LoadFile (Cmd_Argv (1), (void **)&buf);
	if (!buf)
	{
		Com_Printf ("panel_test: can't find %s\n", LOG_CLIENT, Cmd_Argv (1));
		return;
	}
	Com_Printf ("panel_test: %d bytes\n", LOG_CLIENT, len);
	if (len > (int)sizeof(panel.test_text) - 1)
		len = sizeof(panel.test_text) - 1;
	memcpy (panel.test_text, buf, len);
	panel.test_text[len] = 0;
	FS_FreeFile (buf);

	panel.test = true;
	panel.drawn = 0;
	if (!Panel_Current ())
	{
		Com_Printf ("panel_test: this isn't a panel\n", LOG_CLIENT);
		panel.test = false;
		return;
	}
	Com_Printf ("panel_test: %d pieces\n", LOG_CLIENT, panel.num_items);
	cls.key_dest = key_game;
}

// panel_show: the layout of the panel there is now, as the game sent it
static void Panel_Show_f (void)
{
	int	i, len;

	if (!Panel_Current ())
	{
		Com_Printf ("no panel\n", LOG_CLIENT);
		return;
	}
	len = (int)strlen (panel.source);
	Com_Printf ("panel %d, %d bytes, %d pieces:\n", LOG_CLIENT, panel.id, len, panel.num_items);
	for (i = 0; i < len; i += 200)
		Com_Printf ("%.200s", LOG_CLIENT, panel.source + i);
	Com_Printf ("\n", LOG_CLIENT);
}

// "soldier": his sheet, in the games that have one. In another D-Day server the word would be said in
// the chat: there it is the scoreboard, as TAB always was
static void Panel_Soldier_f (void)
{
	if (cls.state != ca_active)
		Cbuf_AddText ("menu_soldier\n");
	else if (panel.server)
		Cbuf_AddText (va ("cmd soldier %s\n", Cmd_Argv (1)));
	else
		Cbuf_AddText ("cmd help\n");
}

qboolean CL_PanelServer (void)
{
	return panel.server && cls.state == ca_active;
}

// out of the server: the next one may not have them
void CL_PanelDisconnect (void)
{
	panel.server = false;
}

void CL_PanelInit (void)
{
	Cmd_AddCommand ("soldier", Panel_Soldier_f);
	Cmd_AddCommand ("panel_show", Panel_Show_f);
	Cmd_AddCommand ("panel_test", Panel_Test_f);
}
