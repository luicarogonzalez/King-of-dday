/*
======================================================================

PANEL: the menus of our own client, with the mouse

One panel with tabs instead of the menus of text, for the players whose client says dday_client in its userinfo. The game
describes it with simple pieces in the svc_layout (docs/PANELES.md) and the client draws them; what comes back is
"pclick <id> <element> <part>", "phover <id> <element>" when the pointer rests on one, and the commands of always (invnext, invprev, invuse, invdrop, putaway).

- For the rest of the game it is one more menu: client->menu is there, with panel set, so whatever closes a menu closes it.
- An element can be used only if it was in the last panel that he got, and not disabled; then each action looks again at
  the points, the limits and the rules as if it came from the console.
- It is built again a few times per second, and only travels when it changed.
- PANEL_MAX bytes: a piece goes in whole or not at all.

======================================================================
*/

#include "g_local.h"
#include "p_soldier.h"
#include "p_panel.h"
#include <ctype.h>

#define PANEL_MAX		1280		// what the client takes, with the final 0
#define PANEL_W			460
#define PANEL_H			236
#define PANEL_ELEMENTS	48
#define PANEL_FRAMES	3			// server frames between two looks for something new...
#define PANEL_FAST		2			// ...and after something that he did
#define NOTE_TIME		4.0f		// seconds that the answer to a click stays
#define DEATH_CLICKS	0.8f		// seconds that the clicks do not close what killed him
#define SHEET_SKILLS	10
#define TAB_FIRST		100
#define SKILL_STEP		((SKILL_COUNT > 9) ? 190 / SKILL_COUNT : 21)	// between two rows of 14

// flags of an element
#define F_ACTIVE		1
#define F_DISABLED		2
#define F_GOLD			4
#define F_MINUS			8
#define F_PLUS			16
#define F_HOVER			32			// the client says when the pointer rests on it

// elements that are not the rows of a tab
#define N_BUTTON		40
#define N_YES			41
#define N_NO			42
#define N_SOLDIER		43
#define N_BOTS			44			// and the 5 that follow: none, 2, 4... 10
#define N_GEAR			1			// and the ones that follow: what he wears, and then the backpack

typedef struct
{
	int		n, flags;
	char	type;			// letter of the piece
} element_t;

typedef struct
{
	panel_tab_t	tab;
	int			id;
	int			sel;					// element chosen with the keyboard, -1 = none
	int			mos;					// the class whose weapon and talents are on the screen
	panel_tab_t	back;					// the tab he had before the one of his death
	qboolean	passing;				// opened by his death: it closes when he comes in
	float		died;
	char		note[96];				// one line for him, until note_end
	float		note_end;
	qboolean	changed;				// something was done with it: look at once
	int			sent_frame;
	char		sent[PANEL_MAX];		// what he has
	int			count, dropped;			// elements in it, and pieces that did not fit
	element_t	element[PANEL_ELEMENTS];
} panel_t;

static panel_t	panels[MAX_CLIENTS];
static char		skins[MAX_CLIENTS][MAX_QPATH];		// how each one looks, for the picture of his soldier

static const char	*tab_name[PANEL_TABS] = { "Soldier", "Class", "Skills", "Weapon", "Talents", "Gear", "Team", "Vote", "Help", "Death" };
static const point_kind_t	tab_points[PANEL_TABS] = { POINT_KINDS, POINT_KINDS, POINT_SKILL, POINT_UPGRADE, POINT_TALENT, POINT_KINDS,
	POINT_KINDS, POINT_KINDS, POINT_KINDS, POINT_KINDS };

static panel_t *Panel_Get (edict_t *ent)
{
	return &panels[ent - g_edicts - 1];
}

qboolean Panel_IsOpen (edict_t *ent)
{
	return (ent->client && ent->client->menu && ent->client->menu->panel);
}

qboolean Panel_HasClient (edict_t *ent)
{
	return (ent->client && !ent->ai && atoi (Info_ValueForKey (ent->client->pers.userinfo, "dday_client")) >= 1);
}

// the piece I came with the version 4
static qboolean Panel_HasGear (edict_t *ent)
{
	return (atoi (Info_ValueForKey (ent->client->pers.userinfo, "dday_client")) >= 4);
}

// and the word dhud of the statusbar with the 5
qboolean Panel_HasHud (edict_t *ent)
{
	return (ent->client && !ent->ai && atoi (Info_ValueForKey (ent->client->pers.userinfo, "dday_client")) >= 5);
}

static void Panel_Tab (edict_t *ent, panel_t *p, panel_tab_t tab);

/*
======================================================================
WRITER
======================================================================
*/

static struct
{
	char	text[PANEL_MAX];
	int		len;
	panel_t	*p;
} out;

// a piece, with the space that goes after it
static qboolean Piece (const char *format, ...)
{
	va_list		args;
	int			n;

	va_start (args, format);
	n = vsnprintf (out.text + out.len, PANEL_MAX - out.len, format, args);
	va_end (args);
	if (n < 0 || n >= PANEL_MAX - out.len)
	{
		out.text[out.len] = 0;
		out.p->dropped++;
		return false;
	}
	out.len += n;
	return true;
}

// what can be pressed. ok: its piece is in the panel
static void Element (char type, int n, int flags, qboolean ok)
{
	panel_t	*p = out.p;

	if (!ok)
		return;
	if (p->count >= PANEL_ELEMENTS)
	{
		gi.dprintf ("Panel: too many elements\n");
		return;
	}
	p->element[p->count].type = type;
	p->element[p->count].n = n;
	p->element[p->count].flags = flags;
	p->count++;
}

static void Button (int n, int x, int y, int w, int h, int flags, const char *text)
{
	Element ('B', n, flags, Piece ("B %i %i %i %i %i %i \"%s\" ", n, x, y, w, h, flags, text));
}

// in a text of the panel these ones have a meaning
static char *Clean (const char *in, char *text, int size)
{
	int		n = 0;

	for (; *in && n < size - 1; in++)
	{
		int		c = *in & 127;

		text[n++] = (c < 32 || c == 127) ? ' ' : (c == '"') ? '\'' : (c == '\\') ? '/' : (c == '{') ? '(' : (c == '}') ? ')' : c;
	}
	text[n] = 0;
	return text;
}

// models/<path>/tris.md2 travels as <path>
static char *Model (gitem_t *item)
{
	static char	path[MAX_QPATH];
	char		*name = (item && item->world_model) ? item->world_model : "";
	int			len = strlen (name);

	if (len > 16 && len < sizeof(path) && !strncmp (name, "models/", 7) && !strcmp (name + len - 9, "/tris.md2"))
		Com_sprintf (path, sizeof(path), "%.*s", len - 16, name + 7);
	else
		Com_sprintf (path, sizeof(path), "%.63s", name);
	return path;
}

static void Note (panel_t *p, const char *text)
{
	if (!text[0])
		return;
	Com_sprintf (p->note, sizeof(p->note), "%s", text);
	p->note_end = level.time + NOTE_TIME;
}

static qboolean Note_Now (panel_t *p)
{
	return (p->note[0] && level.time < p->note_end && p->note_end <= level.time + NOTE_TIME);
}

/*
======================================================================
WEAPONS: what p_guns.c says of them, in what a player understands
======================================================================
*/

typedef struct
{
	int		damage;			// 0 = there is no number for it
	char	*what;			// where it does that damage
	int		rounds, mags;
	float	rate, reload;	// shots per second, and seconds; 0 = nothing to say
	float	rate_speed, reload_speed;		// the upgrades are added to these (Gun_Frames)
} panel_gun_t;

static void Panel_Gun (gitem_t *item, int mos, panel_gun_t *gun)
{
	const float	*n = Gun_NumbersOf (item, mos);

	memset (gun, 0, sizeof(*gun));
	gun->what = "";
	if (!n)
		return;
	gun->rate_speed = n[GUN_RATE];
	gun->reload_speed = n[GUN_RELOAD];
	Gun_Real (item, mos, &gun->rate, &gun->reload);
	if (!item->guninfo)
		gun->rate = 0;		// jets of the flamethrower
	gun->rounds = (int)n[GUN_ROUNDS];
	gun->mags = (int)n[GUN_MAGS];
	if (item->position == LOC_ROCKET)
	{
		gun->damage = (int)(n[GUN_DAMAGE] + 0.5f);
		gun->what = "near the blast";
	}
	else if (item->guninfo)		// the one of the flamethrower is not health
	{
		gun->damage = (int)(n[GUN_DAMAGE] * 2 + 0.5f);	// the chest, see T_Damage
		gun->what = "in the chest";
	}
}

// the number of the weapon with that rank of the upgrade; 0 = there is none
static float Weapon_Number (panel_gun_t *gun, int upgrade, int rank)
{
	float	gain = Soldier_UpgradeGain (upgrade, rank);

	if (upgrade == UP_DAMAGE)
		return gun->damage * (1 + gain);
	if (upgrade == UP_FIRERATE && gun->rate > 0)
		return gun->rate * (1 + gain / gun->rate_speed);
	if (upgrade == UP_RELOAD && gun->reload > 0)
		return gun->reload / (1 + gain / gun->reload_speed);
	return 0;
}

static char *Gun_RateText (float rate, int decimals)
{
	return (rate < 1) ? va("1 shot every %.*f s", decimals, 1 / rate) : va("%.*f shots a second", decimals, rate);
}

/*
======================================================================
SOLDIER: who he is, how he is doing and what he has. From here to the tab of each thing
======================================================================
*/

#define SHEET_X			162		// what is at the right of the picture, in three columns
#define SHEET_STEP		102
#define SHEET_W			94
#define SHEET_RIGHT		(SHEET_X + 2 * SHEET_STEP + SHEET_W)

void Panel_Skin (edict_t *ent, const char *skin)
{
	Com_sprintf (skins[ent - g_edicts - 1], sizeof(skins[0]), "%s", skin);
}

// players/<this>.md2 is what the others see in his hands, as in ShowGun
static char *Sheet_Hands (gitem_t *weapon)
{
	static char	path[MAX_QPATH];

	path[0] = 0;
	if (weapon && weapon->icon && weapon->dllname)
		Com_sprintf (path, sizeof(path), "%s/%s", (weapon->position == LOC_FLAME) ? "usa" :
			(weapon->classnameb == WEAPON_MG42) ? "grm" : weapon->dllname, weapon->icon);
	return path;
}

void Panel_Look (edict_t *ent, char *skin, int skin_size, char *hands, int hands_size)
{
	Com_sprintf (skin, skin_size, "%s", skins[ent - g_edicts - 1]);
	Com_sprintf (hands, hands_size, "%s", Sheet_Hands (ent->client->pers.weapon));
}

// a list of names and values, one piece
static struct
{
	char	text[320];
	int		len, lines;
} sheet;

static void Sheet_Begin (void)
{
	sheet.text[0] = 0;
	sheet.len = sheet.lines = 0;
}

static void Sheet_Value (const char *name, const char *format, ...)
{
	va_list		args;
	char		value[32];

	va_start (args, format);
	vsnprintf (value, sizeof(value), format, args);
	va_end (args);
	Com_sprintf (sheet.text + sheet.len, sizeof(sheet.text) - sheet.len, "%s%s|%s", sheet.lines ? "\\n" : "", name, value);
	sheet.len = strlen (sheet.text);
	sheet.lines++;
}

static void Sheet_End (int column, int y)
{
	Piece ("v %i %i %i \"%s\" ", SHEET_X + column * SHEET_STEP + 2, y, SHEET_W - 6, sheet.text);
}

static void Sheet_Build (edict_t *ent, panel_t *p, soldier_class_t *c)
{
	soldier_t		*s = Soldier_Get (ent);
	soldier_info_t	*talent = talent_info[ent->client->resp.mos];
	gitem_t			*weapon = FFA_ClassWeapon (ent);
	panel_gun_t		gun;
	char			text[48], *end;
	int				i, left, any = 0, minutes = Soldier_Seconds (s) / 60;
	float			n;

	Piece ("s 0 0 150 184 \"%s\" \"%s\" ", skins[ent - g_edicts - 1], Sheet_Hands (weapon));
	Piece ("t 75 190 o c \"Level %i %s\" ", c->level, ent->client->resp.team_on->mos[ent->client->resp.mos]->name);
	Class_Text (ent->client->resp.mos, text, sizeof(text));		// what his class does better
	Piece ("t 75 202 y c \"%s\" ", text);
	Button (N_SOLDIER, 0, 216, 150, 18, s->guest ? F_GOLD : 0, "Name and password");

	// experience
	if (c->level < Soldier_LevelMax ())
	{
		int		cost = Soldier_LevelCost (c->level);

		Piece ("t %i 1 o l \"Experience\" t %i 1 w r \"%i / %i\" ", SHEET_X, SHEET_RIGHT, c->xp, cost);
		Piece ("b %i 13 %i 9 %i %i y ", SHEET_X, SHEET_RIGHT - SHEET_X, c->xp, cost);
		Piece ("t %i 27 d l \"%i to level %i: a skill point, a weapon point%s\" ", SHEET_X, cost - c->xp, c->level + 1,
			(c->level % 2) ? " and a talent" : "");
	}
	else
	{
		Piece ("t %i 1 o l \"Experience\" t %i 1 w r \"Maximum level\" ", SHEET_X, SHEET_RIGHT);
		Piece ("b %i 13 %i 9 1 1 y ", SHEET_X, SHEET_RIGHT - SHEET_X);
	}

	// how he is
	Piece ("t %i 45 o l \"Body\" ", SHEET_X);
	Sheet_Begin ();
	Sheet_Value ("Health", "%i", Soldier_MaxHealth (ent));
	Sheet_Value ("Stamina", "%i", (int)Soldier_MaxStamina (ent));
	Soldier_SkillText (ent, SKILL_AID, c->skill[SKILL_AID], text, sizeof(text));
	if ((end = strchr (text, ',')) != NULL)		// only the time
		*end = 0;
	Sheet_Value ("Bandage", "%s", text);
	Sheet_End (0, 57);

	if (weapon)
	{
		Panel_Gun (weapon, ent->client->resp.mos, &gun);
		Piece ("t %i 45 o l \"%.20s\" ", SHEET_X + SHEET_STEP, weapon->pickup_name);
		Sheet_Begin ();
		if (gun.damage)
			Sheet_Value ("Damage", "%.0f", Weapon_Number (&gun, UP_DAMAGE, c->upgrade[UP_DAMAGE]));
		if ((n = Weapon_Number (&gun, UP_FIRERATE, c->upgrade[UP_FIRERATE])) >= 1)
			Sheet_Value ("Shots", "%.1f a second", n);
		else if (n > 0)
			Sheet_Value ("Shots", "each %.1f s", 1 / n);
		if ((n = Weapon_Number (&gun, UP_RELOAD, c->upgrade[UP_RELOAD])) > 0)
			Sheet_Value ("Reload", "%.1f s", n);
		if (sheet.lines < 3)
			Sheet_Value ("Magazines", "%i", gun.mags + Soldier_MoreMags (ent));
		if (sheet.lines < 3)
			Sheet_Value ("Rounds", "%i", Gun_FullRounds (ent, gun.rounds));
		Sheet_End (1, 57);
	}

	Piece ("t %i 45 o l \"Record\" ", SHEET_X + 2 * SHEET_STEP);
	if (minutes >= 60)
		Piece ("t %i 45 d r \"%i h %i min\" ", SHEET_RIGHT, minutes / 60, minutes % 60);
	else
		Piece ("t %i 45 d r \"%i min\" ", SHEET_RIGHT, minutes);
	Sheet_Begin ();
	Sheet_Value ("Kills", "%i", c->kills);
	Sheet_Value ("Deaths", "%i", c->deaths);
	Sheet_Value ("Per life", c->kills ? "%.1f" : "%.0f", (float)c->kills / (c->deaths ? c->deaths : 1));
	Sheet_End (2, 57);

	// what he has put his points in: the title of each list goes to its tab
	for (i = 0; i < 3; i++)
	{
		left = Soldier_PointsLeft (c, tab_points[PANEL_SKILLS + i]);
		any += left;
		if (left)
			Com_sprintf (text, sizeof(text), "%i to use", left);
		Element ('R', i + 1, left ? F_GOLD : 0, Piece ("R %i %i 98 %i 16 %i \"%s\" \"%s\" ", i + 1, SHEET_X + i * SHEET_STEP, SHEET_W,
			left ? F_GOLD : 0, tab_name[PANEL_SKILLS + i], left ? text : ""));
	}
	Sheet_Begin ();
	// there is only room for some: the ones with points, and then the rest
	for (n = 0, i = 0; i < SKILL_COUNT; i++)
		n += (c->skill[i] > 0);
	left = SHEET_SKILLS - (int)n;
	for (i = 0; i < SKILL_COUNT && sheet.lines < SHEET_SKILLS; i++)
	{
		if (c->skill[i] || left-- > 0)
			Sheet_Value (skill_info[i].name, "%i", c->skill[i]);
	}
	Sheet_End (0, 119);
	Sheet_Begin ();
	for (i = 0; i < UPGRADE_COUNT; i++)
		Sheet_Value (upgrade_info[i].name, "%i", c->upgrade[i]);
	Sheet_End (1, 119);
	Sheet_Begin ();
	for (i = 0; i < TALENTS_PER_CLASS; i++)
		if (talent[i].name)
			Sheet_Value (talent[i].name, "%i", c->talent[i]);
	Sheet_End (2, 119);

	if (s->guest)
		Piece ("t %i 221 r l \"%s\" ", SHEET_X, Store_Passwords () ? "NOT being saved: choose a name and a password" :
			"NOT being saved: this name is already playing");
	else if (!Soldier_InPlay (ent) && !level.intermissiontime)
		Piece ("t %i 221 y l \"Close this to come in\" ", SHEET_X);
	else if (any)
		Piece ("t %i 221 y l \"You have points to use: click on their list\" ", SHEET_X);
	else
		Piece ("t %i 221 d l \"{soldier} opens and closes this\" ", SHEET_X);
}

static void Sheet_Click (edict_t *ent, panel_t *p, int n)
{
	if (n >= 1 && n <= 3)
	{
		Panel_Tab (ent, p, PANEL_SKILLS + n - 1);
		return;
	}
	PMenu_Close (ent);
	stuffcmd (ent, "menu_soldier\n");		// a page of the menu of the client
}

/*
======================================================================
CLASS
======================================================================
*/

// nothing to come in with yet: the first screen of a new player
static qboolean Class_First (edict_t *ent)
{
	return (ent->client->resp.team_on && !ent->client->resp.mos && !ent->client->resp.newmos);
}

static void Class_Build (edict_t *ent, panel_t *p)
{
	TeamS_t		*team = ent->client->resp.team_on ? ent->client->resp.team_on : team_list[0];
	soldier_t	*s = Soldier_Get (ent);
	gitem_t		*weapon;
	panel_gun_t	gun;
	char		text[64], list[96];
	int			mos, i, y, now = ent->client->resp.mos, next = ent->client->resp.newmos;
	qboolean	closed = (!ent->client->resp.team_on || level.intermissiontime);

	if (!team)
		return;

	for (mos = 1; mos < MAX_MOS; mos++)
	{
		int		flags = (mos == now) ? F_ACTIVE : (mos == next) ? F_GOLD : 0;

		flags |= closed ? F_DISABLED : F_HOVER;
		weapon = FFA_WeaponOfClass (team, mos);
		if (s->mos[mos].level || !weapon)
			Com_sprintf (text, sizeof(text), "Level %i", s->mos[mos].level);
		else
			Com_sprintf (text, sizeof(text), "%s", weapon->pickup_name);	// who comes in for the first time knows none of them
		Element ('C', mos, flags, Piece ("C %i %i %i 84 74 %i \"%s\" \"%s\" \"%s\" ", mos, (mos - 1) % 3 * 88, (mos - 1) / 3 * 78,
			flags, team->mos[mos]->name, text, Model (weapon)));
	}

	mos = p->mos;
	weapon = FFA_WeaponOfClass (team, mos);
	Piece ("t 272 2 o l \"%s\" t 460 2 w r \"%i health\" ", team->mos[mos]->name, Soldier_HealthAs (ent, mos));
	if (weapon)
	{
		Panel_Gun (weapon, mos, &gun);
		Piece ("t 272 16 w l \"%s\" ", weapon->pickup_name);
		y = 28;
		if (gun.damage)
			Piece ("t 272 %i n l \"%i %s\" ", y, gun.damage, gun.what), y += 10;
		if (gun.rate > 0)
			Piece ("t 272 %i n l \"%s\" ", y, Gun_RateText (gun.rate, 1)), y += 10;
		Piece ("t 272 %i n l \"%i round%s, %i more\" ", y, gun.rounds, (gun.rounds == 1) ? "" : "s", gun.rounds * gun.mags);
		if (gun.reload > 0)
			Piece ("t 272 %i n l \"%.1f s to reload\" ", y + 10, gun.reload);
	}
	Class_Text (mos, text, sizeof(text));
	if (text[0])
		Piece ("t 272 76 y l \"%s\" ", text);
	Piece ("t 272 96 d l \"Talents\" ");
	for (i = 0, list[0] = 0; i < TALENTS_PER_CLASS; i++)
	{
		if (talent_info[mos][i].name)
			Com_sprintf (list + strlen (list), sizeof(list) - strlen (list), "%s%s", list[0] ? "\\n" : "", talent_info[mos][i].name);
	}
	Piece ("w 272 108 188 n \"%s\" ", list);

	if (level.intermissiontime)
		Piece ("t 272 214 d l \"The match is over\" ");
	else if (!ent->client->resp.team_on)
		Button (N_BUTTON, 272, 206, 188, 24, F_GOLD, "Come in and play");
	else if (Class_First (ent))
		Piece ("t 272 214 y l \"Click one to play it\" ");
	else if (mos == next && next != now)
		Piece ("t 272 214 y l \"Yours in the next life\" ");
	else if (mos == now)
		Piece ("t 272 214 g l \"You are playing it\" ");
	else
		Piece ("t 272 214 y l \"Click: %s\" ", Soldier_InPlay (ent) ? "yours in the next life" : "you come in with it");
}

static void Class_Choose (edict_t *ent, int mos)
{
	if (level.intermissiontime || !ent->client->resp.team_on || mos <= NONE || mos >= MAX_MOS)
		return;
	if (mos == ent->client->resp.mos && (!ent->client->resp.newmos || ent->client->resp.newmos == mos))
		return;
	M_MOS_Join (ent, NULL, mos + 6);		// row of the menu of text. It closes the panel
}

static void Class_Click (edict_t *ent, panel_t *p, int n)
{
	if (n == N_BUTTON)
	{
		if (ent->flyingnun)
		{
			PMenu_Close (ent);
			DoObserverMode (ent);
		}
		return;
	}

	p->mos = n;
	Class_Choose (ent, n);		// one click, also the first one of a new player
}

/*
======================================================================
SKILLS, WEAPON AND TALENTS
======================================================================
*/

// what the sheet beside the list says of each one. Without a key the client shows the name of the command
static const char	*skill_help[SKILL_COUNT] =
{
	"Blows up under who steps on it. Crawling over it is safe.",
	"Hurts, holds and leaves him bleeding until he bandages.",
	"Whoever steps on it moves very slowly.",
	"Blocks the way and the bullets until it is destroyed.",
	"Stick it on a wall or on the floor and blow it up when you want. Bullets set it off too.",
	"Bites, holds him for some seconds and leaves him bleeding until he bandages.",
	"Looks like the bag of a dead player, but it blows up. A shot sets it off.",
	"A cloud that nobody sees through. More points: it lasts longer.",
	"You run and jump for longer.",
	"A faster bandage, that also gives health.",
	"More magazines from your next life.",
	"Health comes back by itself, not while you bleed or burn.",
	"The bags of the dead also give you ammo, up to what you come in with.",
};
static const char	*skill_keys[SKILL_COUNT] = { "{mine}", "{wire}", "{mud}", "{hedgehog}", "{c4}, then {detonate}",
	"{beartrap}", "{fakebag}", "{smoke}", NULL, "{bandage}", NULL, NULL, NULL };

// - and + of a row
static int Point_Flags (edict_t *ent, soldier_class_t *c, point_kind_t kind, int n)
{
	int		flags = 0, count, rank = Soldier_Ranks (c, kind, &count)[n];

	if (rank > 0 && !Soldier_RespecWait (ent) && Soldier_PointCost (ent, kind, n) <= ent->client->pers.credits)
		flags |= F_MINUS;
	if (rank < Soldier_RankMax (kind, n) && Soldier_PointsLeft (c, kind) > 0 && (kind != POINT_UPGRADE || Soldier_UpgradeWorks (ent, n)))
		flags |= F_PLUS;
	return flags;
}

static void Point_Row (int n, int x, int y, int w, int rank, int max, int flags, const char *name, const char *value)
{
	Element ('P', n, flags, Piece ("P %i %i %i %i %i %i %i \"%s\" \"%s\" ", n, x, y, w, rank, max, flags, name, value));
}

static void Points_Left (soldier_class_t *c, point_kind_t kind, const char *name)
{
	int		left = Soldier_PointsLeft (c, kind);

	Piece ("t 10 2 %c l \"%i %s point%s\" ", left ? 'o' : 'd', left, name, (left == 1) ? "" : "s");
}

// the button for all of them and a line with what he has to know
static void Point_Foot (edict_t *ent, panel_t *p, soldier_class_t *c, point_kind_t kind)
{
	int		cost = Soldier_PointCost (ent, kind, -1), one = 0;
	char	text[32] = "Take all back";
	int		count, i, spent = 0, wait = Soldier_RespecWait (ent), *ranks = Soldier_Ranks (c, kind, &count);

	for (i = 0; i < count; i++)
	{
		spent += ranks[i];
		if (ranks[i] && Soldier_PointCost (ent, kind, i) > one)
			one = Soldier_PointCost (ent, kind, i);
	}
	if (cost)
		Com_sprintf (text, sizeof(text), "Take all back: %i", cost);
	Button (N_BUTTON, 4, 214, 120, 18, (spent && !wait && cost <= ent->client->pers.credits) ? 0 : F_DISABLED, text);

	if (Note_Now (p))
		Piece ("t 132 219 r l \"%s\" ", p->note);
	else if (wait && spent)
		Piece ("t 132 219 r l \"Points back in %i s, out of the fight\" ", wait);
	else if (!Soldier_InPlay (ent) && !level.intermissiontime)
		Piece ("t 132 219 y l \"Close this to come in\" ");
	else if (one)
		Piece ("t 132 219 %c l \"Taking a point back costs %i credits\" ", (one > ent->client->pers.credits) ? 'r' : 'd', one);
	else
		Piece ("t 132 219 d l \"Take them back when you want\" ");
}

static void Skills_Build (edict_t *ent, panel_t *p, soldier_class_t *c)
{
	char	text[32];
	int		i, y, one = (p->sel >= 1 && p->sel <= SKILL_COUNT) ? p->sel - 1 : 0;

	Points_Left (c, POINT_SKILL, "skill");
	for (i = 0; i < SKILL_COUNT; i++)
	{
		Soldier_SkillText (ent, i, c->skill[i], text, sizeof(text));
		Point_Row (i + 1, 4, 16 + SKILL_STEP * i, 290, c->skill[i], Soldier_RankMax (POINT_SKILL, i),
			Point_Flags (ent, c, POINT_SKILL, i) | F_HOVER, skill_info[i].name, c->skill[i] ? text : "");
	}

	// the one under the mouse, whole: what it is, what it gives and what one more would give
	Piece ("g 302 16 154 190 ");
	Piece ("t 310 24 o l \"%s\" ", skill_info[one].name);
	Piece ("w 310 38 140 n \"%s\" ", skill_help[one]);
	y = 98;
	if (skill_keys[one])
		Piece ("t 310 %i d l \"Key\" t 310 %i w l \"%s\" ", y, y + 11, skill_keys[one]);
	Soldier_SkillText (ent, one, c->skill[one], text, sizeof(text));
	Piece ("t 310 %i d l \"Now\" t 310 %i w l \"%s\" ", y + 34, y + 45, c->skill[one] ? text : "-");
	if (c->skill[one] < Soldier_RankMax (POINT_SKILL, one))
	{
		Soldier_SkillText (ent, one, c->skill[one] + 1, text, sizeof(text));
		Piece ("t 310 %i d l \"With one more\" t 310 %i g l \"%s\" ", y + 68, y + 79, text);
	}
	Point_Foot (ent, p, c, POINT_SKILL);
}

// "+4%: 104 in the chest"
static void Weapon_Text (panel_gun_t *gun, int upgrade, int rank, int decimals, char *text, int size)
{
	float	n = Weapon_Number (gun, upgrade, rank);
	char	percent[16], number[40] = "";

	Soldier_UpgradeText (upgrade, rank, percent, sizeof(percent));
	if (upgrade == UP_NOISE)
	{
		Com_sprintf (text, size, "%.0f%% noise", 100 * (1 - Soldier_UpgradeGain (upgrade, rank)));
		return;
	}

	if (n > 0 && upgrade == UP_DAMAGE)
		Com_sprintf (number, sizeof(number), "%.*f %s", decimals, n, gun->what);
	else if (n > 0 && upgrade == UP_FIRERATE)
		Com_sprintf (number, sizeof(number), "%s", Gun_RateText (n, decimals));
	else if (n > 0)
		Com_sprintf (number, sizeof(number), "%.*f s", decimals, n);

	if (!number[0])
		Com_sprintf (text, size, "%s", percent);
	else if (rank)
		Com_sprintf (text, size, "%s: %s", percent, number);
	else
		Com_sprintf (text, size, "%s", number);
}

// "88% recoil, aims 12% faster, walks at 64%": only what that weapon has
static void Handling_Text (gitem_t *weapon, int rank, char *text, int size)
{
	float	gain = Soldier_UpgradeGain (UP_HANDLING, rank), walk = (1 + gain) / TRUESIGHT_FACTOR;

	if (weapon->position == LOC_FLAME)
	{
		Com_sprintf (text, size, "Nothing with this weapon");
		return;
	}
	Com_sprintf (text, size, "%.0f%% recoil", 100 * (1 - gain));
	if (rank && weapon->position != LOC_SNIPER && weapon->position != LOC_ROCKET)
		Com_sprintf (text + strlen (text), size - strlen (text), ", aims %.0f%% faster", 100 * gain);
	Com_sprintf (text + strlen (text), size - strlen (text), ", aiming walks at %.0f%%", 100 * ((walk < 1) ? walk : 1));
}

// how many the numbers of a rank and the next one need to be different on the screen
static int Weapon_Decimals (panel_gun_t *gun, int upgrade, int rank)
{
	int		decimals = (upgrade == UP_DAMAGE) ? 0 : 1;
	float	a = Weapon_Number (gun, upgrade, rank), b = Weapon_Number (gun, upgrade, (rank < UPGRADE_MAX) ? rank + 1 : rank - 1);
	char	now[16], next[16];

	if (upgrade == UP_FIRERATE && a > 0 && a < 1)		// seconds for each shot
	{
		a = 1 / a;
		b = 1 / b;
	}
	Com_sprintf (now, sizeof(now), "%.*f", decimals, a);
	Com_sprintf (next, sizeof(next), "%.*f", decimals, b);
	return strcmp (now, next) ? decimals : decimals + 1;
}

static void Weapon_Build (edict_t *ent, panel_t *p, soldier_class_t *c)
{
	gitem_t		*weapon = FFA_ClassWeapon (ent);
	panel_gun_t	gun;
	char		text[64];
	int			i, mags = Soldier_MoreMags (ent);

	if (!weapon)
		return;
	Panel_Gun (weapon, ent->client->resp.mos, &gun);
	gun.rounds = Gun_FullRounds (ent, gun.rounds);
	mags += gun.mags;
	Points_Left (c, POINT_UPGRADE, "weapon");
	Piece ("m 4 28 150 120 0 \"%s\" ", Model (weapon));
	Piece ("t 79 156 o c \"%s\" ", weapon->pickup_name);
	Piece ("t 79 168 n c \"%i round%s\" ", gun.rounds, (gun.rounds == 1) ? "" : "s");
	Piece ("t 79 178 n c \"%i magazine%s\" ", mags, (mags == 1) ? "" : "s");
	for (i = 0; i < UPGRADE_COUNT; i++)
	{
		int		y = 20 + 38 * i, decimals = Weapon_Decimals (&gun, i, c->upgrade[i]);

		Point_Row (i + 1, 172, y, 284, c->upgrade[i], UPGRADE_MAX, Point_Flags (ent, c, POINT_UPGRADE, i),
			upgrade_info[i].name, "");
		if (i == UP_HANDLING)
			Handling_Text (weapon, c->upgrade[i], text, sizeof(text));
		else
			Weapon_Text (&gun, i, c->upgrade[i], decimals, text, sizeof(text));
		Piece ("t 178 %i w l \"%s\" ", y + 16, text);
		if (c->upgrade[i] < UPGRADE_MAX && Soldier_UpgradeWorks (ent, i))
		{
			if (i == UP_HANDLING)
				Handling_Text (weapon, c->upgrade[i] + 1, text, sizeof(text));
			else
				Weapon_Text (&gun, i, c->upgrade[i] + 1, decimals, text, sizeof(text));
			Piece ("t 178 %i g l \"%s\" ", y + 26, text);
		}
	}
	Point_Foot (ent, p, c, POINT_UPGRADE);
}

static void Talents_Build (edict_t *ent, panel_t *p, soldier_class_t *c)
{
	soldier_info_t	*info = talent_info[ent->client->resp.mos];
	char			text[48];
	int				i, y = 20;

	Points_Left (c, POINT_TALENT, "talent");
	Piece ("t 452 2 d r \"One every two levels\" ");
	for (i = 0; i < TALENTS_PER_CLASS; i++)
	{
		if (!info[i].name)
			continue;
		// the first one is of his class, the others of everybody
		Com_sprintf (text, sizeof(text), "%s only", ent->client->resp.team_on->mos[ent->client->resp.mos]->name);
		Point_Row (i + 1, 4, y, 452, c->talent[i], TALENT_MAX, Point_Flags (ent, c, POINT_TALENT, i), info[i].name, i ? "" : text);
		if (c->talent[i])
		{
			Talents_Text (ent->client->resp.mos, i, c->talent[i], text, sizeof(text));
			Piece ("t 10 %i w l \"%s\" ", y + 18, text);
		}
		if (c->talent[i] < TALENT_MAX)
		{
			Talents_Text (ent->client->resp.mos, i, c->talent[i] + 1, text, sizeof(text));
			Piece ("t 452 %i g r \"%s\" ", y + 18, text);
		}
		y += 38;
	}
	Point_Foot (ent, p, c, POINT_TALENT);
}

static void Points_Click (edict_t *ent, panel_t *p, int n, int part)
{
	point_kind_t	kind = tab_points[p->tab];
	char			why[96];

	if (n == N_BUTTON)
		Soldier_ResetPoints (ent, kind, why, sizeof(why));
	else if (part)
		Soldier_ChangePoint (ent, kind, n - 1, (part == 1) ? -1 : 1, why, sizeof(why));
	else
		return;		// on the name: only chooses it
	p->note[0] = 0;
	Note (p, why);
}

/*
======================================================================
GEAR: what he wears at the left, his backpack in the middle and the one under the mouse at the right
======================================================================
*/

#define GEAR_SIZE	42		// of a square
#define GEAR_STEP	44
#define PACK_X		156
#define PACK_WIDE	4
#define ONE_X		340		// the sheet of a piece

static const char	quality_color[GEAR_QUALITIES + 1] = { 'd', 'w', 'b', 'o' };

// which model, the color of its quality, and a mark: + better than his, - he wears none of that kind, . nothing to say
static void Gear_Squares (edict_t *ent, int first, int count, int x, int y, int wide, int flags, const char *models)
{
	soldier_t	*s = Soldier_Get (ent);
	char		cells[GEAR_PLACES * 3 + 1];
	int			i;
	qboolean	ok;

	for (i = 0; i < count; i++)
	{
		gear_t	*g = &s->gear[first + i];

		if (g->quality)
			Com_sprintf (cells + 3 * i, 4, "%i%c%c", g->kind, quality_color[g->quality], (first && Gear_IsBetter (ent, g)) ? '+' : '.');
		else if (!first)
			Com_sprintf (cells + 3 * i, 4, "%id-", i);
		else
			strcpy (cells + 3 * i, "...");
	}
	ok = Piece ("I %i %i %i %i %i %i %i \"%s\" \"%s\" ", N_GEAR + first, x, y, wide, GEAR_SIZE, GEAR_STEP, flags, models, cells);
	for (i = 0; i < count; i++)
		if (!first || s->gear[first + i].quality)
			Element ('I', N_GEAR + first + i, flags, ok);
}

static void Gear_Sum (edict_t *ent, int affix, const char *name, const char *format, float scale)
{
	int		n = Gear_Total (ent, affix);
	char	text[24];

	if (!n)
		return;
	Com_sprintf (text, sizeof(text), (char *)format, n * scale);
	Sheet_Value (name, "%s", text);
}

static void Gear_Build (edict_t *ent, panel_t *p)
{
	soldier_t	*s = Soldier_Get (ent);
	gitem_t		*weapon = FFA_ClassWeapon (ent);
	gear_t		*g, *mine;
	char		text[160], name[32], models[160];
	int			i, y, one = p->sel - N_GEAR, used = 0, rounds;

	s->gear_new = false;
	for (i = GEAR_KINDS; i < GEAR_PLACES; i++)
		used += (s->gear[i].quality > 0);

	// models/<path>/tris.md2 travels as <path>
	for (i = 0, models[0] = 0; i < GEAR_KINDS; i++)
		Com_sprintf (models + strlen (models), sizeof(models) - strlen (models), "%s%.*s", i ? "|" : "",
			(int)strlen (gear_info[i].model) - 16, gear_info[i].model + 7);
	Piece ("t 0 0 o l \"Wearing\" ");
	Gear_Squares (ent, 0, GEAR_KINDS, 0, 12, 1, F_HOVER, models);
	Piece ("t %i 0 o l \"Backpack\" t %i 0 %c r \"%i of %i\" ", PACK_X, PACK_X + PACK_WIDE * GEAR_STEP - 2, (used < GEAR_PACK) ? 'd' : 'r',
		used, GEAR_PACK);
	Gear_Squares (ent, GEAR_KINDS, GEAR_PACK, PACK_X, 12, PACK_WIDE, F_HOVER | F_MINUS, "");

	Piece ("s 48 12 100 144 \"%s\" \"%s\" ", skins[ent - g_edicts - 1], Sheet_Hands (weapon));
	Sheet_Begin ();
	Gear_Sum (ent, AFFIX_DAMAGE, "Each hit", "-%.0f", 1);
	Gear_Sum (ent, AFFIX_HEADSHOT, "Stops headshots", "%.0f%%", 1);
	Gear_Sum (ent, AFFIX_BLEED, "Does not bleed", "%.0f%%", 1);
	if (weapon && Gun_NumbersOf (weapon, ent->client->resp.mos) &&
		(rounds = Gear_Rounds (ent, (int)Gun_NumbersOf (weapon, ent->client->resp.mos)[GUN_ROUNDS])) > 0)
		Sheet_Value ("Rounds", "+%i", rounds);
	if (Gear_Mags (ent))
		Sheet_Value ("Magazines", "+%i", Gear_Mags (ent));
	Gear_Sum (ent, AFFIX_REGEN, "Health in 2 s", "+%.1f", 0.1f);
	Gear_Sum (ent, AFFIX_SPEED, "Speed", "+%.0f%%", 1);
	if (sheet.lines)
		Piece ("v 48 162 100 \"%s\" ", sheet.text);
	else
		Piece ("w 48 162 100 d \"You wear nothing yet\" ");

	if (Note_Now (p))
		Piece ("w %i 150 174 y \"%s\" ", PACK_X, p->note);
	else
		Piece ("w %i 150 174 d \"%s\" ", PACK_X, used ? "Click: wear it or take it off. Right button: sell it. The arrow: better than yours." :
			"Who you kill drops a piece at times. Walk over it to take it.");

	// the one under the mouse
	Piece ("g %i 12 120 222 ", ONE_X);
	if (one < 0 || one >= GEAR_PLACES || (one >= GEAR_KINDS && !s->gear[one].quality))
	{
		Piece ("w %i 20 106 d \"Put the mouse on a piece to see what it gives.\" ", ONE_X + 7);
		return;
	}
	g = &s->gear[one];
	if (!g->quality)
	{
		Com_sprintf (name, sizeof(name), "%s", gear_info[one].name);
		name[0] = toupper (name[0]);
		Gear_KindText (ent, one, "\\n", text, sizeof(text));
		Piece ("t %i 20 o l \"%s\" t %i 34 d l \"It can give\" w %i 46 106 n \"%s\" ", ONE_X + 7, name, ONE_X + 7, ONE_X + 7, text);
		return;
	}
	Gear_Name (g, name, sizeof(name));
	Gear_Text (ent, g, false, "\\n", text, sizeof(text));
	Piece ("t %i 20 %c l \"%s\" w %i 34 106 w \"%s\" ", ONE_X + 7, quality_color[g->quality], name, ONE_X + 7, text);
	y = 90;
	if (one >= GEAR_KINDS)
	{
		mine = &s->gear[g->kind];
		Piece ("l %i %i 106 t %i %i d l \"You wear\" ", ONE_X + 7, y - 6, ONE_X + 7, y);
		if (mine->quality)
		{
			Gear_Name (mine, name, sizeof(name));
			Gear_Text (ent, mine, false, "\\n", text, sizeof(text));
			Piece ("t %i %i %c l \"%s\" w %i %i 106 n \"%s\" ", ONE_X + 7, y + 12, quality_color[mine->quality], name, ONE_X + 7, y + 26, text);
		}
		else
			Piece ("t %i %i n l \"Nothing\" ", ONE_X + 7, y + 12);
		Piece ("t %i 206 g l \"Click: wear it\" t %i 218 d l \"Right button: sell, %i cr\" ", ONE_X + 7, ONE_X + 7, Gear_Price (g));
	}
	else
		Piece ("t %i 218 g l \"Click: take it off\" ", ONE_X + 7);
}

static void Gear_Click (edict_t *ent, panel_t *p, int n, int part)
{
	char	why[96];

	if (part == 1)
		Gear_Sell (ent, n - N_GEAR, why, sizeof(why));
	else
		Gear_Use (ent, n - N_GEAR, why, sizeof(why));
	p->note[0] = 0;
	Note (p, why);
}

/*
======================================================================
TEAM
======================================================================
*/

#define TEAM_ROWS	16

static void Team_Build (edict_t *ent, panel_t *p)
{
	int		team, i, k, n, x, sorted[MAX_CLIENTS], mine = ent->client->resp.team_on ? ent->client->resp.team_on->index : -1;
	char	text[TEAM_ROWS * 32], name[20], why[96];

	for (team = 0; team < 2; team++)
	{
		if (!team_list[team])
			continue;
		for (i = n = 0; i < game.maxclients; i++)
		{
			client_respawn_t	*r = &game.clients[i].resp;

			if (!g_edicts[i + 1].inuse || !r->team_on || r->team_on->index != team)
				continue;
			for (k = n++; k > 0 && game.clients[sorted[k - 1]].resp.score < r->score; k--)
				sorted[k] = sorted[k - 1];
			sorted[k] = i;
		}

		x = team * 234;
		Piece ("g %i 0 226 200 ", x);
		Piece ("t %i 6 %c l \"%s: %i\" ", x + 8, team ? 'a' : 'b', Clean (team_list[team]->teamname, name, 17), n);
		Piece ("t %i 6 w r \"%i\" ", x + 218, team_list[team]->kills);
		Piece ("l %i 17 210 ", x + 8);
		// in columns: the client puts what goes after two spaces in the place of its letter
		Piece ("w %i 21 210 d \"%-15s %2s %5s\" ", x + 8, "Name", "Lv", "Kills");
		for (i = 0, text[0] = 0; i < n && i < TEAM_ROWS; i++)
		{
			gclient_t	*cl = &game.clients[sorted[i]];

			k = strlen (text);
			Com_sprintf (text + k, sizeof(text) - k, "%s%-15.15s %2i %5i", i ? "\\n" : "", Clean (cl->pers.netname, name, 16),
				Soldier_Level (&g_edicts[sorted[i] + 1]), cl->resp.ffa_kills);
		}
		Piece ("w %i 32 210 n \"%s\" ", x + 8, text);

		if (team == mine)
			Piece ("t %i 212 g c \"Your team\" ", x + 113);
		else if (mine >= 0)
		{
			qboolean	no = TDM_WhyNot (ent, team, why, sizeof(why));

			Com_sprintf (text, sizeof(text), "Join %s", Clean (team_list[team]->teamname, name, 17));
			Button (team + 1, x + 13, 204, 200, 20, no ? F_DISABLED : 0, text);
			if (no)
				Piece ("t %i 227 r c \"%s\" ", x + 113, why);
			else if (Soldier_InPlay (ent))
				Piece ("t %i 227 d c \"You die to change\" ", x + 113);
		}
	}
}

/*
======================================================================
VOTE
======================================================================
*/

static int			vote_maps_n;
static const char	*vote_maps[20];

static qboolean Vote_AtEnd (void)
{
	return (level.intermissiontime && level.map_vote_time > 0);
}

static void Vote_Row (int n, int x, int y, int w, int flags, const char *text, const char *right)
{
	char	name[24];

	Element ('R', n, flags, Piece ("R %i %i %i %i 16 %i \"%s\" \"%s\" ", n, x, y, w, flags, Clean (text, name, sizeof(name)), right));
}

// what our own maps are: their names say little
static const char *Vote_About (const char *map)
{
	static const char	*about[][2] = {{"ffa_juno", "beach"}, {"ffa_jungle", "jungle"}, {"ffa_reactor", "reactor"},
							{"ffa_stcroix", "village"}, {"ffa_omaha", "bunkers"}, {"ffa_bocage", "farm"}};
	int					i;

	if (!Q_stricmp ((char *)map, level.mapname))
		return "now";
	for (i = 0; i < (int)(sizeof(about) / sizeof(about[0])); i++)
		if (!Q_stricmp ((char *)map, (char *)about[i][0]))
			return about[i][1];
	return "";
}

static void Vote_Build (edict_t *ent, panel_t *p)
{
	vote_view_t	v;
	char		text[96], name[64];
	int			i;

	if (Vote_AtEnd ())
	{
		int		left = (int)(MapVote_Seconds () + level.map_vote_time - level.time);

		Piece ("t 230 4 o c \"Vote for the next map: %i s\" ", (left > 0) ? left : 0);
		for (i = 0; i < votemaps_count && i < VOTE_OPTIONS; i++)
		{
			char	*mode = (vote_by_modes && votemodes[i] != VMODE_NORMAL) ? (char *)MapVote_ModeLabel (votemodes[i]) : "";

			Com_sprintf (text, sizeof(text), "%s%s%s", mode, (mode[0] && mapvotes[i]) ? ", " : "",
				mapvotes[i] ? va("%i vote%s", mapvotes[i], (mapvotes[i] == 1) ? "" : "s") : "");
			Vote_Row (i + 1, 60, 24 + 22 * i, 340, ent->client->voted ? F_DISABLED : 0, votemaps[i], text);
		}
		if (ent->client->voted)
			Piece ("t 230 214 g c \"You have voted\" ");
		return;
	}

	if (Vote_View (ent, &v))
	{
		Piece ("t 230 30 w c \"%s\" ", Clean (v.caller, name, sizeof(name)));
		Piece ("t 230 44 n c \"wants to %s\" ", Clean (v.what, name, sizeof(name)));
		Piece ("t 230 70 n c \"%i yes, %i no. %i more to win, %i s left\" ", v.yes, v.no, v.needed - v.yes, v.seconds);
		Button (N_YES, 80, 96, 140, 24, (v.can ? 0 : F_DISABLED) | ((v.mine > 0) ? F_ACTIVE : 0), "Yes");
		Button (N_NO, 240, 96, 140, 24, (v.can ? 0 : F_DISABLED) | ((v.mine < 0) ? F_ACTIVE : 0), "No");
		return;
	}

	vote_maps_n = Vote_Maps (vote_maps, sizeof(vote_maps) / sizeof(vote_maps[0]));
	if (Vote_WhyNot (ent, text, sizeof(text)))
		Piece ("t 230 2 r c \"%s\" ", text);
	else
		Piece ("t 230 2 o c \"Click to ask for a vote: a map, or how many bots\" ");
	if (Bots_Most ())
	{
		Piece ("t 4 210 o l \"Bots\" ");
		for (i = 0; i <= BOTS_MOST && i <= Bots_Most (); i += 2)
			Button (N_BOTS + i / 2, 46 + 34 * i, 206, 62, 18, (text[0] ? F_DISABLED : 0) | ((i == Bots_Wanted ()) ? F_ACTIVE : 0),
				i ? va ("%i", i) : "None");
	}
	for (i = 0; i < vote_maps_n; i++)
		Vote_Row (i + 1, 4 + (i / 10) * 230, 18 + 18 * (i % 10), 222, text[0] ? F_DISABLED : 0, vote_maps[i],
			Vote_About (vote_maps[i]));
	if (!vote_maps_n)
		Piece ("t 230 60 d c \"There are no maps for this mode\" ");
}

static void Vote_Click (edict_t *ent, panel_t *p, int n)
{
	if (Vote_AtEnd ())
		MapVote_Cast (ent, n - 1);
	else if (n == N_YES || n == N_NO)
		Vote_Answer (ent, n == N_YES);
	else if (n >= N_BOTS && n <= N_BOTS + BOTS_MOST / 2)
		Vote_ProposeBots (ent, 2 * (n - N_BOTS));
	else if (n >= 1 && n <= vote_maps_n)
		Vote_Propose (ent, vote_maps[n - 1]);
}

/*
======================================================================
HELP
======================================================================
*/

static void Help_Build (edict_t *ent, panel_t *p)
{
	Piece ("t 0 0 o l \"Keys, or commands\" ");
	Piece ("w 0 12 200 n \"{soldier}: your soldier\\n{mine}: mine\\n{wire}: barbed wire\\n{mud}: mud\\n{hedgehog}: hedgehog\\n{c4}: TNT charge\\n{detonate}: set it off\\n{beartrap}: bear trap\\n{fakebag}: trap bag\\n{smoke}: smoke grenade\\n{bandage}: bandage\\n{gear}: gear\\n{skills}: skills\\n"
		"{talents}: talents\\n{dday_menu_class}: class\\n{help}: scores%s\" ", Vote_IsOn () ? " | {vote}: vote a map" : "");
	Piece ("t 212 0 o l \"Money\" ");
	Piece ("w 212 12 248 n \"Who dies drops a bag. Whoever takes it keeps its credits: they pay for taking points back.\" ");
	Piece ("t 212 44 o l \"Traps\" ");
	Piece ("w 212 56 248 n \"Each one has its wait. A new one takes the place of your oldest one. Yours do not hurt you.\" ");
	Piece ("t 212 98 o l \"Bleeding\" ");
	Piece ("w 212 110 248 n \"The barbed wire leaves you bleeding. Stand still and use the bandage.%s\" ",
		Traps_HealAmount (NULL) ? " The Medic also heals himself with it." : "");
	Piece ("t 212 162 o l \"Points\" ");
	Piece ("w 212 174 248 n \"Each level gives one for skills and one for the weapon; every two, a talent. Move them when you want, out "
		"of the fight.\" ");
	if (!level.intermissiontime)
		Button (N_BUTTON, 4, 214, 180, 18, 0, ent->flyingnun ? "Stop watching" : "Only watch");
	Button (N_SOLDIER, 212, 214, 180, 18, 0, "Name and password");
}

static void Help_Click (edict_t *ent, panel_t *p, int n)
{
	if (n == N_SOLDIER)
	{
		PMenu_Close (ent);
		stuffcmd (ent, "menu_soldier\n");		// a page of the menu of the client
		return;
	}
	if (level.intermissiontime)
		return;
	PMenu_Close (ent);
	if (!ent->flyingnun && flyingnun_password->string[0])
	{
		safe_cprintf (ent, PRINT_HIGH, "It has a password: type \"observer <password>\".\n");
		return;
	}
	DoObserverMode (ent);
}

/*
======================================================================
THE PANEL
======================================================================
*/

static qboolean Tab_Shown (edict_t *ent, int tab)
{
	if (tab == PANEL_TEAM)
		return (Mode_Teams () && team_list[0] && team_list[1]);
	if (tab == PANEL_GEAR)
		return Panel_HasGear (ent);
	if (tab == PANEL_DEATH)
		return (Death_Last (ent) != NULL);
	if (tab == PANEL_VOTE)
		return level.intermissiontime ? Vote_AtEnd () : Vote_IsOn ();
	return true;
}

/*
======================================================================
DEATH: what killed him the last time
======================================================================
*/

#define DEATH_X		166			// at the right of the body
#define DEATH_ROW	12

// a column of the list, without the last hit, that goes over it
static void Death_Column (death_t *d, int x, char *(*cell) (death_t *d, death_hit_t *h))
{
	char	text[256];
	int		i, len = 0;

	text[0] = 0;
	for (i = 1; i < d->count; i++)
	{
		Com_sprintf (text + len, sizeof(text) - len, "%s%s", (i > 1) ? "\\n" : "", cell (d, &d->hit[i]));
		len = strlen (text);
	}
	Piece ("t %i 126 w l \"%s\" ", x, cell (d, &d->hit[0]));
	if (len)
		Piece ("k %i %i %i n \"%s\" ", x, 126 + DEATH_ROW + 2, DEATH_ROW, text);
}

static char *Death_When (death_t *d, death_hit_t *h)
{
	return (d->time - h->time < 0.05) ? "Last hit" : va("-%.1f s", d->time - h->time);
}

static char *Death_Who (death_t *d, death_hit_t *h)
{
	static char	name[20];

	return h->name[0] ? Clean (h->name, name, sizeof(name)) : "-";
}

static char *Death_What (death_t *d, death_hit_t *h)
{
	return (h->times > 1) ? va("%s x%i", h->with, h->times) : h->with;
}

static char *Death_Place (death_t *d, death_hit_t *h)
{
	return h->helmet ? "Helmet" : (char *)death_where[h->where];
}

static char *Death_Damage (death_t *d, death_hit_t *h)
{
	return h->helmet ? "Saved you" : va("%i", h->damage);
}

static void Death_Build (edict_t *ent, panel_t *p)
{
	death_t		*d = Death_Last (ent);
	death_hit_t	*last = &d->hit[0], *first = &d->hit[0];
	char		body[96] = "", name[20], kind[64];
	int			sum[WHERE_COUNT], i, x = DEATH_X;

	// where: the body, with what each part took
	memset (sum, 0, sizeof(sum));
	for (i = 0; i < d->count; i++)
	{
		sum[d->hit[i].where] += d->hit[i].damage;
		if (d->hit[i].first < first->first)
			first = &d->hit[i];
	}
	for (i = WHERE_HEAD; i < WHERE_COUNT; i++)
		Com_sprintf (body + strlen (body), sizeof(body) - strlen (body), sum[i] ? "%s%s -%i" : "%s", (i > WHERE_HEAD) ? "|" : "",
			death_where[i], sum[i]);
	Piece ("g 0 0 156 206 H 4 8 150 190 %i \"%s\" ", last->where - 1, body);

	// who
	if (last->where != WHERE_NONE)
		Com_sprintf (kind, sizeof(kind), "%s, %s", last->with, death_where[last->where]);
	else
		Com_sprintf (kind, sizeof(kind), "%s", last->with);
	if (d->killer)
	{
		Piece ("s %i 0 80 104 \"%s\" \"%s\" ", x, d->skin, d->hands);
		x += 92;
		Piece ("t %i 2 d l \"Killed by\" t %i 14 o l \"%s\" t %i 26 n l \"Level %i %s\" ", x, x, Clean (d->name, name, sizeof(name)), x,
			d->level, d->mos);
		if (d->meters >= 5 && last->by >= 0 && last->where != WHERE_NONE && last->mod != MOD_BEARTRAP)
			Piece ("t %i 44 w l \"%s, from %i m\" ", x, kind, d->meters);
		else
			Piece ("t %i 44 w l \"%s\" ", x, kind);
		if (d->health)
		{
			Piece ("t %i 62 n l \"%i of %i health left\" ", x, d->health, d->max_health);
			Piece ("b %i 73 %i 6 %i %i r ", x, 460 - x, d->health, d->max_health);
		}
		else
			Piece ("t %i 62 n l \"Died too\" ", x);
		if (d->back)
			Piece ("t %i 88 g l \"You hit back for %i\" ", x, d->back);
	}
	else
		Piece ("t %i 2 d l \"You died\" t %i 14 o l \"%s\" ", x, x, kind);

	// the last hits
	x = DEATH_X;
	Piece ("t %i 112 d l \"Before\" t %i 112 d l \"Hit by\" t %i 112 d l \"With\" t %i 112 d l \"Where\" t %i 112 d l \"Damage\" ",
		x, x + 42, x + 120, x + 212, x + 256);
	Piece ("g %i 122 %i %i ", x - 4, 460 - x + 4, DEATH_ROW + 1);
	Death_Column (d, x, Death_When);
	Death_Column (d, x + 42, Death_Who);
	Death_Column (d, x + 120, Death_What);
	Death_Column (d, x + 212, Death_Place);
	Death_Column (d, x + 256, Death_Damage);

	if (d->time - first->first < 0.05)
		Piece ("t 4 218 n l \"From %i health to 0 at once\" ", first->health);
	else
		Piece ("t 4 218 n l \"From %i health to 0 in %.1f s\" ", first->health, d->time - first->first);
	if (Panel_Passing (ent))
		Button (N_BUTTON, 340, 214, 120, 18, 0, "Keep it open");
	else if (!Soldier_InPlay (ent) && !level.intermissiontime)
		Piece ("t 460 219 y r \"Close this to come in\" ");
}

qboolean Panel_Passing (edict_t *ent)
{
	return (Panel_IsOpen (ent) && Panel_Get (ent)->passing && Panel_Get (ent)->tab == PANEL_DEATH);
}

// he was firing: a click of those outside of the panel closes it before he sees it
qboolean Panel_JustDied (edict_t *ent)
{
	return (Panel_Passing (ent) && level.time < Panel_Get (ent)->died + DEATH_CLICKS && level.time >= Panel_Get (ent)->died);
}

static qboolean Tab_Disabled (edict_t *ent, int tab)
{
	if (tab_points[tab] != POINT_KINDS)
		return !Soldier_Class (ent);
	if (tab == PANEL_SOLDIER || tab == PANEL_GEAR)
		return !Soldier_Class (ent);
	return (tab == PANEL_TEAM && level.intermissiontime);
}

static void Panel_Tab (edict_t *ent, panel_t *p, panel_tab_t tab)
{
	p->tab = tab;
	p->sel = -1;
	p->id = p->id % 9999 + 1;		// what he pressed in the other one does nothing in this one
	p->note[0] = 0;
	p->changed = true;
	p->mos = ent->client->resp.newmos ? ent->client->resp.newmos : ent->client->resp.mos;
	if (p->mos <= NONE || p->mos >= MAX_MOS)
		p->mos = INFANTRY;
}

static void Panel_Build (edict_t *ent, panel_t *p)
{
	soldier_class_t	*c = Soldier_Class (ent);
	char			title[64], right[64];
	int				i;

	if (!Tab_Shown (ent, p->tab) || Tab_Disabled (ent, p->tab))
		Panel_Tab (ent, p, PANEL_CLASS);
	p->changed = false;

	out.p = p;
	out.len = 0;
	out.text[0] = 0;
	p->count = p->dropped = 0;

	if (p->tab == PANEL_SOLDIER || p->tab == PANEL_DEATH)
	{
		if (p->tab == PANEL_DEATH)
			strcpy (title, Soldier_InPlay (ent) ? "Your last death" : "You are dead");
		else
			Clean (ent->client->pers.netname, title, sizeof(title));
		Com_sprintf (right, sizeof(right), "%i credits", ent->client->pers.credits);
	}
	else if (c)
	{
		Com_sprintf (title, sizeof(title), "%s", ent->client->resp.team_on->mos[ent->client->resp.mos]->name);
		if (c->level < Soldier_LevelMax ())
			Com_sprintf (right, sizeof(right), "Level %i, XP %i/%i, %i credits", c->level, c->xp, Soldier_LevelCost (c->level), ent->client->pers.credits);
		else
			Com_sprintf (right, sizeof(right), "Level %i, %i credits", c->level, ent->client->pers.credits);
	}
	else
	{
		Com_sprintf (title, sizeof(title), "%s", ent->client->resp.team_on ? "Choose your class" : "You are watching");
		Com_sprintf (right, sizeof(right), "%i credits", ent->client->pers.credits);
	}
	Piece ("dpanel %i %i %i %i \"%s\" \"%s\" ", p->id, PANEL_W, PANEL_H, p->sel, title, right);

	for (i = 0; i < PANEL_TABS; i++)
	{
		int		left = (c && tab_points[i] != POINT_KINDS) ? Soldier_PointsLeft (c, tab_points[i]) : 0;
		int		flags = (i == p->tab ? F_ACTIVE : 0) | (Tab_Disabled (ent, i) ? F_DISABLED : 0) |
			((left || (i == PANEL_GEAR && Soldier_Get (ent)->gear_new)) ? F_GOLD : 0);

		if (!Tab_Shown (ent, i))
			continue;
		if (left)
			Element ('T', TAB_FIRST + i, flags, Piece ("T %i %i \"%s %i\" ", TAB_FIRST + i, flags, tab_name[i], left));
		else
			Element ('T', TAB_FIRST + i, flags, Piece ("T %i %i \"%s\" ", TAB_FIRST + i, flags, tab_name[i]));
	}

	switch (p->tab)
	{
	case PANEL_SOLDIER:	Sheet_Build (ent, p, c);	break;
	case PANEL_SKILLS:	Skills_Build (ent, p, c);	break;
	case PANEL_WEAPON:	Weapon_Build (ent, p, c);	break;
	case PANEL_TALENTS:	Talents_Build (ent, p, c);	break;
	case PANEL_GEAR:	Gear_Build (ent, p);		break;
	case PANEL_TEAM:	Team_Build (ent, p);		break;
	case PANEL_VOTE:	Vote_Build (ent, p);		break;
	case PANEL_HELP:	Help_Build (ent, p);		break;
	case PANEL_DEATH:	Death_Build (ent, p);		break;
	default:			Class_Build (ent, p);		break;
	}
	if (out.len)
		out.text[--out.len] = 0;		// the last space
}

static void Panel_Show (edict_t *ent, panel_t *p)
{
	pmenuhnd_t	*hnd = gi.TagMalloc (sizeof(*hnd), TAG_TEMP);

	memset (hnd, 0, sizeof(*hnd));
	hnd->panel = true;
	hnd->cur = -1;
	ent->client->menu = hnd;
	ent->client->inmenu = true;
	ent->client->layout_type = SHOW_SCORES;		// for STAT_LAYOUTS
	ent->client->chasetarget = NULL;			// the wheel would change who he watches
	p->sent[0] = 0;
	p->changed = true;
	p->sent_frame = 0;
}

qboolean Panel_Open (edict_t *ent, panel_tab_t tab)
{
	panel_t	*p;

	if (!Mode_Classes () || !ent->inuse || !Panel_HasClient (ent))
		return false;

	p = Panel_Get (ent);
	if (tab == PANEL_LAST)
		tab = !ent->client->resp.mos ? PANEL_CLASS : (p->tab == PANEL_DEATH) ? p->back : p->tab;
	p->passing = false;
	if (!Panel_IsOpen (ent))
	{
		PMenu_Close (ent);
		Panel_Tab (ent, p, tab);
		Panel_Show (ent, p);
	}
	else if (p->tab != tab)
		Panel_Tab (ent, p, tab);
	return true;
}

qboolean Panel_OpenDeath (edict_t *ent)
{
	panel_t		*p = Panel_Get (ent);
	panel_tab_t	before = (p->tab == PANEL_DEATH) ? p->back : p->tab;

	if (!Panel_Open (ent, PANEL_DEATH))
		return false;
	p->back = before;
	p->passing = true;
	p->died = level.time;
	return true;
}

qboolean Panel_Toggle (edict_t *ent, panel_tab_t tab)
{
	if (!Panel_IsOpen (ent) || (tab != PANEL_LAST && Panel_Get (ent)->tab != tab) || Class_First (ent) || Vote_AtEnd ())
		return false;
	PMenu_Close (ent);
	return true;
}

void Panel_Reopen (edict_t *ent)
{
	Panel_Show (ent, Panel_Get (ent));
}

// a dead player sees the last layout he got, menu or not: it has to be another one
void Panel_Closed (edict_t *ent)
{
	Panel_Get (ent)->sent[0] = 0;
	gi.WriteByte (svc_layout);
	gi.WriteString ("");
	gi.unicast (ent, true);
}

void Panel_RunFrame (void)
{
	int		i;

	for (i = 1; i <= game.maxclients; i++)
	{
		edict_t	*ent = &g_edicts[i];
		panel_t	*p = &panels[i - 1];

		if (!ent->inuse || !Panel_IsOpen (ent))
			continue;
		if (level.framenum >= p->sent_frame && level.framenum - p->sent_frame < (p->changed ? PANEL_FAST : PANEL_FRAMES))
			continue;

		p->sent_frame = level.framenum;
		Panel_Build (ent, p);
		if (!strcmp (out.text, p->sent))
			continue;
		strcpy (p->sent, out.text);
		gi.WriteByte (svc_layout);
		gi.WriteString (out.text);
		gi.unicast (ent, true);
	}
}

/*
======================================================================
WHAT COMES FROM THE PLAYER
======================================================================
*/

static element_t *Panel_Find (panel_t *p, int n)
{
	int		i;

	for (i = 0; i < p->count; i++)
	{
		if (p->element[i].n == n)
			return &p->element[i];
	}
	return NULL;
}

// part 0 the element, 1 its -, 2 its +
static void Panel_Use (edict_t *ent, panel_t *p, element_t *e, int part)
{
	int		n = e->n;

	if (e->flags & F_DISABLED)
		return;
	if (part && ((e->type != 'P' && e->type != 'I') || !(e->flags & (part == 1 ? F_MINUS : F_PLUS))))
		return;

	p->changed = true;
	if (e->type == 'T')
	{
		p->passing = false;
		if (n - TAB_FIRST != p->tab)
			Panel_Tab (ent, p, n - TAB_FIRST);
		return;
	}
	if (e->type == 'P' || e->type == 'C' || e->type == 'I')
		p->sel = n;

	switch (p->tab)
	{
	case PANEL_SOLDIER:	Sheet_Click (ent, p, n);			break;
	case PANEL_CLASS:	Class_Click (ent, p, n);			break;
	case PANEL_SKILLS:
	case PANEL_WEAPON:
	case PANEL_TALENTS:	Points_Click (ent, p, n, part);		break;
	case PANEL_GEAR:	Gear_Click (ent, p, n, part);		break;
	case PANEL_TEAM:
		PMenu_Close (ent);
		TDM_AskTeam (ent, n - 1);
		break;
	case PANEL_VOTE:	Vote_Click (ent, p, n);				break;
	case PANEL_HELP:	Help_Click (ent, p, n);				break;
	case PANEL_DEATH:	p->passing = false;					break;		// "Keep it open"
	default:												break;
	}
}

void Cmd_PanelClick_f (edict_t *ent)
{
	panel_t		*p = Panel_Get (ent);
	element_t	*e;
	int			part = atoi (gi.argv (3));

	// without a panel, or for the one of before: a click that was on its way
	if (!Panel_IsOpen (ent) || atoi (gi.argv (1)) != p->id || part < 0 || part > 2)
		return;
	ent->client->pers.afk_check_time = level.framenum;		// he is there, though he does not move
	e = Panel_Find (p, atoi (gi.argv (2)));
	if (e)
		Panel_Use (ent, p, e, part);
}

// the pointer rests on an element that asked for it: only shows it
void Cmd_PanelHover_f (edict_t *ent)
{
	panel_t		*p = Panel_Get (ent);
	element_t	*e;

	if (!Panel_IsOpen (ent) || atoi (gi.argv (1)) != p->id)
		return;
	e = Panel_Find (p, atoi (gi.argv (2)));
	if (!e || !(e->flags & F_HOVER) || (e->flags & F_DISABLED) || p->sel == e->n)
		return;

	ent->client->pers.afk_check_time = level.framenum;
	p->sel = e->n;
	if (p->tab == PANEL_CLASS && e->type == 'C')
		p->mos = e->n;
	p->changed = true;
}

// the wheel and the keys go through what can be pressed, and then the other tabs
void Panel_Key (edict_t *ent, panel_key_t key)
{
	panel_t		*p = Panel_Get (ent);
	element_t	*e = Panel_Find (p, p->sel), *list[PANEL_ELEMENTS];
	int			i, n = 0, at = -1;

	ent->client->pers.afk_check_time = level.framenum;
	if (key == PANEL_KEY_USE || key == PANEL_KEY_DROP)
	{
		if (e && e->type == 'P')
			Panel_Use (ent, p, e, (key == PANEL_KEY_DROP) ? 1 : 2);
		else if (e && e->type == 'I' && key == PANEL_KEY_DROP)
			Panel_Use (ent, p, e, 1);
		else if (e && key == PANEL_KEY_USE)
			Panel_Use (ent, p, e, 0);
		return;
	}

	for (i = 0; i < p->count; i++)
		if (p->element[i].type != 'T')
			list[n++] = &p->element[i];
	for (i = 0; i < p->count; i++)
		if (p->element[i].type == 'T' && !(p->element[i].flags & (F_ACTIVE | F_DISABLED)))
			list[n++] = &p->element[i];
	if (!n)
		return;
	for (i = 0; i < n; i++)
		if (list[i] == e)
			at = i;

	// the one he was on is gone (he sold it): on from its place
	if (at < 0 && p->sel >= 0 && p->sel < TAB_FIRST)
	{
		for (i = 0; i < n && list[i]->type != 'T'; i++)
		{
			if (list[i]->n < p->sel)
				at = i;
			else
				break;
		}
		if (at >= 0 && key == PANEL_KEY_PREV)
			at = (at + 1) % n;
	}

	if (at < 0)
		at = (key == PANEL_KEY_NEXT) ? 0 : n - 1;
	else
		at = (at + (key == PANEL_KEY_NEXT ? 1 : n - 1)) % n;
	p->sel = list[at]->n;
	if (p->tab == PANEL_CLASS && list[at]->type == 'C')
		p->mos = p->sel;
	p->changed = true;
}

void Panel_Print (edict_t *ent)
{
	panel_t	*p = Panel_Get (ent);

	if (!Panel_IsOpen (ent))
		gi.dprintf ("no panel\n");
	else
		gi.dprintf ("panel %s id %i sel %i bytes %i elements %i dropped %i\n", tab_name[p->tab], p->id, p->sel, (int)strlen (p->sent),
			p->count, p->dropped);
}
