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
// cl_panel.h -- the look of the D-Day client (cl_ui.c) and the game's panels (cl_panel.c)

#ifndef __CL_PANEL_H
#define __CL_PANEL_H

/*
===============================================================================

THE PIECES (cl_ui.c)

Everything is drawn between UI_Begin and UI_End, in units of a canvas that grows
to the real screen: it doesn't look at gl_hudscale or viddef. Positions and sizes
are floats, edges fall on whole pixels. The art is in pics/ui (tools/gen_panel_art.py
and tools/gen_panel_font.py); a missing file is drawn with flat colors.

	UI_Begin (400, 260, 0.85f);
	UI_Window (10, 26, 380, 224, 0, "Options", "");
	UI_Button (20, 40, 100, 16, UIS_HOVER, "Video");
	UI_End ();

===============================================================================
*/

// the states of an element, added; the first three are the flags of docs/PANELES.md
#define UIS_ACTIVE		0x001	// the one in use: the open tab, the current class
#define UIS_DISABLED	0x002
#define UIS_GOLD		0x004	// stands out
#define UIS_HOVER		0x100	// under the mouse
#define UIS_SELECTED	0x200	// chosen with the keys
#define UIS_PRESSED		0x400

// fonts
enum {UIF_BODY, UIF_BOLD, UIF_STENCIL, UIF_COUNT};

#define UI_TEXT			11.0f	// size of the normal text: capitals 8 units high, a line every 10
#define UI_TITLE		17.0f	// size of a window's title (UIF_STENCIL)

// where x is in a text
enum {UI_LEFT, UI_CENTER, UI_RIGHT};

// colors, rgba 0-1
extern const float	ui_white[4], ui_text[4], ui_dim[4], ui_green[4], ui_red[4], ui_yellow[4], ui_gold[4],
					ui_allies[4], ui_axis[4];
extern const float	ui_ink[4];			// dark, to write on paper and on lit buttons
extern const float	ui_olive[4];		// the paint of the windows
extern const float	ui_khaki[4];

const float *UI_ColorCode (char code);	// the letters of docs/PANELES.md: w n d g r y o b a

//
// canvas
//

// w x h units in the middle of the screen, as big as they fit in max of its height (0-1) and 97% of
// its width, but letters no bigger than those of a full panel. Returns the pixels in a unit.
float UI_Begin (float w, float h, float max);
// the whole screen, h units high (0,0 at the top left); its width is UI_CanvasWidth
float UI_BeginScreen (float h);
void UI_End (void);
float UI_CanvasWidth (void);
float UI_CanvasHeight (void);
float UI_Scale (void);				// pixels in a unit
float UI_Pixel (void);				// units in a pixel: the thinnest line

void UI_ScreenSize (int *w, int *h);	// the real one, in pixels, of the last UI_Begin

// real pixels of the screen (IN_PointerPos) to units of the canvas and back
void UI_ToCanvas (float px, float py, float *x, float *y);
void UI_ToScreen (float x, float y, float *px, float *py);

//
// simple drawing
//
void UI_Fill (float x, float y, float w, float h, const float *top, const float *bottom);	// bottom NULL = flat
void UI_Border (float x, float y, float w, float h, float t, const float *rgba);	// t 0 = a pixel
void UI_PicRegion (float x, float y, float w, float h, float s1, float t1, float s2, float t2,
	const float *rgba, const char *pic);
qboolean UI_Pic (float x, float y, float w, float h, const float *rgba, const char *pic);	// false if missing

// y is the top of the capitals. size in units, UI_TEXT is the normal one
void UI_Text (int font, float size, float x, float y, int align, const float *rgba, const char *text);
// the same, smaller or cut with ".." to fit in w
void UI_TextFit (int font, float size, float x, float y, int align, float w, const float *rgba, const char *text);
float UI_TextWidth (int font, float size, const char *text);
float UI_CapHeight (int font, float size);		// height of the capitals
// text cut in lines of at most w, one every line units, "\n" breaks too. Returns the height it takes;
// rgba NULL only measures
float UI_Paragraph (int font, float size, float x, float y, float w, float line, const float *rgba, const char *text);

//
// elements. state: UIS_*
//

// the painted steel around x,y,w,h, which is the content. What it takes outside:
#define UI_WINDOW_SIDE		9
#define UI_WINDOW_TOP		27
#define UI_WINDOW_BOTTOM	9
#define UI_TABS_HEIGHT		17		// more on the top if it has tabs
void UI_Window (float x, float y, float w, float h, float tabs, const char *title, const char *right);
// its right end has room for the x that closes it (or goes back): where it is, and the x itself
void UI_CloseRect (float x, float y, float w, float tabs, float *cx, float *cy, float *size);
void UI_CloseButton (float x, float y, float size, int state);
// a tab over the content at x,y (y + h = the content's y)
void UI_Tab (float x, float y, float w, float h, int state, const char *text);
void UI_Button (float x, float y, float w, float h, int state, const char *text);
void UI_Row (float x, float y, float w, float h, int state, const char *text, const char *right);
void UI_Card (float x, float y, float w, float h, int state);	// a plate; the caller draws on it
void UI_Inset (float x, float y, float w, float h);				// a sunken box
void UI_Photo (float x, float y, float w, float h, qboolean lit);	// a sheet of paper behind a model
void UI_Line (float x, float y, float w);
void UI_Slider (float x, float y, float w, float h, float value, int state);	// value 0-1
void UI_Check (float x, float y, float size, qboolean on, int state);
void UI_Bar (float x, float y, float w, float h, float value, const float *rgba);	// value 0-1
// a paper note beside the box ax,ay,aw,ah, inside the screen; "\n" breaks lines, the first is a title
void UI_Tooltip (float ax, float ay, float aw, float ah, const char *text);
// a paper strip in the middle of the canvas, its top at y: a message over a window. "" draws nothing
void UI_Notice (float y, const char *text);
// a model (an .md2 from the game's folder) turning at yaw (UI_ModelYaw; long ones, as a rifle, sway); skin "" is its own. False if missing
qboolean UI_Model (float x, float y, float w, float h, const char *model, const char *skin, float yaw);
// a player, standing: skin as "usa/class_medic", and what he has in his hands as "usa/w_m1" or ""
qboolean UI_Soldier (float x, float y, float w, float h, const char *skin, const char *hands);
float UI_ModelYaw (void);			// the angle of what turns now
void UI_SetModelYaw (float yaw);	// until -1 they don't turn: they stay at this angle
#define UI_SQUARE_YAW	150			// of a piece in a square: from its front, a bit to the side
// the mouse pointer, at real pixels of the screen
void UI_Pointer (float px, float py);

void UI_TouchPics (void);			// SCR_TouchPics: loads the art

// cl_hud.c, from the words of the game's statusbar
void CL_DrawHud (void);				// dhud: health, stamina, ammo and what is under the crosshair
void CL_DrawScore (int mode);		// dscore: scores, level and credits. 0 Free For All, 1 Team Deathmatch

/*
===============================================================================

THE GAME'S PANELS (cl_panel.c, docs/PANELES.md of the mod)

===============================================================================
*/

void CL_PanelInit (void);
void CL_PanelDisconnect (void);
qboolean CL_PanelServer (void);			// playing in a game that has panels
void CL_PanelKeys (const char *in, char *out, int size);	// {command} in a text: its key
qboolean CL_PanelUp (void);				// a panel is on the screen
qboolean CL_PanelWantsPointer (void);	// and the mouse is for it: IN_PointerWanted
qboolean CL_PanelDraw (void);			// from SCR_DrawLayout; false if the layout isn't a panel
qboolean CL_PanelTestScreen (void);		// panel_test without a game: true if it drew the screen
qboolean CL_PanelKey (int key);			// a key went down in the game: true if the panel took it
void CL_PanelKeyUp (int key);
int CL_PanelRoom (void);				// lines of 8 over the panel, for what the console says there

#endif
