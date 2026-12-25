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
// cl_ui.c -- the look of the D-Day client: painted steel, canvas, paper and stencil letters.
// The pieces cl_panel.h explains, for the game's panels and the main menu.

#include "client.h"
#include "cl_panel.h"
#include "cl_uifont.h"

const float	ui_white[4] = {0.97f, 0.95f, 0.88f, 1.0f};
const float	ui_text[4] = {0.83f, 0.81f, 0.71f, 1.0f};
const float	ui_dim[4] = {0.60f, 0.59f, 0.48f, 1.0f};
const float	ui_green[4] = {0.60f, 0.83f, 0.40f, 1.0f};
const float	ui_red[4] = {0.96f, 0.43f, 0.32f, 1.0f};
const float	ui_yellow[4] = {0.96f, 0.86f, 0.42f, 1.0f};
const float	ui_gold[4] = {0.93f, 0.72f, 0.30f, 1.0f};
const float	ui_allies[4] = {0.53f, 0.72f, 0.94f, 1.0f};
const float	ui_axis[4] = {0.86f, 0.36f, 0.28f, 1.0f};
const float	ui_ink[4] = {0.13f, 0.11f, 0.07f, 1.0f};
const float	ui_olive[4] = {0.29f, 0.31f, 0.20f, 1.0f};
const float	ui_khaki[4] = {0.76f, 0.70f, 0.50f, 1.0f};

static const float	ui_black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
static const float	ui_full[4] = {1.0f, 1.0f, 1.0f, 1.0f};

// the biggest units there are: those of a panel this high, so a small one doesn't get huge letters
#define UI_FULL_HEIGHT		272.0f

static struct
{
	qboolean	open;
	float		scale;		// pixels in a unit
	float		x, y;		// the canvas's corner, in pixels
	float		w, h;		// its size, in units
	int			sw, sh;		// the screen, in pixels
} ui;

/*
================
UI_ColorCode
================
*/
const float *UI_ColorCode (char code)
{
	switch (code)
	{
	case 'w':	return ui_white;
	case 'd':	return ui_dim;
	case 'g':	return ui_green;
	case 'r':	return ui_red;
	case 'y':	return ui_yellow;
	case 'o':	return ui_gold;
	case 'b':	return ui_allies;
	case 'a':	return ui_axis;
	}
	return ui_text;
}

/*
===============================================================================

CANVAS

===============================================================================
*/

static void UI_Open (void)
{
	// an old ref_gl.dll only has the 2D screen of gl_hudscale
	if (vre.BeginPixels)
		vre.BeginPixels (&ui.sw, &ui.sh);
	else
	{
		ui.sw = viddef.width;
		ui.sh = viddef.height;
	}
	if (ui.sw < 1)
		ui.sw = 1;
	if (ui.sh < 1)
		ui.sh = 1;
	ui.open = true;
}

float UI_Begin (float w, float h, float max)
{
	float	fit;

	UI_Open ();
	if (w < 1)
		w = 1;
	if (h < 1)
		h = 1;

	ui.scale = ui.sh * max / h;
	fit = ui.sw * 0.97f / w;
	if (ui.scale > fit)
		ui.scale = fit;
	fit = ui.sh * max / UI_FULL_HEIGHT;
	if (ui.scale > fit)
		ui.scale = fit;
	if (ui.scale < 0.25f)
		ui.scale = 0.25f;

	ui.w = w;
	ui.h = h;
	ui.x = (float)floor ((ui.sw - w * ui.scale) * 0.5f + 0.5f);
	ui.y = (float)floor ((ui.sh - h * ui.scale) * 0.5f + 0.5f);
	return ui.scale;
}

float UI_BeginScreen (float h)
{
	UI_Open ();
	ui.scale = ui.sh / ((h < 1) ? 1 : h);
	ui.x = ui.y = 0;
	ui.w = ui.sw / ui.scale;
	ui.h = h;
	return ui.scale;
}

void UI_End (void)
{
	if (!ui.open)
		return;
	ui.open = false;
	if (vre.EndPixels)
		vre.EndPixels ();
}

float UI_CanvasWidth (void)
{
	return ui.w;
}

float UI_CanvasHeight (void)
{
	return ui.h;
}

void UI_ScreenSize (int *w, int *h)
{
	*w = ui.sw;
	*h = ui.sh;
}

float UI_Scale (void)
{
	return ui.scale;
}

float UI_Pixel (void)
{
	return 1.0f / ui.scale;
}

void UI_ToCanvas (float px, float py, float *x, float *y)
{
	*x = (px - ui.x) / ui.scale;
	*y = (py - ui.y) / ui.scale;
}

void UI_ToScreen (float x, float y, float *px, float *py)
{
	*px = ui.x + x * ui.scale;
	*py = ui.y + y * ui.scale;
}

// both edges of a rectangle on whole pixels, so what touches still touches; at least one wide
static void UI_Snap (float pos, float size, float origin, int *out, int *out_size)
{
	int	a = (int)floor (origin + pos * ui.scale + 0.5f);
	int	b = (int)floor (origin + (pos + size) * ui.scale + 0.5f);

	*out = a;
	*out_size = (b > a) ? b - a : 1;
}

// units of a line that thick, in whole pixels
static float UI_Thick (float units)
{
	int	px = (int)(units * ui.scale + 0.5f);

	return (px < 1 ? 1 : px) / ui.scale;
}

/*
===============================================================================

PICTURES

===============================================================================
*/

#define MAX_UI_PICS		64
#define UI_PIC_RETRY	5000	// ms until a missing one is looked for again

typedef struct
{
	char	name[MAX_QPATH];
	int		w, h;				// -1 = missing
	uint32	time;
} uipic_t;

static uipic_t	ui_pics[MAX_UI_PICS];
static int		ui_numpics;

// the size of a picture, kept: the renderer looks for a missing one on the disk every time
static const uipic_t *UI_FindPic (const char *pic)
{
	uipic_t	*p;
	int		i;

	for (i = 0, p = ui_pics; i < ui_numpics; i++, p++)
		if (!strcmp (p->name, pic))
			break;
	if (i == ui_numpics)
	{
		if (strlen (pic) >= sizeof(p->name) - 10)
			return NULL;
		// the panels only have a few; a game that sends many loses the last ones kept
		if (ui_numpics < MAX_UI_PICS)
			ui_numpics++;
		else
			p--;
		strcpy (p->name, pic);
		p->w = p->h = 0;
	}

	if (!p->w || (p->w < 0 && (uint32)(cls.realtime - p->time) > UI_PIC_RETRY))
	{
		re.DrawGetPicSize (&p->w, &p->h, p->name);
		p->time = cls.realtime;
		if (p->w <= 0 || p->h <= 0)
			p->w = p->h = -1;
	}
	return (p->w > 0) ? p : NULL;
}

void UI_PicRegion (float x, float y, float w, float h, float s1, float t1, float s2, float t2,
	const float *rgba, const char *pic)
{
	const uipic_t	*p = UI_FindPic (pic);
	int				px, py, pw, ph;

	if (!p || !vre.DrawPicRegion || w <= 0 || h <= 0)
		return;
	UI_Snap (x, w, ui.x, &px, &pw);
	UI_Snap (y, h, ui.y, &py, &ph);
	vre.DrawPicRegion ((float)px, (float)py, (float)pw, (float)ph, s1, t1, s2, t2, rgba, (char *)p->name);
}

qboolean UI_Pic (float x, float y, float w, float h, const float *rgba, const char *pic)
{
	if (!vre.DrawPicRegion || !UI_FindPic (pic))
		return false;
	UI_PicRegion (x, y, w, h, 0, 0, 1, 1, rgba ? rgba : ui_full, pic);
	return true;
}

#define UI_ART(n)	"/pics/ui/" n ".png"

// a texture repeated every size units, always from the canvas's corner
static qboolean UI_Tile (float x, float y, float w, float h, float size, const float *rgba, const char *pic)
{
	if (!vre.DrawPicRegion || !UI_FindPic (pic))
		return false;
	UI_PicRegion (x, y, w, h, x / size, y / size, (x + w) / size, (y + h) / size, rgba, pic);
	return true;
}

// a picture with borders: its outer quarters are the corners, corner units big, the rest stretches
static qboolean UI_Nine (float x, float y, float w, float h, float corner, const float *rgba, const char *pic)
{
	static const float	cut[4] = {0.0f, 0.25f, 0.75f, 1.0f};
	float				xs[4], ys[4];
	int					i, j;

	if (!vre.DrawPicRegion || !UI_FindPic (pic))
		return false;
	if (corner > w * 0.5f)
		corner = w * 0.5f;
	if (corner > h * 0.5f)
		corner = h * 0.5f;
	xs[0] = x;
	xs[1] = x + corner;
	xs[2] = x + w - corner;
	xs[3] = x + w;
	ys[0] = y;
	ys[1] = y + corner;
	ys[2] = y + h - corner;
	ys[3] = y + h;
	for (j = 0; j < 3; j++)
		for (i = 0; i < 3; i++)
			if (xs[i + 1] - xs[i] > 0.01f && ys[j + 1] - ys[j] > 0.01f)
				UI_PicRegion (xs[i], ys[j], xs[i + 1] - xs[i], ys[j + 1] - ys[j],
					cut[i], cut[j], cut[i + 1], cut[j + 1], rgba, pic);
	return true;
}

/*
================
UI_Fill
================
*/
void UI_Fill (float x, float y, float w, float h, const float *top, const float *bottom)
{
	int	px, py, pw, ph;

	if (w <= 0 || h <= 0)
		return;
	UI_Snap (x, w, ui.x, &px, &pw);
	UI_Snap (y, h, ui.y, &py, &ph);
	if (vre.DrawFillRGBA)
		vre.DrawFillRGBA (px, py, pw, ph, top, bottom);
	else if (top[3] > 0.5f)
		re.DrawFill (px, py, pw, ph, (top[0] + top[1] + top[2] > 1.2f) ? 10 : 0);
}

void UI_Border (float x, float y, float w, float h, float t, const float *rgba)
{
	t = UI_Thick (t);
	UI_Fill (x, y, w, t, rgba, NULL);
	UI_Fill (x, y + h - t, w, t, rgba, NULL);
	UI_Fill (x, y + t, t, h - 2 * t, rgba, NULL);
	UI_Fill (x + w - t, y + t, t, h - 2 * t, rgba, NULL);
}

static const float *UI_Mul (const float *rgba, float k, float alpha)
{
	static float	out[8][4];
	static int		next;
	float			*c = out[next++ & 7];
	int				i;

	for (i = 0; i < 3; i++)
	{
		c[i] = rgba[i] * k;
		if (c[i] > 1)
			c[i] = 1;
	}
	c[3] = rgba[3] * alpha;
	return c;
}

/*
===============================================================================

LETTERS

===============================================================================
*/

static const struct
{
	const uifontsize_t	*sizes;
	int					num;
	const char			*pic;
} ui_fonts[UIF_COUNT] =
{
	{uifont_body, sizeof(uifont_body) / sizeof(uifont_body[0]), UI_ART ("font_body")},
	{uifont_bold, sizeof(uifont_bold) / sizeof(uifont_bold[0]), UI_ART ("font_bold")},
	{uifont_stencil, sizeof(uifont_stencil) / sizeof(uifont_stencil[0]), UI_ART ("font_stencil")}
};

typedef struct
{
	const uifontsize_t	*size;		// NULL: the font is missing, conchars instead
	float				zoom;		// pixels of the screen in one of the font's
	const char			*pic;
} uiletters_t;

// the letters for that many units: the size drawn for those pixels, or the one below, as it is; what
// has no such size is stretched
static uiletters_t UI_Letters (int font, float units)
{
	uiletters_t			l;
	const uifontsize_t	*s;
	float				want = units * ui.scale;
	int					i;

	if (font < 0 || font >= UIF_COUNT)
		font = UIF_BODY;
	l.pic = ui_fonts[font].pic;
	l.size = NULL;
	l.zoom = want / 8;
	if (!vre.DrawPicRegion || !UI_FindPic (l.pic))
		return l;

	s = ui_fonts[font].sizes;
	for (i = ui_fonts[font].num - 1; i > 0; i--)
		if (s[i].px <= want + 0.5f)
			break;
	l.size = &s[i];
	l.zoom = 1;
	// a title between two sizes comes from the nearest; text stays sharp instead
	if (font == UIF_STENCIL)
	{
		if (i + 1 < ui_fonts[font].num && want > (s[i].px + s[i + 1].px) * 0.5f)
			l.size = &s[i + 1];
		if (fabs (want - l.size->px) > 0.04f * l.size->px)
			l.zoom = want / l.size->px;
	}
	else if (want < s[0].px - 2 || want > s[ui_fonts[font].num - 1].px * 1.08f)
		l.zoom = want / l.size->px;
	return l;
}

// the letter for a character: names bring conchars' colored half and its own symbols
static int UI_Char (int c)
{
	static const char	low[33] = "................[]0123456789.<->";

	c &= 127;
	if (c < 32)
		c = low[c];
	return (c == 127) ? '-' : c;
}

static const uiglyph_t *UI_Glyph (const uifontsize_t *s, int c)
{
	return (c >= UIFONT_FIRST && c <= UIFONT_LAST) ? &s->glyphs[c - UIFONT_FIRST] : NULL;
}

// after two or more spaces the pen goes to the column of the character, all as wide as a digit: the
// game lines up its lists with spaces ("%-16s%4i"), and these letters aren't all the same width.
// i: the first character after them. Pixels of the font from the start of the line.
static float UI_Column (const uifontsize_t *s, const char *text, int i, float pen)
{
	float	column;

	if (i < 2 || text[i] == ' ' || text[i - 1] != ' ' || text[i - 2] != ' ')
		return pen;
	column = (float)i * UI_Glyph (s, '0')->advance;
	return (column > pen) ? column : pen;
}

// the width of the first len characters, in pixels
static float UI_PixelWidth (const uiletters_t *l, const char *text, int len)
{
	const uiglyph_t	*g;
	float			pen = 0;
	int				i;

	if (!l->size)
	{
		for (i = 0; i < len && text[i]; i++)
			pen += 8 * 0.8f;
		return pen * l->zoom;
	}
	for (i = 0; i < len && text[i]; i++)
	{
		pen = UI_Column (l->size, text, i, pen);
		g = UI_Glyph (l->size, UI_Char (text[i]));
		pen += g ? g->advance : l->size->space;
	}
	return pen * l->zoom;
}

static float UI_CapPixels (int font, float units)
{
	const uifontsize_t	*s;

	if (font < 0 || font >= UIF_COUNT)
		font = UIF_BODY;
	// the biggest has the least rounding
	s = &ui_fonts[font].sizes[ui_fonts[font].num - 1];
	return units * ui.scale * s->cap / s->px;
}

// len characters from the pixel x, their baseline at the pixel base. The high half of the characters
// (conchars' colored letters in names, the keys in the game's panels) stands out in another color.
static void UI_DrawLetters (const uiletters_t *l, float x, float base, const char *text, int len, const float *rgba)
{
	const uiglyph_t	*g;
	const char		*pic = l->size ? l->pic : "conchars";
	float			z = l->zoom, s1, t1;
	const float		*color, *other = rgba;
	static const float	other_ink[4] = {0.58f, 0.17f, 0.05f, 1.0f};
	float			left;
	int				c, i;

	if (!vre.DrawPicRegion)
		return;
	if (rgba[0] + rgba[1] + rgba[2] > 0.9f)
		other = ui_gold;
	else if (rgba[0] > 0.01f)
		other = other_ink;		// on paper; a shadow stays black
	x = (float)floor (x + 0.5f);
	base = (float)floor (base + 0.5f);
	left = x;

	for (i = 0; i < len && text[i]; i++)
	{
		color = (text[i] & 128) ? other : rgba;
		if (!l->size)
		{
			c = text[i] & 127;
			s1 = (c & 15) * 0.0625f;
			t1 = (c >> 4) * 0.0625f;
			vre.DrawPicRegion (x, base - 7 * z, 8 * z, 8 * z, s1, t1, s1 + 0.0625f, t1 + 0.0625f, color, (char *)"conchars");
			x += 8 * 0.8f * z;
			continue;
		}
		x = left + UI_Column (l->size, text, i, (x - left) / z) * z;
		c = UI_Char (text[i]);
		if ((g = UI_Glyph (l->size, c)) == NULL)
		{
			x += l->size->space * z;
			continue;
		}
		if (g->w > 0)
			vre.DrawPicRegion (x + g->xoff * z, base - l->size->base * z, g->w * z, l->size->cell * z,
				(float)g->x / UIFONT_ATLAS, (float)g->y / UIFONT_ATLAS,
				(float)(g->x + g->w) / UIFONT_ATLAS, (float)(g->y + l->size->cell) / UIFONT_ATLAS,
				color, (char *)UI_FindPic (pic)->name);
		x += g->advance * z;
	}
}

// the same with its shadow; ink on paper has none
static void UI_DrawLine (const uiletters_t *l, float x, float base, const char *text, int len, const float *rgba)
{
	float	shadow[4] = {0.0f, 0.0f, 0.0f, 0.75f};
	int		drop;

	if (rgba[0] + rgba[1] + rgba[2] > 0.9f)
	{
		shadow[3] *= rgba[3];
		drop = l->size ? (int)(l->size->px * l->zoom / 18 + 0.5f) : 1;
		if (drop < 1)
			drop = 1;
		UI_DrawLetters (l, x + drop, base + drop, text, len, shadow);
	}
	UI_DrawLetters (l, x, base, text, len, rgba);
}

float UI_TextWidth (int font, float size, const char *text)
{
	uiletters_t	l = UI_Letters (font, size);

	return UI_PixelWidth (&l, text, (int)strlen (text)) / ui.scale;
}

float UI_CapHeight (int font, float size)
{
	return UI_CapPixels (font, size) / ui.scale;
}

void UI_Text (int font, float size, float x, float y, int align, const float *rgba, const char *text)
{
	uiletters_t	l = UI_Letters (font, size);
	int			len = (int)strlen (text);
	float		px = ui.x + x * ui.scale;

	if (align == UI_CENTER)
		px -= UI_PixelWidth (&l, text, len) * 0.5f;
	else if (align == UI_RIGHT)
		px -= UI_PixelWidth (&l, text, len);
	UI_DrawLine (&l, px, ui.y + y * ui.scale + UI_CapPixels (font, size), text, len, rgba);
}

void UI_TextFit (int font, float size, float x, float y, int align, float w, const float *rgba, const char *text)
{
	char	cut[256];
	float	width = UI_TextWidth (font, size, text), small;
	int		len;

	if (width > w)
	{
		// up to a quarter smaller, in the middle of the same line
		// (the letters come in steps: the first one that would fit may be a pixel too wide)
		small = size * w / width;
		while (small > size * 0.74f && UI_TextWidth (font, small, text) > w)
			small *= 0.95f;
		if (small < size * 0.74f)
			small = size * 0.74f;
		y += (UI_CapHeight (font, size) - UI_CapHeight (font, small)) * 0.5f;
		size = small;
		if (UI_TextWidth (font, size, text) > w)
		{
			Q_strncpy (cut, text, sizeof(cut) - 3);
			for (len = (int)strlen (cut); len > 0; len--)
			{
				strcpy (cut + len, "..");
				if (UI_TextWidth (font, size, cut) <= w)
					break;
			}
			text = cut;
		}
	}
	UI_Text (font, size, x, y, align, rgba, text);
}

float UI_Paragraph (int font, float size, float x, float y, float w, float line, const float *rgba, const char *text)
{
	uiletters_t	l = UI_Letters (font, size);
	float		max = w * ui.scale, top = y;
	int			len, fit, next;

	while (*text)
	{
		// as many words as fit; a word longer than the line is cut
		for (len = fit = 0; text[len] && text[len] != '\n'; len++)
		{
			if (text[len] == ' ')
				fit = len;
			if (len && UI_PixelWidth (&l, text, len + 1) > max)
				break;
		}
		next = len;
		if (text[len] == '\n')
			next++;
		else if (text[len] && fit)
		{
			len = fit;
			next = fit + 1;
		}
		if (rgba && y < ui.h)
			UI_DrawLine (&l, ui.x + x * ui.scale, ui.y + y * ui.scale + UI_CapPixels (font, size), text, len, rgba);
		y += line;
		text += next;
	}
	return y - top;
}

/*
===============================================================================

ELEMENTS

===============================================================================
*/

// a raised plate of painted steel, tinted
static void UI_Plate (float x, float y, float w, float h, const float *rgba)
{
	if (UI_Nine (x, y, w, h, 4, rgba, UI_ART ("plate")))
		return;
	UI_Fill (x, y, w, h, UI_Mul (rgba, 1.0f, 1.0f), UI_Mul (rgba, 0.75f, 1.0f));
	UI_Border (x, y, w, h, 0, ui_black);
}

// the colors of a plate and its text in a state
static const float *UI_StatePlate (int state)
{
	static const float	normal[4] = {0.42f, 0.44f, 0.29f, 1.0f};
	static const float	hover[4] = {0.60f, 0.61f, 0.41f, 1.0f};
	static const float	pressed[4] = {0.34f, 0.35f, 0.23f, 1.0f};
	static const float	disabled[4] = {0.27f, 0.28f, 0.20f, 0.75f};
	static const float	active[4] = {0.86f, 0.77f, 0.52f, 1.0f};

	if (state & UIS_DISABLED)
		return disabled;
	if (state & UIS_PRESSED)
		return pressed;
	if (state & UIS_ACTIVE)
		return active;
	if (state & (UIS_HOVER | UIS_SELECTED))
		return hover;
	return normal;
}

static const float *UI_StateText (int state)
{
	if (state & UIS_DISABLED)
		return ui_dim;
	if (state & UIS_PRESSED)
		return ui_white;
	if (state & UIS_ACTIVE)
		return ui_ink;
	if (state & UIS_GOLD)
		return ui_gold;
	if (state & (UIS_HOVER | UIS_SELECTED))
		return ui_white;
	return ui_text;
}

// around what the keys chose
static void UI_Selection (float x, float y, float w, float h, int state)
{
	if (state & UIS_SELECTED)
		UI_Border (x, y, w, h, 0.75f, ui_gold);
}

void UI_Inset (float x, float y, float w, float h)
{
	static const float	back[4] = {0.0f, 0.0f, 0.0f, 0.34f};
	static const float	light[4] = {1.0f, 1.0f, 0.85f, 0.10f};
	static const float	dark[4] = {0.0f, 0.0f, 0.0f, 0.55f};
	float				t = UI_Thick (0.4f);

	UI_Fill (x, y, w, h, back, NULL);
	UI_Nine (x, y, w, h, 6, ui_full, UI_ART ("inset"));
	UI_Fill (x, y, w, t, dark, NULL);
	UI_Fill (x, y, t, h, dark, NULL);
	UI_Fill (x, y + h - t, w, t, light, NULL);
	UI_Fill (x + w - t, y, t, h, light, NULL);
}

void UI_Photo (float x, float y, float w, float h, qboolean lit)
{
	static const float	sheet[4] = {0.70f, 0.71f, 0.68f, 1.0f};
	static const float	sheet_lit[4] = {0.86f, 0.86f, 0.82f, 1.0f};
	static const float	flat[4] = {0.56f, 0.53f, 0.41f, 1.0f};

	if (!UI_Tile (x, y, w, h, 128, lit ? sheet_lit : sheet, UI_ART ("paper")))
		UI_Fill (x, y, w, h, flat, NULL);
	UI_Nine (x, y, w, h, 7, ui_full, UI_ART ("inset"));
	UI_Border (x, y, w, h, 0, UI_Mul (ui_black, 1.0f, 0.7f));
}

void UI_Line (float x, float y, float w)
{
	static const float	light[4] = {1.0f, 1.0f, 0.85f, 0.14f};
	static const float	dark[4] = {0.0f, 0.0f, 0.0f, 0.55f};
	float				t = UI_Thick (0.4f);

	UI_Fill (x, y, w, t, dark, NULL);
	UI_Fill (x, y + t, w, t, light, NULL);
}

#define UI_CLOSE	13

void UI_CloseRect (float x, float y, float w, float tabs, float *cx, float *cy, float *size)
{
	*cx = x + w - UI_CLOSE + 1;
	*cy = y - tabs - 19;
	*size = UI_CLOSE;
}

void UI_CloseButton (float x, float y, float size, int state)
{
	uiletters_t	l = UI_Letters (UIF_BOLD, UI_TEXT + 1);
	float		cap = UI_CapHeight (UIF_BOLD, UI_TEXT + 1);

	UI_Plate (x, y, size, size, UI_StatePlate (state));
	UI_DrawLine (&l, ui.x + (x + size * 0.5f) * ui.scale - UI_PixelWidth (&l, "X", 1) * 0.5f,
		ui.y + (y + (size + cap) * 0.5f) * ui.scale, "X", 1, UI_StateText (state));
	UI_Selection (x, y, size, size, state);
}

void UI_Window (float x, float y, float w, float h, float tabs, const char *title, const char *right)
{
	static const float	shadow[4] = {1.0f, 1.0f, 1.0f, 0.8f};
	static const float	inside[4] = {0.62f, 0.63f, 0.50f, 1.0f};
	static const float	inside_flat[4] = {0.13f, 0.14f, 0.095f, 1.0f};
	static const float	light[4] = {1.0f, 1.0f, 0.85f, 0.25f};
	static const float	dark[4] = {0.0f, 0.0f, 0.0f, 0.45f};
	float	ox = x - UI_WINDOW_SIDE, oy = y - UI_WINDOW_TOP - tabs;
	float	ow = w + 2 * UI_WINDOW_SIDE, oh = h + UI_WINDOW_TOP + tabs + UI_WINDOW_BOTTOM;
	float	t = UI_Thick (0.5f), room, rw;

	UI_Nine (ox - 9, oy - 7, ow + 18, oh + 18, 18, shadow, UI_ART ("shadow"));

	// the steel, lit from above
	if (!UI_Tile (ox, oy, ow, oh, 160, ui_full, UI_ART ("steel")))
		UI_Fill (ox, oy, ow, oh, ui_olive, UI_Mul (ui_olive, 0.8f, 1.0f));
	UI_Fill (ox, oy, ow, t, light, NULL);
	UI_Fill (ox, oy, t, oh, light, NULL);
	UI_Fill (ox, oy + oh - t, ow, t, dark, NULL);
	UI_Fill (ox + ow - t, oy, t, oh, dark, NULL);
	UI_Nine (ox, oy, ow, oh, 32, ui_full, UI_ART ("wear"));
	UI_Border (ox - UI_Pixel (), oy - UI_Pixel (), ow + 2 * UI_Pixel (), oh + 2 * UI_Pixel (), 0, ui_black);

	// the title, painted with a stencil
	rw = (right && right[0]) ? UI_TextWidth (UIF_BOLD, UI_TEXT, right) : 0;
	if (rw > w * 0.45f)
		rw = w * 0.45f;
	room = w - rw - 8 - UI_CLOSE;
	if (title && title[0])
		UI_TextFit (UIF_STENCIL, UI_TITLE, x + 2, y - tabs - 19.5f, UI_LEFT, room, ui_khaki, title);
	if (rw)
		UI_TextFit (UIF_BOLD, UI_TEXT, x + w - UI_CLOSE - 5, y - tabs - 16.5f, UI_RIGHT, rw + 0.5f, ui_gold, right);

	// what is inside: canvas in a sunken box
	if (!UI_Tile (x - 4, y - 3, w + 8, h + 7, 128, inside, UI_ART ("canvas")))
		UI_Fill (x - 4, y - 3, w + 8, h + 7, inside_flat, NULL);
	UI_Inset (x - 4, y - 3, w + 8, h + 7);
}

void UI_Tab (float x, float y, float w, float h, int state, const char *text)
{
	static const float	open[4] = {0.62f, 0.63f, 0.50f, 1.0f};
	static const float	open_flat[4] = {0.13f, 0.14f, 0.095f, 1.0f};
	const float			*color;
	float				cap = UI_CapHeight (UIF_BOLD, UI_TEXT);

	if (state & UIS_ACTIVE)
	{
		// the same canvas as the content, as if they were one
		if (!UI_Tile (x, y, w, h - 2, 128, open, UI_ART ("canvas")))
			UI_Fill (x, y, w, h - 2, open_flat, NULL);
		UI_Fill (x, y, w, 1.5f, ui_khaki, NULL);
		color = ui_white;
	}
	else
	{
		UI_Plate (x, y + 1, w, h - 3, UI_StatePlate (state & ~(UIS_ACTIVE | UIS_SELECTED)));
		color = UI_StateText (state & ~UIS_ACTIVE);
	}
	if (state & UIS_GOLD)
		color = ui_gold;
	UI_TextFit (UIF_BOLD, UI_TEXT, x + w * 0.5f, y + (h - 1 - cap) * 0.5f, UI_CENTER, w - 5, color, text);
	UI_Selection (x, y, w, h - 2, state);
}

void UI_Button (float x, float y, float w, float h, int state, const char *text)
{
	float	cap = UI_CapHeight (UIF_BOLD, UI_TEXT);
	float	push = (state & UIS_PRESSED) ? UI_Pixel () : 0;

	UI_Plate (x, y, w, h, UI_StatePlate (state));
	UI_TextFit (UIF_BOLD, UI_TEXT, x + w * 0.5f + push, y + (h - cap) * 0.5f + push, UI_CENTER, w - 6,
		UI_StateText (state), text);
	UI_Selection (x, y, w, h, state);
}

void UI_Row (float x, float y, float w, float h, int state, const char *text, const char *right)
{
	static const float	normal[4] = {0.0f, 0.0f, 0.0f, 0.22f};
	static const float	hover[4] = {0.80f, 0.76f, 0.52f, 0.22f};
	static const float	active[4] = {0.76f, 0.66f, 0.38f, 0.30f};
	float				cap = UI_CapHeight (UIF_BODY, UI_TEXT), rw = 0;
	const float			*color = ui_text;

	if (state & UIS_DISABLED)
		color = ui_dim;
	else if (state & UIS_GOLD)
		color = ui_gold;
	else if (state & (UIS_ACTIVE | UIS_HOVER | UIS_SELECTED))
		color = ui_white;

	UI_Fill (x, y, w, h, (state & UIS_ACTIVE) ? active : normal, NULL);
	if ((state & (UIS_HOVER | UIS_SELECTED | UIS_PRESSED)) && !(state & UIS_DISABLED))
		UI_Fill (x, y, w, h, hover, NULL);
	if (state & (UIS_ACTIVE | UIS_SELECTED))
		UI_Fill (x, y, 2, h, ui_gold, NULL);
	if (right && right[0])
	{
		rw = UI_TextWidth (UIF_BODY, UI_TEXT, right) + 8;
		UI_Text (UIF_BODY, UI_TEXT, x + w - 6, y + (h - cap) * 0.5f, UI_RIGHT, color, right);
	}
	UI_TextFit (UIF_BODY, UI_TEXT, x + 7, y + (h - cap) * 0.5f, UI_LEFT, w - 13 - rw, color, text);
	UI_Selection (x, y, w, h, state);
}

void UI_Card (float x, float y, float w, float h, int state)
{
	static const float	plate[4] = {0.40f, 0.42f, 0.28f, 1.0f};
	static const float	lit[4] = {0.55f, 0.56f, 0.38f, 1.0f};
	static const float	off[4] = {0.25f, 0.26f, 0.19f, 0.8f};

	UI_Plate (x, y, w, h, (state & UIS_DISABLED) ? off
		: (state & (UIS_HOVER | UIS_SELECTED | UIS_ACTIVE)) ? lit : plate);
	if (state & UIS_ACTIVE)
		UI_Border (x, y, w, h, 1, ui_khaki);
	UI_Selection (x, y, w, h, state);
}

void UI_Bar (float x, float y, float w, float h, float value, const float *rgba)
{
	float	t = UI_Thick (0.5f);

	value = (value < 0) ? 0 : (value > 1) ? 1 : value;
	UI_Inset (x, y, w, h);
	if (value > 0)
		UI_Fill (x + t, y + t, (w - 2 * t) * value, h - 2 * t, rgba, UI_Mul (rgba, 0.62f, 1.0f));
}

void UI_Slider (float x, float y, float w, float h, float value, int state)
{
	float	knob = h * 0.6f, pos;

	value = (value < 0) ? 0 : (value > 1) ? 1 : value;
	pos = x + (w - knob) * value;
	UI_Inset (x, y + h * 0.5f - 2, w, 4);
	if (!(state & UIS_DISABLED))
		UI_Fill (x + 1, y + h * 0.5f - 1, pos - x, 2, ui_khaki, NULL);
	UI_Plate (pos, y, knob, h, UI_StatePlate (state | ((state & UIS_DISABLED) ? 0 : UIS_ACTIVE)));
	UI_Selection (pos, y, knob, h, state);
}

void UI_Check (float x, float y, float size, qboolean on, int state)
{
	UI_Inset (x, y, size, size);
	if (state & (UIS_HOVER | UIS_SELECTED))
		UI_Border (x, y, size, size, 0, ui_gold);
	if (on)
		UI_Fill (x + size * 0.22f, y + size * 0.22f, size * 0.56f, size * 0.56f,
			(state & UIS_DISABLED) ? ui_dim : ui_gold, NULL);
}

/*
================
UI_Tooltip
================
*/
void UI_Tooltip (float ax, float ay, float aw, float ah, const char *text)
{
	static const float	paper_flat[4] = {0.83f, 0.77f, 0.60f, 1.0f};
	static const float	shadow[4] = {1.0f, 1.0f, 1.0f, 0.7f};
	const char			*rest = strchr (text, '\n');
	char				title[128];
	float				x, y, w, h, tw, left, top, right, bottom;
	const float			pad = 7, max = 176, line = 10.5f;
	int					len;

	if (!text[0])
		return;

	// the first line of several is what it is about
	title[0] = 0;
	if (rest && rest[1])
	{
		len = (int)(rest - text);
		if (len > (int)sizeof(title) - 1)
			len = sizeof(title) - 1;
		memcpy (title, text, len);
		title[len] = 0;
		text = rest + 1;
	}

	// as wide as its longest line
	w = title[0] ? UI_TextWidth (UIF_BOLD, UI_TEXT, title) : 0;
	{
		const char	*p, *end;
		char		one[256];

		for (p = text; *p; p = *end ? end + 1 : end)
		{
			end = strchr (p, '\n');
			if (!end)
				end = p + strlen (p);
			len = (int)(end - p);
			if (len > (int)sizeof(one) - 1)
				len = sizeof(one) - 1;
			memcpy (one, p, len);
			one[len] = 0;
			tw = UI_TextWidth (UIF_BODY, UI_TEXT, one);
			if (w < tw)
				w = tw;
		}
	}
	w += 0.5f;
	if (w > max)
		w = max;

	h = (title[0] ? UI_Paragraph (UIF_BOLD, UI_TEXT, 0, 0, w, line, NULL, title) + 2 : 0)
		+ UI_Paragraph (UIF_BODY, UI_TEXT, 0, 0, w, line, NULL, text) - line + 8;

	// under the box, or over it, inside the screen
	UI_ToCanvas (0, 0, &left, &top);
	UI_ToCanvas ((float)ui.sw, (float)ui.sh, &right, &bottom);
	// (of a wide row at its left: the numbers and buttons of the next ones are at the right)
	x = (aw > 200) ? ax + 40 : ax + aw * 0.5f - 10;
	y = ay + ah + 4;
	if (y + h + 2 * pad > bottom - 3)
		y = ay - h - 2 * pad - 4;
	if (x + w + 2 * pad > right - 3)
		x = right - 3 - w - 2 * pad;
	if (x < left + 3)
		x = left + 3;
	if (y < top + 3)
		y = top + 3;

	UI_Nine (x - 5, y - 4, w + 2 * pad + 10, h + 2 * pad + 10, 9, shadow, UI_ART ("shadow"));
	if (!UI_Tile (x, y, w + 2 * pad, h + 2 * pad, 128, ui_full, UI_ART ("paper")))
		UI_Fill (x, y, w + 2 * pad, h + 2 * pad, paper_flat, NULL);
	UI_Border (x, y, w + 2 * pad, h + 2 * pad, 0, UI_Mul (ui_ink, 1.0f, 0.55f));
	y += pad;
	if (title[0])
		y += UI_Paragraph (UIF_BOLD, UI_TEXT, x + pad, y, w, line, ui_ink, title) + 2;
	UI_Paragraph (UIF_BODY, UI_TEXT, x + pad, y, w, line, ui_ink, text);
}

/*
================
UI_Notice
================
*/
void UI_Notice (float y, const char *text)
{
	static const float	paper_flat[4] = {0.83f, 0.77f, 0.60f, 1.0f};
	static const float	shadow[4] = {1.0f, 1.0f, 1.0f, 0.7f};
	char				line[256];
	const char			*p, *end;
	float				w = 0, h, x, one, left, bottom;
	int					len, lines = 0;

	for (p = text; *p; p = *end ? end + 1 : end)
	{
		end = strchr (p, '\n');
		if (!end)
			end = p + strlen (p);
		len = (int)(end - p);
		if (!len)
			continue;
		if (len > (int)sizeof(line) - 1)
			len = sizeof(line) - 1;
		memcpy (line, p, len);
		line[len] = 0;
		one = UI_TextWidth (UIF_BOLD, UI_TEXT, line);
		if (w < one)
			w = one;
		lines++;
	}
	if (!lines)
		return;

	if (w > ui.w - 24)
		w = ui.w - 24;
	h = lines * 11 + 8.0f;
	x = (ui.w - w) * 0.5f;
	UI_ToCanvas (0, (float)ui.sh, &left, &bottom);
	if (y + h > bottom - 2)
		y = bottom - 2 - h;

	UI_Nine (x - 17, y - 4, w + 34, h + 10, 9, shadow, UI_ART ("shadow"));
	if (!UI_Tile (x - 12, y, w + 24, h, 128, ui_full, UI_ART ("paper")))
		UI_Fill (x - 12, y, w + 24, h, paper_flat, NULL);
	UI_Border (x - 12, y, w + 24, h, 0, UI_Mul (ui_ink, 1.0f, 0.55f));
	y += 5.5f;
	for (p = text; *p; p = *end ? end + 1 : end)
	{
		end = strchr (p, '\n');
		if (!end)
			end = p + strlen (p);
		len = (int)(end - p);
		if (!len)
			continue;
		if (len > (int)sizeof(line) - 1)
			len = sizeof(line) - 1;
		memcpy (line, p, len);
		line[len] = 0;
		UI_TextFit (UIF_BOLD, UI_TEXT, ui.w * 0.5f, y, UI_CENTER, w + 1, ui_ink, line);
		y += 11;
	}
}

/*
================
UI_Pointer
================
*/
static const char *ui_arrow[] =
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

void UI_Pointer (float px, float py)
{
	const char	*row;
	int			r, c, end, x = (int)px, y = (int)py, k = ui.sh / 480;
	float		size;

	// a 26th of the screen high
	size = ui.sh / 26.0f;
	if (size < 22)
		size = 22;
	if (vre.DrawPicRegion && UI_FindPic (UI_ART ("pointer")))
	{
		// its tip is at 4/64 of the picture
		vre.DrawPicRegion ((float)floor (px - size / 16 + 0.5f), (float)floor (py - size / 16 + 0.5f), size, size,
			0, 0, 1, 1, ui_full, (char *)UI_FindPic (UI_ART ("pointer"))->name);
		return;
	}

	if (!vre.DrawFillRGBA)
		return;
	if (k < 1)
		k = 1;
	for (r = 0; r < (int)(sizeof(ui_arrow) / sizeof(ui_arrow[0])); r++)
	{
		row = ui_arrow[r];
		for (c = 0; row[c]; c = end)
		{
			for (end = c + 1; row[end] == row[c]; end++)
				;
			if (row[c] != ' ')
				vre.DrawFillRGBA (x + c * k, y + r * k, (end - c) * k, k, (row[c] == '#') ? ui_black : ui_khaki, NULL);
		}
	}
}

/*
===============================================================================

MODELS

===============================================================================
*/

#define UI_MODEL_FOV		30
#define UI_MODEL_TURN		0.045f	// degrees per ms
#define MAX_UI_MODELS		48

typedef struct
{
	char		path[MAX_QPATH];
	qboolean	valid;
	uint32		time;			// when it was looked for
	vec3_t		center, half;	// of frame 0
} uimodel_t;

static uimodel_t	ui_models[MAX_UI_MODELS];
static int			ui_nextmodel, ui_nummodels;

extern float CalcFov (float fov_x, int width, int height);

static float	ui_model_yaw = -1;

// the models that are drawn from here on stay at that angle; -1 = they turn
void UI_SetModelYaw (float yaw)
{
	ui_model_yaw = yaw;
}

float UI_ModelYaw (void)
{
	if (ui_model_yaw >= 0)
		return ui_model_yaw;
	return anglemod (cls.realtime * UI_MODEL_TURN);
}

#define UI_MODEL_SWAY		32		// degrees each way of what is long, a rifle: end on it is nothing
#define UI_BODY_TURN		48		// a soldier, from facing us: his rifle is seen from its side...
#define UI_BODY_SWAY		26		// ...and he moves this much each way
#define UI_BODY_FRAMES		40		// of standing, in the models of the players
#define UI_MODEL_PITCH		9		// the view looks down on the models

// center and half size of the first frame of an md2, which is checked: the file is anybody's
static void UI_ReadBounds (uimodel_t *m)
{
	byte			*buf = NULL;
	dmdl_t			*hdr;
	daliasframe_t	*frame;
	int				len, ofs, num_xyz, i, j;
	float			v, scale[3], translate[3], mins[3], maxs[3];

	m->valid = false;
	m->time = cls.realtime;
	len = FS_LoadFile (m->path, (void **)&buf);
	if (!buf)
		return;

	hdr = (dmdl_t *)buf;
	if (len >= (int)sizeof(dmdl_t) && LittleLong (hdr->ident) == IDALIASHEADER && LittleLong (hdr->version) == ALIAS_VERSION)
	{
		ofs = (int)LittleLong (hdr->ofs_frames);
		num_xyz = LittleLong (hdr->num_xyz);
		if (LittleLong (hdr->num_frames) > 0 && num_xyz > 0 && num_xyz <= MAX_VERTS && ofs > 0 && ofs < len
			&& (int)sizeof(daliasframe_t) + (num_xyz - 1) * (int)sizeof(dtrivertx_t) <= len - ofs)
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
				for (j = 0; j < 3; j++)
				{
					v = frame->verts[i].v[j] * scale[j] + translate[j];
					if (v < mins[j])
						mins[j] = v;
					if (v > maxs[j])
						maxs[j] = v;
				}
			m->valid = true;
			for (j = 0; j < 3; j++)
			{
				m->center[j] = (mins[j] + maxs[j]) * 0.5f;
				m->half[j] = (maxs[j] - mins[j]) * 0.5f;
				if (!(m->half[j] >= 0 && m->half[j] < 100000))
					m->valid = false;
			}
		}
	}
	FS_FreeFile (buf);
}

static const uimodel_t *UI_FindModel (const char *path)
{
	uimodel_t	*m;
	int			i;

	for (i = 0, m = ui_models; i < ui_nummodels; i++, m++)
		if (!strcmp (m->path, path))
			break;
	if (i == ui_nummodels)
	{
		if (strlen (path) >= sizeof(m->path))
			return NULL;
		if (ui_nummodels < MAX_UI_MODELS)
			ui_nummodels++;
		else
		{
			m = &ui_models[ui_nextmodel];
			ui_nextmodel = (ui_nextmodel + 1) % MAX_UI_MODELS;
		}
		strcpy (m->path, path);
		UI_ReadBounds (m);
	}
	else if (!m->valid && (uint32)(cls.realtime - m->time) > UI_PIC_RETRY * 4)
		UI_ReadBounds (m);
	return m->valid ? m : NULL;
}

// body: a player, with what he has in his hands ("" = nothing), breathing and facing who looks at him
static qboolean UI_DrawModel (float x, float y, float w, float h, const char *model, const char *skin, qboolean body,
	const char *hands, float yaw)
{
	const uimodel_t	*m;
	struct model_s	*handle;
	refdef_t		refdef;
	entity_t		ents[2], *ent = &ents[0];
	char			name[MAX_QPATH];
	float			tan_h, tan_v, dist, d, s, c, a, sp, cp, across, deep, up;
	int				px, py, pw, ph, i;
	qboolean		sway;

	// a viewport out of the screen isn't worth asking the driver
	UI_Snap (x, w, ui.x, &px, &pw);
	UI_Snap (y, h, ui.y, &py, &ph);
	if (px < 0 || py < 0 || pw < 4 || ph < 4 || px + pw > ui.sw || py + ph > ui.sh)
		return false;
	if ((m = UI_FindModel (model)) == NULL)
		return false;
	// the renderer writes on the name
	strcpy (name, m->path);
	handle = re.RegisterModel (name);
	if (!handle)
		return false;

	memset (&refdef, 0, sizeof(refdef));
	refdef.fov_x = UI_MODEL_FOV;
	refdef.fov_y = CalcFov (refdef.fov_x, pw, ph);
	tan_h = (float)tan (refdef.fov_x * 0.5f * M_PI / 180.0f);
	tan_v = (float)tan (refdef.fov_y * 0.5f * M_PI / 180.0f);
	sp = (float)sin (UI_MODEL_PITCH * M_PI / 180.0f);
	cp = (float)cos (UI_MODEL_PITCH * M_PI / 180.0f);

	// a rifle sways around its side
	sway = (m->half[0] > 2.2f * m->half[1] || m->half[1] > 2.2f * m->half[0]);
	if (body)
	{
		sway = false;
		yaw = 180.0f + UI_BODY_TURN + UI_BODY_SWAY * (float)sin (yaw * M_PI / 180.0f);
	}
	if (sway)
		yaw = ((m->half[0] > m->half[1]) ? 90.0f : 180.0f) + UI_MODEL_SWAY * (float)sin (yaw * M_PI / 180.0f);

	// far enough for its box at every angle it will have, so it doesn't grow and shrink
	dist = 1;
	for (i = 0; i < 12; i++)
	{
		if (sway)
			a = ((m->half[0] > m->half[1]) ? 90.0f : 0.0f) + UI_MODEL_SWAY * (i / 5.5f - 1);
		else if (body)
			a = UI_BODY_TURN + UI_BODY_SWAY * (i / 5.5f - 1);
		else
			a = i * 15.0f;
		a *= (float)M_PI / 180.0f;
		s = (float)fabs (sin (a));
		c = (float)fabs (cos (a));
		across = m->half[1] * c + m->half[0] * s;
		deep = m->half[0] * c + m->half[1] * s;
		up = m->half[2] * cp + deep * sp;
		// the corner of the box nearer to the view is rarely filled: half of its depth is enough
		d = across / tan_h + deep * 0.5f;
		if (dist < d)
			dist = d;
		d = up / tan_v + (deep * cp + m->half[2] * sp) * 0.5f;
		if (dist < d)
			dist = d;
	}
	dist = dist * 1.05f;

	memset (ents, 0, sizeof(ents));
	s = (float)sin (yaw * M_PI / 180.0f);
	c = (float)cos (yaw * M_PI / 180.0f);
	ent->model = handle;
	ent->origin[0] = dist * cp - (m->center[0] * c - m->center[1] * s);
	ent->origin[1] = -(m->center[0] * s + m->center[1] * c);
	ent->origin[2] = -dist * sp - m->center[2];
	VectorCopy (ent->origin, ent->oldorigin);
	ent->angles[1] = yaw;
	ent->flags = RF_FULLBRIGHT;
	refdef.num_entities = 1;
	if (skin && skin[0] && strlen (skin) < sizeof(name))
	{
		strcpy (name, skin);
		ent->skin = re.RegisterSkin (name);
	}
	if (body)
	{
		// the frames of a player who stands still; the renderer goes back to 0 if the model has fewer
		i = (int)(cls.realtime / 100);
		ent->frame = i % UI_BODY_FRAMES;
		ent->oldframe = (i + UI_BODY_FRAMES - 1) % UI_BODY_FRAMES;
		ent->backlerp = 1.0f - (cls.realtime % 100) * 0.01f;
		if (hands[0] && strlen (hands) < sizeof(name) && UI_FindModel (hands))
		{
			ents[1] = *ent;
			ents[1].skin = NULL;
			strcpy (name, hands);
			ents[1].model = re.RegisterModel (name);
			if (ents[1].model)
				refdef.num_entities = 2;
		}
	}

	refdef.viewangles[PITCH] = UI_MODEL_PITCH;
	refdef.x = px;
	refdef.y = py;
	refdef.width = pw;
	refdef.height = ph;
	refdef.time = cls.realtime * 0.001f;
	refdef.rdflags = RDF_NOWORLDMODEL | RDF_NOCLEARCOLOR;
	refdef.entities = ents;
	re.RenderFrame (&refdef);
	return true;
}

qboolean UI_Model (float x, float y, float w, float h, const char *model, const char *skin, float yaw)
{
	return UI_DrawModel (x, y, w, h, model, skin, false, "", yaw);
}

qboolean UI_Soldier (float x, float y, float w, float h, const char *skin, const char *hands)
{
	char	model[MAX_QPATH], file[MAX_QPATH], gun[MAX_QPATH];

	Com_sprintf (model, sizeof(model), "players/%.*s/tris.md2", (int)strcspn (skin, "/"), skin);
	Com_sprintf (file, sizeof(file), "players/%s.pcx", skin);
	gun[0] = 0;
	if (hands[0])
		Com_sprintf (gun, sizeof(gun), "players/%s.md2", hands);
	return UI_DrawModel (x, y, w, h, model, file, true, gun, UI_ModelYaw ());
}

/*
================
UI_TouchPics
================
*/
void UI_TouchPics (void)
{
	static const char	*art[] = {UI_ART ("font_body"), UI_ART ("font_bold"), UI_ART ("font_stencil"),
							UI_ART ("steel"), UI_ART ("canvas"), UI_ART ("paper"), UI_ART ("plate"),
							UI_ART ("shadow"), UI_ART ("inset"), UI_ART ("wear"), UI_ART ("pointer"),
							UI_ART ("hud_health"), UI_ART ("hud_stamina"), UI_ART ("hud_mag"),
							UI_ART ("body_head"), UI_ART ("body_chest"), UI_ART ("body_stomach"), UI_ART ("body_legs"),
							UI_ART ("body_feet")};
	int					i;

	// what was missing may be there now: another game folder
	ui_numpics = 0;
	ui_nummodels = 0;
	for (i = 0; i < (int)(sizeof(art) / sizeof(art[0])); i++)
		UI_FindPic (art[i]);
}
