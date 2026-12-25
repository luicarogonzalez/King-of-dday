/*
qmenu.c -- the pieces of the menus: pages of items used with the mouse and with the keys. The rules
of both are in qmenu.h, the drawing in cl_ui.c
*/

#include "client.h"
#include "qmenu.h"

#define DRAG_BAR		(-2)		// menu->drag: the scroll bar
#define HOT_CLOSE		(-3)		// menu->hot, menu->press: the x of the window
#define BAR_WIDTH		7.0f
#define NOTICE_MS		5000

/*
===============================================================================

BUILDING A PAGE

===============================================================================
*/

static qboolean Item_Chosen (const menuitem_t *item)	// it can be
{
	return item->type >= MI_TAB && !(item->flags & (MIF_DISABLED | MIF_HIDDEN));
}

void Menu_Build (menu_t *menu)
{
	int	i;

	menu->nitems = 0;
	menu->tall = menu->scroll = 0;
	menu->cursor = menu->hot = menu->focus = menu->press = menu->drag = -1;
	menu->build (menu);

	for (i = 0; i < menu->nitems; i++)
		if (Item_Chosen (&menu->items[i]) && menu->items[i].type != MI_TAB)
		{
			menu->cursor = i;
			break;
		}
}

void Menu_Rebuild (menu_t *menu)
{
	float	scroll = menu->scroll;
	int		cursor = menu->cursor, focus = menu->focus;

	menu->nitems = 0;
	menu->tall = 0;
	menu->build (menu);
	menu->press = menu->drag = -1;
	menu->hot = -1;
	menu->cursor = (cursor < menu->nitems) ? cursor : menu->nitems - 1;
	menu->focus = (focus >= 0 && focus < menu->nitems && menu->items[focus].type == MI_FIELD) ? focus : -1;
	while (menu->cursor > 0 && !Item_Chosen (&menu->items[menu->cursor]))
		menu->cursor--;
	menu->scroll = scroll;
	if (menu->scroll > menu->tall - menu->sh)
		menu->scroll = menu->tall - menu->sh;
	if (menu->scroll < 0)
		menu->scroll = 0;
}

menuitem_t *Menu_Add (menu_t *menu, menuitemtype_t type, const char *text, float x, float y, float w, float h)
{
	menuitem_t	*item;

	if (menu->nitems >= MAX_MENU_ITEMS)
		Com_Error (ERR_FATAL, "Menu_Add: too many items in \"%s\"", menu->title ? menu->title : "");

	item = &menu->items[menu->nitems++];
	memset (item, 0, sizeof(*item));
	item->type = type;
	item->text = text;
	item->x = x;
	item->y = y;
	item->w = w;
	item->h = h;
	item->menu = menu;
	item->show = 1;
	item->step = 1;
	return item;
}

menuitem_t *Menu_Note (menu_t *menu, const char *text, float x, float y, float w)
{
	float	h;

	UI_BeginScreen (MENU_HEIGHT);
	h = UI_Paragraph (UIF_BODY, UI_TEXT, 0, 0, w, 11.5f, NULL, text);
	UI_End ();
	return Menu_Add (menu, MI_NOTE, text, x, y, w, h);
}

void Menu_Notice (menu_t *menu, const char *text)
{
	static char	notice[256];

	Q_strncpy (notice, text, sizeof(notice) - 1);
	menu->notice = notice;
	menu->notice_time = cls.realtime + NOTICE_MS;
}

static void Option_Change (menuitem_t *item)
{
	if (item->type == MI_LIST && item->values)
		Cvar_Set (item->cvar, item->values[(int)item->value]);
	else
		Cvar_SetValue (item->cvar, item->value);
}

menuitem_t *Menu_Slider (menu_t *menu, const char *cvar, const char *text, const char *help, float x, float y, float w,
	float min, float max, float step, const char *format, float show)
{
	menuitem_t	*item = Menu_Add (menu, MI_SLIDER, text, x, y, w, MENU_OPTION_HEIGHT);

	item->cvar = cvar;
	item->help = help;
	item->min = min;
	item->max = max;
	item->step = step;
	item->format = format;
	item->show = show;
	item->value = Cvar_VariableValue (cvar);
	item->change = Option_Change;
	return item;
}

menuitem_t *Menu_Check (menu_t *menu, const char *cvar, const char *text, const char *help, float x, float y, float w)
{
	menuitem_t	*item = Menu_Add (menu, MI_CHECK, text, x, y, w, MENU_OPTION_HEIGHT);

	item->cvar = cvar;
	item->help = help;
	item->value = Cvar_VariableValue (cvar) ? 1.0f : 0.0f;
	item->change = Option_Change;
	return item;
}

menuitem_t *Menu_List (menu_t *menu, const char *cvar, const char *text, const char *help, float x, float y, float w,
	const char **names, const char **values)
{
	menuitem_t	*item = Menu_Add (menu, MI_LIST, text, x, y, w, MENU_OPTION_HEIGHT);
	const char	*now = Cvar_VariableString (cvar);
	float		best = 0, d;
	int			i;

	item->cvar = cvar;
	item->help = help;
	item->names = names;
	item->values = values;
	item->change = Option_Change;

	// the nearest one: a value typed in the console may not be on the list, and stays until it moves
	for (i = 0; names[i]; i++)
	{
		d = values ? (float)fabs (atof (values[i]) - atof (now)) : (float)fabs ((double)i - atof (now));
		if (!i || d < best)
		{
			best = d;
			item->value = (float)i;
		}
	}
	return item;
}

/*
===============================================================================

WHERE THINGS ARE

===============================================================================
*/

// where an item is on the canvas; false if it doesn't show
static qboolean Item_Place (const menu_t *menu, const menuitem_t *item, float *x, float *y)
{
	if (item->flags & MIF_HIDDEN)
		return false;

	*x = menu->ox + item->x;
	*y = menu->oy + item->y;
	if (item->flags & MIF_SCROLL)
	{
		*x += menu->sx;
		*y += menu->sy - menu->scroll;
		if (*y < menu->oy + menu->sy - 0.1f || *y + item->h > menu->oy + menu->sy + menu->sh + 0.1f)
			return false;
	}
	return true;
}

// where the value of an option is, in units of the item
static void Item_Value (const menuitem_t *item, float *x, float *w)
{
	*x = item->w * (item->menu->split ? item->menu->split : 0.45f);
	*w = item->w - *x - 6;
}

#define SLIDER_NUMBER	42.0f		// for its number, at the right

static float Slider_Width (const menuitem_t *item)
{
	float	x, w;

	Item_Value (item, &x, &w);
	return item->format ? w - SLIDER_NUMBER : w;
}

// the x of the window
static void Menu_CloseRect (const menu_t *menu, float *x, float *y, float *size)
{
	UI_CloseRect (menu->ox, menu->oy, menu->w, menu->tabs ? (float)UI_TABS_HEIGHT : 0.0f, x, y, size);
}

// the item at a place of the canvas, HOT_CLOSE or -1
static int Menu_ItemAt (const menu_t *menu, float x, float y)
{
	const menuitem_t	*item;
	float				ix, iy, size;
	int					i;

	if (menu->window)
	{
		Menu_CloseRect (menu, &ix, &iy, &size);
		if (x >= ix - 2 && x < ix + size + 2 && y >= iy - 2 && y < iy + size + 2)
			return HOT_CLOSE;
	}

	for (i = menu->nitems - 1; i >= 0; i--)
	{
		item = &menu->items[i];
		if (item->type < MI_TAB || !Item_Place (menu, item, &ix, &iy))
			continue;
		if (x >= ix && x < ix + item->w && y >= iy && y < iy + item->h)
			return i;
	}
	return -1;
}

static qboolean Menu_Scrolls (const menu_t *menu)
{
	return menu->sh > 0 && menu->tall > menu->sh + 0.1f;
}

// the scroll bar on the canvas, and its thumb
static void Menu_Bar (const menu_t *menu, float *x, float *y, float *h, float *thumb, float *thumb_h)
{
	*x = menu->ox + menu->sx + menu->sw - BAR_WIDTH;
	*y = menu->oy + menu->sy;
	*h = menu->sh;
	*thumb_h = menu->sh * menu->sh / menu->tall;
	if (*thumb_h < 14)
		*thumb_h = 14;
	*thumb = *y + (*h - *thumb_h) * menu->scroll / (menu->tall - menu->sh);
}

static void Menu_ScrollTo (menu_t *menu, float scroll)
{
	float	line = menu->line ? menu->line : 1, max = menu->tall - menu->sh;

	if (!Menu_Scrolls (menu))
	{
		menu->scroll = 0;
		return;
	}
	// whole lines: nothing is cut at the edges
	max = (float)ceil (max / line - 0.01f) * line;
	scroll = (float)floor (scroll / line + 0.5f) * line;
	menu->scroll = (scroll > max) ? max : (scroll < 0) ? 0 : scroll;
}

static void Menu_Reveal (menu_t *menu, int i)
{
	const menuitem_t	*item;
	float				line = menu->line ? menu->line : 1;

	if (i < 0 || i >= menu->nitems)
		return;
	item = &menu->items[i];
	if (!(item->flags & MIF_SCROLL))
		return;
	if (item->y < menu->scroll)
		Menu_ScrollTo (menu, (float)floor (item->y / line + 0.01f) * line);
	else if (item->y + item->h > menu->scroll + menu->sh)
		Menu_ScrollTo (menu, (float)ceil ((item->y + item->h - menu->sh) / line - 0.01f) * line);
	// the first ones bring the title over them along
	if (menu->scroll <= line * 1.5f && item->y < menu->sh - line * 2)
		Menu_ScrollTo (menu, 0);
}

/*
===============================================================================

FIELDS

===============================================================================
*/

static void Field_Text (const menuitem_t *f, char *out, int size)
{
	int	i;

	Q_strncpy (out, f->buffer, size - 1);
	if (f->flags & MIF_PASSWORD)
		for (i = 0; out[i]; i++)
			out[i] = '*';
}

static float Field_WidthOf (const char *text, int from, int to)
{
	char	part[256];

	Q_strncpy (part, text + from, sizeof(part) - 1);
	if (to - from < (int)sizeof(part))
		part[to - from] = 0;
	return UI_TextWidth (UIF_BODY, UI_TEXT, part);
}

static qboolean Field_Takes (const menuitem_t *f, int key)
{
	if (key < 32 || key > 126)
		return false;
	if (f->flags & MIF_SIMPLE)
		return isalnum (key) != 0;
	// they end a command or a value of the userinfo, or start a variable
	return key != '"' && key != '\\' && key != ';' && key != '$' && key != '%';
}

static void Field_Insert (menuitem_t *f, int key)
{
	int	len = (int)strlen (f->buffer);

	if (!Field_Takes (f, key) || len >= f->size - 1)
		return;
	memmove (f->buffer + f->cursor + 1, f->buffer + f->cursor, len - f->cursor + 1);
	f->buffer[f->cursor++] = (char)key;
	if (f->change)
		f->change (f);
}

static void Field_Delete (menuitem_t *f, int at)
{
	int	len = (int)strlen (f->buffer);

	if (at < 0 || at >= len)
		return;
	memmove (f->buffer + at, f->buffer + at + 1, len - at);
	if (f->change)
		f->change (f);
}

// a key for the text: true if it was
static qboolean Field_Key (menuitem_t *f, int key)
{
	static const char	pad[] = "7894561230.";
	static const int	pad_keys[] = {K_KP_HOME, K_KP_UPARROW, K_KP_PGUP, K_KP_LEFTARROW, K_KP_5, K_KP_RIGHTARROW,
							K_KP_END, K_KP_DOWNARROW, K_KP_PGDN, K_KP_INS, K_KP_DEL};
	int		i, len = (int)strlen (f->buffer);
	char	*paste, *p;

	if (f->cursor > len)
		f->cursor = len;

	for (i = 0; i < (int)(sizeof(pad_keys) / sizeof(pad_keys[0])); i++)
		if (key == pad_keys[i])
		{
			key = pad[i];
			break;
		}
	switch (key)
	{
	case K_KP_SLASH:	key = '/'; break;
	case K_KP_MINUS:	key = '-'; break;
	case K_KP_PLUS:		key = '+'; break;
	}

	if (((key == 'v' || key == 'V') && keydown[K_CTRL]) || (key == K_INS && keydown[K_SHIFT]))
	{
		paste = Sys_GetClipboardData ();
		if (paste)
		{
			for (p = paste; *p && *p != '\n' && *p != '\r'; p++)
				Field_Insert (f, *p & 255);
			free (paste);
		}
		return true;
	}

	switch (key)
	{
	case K_BACKSPACE:
		if (f->cursor > 0)
			Field_Delete (f, --f->cursor);
		return true;
	case K_DEL:
		Field_Delete (f, f->cursor);
		return true;
	case K_LEFTARROW:
		if (f->cursor > 0)
			f->cursor--;
		return true;
	case K_RIGHTARROW:
		if (f->cursor < len)
			f->cursor++;
		return true;
	case K_HOME:
		f->cursor = 0;
		return true;
	case K_END:
		f->cursor = len;
		return true;
	}

	if (key < 32 || key > 126)
		return false;
	Field_Insert (f, key);
	return true;		// also one it doesn't take: it was for the field
}

/*
===============================================================================

DRAWING

===============================================================================
*/

static const char *Item_ValueText (const menuitem_t *item)
{
	static char	text[32];
	int			i;

	if (item->type == MI_CHECK)
		return item->value ? "Yes" : "No";
	if (item->type == MI_LIST)
	{
		for (i = 0; i < (int)item->value && item->names[i]; i++)
			;
		return item->names[i] ? item->names[i] : "";
	}
	Com_sprintf (text, sizeof(text), item->format, item->value * item->show);
	return text;
}

static void Item_DrawField (menuitem_t *item, float x, float y, int state, qboolean writing)
{
	char	text[256];
	float	vx, vw, cap = UI_CapHeight (UIF_BODY, UI_TEXT), px;
	int		len, last;

	Item_Value (item, &vx, &vw);
	if (!item->text[0])
	{
		vx = 0;
		vw = item->w;
	}
	UI_Inset (x + vx, y + 1, vw, item->h - 2);
	if (state & (UIS_HOVER | UIS_SELECTED))
		UI_Border (x + vx, y + 1, vw, item->h - 2, 0, writing ? ui_gold : ui_khaki);

	Field_Text (item, text, sizeof(text));
	len = (int)strlen (text);
	if (item->cursor > len)
		item->cursor = len;

	// the part that fits, with the cursor in it
	if (item->first > item->cursor)
		item->first = item->cursor;
	while (item->first < item->cursor && Field_WidthOf (text, item->first, item->cursor) > vw - 12)
		item->first++;
	for (last = len; last > item->cursor && Field_WidthOf (text, item->first, last) > vw - 9; last--)
		;
	text[last] = 0;
	UI_Text (UIF_BODY, UI_TEXT, x + vx + 5, y + (item->h - cap) * 0.5f, UI_LEFT,
		(state & UIS_DISABLED) ? ui_dim : ui_white, text + item->first);

	if (writing && ((cls.realtime >> 8) & 1))
	{
		px = x + vx + 5 + Field_WidthOf (text, item->first, item->cursor);
		UI_Fill (px, y + (item->h - cap) * 0.5f - 1.5f, 1, cap + 3, ui_gold, NULL);
	}
}

static void Item_Draw (menuitem_t *item, float x, float y, int state, qboolean writing)
{
	const float	*color = item->color ? item->color : ui_text;
	float		vx, vw, cap = UI_CapHeight (UIF_BODY, UI_TEXT), ty = y + (item->h - cap) * 0.5f;

	switch (item->type)
	{
	case MI_TEXT:
		UI_TextFit (UIF_BODY, UI_TEXT, (item->flags & MIF_CENTER) ? x + item->w * 0.5f : x, ty,
			(item->flags & MIF_CENTER) ? UI_CENTER : UI_LEFT, item->w, color, item->text);
		return;

	case MI_HEADER:
		UI_Text (UIF_STENCIL, 12, x + 2, y + item->h - UI_CapHeight (UIF_STENCIL, 12) - 3.5f, UI_LEFT, ui_gold, item->text);
		UI_Line (x, y + item->h - 1.5f, item->w);
		return;

	case MI_NOTE:
		UI_Paragraph (UIF_BODY, UI_TEXT, x, y, item->w, 11.5f, color, item->text);
		return;

	case MI_TAB:
		UI_Tab (x, y, item->w, item->h, state, item->text);
		return;

	case MI_BUTTON:
		if (item->draw)
			item->draw (item, x, y, state);
		else
			UI_Button (x, y, item->w, item->h, state, item->text);
		return;

	case MI_ROW:
		if (item->draw)
			item->draw (item, x, y, state);
		else
			UI_Row (x, y, item->w, item->h, state, item->text, NULL);
		return;

	default:
		break;
	}

	// an option: its name on the left, its value on the right
	if (item->type != MI_FIELD || item->text[0])
		UI_Row (x, y, item->w, item->h, state, item->text, NULL);
	Item_Value (item, &vx, &vw);
	color = (state & UIS_DISABLED) ? ui_dim : ui_white;

	switch (item->type)
	{
	case MI_CHECK:
		UI_Check (x + vx, y + (item->h - 10) * 0.5f, 10, item->value != 0, state);
		UI_Text (UIF_BODY, UI_TEXT, x + vx + 16, ty, UI_LEFT, color, Item_ValueText (item));
		break;

	case MI_SLIDER:
		UI_Slider (x + vx, y + (item->h - 11) * 0.5f, Slider_Width (item), 11,
			(item->value - item->min) / (item->max - item->min), state & ~UIS_SELECTED);
		if (item->format)
			UI_Text (UIF_BODY, UI_TEXT, x + vx + vw - 1, ty, UI_RIGHT, color, Item_ValueText (item));
		break;

	case MI_LIST:
		{
			qboolean	first = item->value <= 0, last = !item->names[0] || !item->names[(int)item->value + 1];

			UI_Inset (x + vx, y + 1.5f, vw, item->h - 3);
			UI_Text (UIF_BOLD, UI_TEXT, x + vx + 7, ty, UI_CENTER, (first || (state & UIS_DISABLED)) ? ui_dim : ui_gold, "<");
			UI_Text (UIF_BOLD, UI_TEXT, x + vx + vw - 7, ty, UI_CENTER, (last || (state & UIS_DISABLED)) ? ui_dim : ui_gold, ">");
			UI_TextFit (UIF_BODY, UI_TEXT, x + vx + vw * 0.5f, ty, UI_CENTER, vw - 28, color, Item_ValueText (item));
		}
		break;

	case MI_FIELD:
		Item_DrawField (item, x, y, state, writing);
		break;

	default:
		break;
	}
}

void Menu_Draw (menu_t *menu, qboolean top)
{
	menuitem_t	*item;
	const char	*help = NULL;
	float		sw = UI_CanvasWidth (), sh = UI_CanvasHeight (), x, y, th, bx, by, bh, thumb, thumb_h;
	int			i, state;

	menu->scale = UI_Scale ();

	// the content in the middle, with what its window takes round it
	menu->ox = (float)floor ((sw - menu->w) * 0.5f);
	th = menu->tabs ? (float)UI_TABS_HEIGHT : 0.0f;
	if (menu->full)
		menu->ox = menu->oy = 0;
	else if (menu->window)
	{
		y = sh - (menu->h + UI_WINDOW_TOP + th + UI_WINDOW_BOTTOM);
		menu->oy = UI_WINDOW_TOP + th + (float)floor (y * (0.5f + 0.5f * menu->low));
	}
	else
		menu->oy = (float)floor ((sh - menu->h) * 0.5f);

	if (menu->frame)
		menu->frame (menu);

	if (menu->window)
		UI_Window (menu->ox, menu->oy, menu->w, menu->h, th, menu->title, menu->right);
	if (menu->draw)
		menu->draw (menu, menu->ox, menu->oy);
	if (menu->window)
	{
		Menu_CloseRect (menu, &bx, &by, &bh);
		UI_CloseButton (bx, by, bh, (top && menu->hot == HOT_CLOSE) ? UIS_HOVER : 0);
	}

	for (i = 0, item = menu->items; i < menu->nitems; i++, item++)
	{
		if (!Item_Place (menu, item, &x, &y))
			continue;
		state = 0;
		if (item->flags & MIF_DISABLED)
			state |= UIS_DISABLED;
		if (item->flags & MIF_GOLD)
			state |= UIS_GOLD;
		if (item->flags & MIF_ACTIVE)
			state |= UIS_ACTIVE;
		if (top && item->type >= MI_TAB)
		{
			if (i == menu->cursor)
				state |= UIS_SELECTED;
			if (i == menu->hot)
				state |= UIS_HOVER;
			if (i == menu->press && (i == menu->hot || i == menu->drag))
				state |= UIS_PRESSED;
		}
		Item_Draw (item, x, y, state, top && item->type == MI_FIELD
			&& (i == menu->focus || (menu->focus < 0 && i == menu->cursor)));
	}

	if (Menu_Scrolls (menu))
	{
		Menu_Bar (menu, &bx, &by, &bh, &thumb, &thumb_h);
		UI_Inset (bx, by, BAR_WIDTH, bh);
		UI_Card (bx + 0.5f, thumb, BAR_WIDTH - 1, thumb_h, (menu->drag == DRAG_BAR) ? UIS_HOVER : 0);
	}

	// under the items: the notice, or the help of the chosen one
	if (menu->notice && (int)(menu->notice_time - cls.realtime) > 0)
		help = menu->notice;
	else
	{
		menu->notice = NULL;
		i = (menu->hot >= 0) ? menu->hot : menu->cursor;
		if (i >= 0 && i < menu->nitems)
			help = menu->items[i].help;
	}
	if (menu->window && help && help[0])
		UI_TextFit (UIF_BODY, UI_TEXT, menu->ox + menu->w * 0.5f, menu->oy + menu->h - MENU_HELP + 5, UI_CENTER, menu->w - 8,
			menu->notice ? ui_yellow : ui_khaki, help);
}

/*
===============================================================================

THE MOUSE

===============================================================================
*/

static void Menu_Units (const menu_t *menu, float px, float py, float *x, float *y)
{
	float	scale = (menu->scale > 0) ? menu->scale : 1;

	*x = px / scale;
	*y = py / scale;
}

static void Slider_Set (menuitem_t *item, float value)
{
	if (item->step)
		value = (float)floor (value / item->step + 0.5f) * item->step;
	if (value > item->max)
		value = item->max;
	if (value < item->min)
		value = item->min;
	if (value == item->value)
		return;
	item->value = value;
	if (item->change)
		item->change (item);
}

static void Slider_Drag (menu_t *menu, menuitem_t *item, float x)
{
	float	ix, iy, vx, vw, w = Slider_Width (item), knob = 11 * 0.6f;

	if (!Item_Place (menu, item, &ix, &iy))
		return;
	Item_Value (item, &vx, &vw);
	Slider_Set (item, item->min + (item->max - item->min) * (x - ix - vx - knob * 0.5f) / (w - knob));
}

void Menu_Pointer (menu_t *menu, float px, float py)
{
	float	x, y, bx, by, bh, thumb, thumb_h;
	int		i;

	Menu_Units (menu, px, py, &x, &y);

	if (menu->drag == DRAG_BAR)
	{
		if (Menu_Scrolls (menu))
		{
			Menu_Bar (menu, &bx, &by, &bh, &thumb, &thumb_h);
			Menu_ScrollTo (menu, (y - menu->drag_from - by) * (menu->tall - menu->sh) / (bh - thumb_h));
		}
		return;
	}
	if (menu->drag >= 0)
	{
		Slider_Drag (menu, &menu->items[menu->drag], x);
		return;
	}

	i = Menu_ItemAt (menu, x, y);
	if (i == menu->hot)
		return;
	menu->hot = i;

	// over an item it is chosen, but the letters stay with the field that has them
	if (i >= 0 && menu->focus < 0 && menu->press == -1 && Item_Chosen (&menu->items[i]) && menu->items[i].type != MI_TAB)
		menu->cursor = i;
}

static void List_Step (menuitem_t *item, int dir)
{
	int	value = (int)item->value + dir;

	if (value < 0 || !item->names[0] || (dir > 0 && !item->names[value]))
		return;
	item->value = (float)value;
	if (item->change)
		item->change (item);
}

// the mouse steps round: from the last one to the first
static void List_Turn (menuitem_t *item, int dir)
{
	int	count;

	for (count = 0; item->names[count]; count++)
		;
	if (count < 2)
		return;
	item->value = (float)(((int)item->value + dir + count) % count);
	if (item->change)
		item->change (item);
}

static void Check_Turn (menuitem_t *item)
{
	item->value = item->value ? 0.0f : 1.0f;
	if (item->change)
		item->change (item);
}

static const char *Menu_Press (menu_t *menu, int button)
{
	menuitem_t	*item;
	float		px, py, x, y, ix = 0, iy = 0, vx, vw, bx, by, bh, thumb, thumb_h;
	int			i;

	IN_PointerPos (&px, &py);
	Menu_Units (menu, px, py, &x, &y);
	i = Menu_ItemAt (menu, x, y);
	menu->hot = i;
	item = (i >= 0) ? &menu->items[i] : NULL;

	// the scroll bar
	if (!button && Menu_Scrolls (menu))
	{
		Menu_Bar (menu, &bx, &by, &bh, &thumb, &thumb_h);
		if (x >= bx - 1 && x < bx + BAR_WIDTH + 1 && y >= by && y < by + bh)
		{
			menu->drag = DRAG_BAR;
			// on the thumb it goes from there; beside it, the thumb comes
			menu->drag_from = (y >= thumb && y < thumb + thumb_h) ? y - thumb : thumb_h * 0.5f;
			Menu_Pointer (menu, px, py);
			return NULL;
		}
	}

	if (item && item->click && !(item->flags & MIF_DISABLED) && Item_Place (menu, item, &ix, &iy)
		&& item->click (item, button, x - ix, y - iy))
	{
		menu->focus = -1;
		menu->cursor = i;
		return menu_move_sound;
	}

	if (button)
	{
		if (item && item->type == MI_LIST && !(item->flags & MIF_DISABLED))
		{
			menu->focus = -1;
			menu->cursor = i;
			List_Turn (item, -1);
			return menu_move_sound;
		}
		Menu_Close (menu);
		return NULL;
	}

	menu->focus = -1;
	if (i == HOT_CLOSE)
		menu->press = i;
	if (!item || (item->flags & MIF_DISABLED))
		return NULL;
	if (item->type != MI_TAB)
		menu->cursor = i;
	Item_Place (menu, item, &ix, &iy);

	switch (item->type)
	{
	case MI_TAB:
	case MI_BUTTON:
	case MI_ROW:
		menu->press = i;		// it acts when the button comes up on it
		return NULL;

	case MI_CHECK:
		Check_Turn (item);
		return menu_move_sound;

	case MI_SLIDER:
		menu->press = menu->drag = i;
		Slider_Drag (menu, item, x);
		return NULL;

	case MI_LIST:
		Item_Value (item, &vx, &vw);
		List_Turn (item, (x >= ix + vx && x < ix + vx + 16) ? -1 : 1);
		return menu_move_sound;

	case MI_FIELD:
		{
			char	text[256];

			// the cursor between the letters nearest to the click
			menu->focus = i;
			Item_Value (item, &vx, &vw);
			if (!item->text[0])
				vx = 0;
			Field_Text (item, text, sizeof(text));
			// the letters are measured with the scale of the canvas, which is closed now
			UI_BeginScreen (MENU_HEIGHT);
			for (item->cursor = item->first; text[item->cursor]; item->cursor++)
				if (ix + vx + 5 + (Field_WidthOf (text, item->first, item->cursor)
					+ Field_WidthOf (text, item->first, item->cursor + 1)) * 0.5f > x)
					break;
			UI_End ();
		}
		return menu_move_sound;

	default:
		break;
	}
	return NULL;
}

const char *Menu_KeyUp (menu_t *menu, int key)
{
	int		i = menu->press;
	float	px, py, x, y;

	if (key != K_MOUSE1)
		return NULL;

	menu->press = -1;
	if (menu->drag != -1)
	{
		menu->drag = -1;
		return (i >= 0) ? menu_move_sound : NULL;		// how loud it is now, for the volume
	}
	if (i == -1 || i >= menu->nitems)
		return NULL;

	IN_PointerPos (&px, &py);
	Menu_Units (menu, px, py, &x, &y);
	if (Menu_ItemAt (menu, x, y) != i)
		return NULL;
	if (i == HOT_CLOSE)
	{
		Menu_Close (menu);
		return NULL;
	}
	if (!menu->items[i].action)
		return NULL;
	menu->items[i].action (&menu->items[i]);
	return menu_move_sound;
}

/*
===============================================================================

THE KEYBOARD

===============================================================================
*/

void Menu_Close (menu_t *menu)
{
	if (menu->close && !menu->close (menu))
		return;
	M_PopMenu ();
}

static int Menu_ActiveTab (const menu_t *menu)
{
	int	i;

	for (i = 0; i < menu->nitems; i++)
		if (menu->items[i].type == MI_TAB && (menu->items[i].flags & MIF_ACTIVE))
			return i;
	return -1;
}

static qboolean Menu_Reachable (const menu_t *menu, int i)
{
	// of the tabs, only the open one
	return Item_Chosen (&menu->items[i]) && (menu->items[i].type != MI_TAB || i == Menu_ActiveTab (menu));
}

static qboolean Menu_SameRow (const menu_t *menu, int a, int b)
{
	return menu->items[a].y == menu->items[b].y
		&& (menu->items[a].flags & MIF_SCROLL) == (menu->items[b].flags & MIF_SCROLL);
}

// the next one in the order they were added; with row, the next in another row
static void Menu_Step (menu_t *menu, int dir, qboolean row)
{
	int	i, n, from = menu->cursor;

	if (!menu->nitems)
		return;
	if (from < 0 || from >= menu->nitems)
		from = (dir > 0) ? menu->nitems - 1 : 0;

	for (i = from, n = 0; n < menu->nitems; n++)
	{
		i = (i + dir + menu->nitems) % menu->nitems;
		if (!Menu_Reachable (menu, i) || (row && i != from && Menu_SameRow (menu, i, from)))
			continue;
		// going up into a row of buttons: its first one
		if (row && dir < 0)
			while (i > 0 && Menu_Reachable (menu, i - 1) && Menu_SameRow (menu, i - 1, i))
				i--;
		break;
	}
	menu->cursor = i;
	menu->focus = -1;
	Menu_Reveal (menu, i);
}

// along a row of buttons, or of tabs
static qboolean Menu_Along (menu_t *menu, int dir)
{
	int	i, from = menu->cursor;

	for (i = from + dir; i >= 0 && i < menu->nitems; i += dir)
	{
		if (!Item_Chosen (&menu->items[i]) || menu->items[i].type != menu->items[from].type || !Menu_SameRow (menu, i, from))
			continue;
		menu->cursor = i;
		if (menu->items[i].type == MI_TAB && menu->items[i].action)
			menu->items[i].action (&menu->items[i]);
		return true;
	}
	return false;
}

// how much a held arrow moves a slider: the longer, the faster
static int Slider_Notches (int key)
{
	int	held = key_repeats[key];

	return (held > 30) ? 5 : (held > 8) ? 2 : 1;
}

static const char *Menu_Side (menu_t *menu, menuitem_t *item, int dir, int key)
{
	float	n;

	switch (item->type)
	{
	case MI_SLIDER:
		// a value typed in the console may be between two steps: go to the next
		n = item->value / item->step;
		if (dir > 0)
			n = (float)floor (n + 0.001f) + Slider_Notches (key);
		else
			n = (float)ceil (n - 0.001f) - Slider_Notches (key);
		Slider_Set (item, n * item->step);
		return menu_move_sound;
	case MI_LIST:
		List_Step (item, dir);
		return menu_move_sound;
	case MI_CHECK:
		if ((item->value != 0) != (dir > 0))
			Check_Turn (item);
		return menu_move_sound;
	case MI_TAB:
	case MI_BUTTON:
		return Menu_Along (menu, dir) ? menu_move_sound : NULL;
	default:
		return NULL;
	}
}

const char *Menu_Key (menu_t *menu, int key)
{
	menuitem_t	*item;

	if (menu->key && menu->key (menu, key))
		return NULL;

	switch (key)
	{
	case K_MOUSE1:
		return Menu_Press (menu, 0);
	case K_MOUSE2:
		return Menu_Press (menu, 1);
	case K_MWHEELUP:
	case K_MWHEELDOWN:
		if (Menu_Scrolls (menu) && menu->drag == -1)
		{
			float	px, py;

			Menu_ScrollTo (menu, menu->scroll + ((key == K_MWHEELUP) ? -3 : 3) * (menu->line ? menu->line : 12));
			menu->hot = -1;
			IN_PointerPos (&px, &py);
			Menu_Pointer (menu, px, py);
		}
		return NULL;
	}

	// the letters go to the field that was clicked, or to the one the keys chose
	item = (menu->focus >= 0) ? &menu->items[menu->focus]
		: (menu->cursor >= 0 && menu->cursor < menu->nitems) ? &menu->items[menu->cursor] : NULL;
	if (item && item->type == MI_FIELD && !(item->flags & MIF_DISABLED) && Field_Key (item, key))
		return NULL;

	switch (key)
	{
	case K_ESCAPE:
		Menu_Close (menu);
		return NULL;

	case K_UPARROW:
	case K_KP_UPARROW:
		Menu_Step (menu, -1, true);
		return menu_move_sound;
	case K_DOWNARROW:
	case K_KP_DOWNARROW:
		Menu_Step (menu, 1, true);
		return menu_move_sound;
	case K_TAB:
		Menu_Step (menu, keydown[K_SHIFT] ? -1 : 1, false);
		return menu_move_sound;

	case K_PGUP:
	case K_KP_PGUP:
	case K_PGDN:
	case K_KP_PGDN:
		if (Menu_Scrolls (menu))
			Menu_ScrollTo (menu, menu->scroll + ((key == K_PGUP || key == K_KP_PGUP) ? -1 : 1) * (menu->sh - menu->line));
		return NULL;

	case K_LEFTARROW:
	case K_KP_LEFTARROW:
		return item ? Menu_Side (menu, item, -1, key) : NULL;
	case K_RIGHTARROW:
	case K_KP_RIGHTARROW:
		return item ? Menu_Side (menu, item, 1, key) : NULL;

	case K_ENTER:
	case K_KP_ENTER:
		if (!item || (item->flags & MIF_DISABLED))
			return NULL;
		menu->focus = -1;
		if (item->type == MI_CHECK)
			Check_Turn (item);
		else if (item->type == MI_LIST)
			List_Turn (item, 1);
		else if (item->action)
			item->action (item);
		else if (item->type == MI_FIELD)
			Menu_Step (menu, 1, true);
		return menu_move_sound;
	}
	return NULL;
}
