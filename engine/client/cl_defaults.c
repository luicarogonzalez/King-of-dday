/*
cl_defaults.c -- what a new player starts with, and what "Reset" in the options goes back to

The keys are D-Day: Normandy's own (its config.cfg), with the traps, the bandage and the panels of
this mod on the keys it left for picking weapons up: here each class has a single weapon. A folder
without config.cfg gets all of them; one that comes from the old D-Day keeps its keys and only the
new commands are added, on the keys that are free (CL_DefaultBinds).
*/

#include "client.h"

typedef struct
{
	const char	*key;
	const char	*command;
	qboolean	added;		// doesn't exist in the old D-Day
} defaultbind_t;

static const defaultbind_t default_binds[] =
{
	{"w",			"+forward"},
	{"s",			"+back"},
	{"a",			"+moveleft"},
	{"d",			"+moveright"},
	{"UPARROW",		"+forward"},
	{"DOWNARROW",	"+back"},
	{"LEFTARROW",	"+moveleft"},
	{"RIGHTARROW",	"+moveright"},
	{"SPACE",		"+moveup"},
	{"CTRL",		"stance"},
	{"SHIFT",		"+speed"},

	{"MOUSE1",		"+attack"},
	{"MOUSE2",		"use weapon"},
	{"MOUSE3",		"reload"},
	{"r",			"reload"},
	{"MWHEELUP",	"use weapon1"},
	{"MWHEELDOWN",	"use melee"},
	{"1",			"use melee"},
	{"2",			"use weapon2"},
	{"3",			"use weapon1"},
	{"4",			"beartrap",		true},
	{"5",			"fakebag",		true},
	{"e",			"use weapon1"},
	{"f",			"use weapon2"},
	{"g",			"smoke",		true},
	{"v",			"arty"},
	{"x",			"drop ammo"},

	{"6",			"mine",			true},
	{"7",			"wire",			true},
	{"8",			"mud",			true},
	{"9",			"hedgehog",		true},
	{"0",			"c4",			true},
	{"z",			"detonate",		true},
	{"c",			"bandage",		true},

	{"TAB",			"soldier"},
	{"q",			"help"},
	{"m",			"dday_menu_class"},
	{",",			"vote",			true},
	{"n",			"skills",		true},
	{"k",			"talents",		true},
	{"b",			"dday_menu_main"},
	{"HOME",		"observer"},
	{"ENTER",		"invuse"},
	{"KP_ENTER",	"invuse"},
	{"[",			"invprev"},
	{"]",			"invnext"},
	{"PGUP",		"invprev"},
	{"PGDN",		"invnext"},

	{"t",			"messagemode"},
	{"y",			"messagemode2"},
	{"KP_PLUS",		"vote yes"},
	{"KP_MINUS",	"vote no"},

	{"F1",			"vv"},
	{"F2",			"aa"},
	{"F3",			"bb"},
	{"F4",			"cc"},
	{"F5",			"zz"},
	{"F6",			"ee"},
	{"F7",			"ff"},
	{"F8",			"mm"},
	{"F9",			"gg"},
	{"F10",			"ww"},
	{"F11",			"ii"},
	{"F12",			"hh"},
	{"h",			"dd"},
	{"i",			"gear",			true},
	{"j",			"xx"},
	{"l",			"ss"},
	{"o",			"kk"},
	{"p",			"jj"},
	{"u",			"ll"},
	{"SEMICOLON",	"qq"},

	{"INS",			"screenshot"},
	{"PAUSE",		"pause"},
};

// the shouts, as in D-Day's autoexec.cfg (which runs later and wins): each one alternates its voices
static const char *default_aliases[] =
{
	"alias vv v1", "alias v1 \"shout thanks1; wave 1; alias vv v2\"", "alias v2 \"shout thanks2; wave 1; alias vv v1\"",
	"alias aa a1", "alias a1 \"shout yes1; wave 1; alias aa a2\"", "alias a2 \"shout yes2; wave 1; alias aa a1\"",
	"alias bb b1", "alias b1 \"shout no1; wave 0; alias bb b2\"", "alias b2 \"shout no2; wave 0; alias bb b1\"",
	"alias cc c1", "alias c1 \"shout cover1; wave 0; alias cc c2\"", "alias c2 \"shout cover2; wave 0; alias cc c3\"",
	"alias c3 \"shout cover3; wave 0; alias cc c1\"",
	"alias zz z1", "alias z1 \"shout move1; wave 4; alias zz z2\"", "alias z2 \"shout move2; wave 4; alias zz z1\"",
	"alias ee e1", "alias e1 \"shout left1; wave 4; alias ee e2\"", "alias e2 \"shout left2; wave 4; alias ee e1\"",
	"alias ff f1", "alias f1 \"shout right1; wave 4; alias ff f2\"", "alias f2 \"shout right2; wave 4; alias ff f1\"",
	"alias gg g1", "alias g1 \"say_team Attack!!; shout attack1; wave 4; alias gg g2\"",
	"alias g2 \"say_team Attack!!; shout attack2; wave 4; alias gg g1\"",
	"alias hh h1", "alias h1 \"say_team Retreat!!; shout retreat1; wave 3; alias hh h2\"",
	"alias h2 \"say_team Retreat!!; shout retreat2; wave 3; alias hh h1\"",
	"alias ii i1", "alias i1 \"say_team Get on my shoulders!; shout shoulders1; alias ii i2\"",
	"alias i2 \"say_team Get on my shoulders!; shout shoulders2; alias ii i1\"",
	"alias jj j1", "alias j1 \"say_team Incoming!!!; shout incoming1; alias jj j2\"",
	"alias j2 \"say_team Incoming!!!; shout incoming2; alias jj j1\"",
	"alias kk k1", "alias k1 \"shout follow1; wave 3; alias kk k2\"", "alias k2 \"shout follow2; wave 3; alias kk k1\"",
	"alias ww w1", "alias w1 \"shout funny1; wave 2; alias ww w2\"", "alias w2 \"shout funny2; wave 2; alias ww w3\"",
	"alias w3 \"shout funny3; wave 2; alias ww w1\"",
	"alias ll l1", "alias l1 \"say_team Sniper!!!; shout sniper1; wave 4; alias ll l2\"",
	"alias l2 \"say_team Sniper!!!; shout sniper2; wave 4; alias ll l1\"",
	"alias qq q1", "alias q1 \"say_team Squad, Cease Fire!!; shout cease1; alias qq q2\"",
	"alias q2 \"say_team Squad, Cease Fire!!; shout cease2; alias qq q1\"",
	"alias xx x1", "alias x1 \"shout eye1; alias xx x2\"", "alias x2 \"shout smoke1; alias xx x1\"",
	"alias mm \"say_team Medic!!; wave 3; shout medic; medic\"",
	"alias ss \"shout grenade1; wave 4\"",
	"alias dd \"shout help1; wave 3\"",
};

typedef struct
{
	const char	*name;
	const char	*value;
	int			flags;
	qboolean	screen;		// how the picture gets to the screen: a reset leaves it as it is
} defaultcvar_t;

static const defaultcvar_t default_cvars[] =
{
	{"skin",			"usa/usa",		CVAR_USERINFO | CVAR_ARCHIVE},
	{"rate",			"25000",		CVAR_USERINFO | CVAR_ARCHIVE},
	{"msg",				"0",			CVAR_USERINFO | CVAR_ARCHIVE},
	{"hand",			"0",			CVAR_USERINFO | CVAR_ARCHIVE},
	{"fov",				"90",			CVAR_USERINFO | CVAR_ARCHIVE},
	{"cl_run",			"1",			CVAR_ARCHIVE},
	{"freelook",		"1",			CVAR_ARCHIVE},
	{"lookspring",		"0",			CVAR_ARCHIVE},
	{"lookstrafe",		"0",			CVAR_ARCHIVE},
	{"sensitivity",		"3",			CVAR_ARCHIVE},
	{"m_pitch",			"0.022",		CVAR_ARCHIVE},
	{"m_filter",		"0",			CVAR_ARCHIVE},
	{"crosshair",		"0",			CVAR_ARCHIVE},
	{"viewsize",		"100",			CVAR_ARCHIVE},
	{"s_volume",		"0.5",			CVAR_ARCHIVE},
	{"s_khz",			"44",			CVAR_ARCHIVE},
	{"allow_download",	"1",			CVAR_ARCHIVE},		// the server's code would say 0
	{"r_maxfps",		"1000",			CVAR_ARCHIVE},
	{"cl_dlight_scale",	"1",			CVAR_ARCHIVE},
	{"cl_blend_scale",	"1",			CVAR_ARCHIVE},
	{"scr_minichat",	"1",			CVAR_ARCHIVE},		// the chat in its own box: the deaths scroll at the top

	{"gl_hudscale",		"0",			CVAR_ARCHIVE},		// from the height of the screen
	{"gl_modulate",		"2",			CVAR_ARCHIVE},
	{"gl_texturemode",	"GL_LINEAR_MIPMAP_LINEAR", CVAR_ARCHIVE},
	{"gl_ext_texture_filter_anisotropic", "1", CVAR_ARCHIVE},
	{"gl_ext_max_anisotropy", "8",		CVAR_ARCHIVE},
	{"gl_picmip",		"0",			CVAR_ARCHIVE},
	{"vid_gamma",		"1",			CVAR_ARCHIVE},
	{"r_saturation",	"1",			CVAR_ARCHIVE},
	{"r_contrast",		"1",			CVAR_ARCHIVE},
	{"r_brightness",	"1",			CVAR_ARCHIVE},
	{"r_gamma",			"1",			CVAR_ARCHIVE},

	{"vid_fullscreen",	"1",			CVAR_ARCHIVE,	true},
	{"gl_mode",			"15",			CVAR_ARCHIVE,	true},	// the desktop's own size
	{"gl_swapinterval",	"1",			CVAR_ARCHIVE,	true},
};

#define COUNT(a)	((int)(sizeof(a) / sizeof(a[0])))

static qboolean CL_CommandBound (const char *command)
{
	int	i;

	for (i = 0; i < 256; i++)
		if (keybindings[i] && !Q_stricmp (keybindings[i], command))
			return true;
	return false;
}

// every key as a new player has it
void CL_DefaultBinds (void)
{
	int	i;

	for (i = 0; i < 256; i++)
		if (keybindings[i] && keybindings[i][0])
			Key_SetBinding (i, "");
	for (i = 0; i < COUNT (default_binds); i++)
		Key_SetBinding (Key_StringToKeynum ((char *)default_binds[i].key), (char *)default_binds[i].command);
}

// the options as a new player has them; the name, the password and the screen's size stay
void CL_DefaultCvars (void)
{
	int	i;

	for (i = 0; i < COUNT (default_cvars); i++)
		if (!default_cvars[i].screen)
			Cvar_Set (default_cvars[i].name, default_cvars[i].value);
}

/*
================
CL_InitDefaults

Before anything else of the client registers its variables, and after config.cfg: only what the
player never set gets a value here.
================
*/
void CL_InitDefaults (void)
{
	cvar_t	*added;
	char	*bound;
	int		i, key;

	for (i = 0; i < COUNT (default_aliases); i++)
		Cbuf_AddText ((char *)va ("%s\n", default_aliases[i]));
	Cbuf_Execute ();

	for (i = 0; i < COUNT (default_cvars); i++)
		Cvar_Get (default_cvars[i].name, default_cvars[i].value, default_cvars[i].flags);

	// a name belongs to the first who uses it with a password: everybody starts with one of his own
	Cvar_Get ("name", va ("Soldier%i", 100 + (int)(randomMT () % 900)), CVAR_USERINFO | CVAR_ARCHIVE);

	added = Cvar_Get ("cl_ddaybinds", "0", CVAR_ARCHIVE);
	if (Sys_FileLength (va ("%s/config.cfg", FS_Gamedir ())) == -1)
		CL_DefaultBinds ();
	else if (!added->intvalue)
	{
		for (i = 0; i < COUNT (default_binds); i++)
		{
			if (!default_binds[i].added || CL_CommandBound (default_binds[i].command))
				continue;
			key = Key_StringToKeynum ((char *)default_binds[i].key);
			bound = keybindings[key];
			// picking up another weapon is of no use here, the teams are in the main menu too
			if (!bound || !bound[0] || !Q_stricmp (bound, "use pickup") || !Q_stricmp (bound, "dday_menu_team")
				|| !Q_stricmp (bound, "ss"))
				Key_SetBinding (key, (char *)default_binds[i].command);
		}

		// of the days of the modem: the game sends more than that now
		if (Cvar_IntValue ("rate") < 15000)
			Cvar_Set ("rate", "25000");
	}
	// TAB was the scoreboard: now it is the soldier, and the scoreboard is on the key next to it
	if (added->intvalue < 2 && !CL_CommandBound ("soldier"))
	{
		bound = keybindings[K_TAB];
		if (!bound || !bound[0] || !Q_stricmp (bound, "help"))
		{
			Key_SetBinding (K_TAB, "soldier");
			bound = keybindings['q'];
			if (!CL_CommandBound ("help") && (!bound || !bound[0] || !Q_stricmp (bound, "autopickup")))
				Key_SetBinding ('q', "help");
		}
	}
	// the charge of TNT came later: only on keys that do nothing
	if (added->intvalue < 3)
	{
		if (!CL_CommandBound ("c4") && (!keybindings['0'] || !keybindings['0'][0]))
			Key_SetBinding ('0', "c4");
		if (!CL_CommandBound ("detonate") && (!keybindings['z'] || !keybindings['z'][0]))
			Key_SetBinding ('z', "detonate");
	}
	// and these three: their keys were of grenades and special weapons, that no class has here
	if (added->intvalue < 4)
	{
		static const char	*late[3][2] = {{"4", "beartrap"}, {"5", "fakebag"}, {"g", "smoke"}};

		for (i = 0; i < 3; i++)
		{
			key = Key_StringToKeynum ((char *)late[i][0]);
			bound = keybindings[key];
			if (!CL_CommandBound (late[i][1]) && (!bound || !bound[0] || !Q_stricmp (bound, "use grenades") || !Q_stricmp (bound, "use special")))
				Key_SetBinding (key, (char *)late[i][1]);
		}
	}
	// the gear goes on the I of inventory, and the joke that was there with the other shouts
	if (added->intvalue < 5 && !CL_CommandBound ("gear"))
	{
		bound = keybindings['i'];
		if (!bound || !bound[0])
			Key_SetBinding ('i', "gear");
		else if (!Q_stricmp (bound, "ww"))
		{
			Key_SetBinding ('i', "gear");
			if (!keybindings[K_F10] || !keybindings[K_F10][0])
				Key_SetBinding (K_F10, "ww");
		}
	}
	// the vote for a map: on its key, if it does nothing
	if (added->intvalue < 6 && !CL_CommandBound ("vote") && (!keybindings[','] || !keybindings[','][0]))
		Key_SetBinding (',', "vote");
	Cvar_Set ("cl_ddaybinds", "6");
}
