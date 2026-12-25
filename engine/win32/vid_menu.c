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
// vid_menu.c -- the video page: screen, quality and color.
//
// What can change while the game runs changes as it moves. The size of the screen, full screen, the
// antialiasing and the quality of the textures start the picture again: they wait for "Apply" (or
// for leaving the page), and then a question goes back by itself if nobody answers, because the
// screen may show nothing.

#include "../client/client.h"
#include "../client/qmenu.h"

extern cvar_t *vid_ref;

extern qboolean EXPORT VID_GetModeInfo (unsigned int *width, unsigned int *height, int mode);

#define MODE_DESKTOP	15		// vid_dll.c VID_MODE_DESKTOP
#define MAX_MODES		32
#define KEEP_SECONDS	12

static int	video_tab;

// what starts the picture again: the cvars, what they have and what the page shows
typedef struct
{
	int		mode, fullscreen, samples, textures;
} screen_t;

static screen_t	video_now, video_new, video_old;

static int			num_modes;
static int			mode_numbers[MAX_MODES];		// of gl_mode
static char			mode_labels[MAX_MODES][32];
static const char	*mode_names[MAX_MODES + 1];

static menuitem_t	*video_apply, *video_undo;

/*
===============================================================================

THE SCREEN

===============================================================================
*/

static void Video_Read (screen_t *s)
{
	s->mode = Cvar_IntValue ("gl_mode");
	s->fullscreen = Cvar_IntValue ("vid_fullscreen") != 0;
	s->samples = Cvar_IntValue ("gl_ext_multisample") ? Cvar_IntValue ("gl_ext_samples") : 0;
	s->textures = 3 - Cvar_IntValue ("gl_picmip");
}

static qboolean Video_Pending (void)
{
	return memcmp (&video_now, &video_new, sizeof(video_now)) != 0;
}

static void Video_Write (const screen_t *s)
{
	screen_t	was;

	Video_Read (&was);
	if (s->mode != was.mode)
		Cvar_SetValue ("gl_mode", (float)s->mode);
	if (s->fullscreen != was.fullscreen)
		Cvar_SetValue ("vid_fullscreen", (float)s->fullscreen);
	if (s->samples != was.samples)
	{
		Cvar_SetValue ("gl_ext_multisample", s->samples ? 1.0f : 0.0f);
		if (s->samples)
			Cvar_SetValue ("gl_ext_samples", (float)s->samples);
		vid_ref->modified = true;
	}
	if (s->textures != was.textures)
	{
		Cvar_SetValue ("gl_picmip", (float)(3 - s->textures));
		vid_ref->modified = true;
	}

	// any other left the game without a picture: only ref_gl.dll comes with it
	Cvar_Set ("vid_ref", "gl");
	Cvar_Set ("gl_driver", "opengl32");
	video_now = video_new = *s;
}

static void Video_Keep (void)
{
	CL_WriteConfiguration ();
}

static void Video_Revert (void)
{
	Video_Write (&video_old);
	CL_WriteConfiguration ();
}

static void Video_Ask (void)
{
	screen_t	was = video_now;

	Video_Write (&video_new);
	video_old = was;
	// textures and antialiasing leave the screen as it was: nothing to be afraid of
	if (was.mode != video_now.mode || was.fullscreen != video_now.fullscreen)
		M_Confirm ("Video", "Keep these settings? Without an answer they go back to what they were.",
			"Keep", "Go back", Video_Keep, Video_Revert, KEEP_SECONDS);
	else
		CL_WriteConfiguration ();
}

static void Video_Apply (menuitem_t *item)
{
	if (Video_Pending ())
		Video_Ask ();
}

static void Video_Undo (menuitem_t *item)
{
	video_new = video_now;
	Menu_Rebuild (item->menu);
}

// leaving with something pending is to want it
static qboolean Video_Close (menu_t *menu)
{
	if (!Video_Pending ())
	{
		CL_WriteConfiguration ();
		return true;
	}
	M_PopMenu ();
	Video_Ask ();
	return false;
}

static int Video_ModeSort (const void *a, const void *b)
{
	unsigned int	aw = 0, ah = 0, bw = 0, bh = 0;

	VID_GetModeInfo (&aw, &ah, *(const int *)a);
	VID_GetModeInfo (&bw, &bh, *(const int *)b);
	return (aw != bw) ? (int)aw - (int)bw : (int)ah - (int)bh;
}

// the sizes that fit in this monitor, small to big, and the monitor's own first
static void Video_Modes (void)
{
	unsigned int	dw = 0, dh = 0, w = 0, h = 0;
	int				i;

	VID_GetModeInfo (&dw, &dh, MODE_DESKTOP);
	num_modes = 0;
	for (i = 0; VID_GetModeInfo (&w, &h, i) && num_modes < MAX_MODES - 1; i++)
	{
		if (i == MODE_DESKTOP)
			continue;
		if (i != video_now.mode && (w < 640 || h < 480 || w > dw || h > dh))
			continue;
		mode_numbers[num_modes++] = i;
	}
	qsort (mode_numbers, num_modes, sizeof(mode_numbers[0]), Video_ModeSort);
	memmove (mode_numbers + 1, mode_numbers, num_modes * sizeof(mode_numbers[0]));
	mode_numbers[0] = MODE_DESKTOP;
	num_modes++;

	for (i = 0; i < num_modes; i++)
	{
		VID_GetModeInfo (&w, &h, mode_numbers[i]);
		Com_sprintf (mode_labels[i], sizeof(mode_labels[i]), i ? "%u x %u" : "Desktop (%u x %u)", w, h);
		mode_names[i] = mode_labels[i];
	}
	mode_names[num_modes] = NULL;
}

static void Mode_Change (menuitem_t *item)
{
	video_new.mode = mode_numbers[(int)item->value];
}

static void Fullscreen_Change (menuitem_t *item)
{
	video_new.fullscreen = item->value != 0;
}

static void Video_BuildScreen (menu_t *menu)
{
	static const char	*fps_names[] = {"60", "75", "100", "120", "144", "165", "240", "Unlimited", NULL};
	static const char	*fps_values[] = {"60", "75", "100", "120", "144", "165", "240", "1000", NULL};
	static const char	*hud_names[] = {"Automatic", "1x", "1.5x", "2x", "2.5x", "3x", "4x", NULL};
	static const char	*hud_values[] = {"0", "1", "1.5", "2", "2.5", "3", "4", NULL};
	menuitem_t			*item;
	float				w = menu->w, y = 6;
	int					i;

	item = Menu_Add (menu, MI_LIST, "Resolution", 0, y, w, MENU_OPTION_HEIGHT);
	item->names = mode_names;
	for (i = 0; i < num_modes; i++)
		if (mode_numbers[i] == video_new.mode)
			item->value = (float)i;
	item->change = Mode_Change;
	item->help = "Of the screen, or of the window";
	y += 20;
	item = Menu_Add (menu, MI_CHECK, "Full screen", 0, y, w, MENU_OPTION_HEIGHT);
	item->value = (float)video_new.fullscreen;
	item->change = Fullscreen_Change;
	item->help = "ALT + ENTER switches at any time";
	y += 26;

	Menu_Slider (menu, "fov", "Field of view", "How much you see to the sides. 90 is normal", 0, y, w, 70, 110, 1, "%.0f", 1);
	y += 20;
	Menu_List (menu, "gl_hudscale", "HUD size", "Health, ammo, messages and console", 0, y, w,
		hud_names, hud_values);
	y += 26;
	Menu_Check (menu, "gl_swapinterval", "Vsync", "No torn frames, with a little more mouse delay", 0, y, w);
	y += 20;
	Menu_List (menu, "r_maxfps", "FPS limit", "A limit keeps the PC cooler and quieter", 0, y, w, fps_names, fps_values);
}

/*
===============================================================================

QUALITY

===============================================================================
*/

static const int	samples_values[] = {0, 2, 4, 8};
static const char	*samples_names[] = {"Off", "2x", "4x", "8x", NULL};
static const int	aniso_values[] = {0, 2, 4, 8, 16};
static const char	*aniso_names[] = {"Off", "2x", "4x", "8x", "16x", NULL};

// the last of the values that is not over this one
static int ValueIndex (const int *values, int count, int value)
{
	int	i;

	for (i = count - 1; i > 0; i--)
		if (value >= values[i])
			break;
	return i;
}

static void Samples_Change (menuitem_t *item)
{
	video_new.samples = samples_values[(int)item->value];
}

static void Textures_Change (menuitem_t *item)
{
	video_new.textures = (int)item->value;
}

static void Aniso_Change (menuitem_t *item)
{
	int	value = aniso_values[(int)item->value];

	Cvar_SetValue ("gl_ext_texture_filter_anisotropic", value ? 1.0f : 0.0f);
	if (value)
		Cvar_SetValue ("gl_ext_max_anisotropy", (float)value);
}

static void Video_BuildQuality (menu_t *menu)
{
	static const char	*texture_names[] = {"Very low", "Low", "Medium", "Full", NULL};
	menuitem_t			*item;
	float				w = menu->w, y = 6;

	item = Menu_Add (menu, MI_LIST, "Antialiasing", 0, y, w, MENU_OPTION_HEIGHT);
	item->names = samples_names;
	item->value = (float)ValueIndex (samples_values, 4, video_new.samples);
	item->change = Samples_Change;
	item->help = "Smooth edges. It costs FPS";
	y += 20;
	item = Menu_Add (menu, MI_LIST, "Anisotropic filter", 0, y, w, MENU_OPTION_HEIGHT);
	item->names = aniso_names;
	item->value = (float)(Cvar_IntValue ("gl_ext_texture_filter_anisotropic")
		? ValueIndex (aniso_values, 5, Cvar_IntValue ("gl_ext_max_anisotropy")) : 0);
	item->change = Aniso_Change;
	item->help = "Sharper ground and walls in the distance. It costs almost nothing";
	y += 20;
	item = Menu_Add (menu, MI_LIST, "Texture quality", 0, y, w, MENU_OPTION_HEIGHT);
	item->names = texture_names;
	item->value = (float)((video_new.textures < 0) ? 0 : (video_new.textures > 3) ? 3 : video_new.textures);
	item->change = Textures_Change;
	item->help = "Only an old video card needs less than full";
	y += 26;
	Menu_Check (menu, "gl_shadows", "Shadows", "Simple ones, on the ground", 0, y, w);
	y += 20;
	Menu_Check (menu, "gl_finish", "Sync every frame", "Less mouse delay on some video cards, but fewer FPS",
		0, y, w);
}

/*
===============================================================================

COLOR

===============================================================================
*/

static const struct
{
	const char	*name;
	float		saturation, contrast, brightness, gamma;
} color_presets[] =
{
	{"Normal",		1.0f, 1.0f, 1.0f, 1.0f},
	{"Brighter",	1.0f, 1.0f, 1.0f, 1.3f},
	{"War film",	0.45f, 1.06f, 1.0f, 1.15f},
	{"Vivid",		1.3f, 1.08f, 1.0f, 1.1f},
};

#define NUM_PRESETS	((int)(sizeof(color_presets) / sizeof(color_presets[0])))

static menuitem_t	*color_preset;

static qboolean Color_Is (const char *cvar, float value)
{
	return fabs (Cvar_VariableValue (cvar) - value) < 0.004f;
}

// the preset the sliders have, or "Custom"
static int Color_Preset (void)
{
	int	i;

	for (i = 0; i < NUM_PRESETS; i++)
		if (Color_Is ("r_saturation", color_presets[i].saturation) && Color_Is ("r_contrast", color_presets[i].contrast)
			&& Color_Is ("r_brightness", color_presets[i].brightness) && Color_Is ("r_gamma", color_presets[i].gamma))
			return i;
	return NUM_PRESETS;
}

static void Color_PresetChange (menuitem_t *item)
{
	int	i = (int)item->value;

	if (i >= NUM_PRESETS)
		return;
	Cvar_SetValue ("r_saturation", color_presets[i].saturation);
	Cvar_SetValue ("r_contrast", color_presets[i].contrast);
	Cvar_SetValue ("r_brightness", color_presets[i].brightness);
	Cvar_SetValue ("r_gamma", color_presets[i].gamma);
	Menu_Rebuild (item->menu);
}

static void Color_SliderChange (menuitem_t *item)
{
	Cvar_SetValue (item->cvar, item->value);
	color_preset->value = (float)Color_Preset ();
}

static void Video_BuildColor (menu_t *menu)
{
	static const char	*preset_names[NUM_PRESETS + 2];
	static const struct
	{
		const char	*cvar, *name, *help;
		float		min, max;
	} sliders[] =
	{
		{"r_gamma",			"Gamma",				"Lights up dark places, not the bright ones", 0.5f, 2.0f},
		{"r_brightness",	"Brightness",			NULL,	0.5f, 1.5f},
		{"r_contrast",		"Contrast",				NULL,	0.5f, 1.5f},
		{"r_saturation",	"Saturation",				"0% is black and white", 0.0f, 2.0f},
	};
	menuitem_t	*item;
	float		w = menu->w, y = 6;
	int			i;

	for (i = 0; i < NUM_PRESETS; i++)
		preset_names[i] = color_presets[i].name;
	preset_names[NUM_PRESETS] = "Custom";
	preset_names[NUM_PRESETS + 1] = NULL;

	color_preset = item = Menu_Add (menu, MI_LIST, "Preset", 0, y, w, MENU_OPTION_HEIGHT);
	item->names = preset_names;
	item->value = (float)Color_Preset ();
	item->change = Color_PresetChange;
	y += 20;

	for (i = 0; i < (int)(sizeof(sliders) / sizeof(sliders[0])); i++)
	{
		item = Menu_Slider (menu, sliders[i].cvar, sliders[i].name, sliders[i].help, 0, y, w, sliders[i].min, sliders[i].max, 0.01f,
			"%.0f%%", 100);
		item->change = Color_SliderChange;
		y += 18;
	}
	y += 2;
	Menu_Slider (menu, "cl_dlight_scale", "Dynamic lights", "Of shots and explosions", 0, y, w, 0, 1, 0.01f, "%.0f%%", 100);
	y += 18;
	Menu_Slider (menu, "cl_blend_scale", "Screen flashes", "When you are hurt, or pick something up", 0, y, w, 0, 1, 0.01f, "%.0f%%", 100);
}

/*
===============================================================================

THE PAGE

===============================================================================
*/

static void Video_Tab (menuitem_t *item)
{
	menu_t	*menu = item->menu;
	int		tab = item->id;

	video_tab = tab;
	Menu_Build (menu);
	menu->cursor = tab;
}

static void Video_Build (menu_t *menu)
{
	static const char	*tabs[] = {"Screen", "Quality", "Color", NULL};
	menuitem_t			*item;
	float				y;

	Video_Modes ();
	M_Tabs (menu, tabs, video_tab, Video_Tab);
	menu->clear = (video_tab == 2);		// the colors are seen on the game
	menu->low = menu->clear ? 1.0f : 0.0f;
	menu->h = menu->clear ? 162.0f : 196.0f;

	switch (video_tab)
	{
	case 0:		Video_BuildScreen (menu); break;
	case 1:		Video_BuildQuality (menu); break;
	default:	Video_BuildColor (menu); break;
	}

	y = menu->h - MENU_HELP - 20;
	video_apply = item = Menu_Add (menu, MI_BUTTON, "Apply", menu->w * 0.5f - 124, y, 120, 19);
	item->action = Video_Apply;
	item->help = "The screen restarts, it takes a moment";
	video_undo = item = Menu_Add (menu, MI_BUTTON, "Undo", menu->w * 0.5f + 4, y, 120, 19);
	item->action = Video_Undo;
	item->help = "Forget these changes";
}

static void Video_Frame (menu_t *menu)
{
	// not on the page of the colors, which hides as little of the game as it can
	int	off = (Video_Pending () && !menu->clear) ? 0 : MIF_HIDDEN;

	video_apply->flags = off ? off : MIF_GOLD;
	video_undo->flags = off;
}

static void Video_Draw (menu_t *menu, float x, float y)
{
	if (video_tab == 2 && cls.state != ca_active)
		UI_Text (UIF_BODY, UI_TEXT, x + menu->w * 0.5f, y + menu->h - MENU_HELP - 5, UI_CENTER, ui_dim,
			"Open this page during a game to see the changes");
	else if (Video_Pending () && !menu->clear)
		UI_Text (UIF_BODY, UI_TEXT, x + menu->w * 0.5f, y + menu->h - MENU_HELP - 34, UI_CENTER, ui_gold,
			"These changes restart the screen");
}

menu_t video_menu =
{
	.title = "Video", .w = 400, .h = 196, .window = true, .tabs = 3, .split = 0.5f,
	.build = Video_Build, .frame = Video_Frame, .draw = Video_Draw, .close = Video_Close
};

// the renderer started or changed its mode (vid_dll.c, ref_gl): what the page shows is again what there is
void EXPORT VID_MenuInit (void)
{
	Video_Read (&video_now);
	video_new = video_now;
	if (video_menu.nitems)
		Menu_Rebuild (&video_menu);
}

void M_Menu_Color_f (void)
{
	video_tab = 2;
	M_PushMenu (&video_menu);
}
