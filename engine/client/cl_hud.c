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
// cl_hud.c -- what the D-Day game shows while he plays: bars of health and stamina at the bottom left,
// the weapon and its ammo at the right, the scores, the level and the credits over them, and the messages.
// The game's statusbar has the words "dhud" and "dscore" where they go, and what it always had until
// "dend", for the clients without this.

#include "client.h"
#include "cl_panel.h"

// as in the game (q_shared.h, Hud_Stats in p_hud.c). The health and the ammo are in the stats of always
#define STAT_ROUNDS			3
#define STAT_MAGS_ICON		4		// 0: the weapon has no rounds to count
#define STAT_MAGS			5
#define STAT_IDENT			17		// somebody in the crosshair: the next ones
#define STAT_IDENT_NAME		18
#define STAT_IDENT_HEALTH	19
#define STAT_IDENT_ICON		20
#define STAT_AUTOPICKUP		29
#define STAT_TIME_LEFT		30		// the last minute
#define STAT_XP				59
#define STAT_XP_LEVEL		60		// what the level costs. 0: he has no class yet, -1: the last level

// the Free For All
#define STAT_TOP_NAME		22
#define STAT_FFA_MINE		23
#define STAT_TOP_SCORE		24
#define STAT_SAY_NUMBER		25		// "Pepe NEEDS / 5 / MORE FRAGS TO WIN"
#define STAT_SAY_TOP		26
#define STAT_SAY_BOTTOM		27
// the Team Deathmatch
#define STAT_MY_TEAM		22
#define STAT_MY_KILLS		23
#define STAT_CLOCK			24
#define STAT_OTHER_TEAM		25
#define STAT_OTHER_KILLS	26
#define STAT_STATUS			27
// both
#define STAT_CREDITS		2
#define STAT_LEVEL			12		// with the inventory open, the item that is selected
#define STAT_HUD_ROUNDS		42		// what a full magazine has
#define STAT_HUD_HEALTH		50		// his maximum
#define STAT_HUD_STAMINA	51		// 0-100
#define STAT_HUD_FLAGS		56		// 0 = there is nothing to draw
#define STAT_HUD_HEAL		57		// the Medic: seconds until he can heal himself again
#define HUD_BLEEDING		2
#define HUD_BANDAGING		4
#define HUD_TIRED			8		// no jumps until he rests
#define HUD_CAN_HEAL		16
#define HUD_WOUNDED			32		// the leg or the chest, without bleeding

// units of a screen 360 high
#define HUD_HEIGHT			360
#define HUD_MARGIN			12
#define HUD_WIDTH			142		// of each side
#define HUD_ICON			13
#define HUD_BAR_X			(HUD_MARGIN + HUD_ICON + 4)
#define HUD_BAR_WIDTH		(HUD_WIDTH - HUD_ICON - 4)
#define HUD_HEALTH_BAR		14
#define HUD_STAMINA_BAR		7
#define HUD_GAP				4

#define SCORE_WIDTH			124
#define SCORE_PAD			6
#define SCORE_ROW			18

#define XP_WAIT				1200	// ms what he has just won stays in another color

#define HIT_WAIT			350		// ms the health just lost stays in the bar...
#define HIT_FALL			700		// ...and the ones the whole bar would take to go
#define HUD_AWAY			500		// not drawn for this long: it doesn't move from what it had

static struct
{
	uint32	time;			// of the last picture
	int		health;
	uint32	hit;
	float	life, lost, stamina;	// what the bars show, 0-1. lost: up to where the last hits took it from
} hud;

static struct
{
	uint32	time, won;
	int		xp, cost, level;
	float	full;			// what the bar shows
} score;

static const float	hud_plate[4] = {0.05f, 0.05f, 0.03f, 0.55f};
static const float	hud_plate_none[4] = {0.05f, 0.05f, 0.03f, 0.0f};

static const float	hud_life[4] = {0.80f, 0.17f, 0.12f, 1.0f};
static const float	hud_life_low[4] = {1.0f, 0.30f, 0.20f, 1.0f};
static const float	hud_gone[4] = {0.80f, 0.55f, 0.32f, 0.90f};	// the health he has just lost
static const float	hud_stamina[4] = {0.50f, 0.74f, 0.30f, 1.0f};
static const float	hud_tired[4] = {0.90f, 0.58f, 0.16f, 1.0f};

static int Hud_Stat (int stat)
{
	return cl.frame.playerstate.stats[stat];
}

// 0-1, once every ms
static float Hud_Pulse (int ms)
{
	return 0.5f + 0.5f * (float)sin ((cls.realtime % ms) * (2 * M_PI) / ms);
}

static float Hud_Toward (float from, float to, uint32 passed)
{
	float	k = passed / 90.0f;

	return (k >= 1 || fabs (to - from) < 0.004f) ? to : from + (to - from) * k;
}

static void Hud_Follow (float life, float stamina)
{
	uint32	passed = cls.realtime - hud.time;
	int		health = Hud_Stat (STAT_HEALTH);

	if (!hud.time || passed > HUD_AWAY)
	{
		hud.life = hud.lost = life;
		hud.stamina = stamina;
	}
	else
	{
		if (health < hud.health)
			hud.hit = cls.realtime;
		// what is lost goes at once, what is won grows
		hud.life = (life < hud.life) ? life : Hud_Toward (hud.life, life, passed);
		hud.stamina = Hud_Toward (hud.stamina, stamina, passed);
		if ((uint32)(cls.realtime - hud.hit) > HIT_WAIT)
			hud.lost -= (float)passed / HIT_FALL;
		if (hud.lost < hud.life)
			hud.lost = hud.life;
	}
	hud.health = health;
	hud.time = cls.realtime ? cls.realtime : 1;
}

// value 0-1, and from it to next in the other color
static void Hud_Bar (float x, float y, float w, float h, float value, float next, const float *rgba, const float *between)
{
	static const float	back[4] = {0.05f, 0.05f, 0.03f, 0.62f};
	static const float	edge[4] = {0.0f, 0.0f, 0.0f, 0.85f};
	static const float	shine[4] = {1.0f, 1.0f, 1.0f, 0.22f};
	float				bottom[4], px = UI_Pixel ();
	int					i;

	for (i = 0; i < 3; i++)
		bottom[i] = rgba[i] * 0.55f;
	bottom[3] = rgba[3];

	UI_Fill (x - px, y - px, w + 2 * px, h + 2 * px, edge, NULL);
	UI_Fill (x, y, w, h, back, NULL);
	if (next > value)
		UI_Fill (x + w * value, y, w * (next - value), h, between, NULL);
	if (value > 0)
	{
		UI_Fill (x, y, w * value, h, rgba, bottom);
		UI_Fill (x, y, w * value, px, shine, NULL);
	}
}

// text in the middle of a height
static void Hud_Text (int font, float size, float x, float y, float h, int align, const float *rgba, const char *text)
{
	UI_Text (font, size, x, y + (h - UI_CapHeight (font, size)) * 0.5f, align, rgba, text);
}

// over the bars: only what he can do something about
static void Hud_State (float y, int flags)
{
	char		text[64];
	float		rgba[4];
	const float	*color = ui_red;
	const char	*state;

	if (flags & HUD_BANDAGING)
	{
		state = "BANDAGING...";
		color = ui_yellow;
	}
	else if (flags & HUD_BLEEDING)
		state = "BLEEDING - {bandage}";
	else if (flags & HUD_WOUNDED)
	{
		state = "WOUNDED - {bandage}";
		color = ui_yellow;
	}
	else if (flags & HUD_CAN_HEAL)
	{
		state = "HEAL YOURSELF - {bandage}";
		color = ui_green;
	}
	else if (Hud_Stat (STAT_HUD_HEAL) > 0)
	{
		state = va ("Next heal in %i", Hud_Stat (STAT_HUD_HEAL));
		color = ui_text;
	}
	else
		return;

	CL_PanelKeys (state, text, sizeof(text));
	memcpy (rgba, color, sizeof(rgba));
	if (color == ui_red)
		rgba[3] = 0.55f + 0.45f * Hud_Pulse (700);
	UI_TextFit (UIF_BOLD, UI_TEXT, HUD_MARGIN, y, UI_LEFT, HUD_WIDTH, rgba, text);
}

// a text of the game, without the spaces and the colors it has for conchars. "" if there is none
static const char *Hud_String (int stat)
{
	static char	text[2][MAX_QPATH];
	static int	next;
	char		*out = text[next++ & 1];
	int			index = Hud_Stat (stat), len;

	out[0] = 0;
	if (index <= 0 || index >= MAX_CONFIGSTRINGS)
		return out;
	Q_strncpy (out, cl.configstrings[index], MAX_QPATH - 1);
	for (len = 0; out[len]; len++)
	{
		out[len] &= 127;
		if (out[len] == '\n')
			out[len] = ' ';
	}
	while (len > 0 && out[len - 1] == ' ')
		out[--len] = 0;
	while (*out == ' ')
		out++;
	return out;
}

static const char *Hud_Picture (int stat)
{
	int		index = Hud_Stat (stat);

	return (index > 0 && index < MAX_IMAGES && cl.configstrings[CS_IMAGES + index][0]) ? cl.configstrings[CS_IMAGES + index] : NULL;
}

// a picture of the game in a box, against its right side
static void Hud_Icon (float right, float y, float w, float h, const char *pic)
{
	int		pw, ph;

	re.DrawGetPicSize (&pw, &ph, (char *)pic);
	if (pw <= 0 || ph <= 0)
		return;
	if (w > h * pw / ph)
		w = h * pw / ph;
	UI_Pic (right - w, y + (h - w * ph / pw) * 0.5f, w, w * ph / pw, NULL, pic);
}

static void Hud_Weapon (float right, float bottom)
{
	int			rounds = Hud_Stat (STAT_ROUNDS), mags = Hud_Stat (STAT_MAGS), full = Hud_Stat (STAT_HUD_ROUNDS);
	const char	*weapon = Hud_Picture (STAT_SELECTED_ICON), *pick = Hud_Picture (STAT_AUTOPICKUP);
	const char	*text;
	const float	*color = ui_white;
	float		x = right, y = bottom - 24, low[4];

	if (weapon || mags > 0)
		UI_Fill (right - 104, bottom - 50, 104 + 5, 50 + 4, hud_plate_none, hud_plate);
	if (Hud_Stat (STAT_MAGS_ICON))
	{
		Hud_Text (UIF_STENCIL, 17, right - 18, y, 24, UI_LEFT, mags ? ui_text : ui_red, va ("%i", mags));
		x = right - 34;
		UI_Pic (x, y + 5, HUD_ICON, HUD_ICON, mags ? ui_khaki : ui_red, "/pics/ui/hud_mag.png");
		x -= 8;
		if (full > 1)
		{
			text = va ("/%i", full);
			Hud_Text (UIF_BOLD, UI_TEXT, x, y + 5, 24 - 5, UI_RIGHT, ui_text, text);
			x -= UI_TextWidth (UIF_BOLD, UI_TEXT, text) + 2;
		}
		// the last quarter of the magazine
		if (rounds * 4 <= full)
		{
			memcpy (low, ui_red, sizeof(low));
			if (!rounds)
				low[3] = 0.45f + 0.55f * Hud_Pulse (600);
			color = low;
		}
		Hud_Text (UIF_STENCIL, (rounds > 99) ? 22 : 30, x, y, 24, UI_RIGHT, color, va ("%i", rounds));
	}
	else if (mags > 0)		// grenades and the like
		Hud_Text (UIF_STENCIL, 30, x, y, 24, UI_RIGHT, ui_white, va ("%i", mags));
	else
		y = bottom;

	if (weapon)
		Hud_Icon (right, y - 26, 88, 22, weapon);
	if (pick)
		Hud_Icon (right - 94, y - 24, 18, 18, pick);
}

// the canvas, 360 high. The messages of the middle have 320 of the 2D screen: on a narrow one the sides
// get smaller to leave them their room
static void Hud_Begin (void)
{
	float	height = HUD_HEIGHT, room;
	int		sw, sh;

	UI_BeginScreen (height);
	UI_ScreenSize (&sw, &sh);
	room = (viddef.width / 2 - 160) * ((float)sw / viddef.width);
	if (room < 150)
		room = 150;
	if ((HUD_MARGIN + HUD_WIDTH) * sh / height > room)
	{
		UI_End ();
		UI_BeginScreen ((HUD_MARGIN + HUD_WIDTH) * sh / room);
	}
}

static void Hud_Body (int flags, int max, float height)
{
	int			health = Hud_Stat (STAT_HEALTH), i;
	float		y, life, x, pulse, color[4];
	const char	*text;

	if (health < 0)
		health = 0;
	life = (health >= max) ? 1 : (float)health / max;
	Hud_Follow (life, Hud_Stat (STAT_HUD_STAMINA) * 0.01f);

	y = height - HUD_MARGIN - HUD_STAMINA_BAR;
	Hud_Bar (HUD_BAR_X, y, HUD_BAR_WIDTH, HUD_STAMINA_BAR, hud.stamina, 0, (flags & HUD_TIRED) ? hud_tired : hud_stamina, NULL);
	UI_Pic (HUD_MARGIN + 1, y + (HUD_STAMINA_BAR - 11) * 0.5f, 11, 11, (flags & HUD_TIRED) ? hud_tired : hud_stamina, "/pics/ui/hud_stamina.png");

	y -= HUD_GAP + HUD_HEALTH_BAR;
	memcpy (color, hud_life, sizeof(color));
	if (health > 0 && ((flags & HUD_BLEEDING) || life <= 0.25f))
	{
		pulse = Hud_Pulse (700);
		for (i = 0; i < 3; i++)
			color[i] += (hud_life_low[i] - color[i]) * pulse;
	}
	Hud_Bar (HUD_BAR_X, y, HUD_BAR_WIDTH, HUD_HEALTH_BAR, hud.life, hud.lost, color, hud_gone);
	UI_Pic (HUD_MARGIN, y + (HUD_HEALTH_BAR - HUD_ICON) * 0.5f, HUD_ICON, HUD_ICON, color, "/pics/ui/hud_health.png");
	text = va ("%i", health);
	x = HUD_BAR_X + 5;
	Hud_Text (UIF_BOLD, 13, x, y, HUD_HEALTH_BAR, UI_LEFT, ui_white, text);
	x += UI_TextWidth (UIF_BOLD, 13, text) + 3;
	Hud_Text (UIF_BODY, 10, x, y, HUD_HEALTH_BAR, UI_LEFT, ui_text, va ("/ %i", max));

	Hud_State (y - HUD_GAP - UI_CapHeight (UIF_BOLD, UI_TEXT) - 1, flags);
}

/*
================
CL_DrawHud
================
*/
void CL_DrawHud (void)
{
	int			flags = Hud_Stat (STAT_HUD_FLAGS), max = Hud_Stat (STAT_HUD_HEALTH);
	float		width, height, right, x, y;
	const char	*pic, *text;

	Hud_Begin ();
	width = UI_CanvasWidth ();
	height = UI_CanvasHeight ();
	right = width - HUD_MARGIN;

	if (flags && max > 0)
	{
		Hud_Body (flags, max, height);
		Hud_Weapon (right, height - HUD_MARGIN);
	}

	// over the weapon: the seconds of a wait (to come in, the vote...), and the briefcase or the sign of the help
	y = height - HUD_MARGIN - 50 - 32;
	x = right;
	if (Hud_Stat (STAT_TIMER) > 0)
	{
		text = va ("%i", Hud_Stat (STAT_TIMER));
		Hud_Text (UIF_STENCIL, 24, x, y, 24, UI_RIGHT, ui_white, text);
		x -= UI_TextWidth (UIF_STENCIL, 24, text) + 6;
		if ((pic = Hud_Picture (STAT_TIMER_ICON)) != NULL)
			Hud_Icon (x, y, 24, 24, pic);
		x -= 30;
	}
	// (with the weapon out of sight the game sends its picture here: it is already under this)
	if ((pic = Hud_Picture (STAT_HELPICON)) != NULL && Hud_Stat (STAT_HELPICON) != Hud_Stat (STAT_SELECTED_ICON))
		Hud_Icon (x, y, 24, 24, pic);

	// what he has just taken
	if ((pic = Hud_Picture (STAT_PICKUP_ICON)) != NULL)
	{
		text = Hud_String (STAT_PICKUP_STRING);
		y = height - HUD_MARGIN - UI_CapHeight (UIF_BOLD, UI_TEXT);
		UI_Text (UIF_BOLD, UI_TEXT, width * 0.5f, y, UI_CENTER, ui_text, text);
		Hud_Icon (width * 0.5f + 44, y - 28, 88, 24, pic);
	}

	// who is in the crosshair
	if (Hud_Stat (STAT_IDENT))
	{
		text = Hud_String (STAT_IDENT_NAME);
		y = height * 0.5f + 24;
		UI_Text (UIF_BOLD, UI_TEXT, width * 0.5f, y, UI_CENTER, ui_white, text);
		if ((pic = Hud_Picture (STAT_IDENT_ICON)) != NULL)
			Hud_Icon (width * 0.5f - UI_TextWidth (UIF_BOLD, UI_TEXT, text) * 0.5f - 4, y - 4, 16, 16, pic);
		if (Hud_Stat (STAT_IDENT_HEALTH) > 0)
			UI_Text (UIF_BODY, UI_TEXT, width * 0.5f, y + 12, UI_CENTER, ui_text, Hud_String (STAT_IDENT_HEALTH));
	}
	UI_End ();
}

/*
===============================================================================

THE SCORES

===============================================================================
*/

// the experience: what he has just won is of another color for a while, and then the bar takes it
static void Score_Experience (float x, float y, float w)
{
	int		xp = Hud_Stat (STAT_XP), cost = Hud_Stat (STAT_XP_LEVEL);
	float	now = (cost < 0) ? 1 : (float)xp / cost;
	uint32	passed = cls.realtime - score.time;

	// another level, another class or a new game: from what it is
	if (!score.time || passed > HUD_AWAY || cost != score.cost || xp < score.xp)
	{
		score.full = now;
		score.won = cls.realtime - XP_WAIT;
	}
	else if (xp > score.xp)
		score.won = cls.realtime;
	if ((uint32)(cls.realtime - score.won) >= XP_WAIT)
		score.full = Hud_Toward (score.full, now, passed / 3);
	score.xp = xp;
	score.cost = cost;
	score.time = cls.realtime ? cls.realtime : 1;

	Hud_Bar (x, y, w, 5, score.full, (now > 1) ? 1 : now, ui_gold, ui_white);
}

// a line of the plate: what it is and how much. Returns the y of the next one
static float Score_Row (float x, float y, float w, const char *name, const float *rgba, int value)
{
	const char	*text = va ("%i", value);

	Hud_Text (UIF_STENCIL, 18, x + w, y, SCORE_ROW, UI_RIGHT, ui_white, text);
	UI_TextFit (UIF_BOLD, UI_TEXT, x, y + (SCORE_ROW - UI_CapHeight (UIF_BOLD, UI_TEXT)) * 0.5f, UI_LEFT,
		w - UI_TextWidth (UIF_STENCIL, 18, text) - 6, rgba, name);
	return y + SCORE_ROW;
}

static float Score_Teams (float x, float y, float w)
{
	const char	*pic, *clock = Hud_String (STAT_CLOCK);
	float		mid = x + w * 0.5f;

	if (*clock)
	{
		Hud_Text (UIF_STENCIL, 18, mid, y, SCORE_ROW, UI_CENTER, ui_white, clock);
		y += SCORE_ROW + 2;
	}
	// his team is always the one at the left. (The game takes away the picture of the winner to make it blink)
	if ((pic = Hud_Picture (STAT_MY_TEAM)) != NULL)
		Hud_Icon (x + 24, y, 24, 24, pic);
	if ((pic = Hud_Picture (STAT_OTHER_TEAM)) != NULL)
		Hud_Icon (x + w, y, 24, 24, pic);
	Hud_Text (UIF_STENCIL, 22, mid - 6, y, 24, UI_RIGHT, ui_white, va ("%i", Hud_Stat (STAT_MY_KILLS)));
	Hud_Text (UIF_STENCIL, 22, mid + 6, y, 24, UI_LEFT, ui_text, va ("%i", Hud_Stat (STAT_OTHER_KILLS)));
	Hud_Text (UIF_BOLD, UI_TEXT, mid, y, 24, UI_CENTER, ui_dim, "-");
	y += 26;
	UI_Text (UIF_BOLD, 8, x, y, UI_LEFT, ui_gold, "YOUR TEAM");
	UI_Text (UIF_BOLD, 8, x + w, y, UI_RIGHT, ui_text, "ENEMY");
	return y + 10;
}

/*
================
CL_DrawScore
================
*/
void CL_DrawScore (int mode)
{
	float		width, x, y, w = SCORE_WIDTH - 2 * SCORE_PAD, bottom, low[4];
	const char	*text;
	qboolean	teams = (mode == 1), soldier = (Hud_Stat (STAT_XP_LEVEL) != 0);
	int			left = teams ? 0 : Hud_Stat (STAT_TIME_LEFT), number;

	Hud_Begin ();
	width = UI_CanvasWidth ();
	x = width - HUD_MARGIN - SCORE_WIDTH + SCORE_PAD;
	y = HUD_MARGIN + 4;

	bottom = y + (teams ? (*Hud_String (STAT_CLOCK) ? SCORE_ROW + 2 : 0) + 36 : 10 + SCORE_ROW) + 3 + SCORE_ROW + 4;
	if (soldier)
		bottom += 3 + 10 + 5 + 6 + 10;
	UI_Fill (x - SCORE_PAD, HUD_MARGIN, SCORE_WIDTH, bottom - HUD_MARGIN, hud_plate, hud_plate);

	if (teams)
		y = Score_Teams (x, y, w);
	else
	{
		UI_Text (UIF_BOLD, 8, x, y + 1, UI_LEFT, ui_gold, "TOP SCORER");
		text = Hud_String (STAT_TOP_NAME);
		y = Score_Row (x, y + 9, w, text, ui_text, Hud_Stat (STAT_TOP_SCORE)) + 1;
	}
	UI_Line (x, y, w);
	y = Score_Row (x, y + 2, w, "YOU", ui_gold, Hud_Stat (teams ? STAT_FRAGS : STAT_FFA_MINE)) + 1;

	if (soldier)
	{
		UI_Line (x, y, w);
		y += 6;
		if (!(Hud_Stat (STAT_LAYOUTS) & 2))
			score.level = Hud_Stat (STAT_LEVEL);
		UI_Text (UIF_BOLD, UI_TEXT, x, y, UI_LEFT, ui_text, va ("Level %i", score.level));
		if (Hud_Stat (STAT_XP_LEVEL) < 0)
			UI_Text (UIF_BODY, 10, x + w, y, UI_RIGHT, ui_text, "Maximum");
		else
			UI_Text (UIF_BODY, 10, x + w, y, UI_RIGHT, ui_text, va ("%i / %i", Hud_Stat (STAT_XP), Hud_Stat (STAT_XP_LEVEL)));
		y += 11;
		Score_Experience (x, y, w);
		y += 11;
		UI_Text (UIF_BODY, UI_TEXT, x, y, UI_LEFT, ui_text, "Credits");
		UI_Text (UIF_BOLD, UI_TEXT, x + w, y, UI_RIGHT, ui_gold, va ("%i", Hud_Stat (STAT_CREDITS)));
	}

	if (left > 0)
	{
		memcpy (low, ui_red, sizeof(low));
		if (left <= 10)
			low[3] = 0.45f + 0.55f * Hud_Pulse (1000);
		UI_Fill (x - SCORE_PAD, bottom + 4, SCORE_WIDTH, SCORE_ROW + 4, hud_plate, hud_plate);
		Hud_Text (UIF_BOLD, UI_TEXT, x, bottom + 4, SCORE_ROW + 4, UI_LEFT, ui_red, "TIME LEFT");
		Hud_Text (UIF_STENCIL, 18, x + w, bottom + 4, SCORE_ROW + 4, UI_RIGHT, low, va ("%i", left));
	}

	// what the game says to everybody, over the messages of the middle
	if (teams)
		UI_Text (UIF_STENCIL, 16, width * 0.5f, 97, UI_CENTER, ui_gold, Hud_String (STAT_STATUS));
	else
	{
		number = Hud_Stat (STAT_SAY_NUMBER);
		UI_Text (UIF_STENCIL, 16, width * 0.5f, 46, UI_CENTER, ui_gold, Hud_String (STAT_SAY_TOP));
		if (number)
			UI_Text (UIF_STENCIL, 38, width * 0.5f, 63, UI_CENTER, ui_white, va ("%i", number));
		UI_Text (UIF_STENCIL, 16, width * 0.5f, 97, UI_CENTER, ui_gold, Hud_String (STAT_SAY_BOTTOM));
	}
	UI_End ();
}
