/*
qmenu.h -- the pieces of the menus: pages of items used with the mouse and with the keys

A page (menu_t) is built each time it opens (build adds its items) and drawn by Menu_Draw with the
pieces of cl_panel.h, in units of a canvas MENU_HEIGHT high. Everything the mouse and the keyboard
do to an item is here, once for all the menus:

	mouse		over an item chooses it, left click acts, a list steps with the left and the right
				button, a slider is dragged, a field takes the letters, the wheel scrolls, the right
				button on anything else goes back
	keyboard	up, down and TAB choose, left and right change a value (or go along a row of buttons),
				ENTER acts, ESC goes back
*/

#ifndef __QMENU_H__
#define __QMENU_H__

#include "cl_panel.h"

#define MENU_HEIGHT			360.0f	// units in the height of the screen: 2 pixels each at 720, 3 at 1080
#define MENU_HELP			17.0f	// of the content: the bottom of a page, where the help of an item goes
#define MAX_MENU_ITEMS		140

typedef enum
{
	MI_TEXT,		// not chosen: text at the left
	MI_HEADER,		// the title of a group
	MI_NOTE,		// a paragraph as wide as the item
	MI_TAB,
	MI_BUTTON,
	MI_CHECK,		// yes or no: value 0 or 1
	MI_SLIDER,
	MI_LIST,		// one of names
	MI_FIELD,		// text the player writes in buffer
	MI_ROW,			// draws itself (draw), chosen and clicked as a whole
} menuitemtype_t;

#define MIF_DISABLED	0x01
#define MIF_GOLD		0x02
#define MIF_ACTIVE		0x04	// the open tab, the chosen row
#define MIF_SCROLL		0x08	// in the scrolling area, y from its top
#define MIF_PASSWORD	0x10	// a field that shows only stars
#define MIF_SIMPLE		0x20	// a field of letters and numbers only
#define MIF_HIDDEN		0x40
#define MIF_CENTER		0x80	// a text or a note in the middle of its width
#define MIF_BIG			0x100	// a button of the main menu

struct menu_s;

typedef struct menuitem_s
{
	menuitemtype_t	type;
	int				flags;
	float			x, y, w, h;			// in units, from the corner of the page's content
	const char		*text;
	const char		*help;				// a line under the page while it is chosen
	const float		*color;				// of a text, NULL = the normal one
	int				id;					// for the page's own use
	struct menu_s	*menu;

	void			(*action) (struct menuitem_s *item);	// click or ENTER on a button, a row, a field
	void			(*change) (struct menuitem_s *item);	// the value moved
	void			(*draw) (struct menuitem_s *item, float x, float y, int state);
	qboolean		(*click) (struct menuitem_s *item, int button, float x, float y);	// true if it took it; x, y in the item

	float			value, min, max;	// MI_SLIDER; MI_LIST and MI_CHECK in value too
	float			step;				// what an arrow moves
	const char		*format;			// how the number is shown, value * show
	float			show;
	const char		**names;

	const char		*cvar;				// what it changes, for Menu_Slider, Menu_Check and Menu_List
	const char		**values;			// of MI_LIST, one for each name; NULL = its number

	char			*buffer;
	int				size;				// of the buffer
	int				cursor;				// where it writes
	int				first;				// the first letter that shows
} menuitem_t;

typedef struct menu_s
{
	const char	*title;
	float		w, h;					// of the content
	int			tabs;					// it has a row of tabs over the content
	qboolean	window;					// the painted window round it (the main menu has none)
	qboolean	full;					// the content is the whole screen
	qboolean	overlay;				// over the page it was opened from, which stays behind
	qboolean	clear;					// the game behind isn't darkened, to see what changes
	float		low;					// 0 in the middle, 1 at the bottom of the screen
	float		split;					// where the values start, 0-1 of an item's width

	void		(*build) (struct menu_s *menu);					// adds the items
	void		(*frame) (struct menu_s *menu);					// every frame, before drawing
	void		(*draw) (struct menu_s *menu, float x, float y);	// after the window and before the items
	qboolean	(*key) (struct menu_s *menu, int key);			// before anything else; true if it took it
	qboolean	(*close) (struct menu_s *menu);					// going back; false = not yet

	// the scrolling area, in units of the content. scroll is how much of it went up
	float		sx, sy, sw, sh;
	float		tall, scroll, line;

	const char	*right;					// at the right of the title
	const char	*notice;				// a message in the place of the help line
	unsigned	notice_time;			// cls.realtime it goes away

	menuitem_t	items[MAX_MENU_ITEMS];
	int			nitems;
	int			cursor;					// the chosen one, -1 none
	int			hot;					// under the mouse, -1 none
	int			focus;					// the field that takes the letters whatever is under the mouse
	int			press;					// the button is down on it, -1 none
	int			drag;					// a slider is being dragged; -2 the scroll bar
	float		drag_from;
	float		ox, oy;					// where the content was drawn
	float		scale;					// pixels in a unit then
} menu_t;

extern const char *menu_in_sound, *menu_move_sound, *menu_out_sound;

void Menu_Build (menu_t *menu);			// from nothing: the first item chosen
void Menu_Rebuild (menu_t *menu);		// the same place chosen and scrolled
menuitem_t *Menu_Add (menu_t *menu, menuitemtype_t type, const char *text, float x, float y, float w, float h);
menuitem_t *Menu_Note (menu_t *menu, const char *text, float x, float y, float w);	// a paragraph, its height in h
void Menu_Notice (menu_t *menu, const char *text);

// options of a cvar, which changes with them
menuitem_t *Menu_Slider (menu_t *menu, const char *cvar, const char *text, const char *help, float x, float y, float w,
	float min, float max, float step, const char *format, float show);
menuitem_t *Menu_Check (menu_t *menu, const char *cvar, const char *text, const char *help, float x, float y, float w);
menuitem_t *Menu_List (menu_t *menu, const char *cvar, const char *text, const char *help, float x, float y, float w,
	const char **names, const char **values);
#define MENU_OPTION_HEIGHT	17.0f

void Menu_Draw (menu_t *menu, qboolean top);	// between UI_BeginScreen and UI_End; top: it has the mouse
void Menu_Pointer (menu_t *menu, float px, float py);	// the mouse moved, in pixels of the screen
const char *Menu_Key (menu_t *menu, int key);	// a key or a mouse button went down: the sound to play
const char *Menu_KeyUp (menu_t *menu, int key);
void Menu_Close (menu_t *menu);			// going back, as with ESC

//
// menu.c: the pages that are open
//
void M_PushMenu (menu_t *menu);
void M_PopMenu (void);
// a question over the page; yes or no may be NULL. seconds > 0: "no" by itself when they are over
void M_Confirm (const char *title, const char *text, const char *yes_text, const char *no_text,
	void (*yes) (void), void (*no) (void), int seconds);
void M_Message (const char *title, const char *text);
void M_Tabs (menu_t *menu, const char **names, int open, void (*action) (menuitem_t *item));

#endif
