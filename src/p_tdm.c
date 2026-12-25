/*
======================================================================

TEAM DEATHMATCH (tdm 1): the two teams of the map, with the classes, levels, traps and bags of the Free For All

There is nothing to win until enough people are playing: a warmup, a countdown where everybody comes in again, and
the match, which the first team to the frag limit or the one ahead at the end of the time wins. The teams are kept
even: whoever comes in goes to the smaller one, and a dead player is moved when somebody leaves.

  tdm_minplayers	people needed for a match
  tdm_count_bots	1: the bots count as people for that
  tdm_countdown		seconds between having them and the match
  tdm_grace			seconds that a match goes on without them
  tdm_fraglimit		frags of a team to win (0 = none)
  tdm_timelimit		minutes (0 = none)
  tdm_suddendeath	seconds of "the next frag wins" after a tie (0 = a draw at once)
  tdm_win_xp		experience for each player of the winning team
  tdm_balance_time	seconds with 2 or more of difference before moving somebody (0 = never)

What belongs to any mode with two teams and classes asks Mode_Teams (); only the rules of this one ask G_IsTDM ().

======================================================================
*/

#include "g_local.h"
#include "p_soldier.h"

#define TDM_CS_CLOCK	(CS_PLAYERIDS - 1)	// the texts of the statusbar. The Free For All uses the same two slots
#define TDM_CS_STATUS	(CS_PLAYERIDS - 2)
#define TDM_STATUS_LEN	40					// letters in the 320 pixels where it is centered
#define TDM_ASK_WAIT	30					// seconds between two changes of team that a player asks for

typedef enum { TDM_WARMUP, TDM_COUNTDOWN, TDM_MATCH, TDM_OVER } tdm_state_t;

static cvar_t	*tdm;
static cvar_t	*tdm_minplayers, *tdm_count_bots, *tdm_countdown, *tdm_grace, *tdm_fraglimit, *tdm_timelimit;
static cvar_t	*tdm_suddendeath, *tdm_win_xp, *tdm_balance_time;

// all of it starts from zero with each level
static struct
{
	tdm_state_t	state;
	float		start;			// of the match
	float		until;			// end of the countdown, or of the sudden death (0 = there is none)
	float		short_since;	// playing with fewer people than the minimum since then
	float		uneven_since;	// 2 or more of difference between the teams since then
	qboolean	last_minute;	// already said
	edict_t		*moved;			// the last one that was moved: not twice in a row
	edict_t		*told;			// he knows that he will be moved
	int			joins;
	int			join[MAX_CLIENTS];		// order in which they came into their team
	float		next_ask[MAX_CLIENTS];
	char		clock[8], status[TDM_STATUS_LEN * 2];
} match;

void BOT_Respawn (edict_t *self);
void EndObserverMode (edict_t *ent);
void turret_off (edict_t *self);
void RemoveSandbags (void);
void EndDMLevel (void);
void centerprintall (char *mesg, ...);

void TDM_Init (void)
{
	tdm = gi.cvar ("tdm", "0", CVAR_SERVERINFO|CVAR_LATCH);
	tdm_minplayers = gi.cvar ("tdm_minplayers", "4", 0);
	tdm_count_bots = gi.cvar ("tdm_count_bots", "0", 0);
	tdm_countdown = gi.cvar ("tdm_countdown", "5", 0);
	tdm_grace = gi.cvar ("tdm_grace", "30", 0);
	tdm_fraglimit = gi.cvar ("tdm_fraglimit", "50", 0);
	tdm_timelimit = gi.cvar ("tdm_timelimit", "10", 0);
	tdm_suddendeath = gi.cvar ("tdm_suddendeath", "60", 0);
	tdm_win_xp = gi.cvar ("tdm_win_xp", "50", 0);
	tdm_balance_time = gi.cvar ("tdm_balance_time", "10", 0);
}

// with both, the Free For All goes first: a vote for it does not have to touch this one
qboolean G_IsTDM (void)
{
	return (tdm && tdm->value && deathmatch->value && !ctb_mode->value && !G_IsFFA ());
}

// two teams, classes and levels: here the next mode of this kind is added
qboolean Mode_Teams (void)
{
	return G_IsTDM ();
}

// where each player picks a class with a single weapon and has a level: the progression asks this
qboolean Mode_Classes (void)
{
	return (FFA_Classes () || Mode_Teams ());
}

// the objectives of the map are not used
qboolean Mode_NoObjectives (void)
{
	return (G_IsFFA () || G_IsTDM ());
}

// false when nothing that happens gives score, experience or bags
qboolean Mode_Counts (void)
{
	return (!G_IsTDM () || match.state == TDM_MATCH);
}

/*
======================================================================
TEAMS
======================================================================
*/

static qboolean TDM_HasTeams (void)
{
	return (team_list[0] && team_list[1]);
}

// he has come into the battle at least once: not in the menu of the classes, nor watching
static qboolean TDM_Playing (edict_t *ent)
{
	return (ent->inuse && ent->client && ent->client->resp.team_on && ent->client->resp.AlreadySpawned && !ent->flyingnun);
}

static qboolean TDM_IsDead (edict_t *ent)
{
	return (ent->deadflag || ent->health < 1 || ent->client->limbo_mode);
}

// all: also the ones who are still in the menu of the classes
static int TDM_Count (int team, qboolean all, edict_t *skip)
{
	edict_t	*e;
	int		i, n = 0;

	for (i = 1; i <= game.maxclients; i++)
	{
		e = &g_edicts[i];
		if (e == skip || !e->inuse || !e->client || !e->client->resp.team_on || e->client->resp.team_on->index != team)
			continue;
		if (all || TDM_Playing (e))
			n++;
	}
	return n;
}

static int TDM_People (void)
{
	int		i, n = 0;

	for (i = 1; i <= game.maxclients; i++)
	{
		if (TDM_Playing (&g_edicts[i]) && (!g_edicts[i].ai || tdm_count_bots->value))
			n++;
	}
	return n;
}

static int TDM_Levels (int team, edict_t *skip)
{
	int		i, n = 0;

	for (i = 1; i <= game.maxclients; i++)
	{
		if (&g_edicts[i] != skip && TDM_Playing (&g_edicts[i]) && g_edicts[i].client->resp.team_on->index == team)
			n += Soldier_Level (&g_edicts[i]);
	}
	return n;
}

// for somebody who comes in: the smaller team, the one that is losing, the one with less levels
TeamS_t *TDM_PickTeam (edict_t *ent)
{
	int		diff;

	if (!TDM_HasTeams ())
		return team_list[0];

	diff = TDM_Count (0, true, ent) - TDM_Count (1, true, ent);
	if (!diff)
		diff = team_list[0]->kills - team_list[1]->kills;
	if (!diff)
		diff = TDM_Levels (0, ent) - TDM_Levels (1, ent);
	if (!diff)
		diff = (rand() & 1) ? 1 : -1;

	return team_list[diff > 0];
}

void TDM_Joined (edict_t *ent)
{
	match.join[ent - g_edicts - 1] = ++match.joins;
	match.next_ask[ent - g_edicts - 1] = 0;
	safe_bprintf (PRINT_HIGH, "%s joins team %s.\n", ent->client->pers.netname, ent->client->resp.team_on->teamname);
}

// the slot is free: nothing here can be of the next one who uses it
void TDM_Forget (edict_t *gone)
{
	if (match.moved == gone)
		match.moved = NULL;
	if (match.told == gone)
		match.told = NULL;
}

// he goes on in the other team with his class, his score and his credits. He has to be dead: he comes in there with
// the uniform and the weapon of the new one
static void TDM_Switch (edict_t *ent, int team)
{
	Traps_Remove (ent);				// they would hurt who is with him now
	FFA_ForgetPlayer (ent);			// the same for his wounds
	ent->client->last_wound_inflictor = NULL;
	ent->enemy = NULL;				// the bleeding uses it
	ent->client->resp.team_on = team_list[team];
	match.join[ent - g_edicts - 1] = ++match.joins;
}

// also from the console (sv switch): it does not look at the numbers. Alive, he has to die for it, and with a wound
// it is a frag for the others, as always
void TDM_ChangeTeam (edict_t *ent, int team)
{
	if (!TDM_HasTeams () || !ent->client->resp.team_on || ent->client->resp.team_on->index == team)
		return;

	if (TDM_Playing (ent) && !TDM_IsDead (ent))
	{
		qboolean	unhurt = (ent->health >= Soldier_MaxHealth (ent));

		if (unhurt)
			ent->client->last_wound_inflictor = NULL;	// an old wound, that is cured
		T_Damage (ent, world, world, vec3_origin, ent->s.origin, vec3_origin, ent->health + 999, 0, DAMAGE_NO_PROTECTION,
			unhurt ? MOD_CHANGETEAM : MOD_CHANGETEAM_WOUNDED);
	}

	TDM_Switch (ent, team);
	safe_bprintf (PRINT_HIGH, "%s has switched to team %s.\n", ent->client->pers.netname, team_list[team]->teamname);
}

// true: he cannot go to that team now, and why (nothing when there is nobody to tell it to)
qboolean TDM_WhyNot (edict_t *ent, int team, char *why, int size)
{
	int		n = ent - g_edicts - 1;

	why[0] = 0;
	if (!TDM_HasTeams () || team < 0 || team > 1 || !ent->client->resp.team_on || ent->flyingnun || level.intermissiontime)
		return true;

	if (ent->client->resp.team_on->index == team)
		Com_sprintf (why, size, "Already on team %s!", team_list[team]->teamname);
	else if (TDM_Count (team, true, NULL) >= TDM_Count (!team, true, NULL))
		Com_sprintf (why, size, "It would leave the teams uneven");
	else if (level.time < match.next_ask[n])
		Com_sprintf (why, size, "You can change again in %i seconds", (int)(match.next_ask[n] - level.time) + 1);
	return why[0] != 0;
}

// from the menu of the teams
void TDM_AskTeam (edict_t *ent, int team)
{
	int		n = ent - g_edicts - 1;
	char	why[64];

	if (TDM_WhyNot (ent, team, why, sizeof(why)))
	{
		if (why[0])
			safe_cprintf (ent, PRINT_HIGH, "%s (%s %i, %s %i).\n", why, team_list[0]->teamname, TDM_Count (0, true, NULL),
				team_list[1]->teamname, TDM_Count (1, true, NULL));
		return;
	}

	match.next_ask[n] = level.time + TDM_ASK_WAIT;
	TDM_ChangeTeam (ent, team);
}

// people of a team, the last one to come in first; the one that was moved the last time is not there
static int TDM_LastJoined (int team, edict_t **list)
{
	edict_t	*e;
	int		i, k, n = 0;

	for (i = 1; i <= game.maxclients; i++)
	{
		e = &g_edicts[i];
		if (e == match.moved || !TDM_Playing (e) || e->ai || e->client->resp.team_on->index != team)
			continue;
		for (k = n++; k > 0 && match.join[list[k - 1] - g_edicts - 1] < match.join[i - 1]; k--)
			list[k] = list[k - 1];
		list[k] = e;
	}
	return n;
}

static void TDM_Move (edict_t *ent, int team)
{
	TDM_Switch (ent, team);
	match.moved = ent;
	match.told = NULL;
	match.uneven_since = 0;
	safe_bprintf (PRINT_HIGH, "%s goes to team %s, to keep the teams even.\n", ent->client->pers.netname, team_list[team]->teamname);
	safe_centerprintf (ent, "You are now in team %s\n\nto keep the teams even\n", team_list[team]->teamname);
}

// moves the last one who came into the bigger team as soon as he is dead; if he stays alive for long, the next ones.
// The bots go apart (TDM_Bots)
static void TDM_Balance (void)
{
	edict_t	*list[MAX_CLIENTS];
	int		diff = TDM_Count (0, false, NULL) - TDM_Count (1, false, NULL), from = (diff < 0), i, n;

	if (abs (diff) < 2 || tdm_balance_time->value <= 0)
	{
		if (match.told && abs (diff) < 2)
			safe_cprintf (match.told, PRINT_HIGH, "The teams are even again: you stay in yours.\n");
		match.told = NULL;
		match.uneven_since = 0;
		return;
	}
	if (!match.uneven_since)
		match.uneven_since = level.time;
	if (level.time < match.uneven_since + tdm_balance_time->value)
		return;

	n = TDM_LastJoined (from, list);
	for (i = 0; i < n; i++)
	{
		if (TDM_IsDead (list[i]))
		{
			TDM_Move (list[i], !from);
			return;
		}
		if (!match.told)
		{
			match.told = list[i];
			safe_cprintf (list[i], PRINT_HIGH, "The teams are uneven: when you die you go to team %s.\n", team_list[!from]->teamname);
		}
		if (level.time < match.uneven_since + 2 * tdm_balance_time->value)
			return;
	}
}

// alliedlevel and axislevel: players of the two teams together, half in each one. The bots fill what the people leave
void TDM_Bots (void)
{
	int		want = (int)((alliedlevel->value + axislevel->value + 1) / 2), team, i;

	if (!bots->value || !TDM_HasTeams () || level.framenum <= 40 || !Bots_Turn ())
		return;

	for (team = 0; team < 2; team++)
	{
		int		count = TDM_Count (team, true, NULL);

		if (count > want)
		{
			for (i = 1; i <= game.maxclients; i++)
			{
				if (g_edicts[i].inuse && g_edicts[i].ai && g_edicts[i].client->resp.team_on && g_edicts[i].client->resp.team_on->index == team)
				{
					BOT_RemoveBot ("", &g_edicts[i]);
					break;
				}
			}
		}
		else if (count < want && (team ? level.axis_cmps : level.allied_cmps) &&
			(level.framenum > 1800 || !playermaxforbots->value || HumanPlayerCount () < playermaxforbots->value))
			BOT_SpawnBot (team, "", "", NULL);
	}
}

// nobody hurts, slows, burns or wounds somebody of his team; himself, yes
qboolean Mode_FriendlyFire (edict_t *targ, edict_t *inflictor, edict_t *attacker)
{
	edict_t	*by = attacker;

	if (!targ || !targ->client || !Mode_Teams ())
		return false;

	// some things hurt on their own, with their author behind
	if (by && !by->client)
		by = (by->owner && by->owner->client) ? by->owner : by->master;
	if ((!by || !by->client) && inflictor && !inflictor->client)
		by = (inflictor->owner && inflictor->owner->client) ? inflictor->owner : inflictor->master;

	return (by && by->client && by != targ && OnSameTeam (by, targ));
}

// places where a player of this team can come in: the ones of any class, except the ones in the sky for the Airborne.
// The ones without a team are for whoever is farther from the enemy
qboolean TDM_OwnSpot (edict_t *ent, edict_t *spot)
{
	int		len;

	if (!spot->inuse || !spot->classname)
		return false;
	if (spot->obj_owner != ent->client->resp.team_on->index && spot->obj_owner != -1)
		return false;

	if (!Q_stricmp (spot->classname, "info_special_start"))
		return (ent->client->resp.mos == SPECIAL);
	if (!strcmp (spot->classname, "info_reinforcements_nearest"))
		return true;

	len = strlen (spot->classname);
	return (!Q_strncasecmp (spot->classname, "info_", 5) && len > 6 && !Q_stricmp (spot->classname + len - 6, "_start") &&
		strcmp (spot->classname, "info_team_start") && strcmp (spot->classname, "info_player_start"));
}

/*
======================================================================
THE MATCH
======================================================================
*/

static void TDM_ZeroScores (void)
{
	int		i;

	for (i = 0; i < 2; i++)
		team_list[i]->kills = team_list[i]->losses = team_list[i]->score = 0;

	for (i = 0; i < game.maxclients; i++)
	{
		client_respawn_t	*r = &game.clients[i].resp;

		r->score = r->points = r->ffa_kills = r->ffa_deaths = r->accuracy_hits = r->accuracy_misses = 0;
		r->stat_human_plus = r->stat_human_minus = r->stat_bot_plus = r->stat_bot_minus = 0;
	}
}

static void TDM_RemoveBags (void)
{
	int		i;

	for (i = game.maxclients + 1; i < globals.num_edicts; i++)
	{
		if (g_edicts[i].inuse && g_edicts[i].classname && !strcmp (g_edicts[i].classname, "moneybag"))
			G_FreeEdict (&g_edicts[i]);
	}
}

// nothing stays of the warmup: traps, bags, weapons on the ground, fire, sandbags, what is still flying
static void TDM_CleanGround (void)
{
	static char	*leftovers[] = {"fire", "rocket", "bolt", "hmg_bullet", "chute", NULL};
	edict_t		*e;
	int			i, k;

	Traps_RemoveAll ();
	TDM_RemoveBags ();
	RemoveSandbags ();

	for (i = 1; i < globals.num_edicts; i++)
	{
		e = &g_edicts[i];
		if (!e->inuse)
			continue;

		e->burnout = 0;			// the fire on him is one of the leftovers
		e->burner = NULL;
		if (e->client || !e->classname)
			continue;

		if (e->item && (e->spawnflags & (DROPPED_ITEM|DROPPED_PLAYER_ITEM)))
			G_FreeEdict (e);
		for (k = 0; e->inuse && leftovers[k]; k++)
		{
			if (!strcmp (e->classname, leftovers[k]))
				G_FreeEdict (e);
		}
	}
}

// comes in again with everything new, dead or alive. It is not a death
static void TDM_Respawn (edict_t *ent)
{
	Traps_Reset (ent);
	turret_off (ent);

	if (ent->ai)
	{
		if (ent->ai->camp_targ > -1)
			camp_spots[ent->ai->camp_targ].owner = NULL;
		ent->s.modelindex = ent->s.modelindex2 = 0;		// it leaves a body in the place, which was standing
		BOT_Respawn (ent);
		return;
	}

	PMenu_Close (ent);
	PutClientInServer (ent);

	// as after a death, but without the wait
	ent->movetype = MOVETYPE_NOCLIP;
	ent->solid = SOLID_NOT;
	ent->svflags |= SVF_NOCLIENT;
	ent->client->limbo_mode = true;
	ent->leave_limbo_time = 0;
	EndObserverMode (ent);
}

static void TDM_Start (void)
{
	edict_t	*list[MAX_CLIENTS];
	int		i, diff;

	TDM_CleanGround ();

	// all of them come in again, so there is no need to wait for a death
	while (tdm_balance_time->value > 0)
	{
		diff = TDM_Count (0, false, NULL) - TDM_Count (1, false, NULL);
		if (abs (diff) < 2 || !TDM_LastJoined (diff < 0, list))
			break;
		TDM_Move (list[0], diff > 0);
	}

	TDM_ZeroScores ();
	match.state = TDM_MATCH;
	match.start = level.time;
	match.until = match.short_since = match.uneven_since = 0;
	match.last_minute = false;

	for (i = 1; i <= game.maxclients; i++)
	{
		if (TDM_Playing (&g_edicts[i]))
			TDM_Respawn (&g_edicts[i]);
	}

	gi.dprintf ("TDM: the match begins, %i against %i\n", TDM_Count (0, false, NULL), TDM_Count (1, false, NULL));
	centerprintall ("The match begins!");
}

static void TDM_BackToWarmup (char *why)
{
	match.state = TDM_WARMUP;
	match.short_since = 0;
	TDM_ZeroScores ();
	TDM_RemoveBags ();
	centerprintall ("%s", why);
}

// winner -1: a draw
static void TDM_End (int winner)
{
	int		i;

	match.state = TDM_OVER;
	Last_Team_Winner = winner;

	if (winner < 0)
		safe_bprintf (PRINT_HIGH, "The match ends in a draw: %i - %i.\n", team_list[0]->kills, team_list[1]->kills);
	else
		safe_bprintf (PRINT_HIGH, "Team %s wins the match: %i - %i!\n", team_list[winner]->teamname, team_list[winner]->kills,
			team_list[!winner]->kills);

	for (i = 1; winner >= 0 && i <= game.maxclients; i++)
	{
		if (!TDM_Playing (&g_edicts[i]) || g_edicts[i].ai || g_edicts[i].client->resp.team_on->index != winner || tdm_win_xp->value < 1)
			continue;
		safe_cprintf (&g_edicts[i], PRINT_HIGH, "Your team wins: ");
		Soldier_AddXP (&g_edicts[i], (int)tdm_win_xp->value);
	}

	EndDMLevel ();
}

// seconds left, 0 without a limit
static float TDM_TimeLeft (void)
{
	float	left = match.start + tdm_timelimit->value * 60 - level.time;

	return (tdm_timelimit->value <= 0) ? 0 : (left > 0) ? left : 0;
}

static void TDM_CheckEnd (void)
{
	int			a = team_list[0]->kills, b = team_list[1]->kills, limit = (int)tdm_fraglimit->value;
	qboolean	over = (match.until || (limit > 0 && (a >= limit || b >= limit)) || (tdm_timelimit->value > 0 && !TDM_TimeLeft ()));

	if (over && a != b)
		TDM_End (a < b);
	else if (over && !match.until && tdm_suddendeath->value > 0)
	{
		match.until = level.time + tdm_suddendeath->value;
		centerprintall ("Sudden death!\n\nThe next frag wins");
	}
	else if (over && level.time >= match.until)
		TDM_End (-1);
	else if (!over && !match.last_minute && tdm_timelimit->value > 1 && TDM_TimeLeft () <= 60)
	{
		match.last_minute = true;
		gi.positioned_sound (vec3_origin, g_edicts, CHAN_AUTO, gi.soundindex ("misc/1_minute.wav"), 1, ATTN_NONE, 0);
		centerprintall ("One minute left");
	}
}

// one of the texts of the statusbar. It only travels when it changes; orange: the other color of the letters
static void TDM_Text (int cs, char *last, int size, char *text, int width, qboolean orange)
{
	char	out[TDM_STATUS_LEN * 2];
	int		i, len = strlen (text);

	if (!strcmp (last, text))
		return;
	Com_sprintf (last, size, "%s", text);

	Com_sprintf (out, sizeof(out), "%*s%.*s", (len && len < width) ? (width - len) / 2 : 0, "", width, text);
	for (i = 0; orange && out[i]; i++)
		out[i] |= 0x80;
	gi.configstring (cs, out);
}

static void TDM_Texts (int people, int need)
{
	char	status[64] = "", clock[8] = "";
	int		left = (int)ceil (TDM_TimeLeft ());

	switch (match.state)
	{
	case TDM_WARMUP:
		Com_sprintf (status, sizeof(status), "Waiting for players %i/%i", people, need);
		break;
	case TDM_COUNTDOWN:
		Com_sprintf (status, sizeof(status), "The match begins in %i", (int)ceil (match.until - level.time));
		break;
	case TDM_MATCH:
		if (match.short_since)
			Com_sprintf (status, sizeof(status), "Waiting for players %i/%i: %i", people, need,
				(int)ceil (match.short_since + tdm_grace->value - level.time));
		else if (match.until)
			Com_sprintf (status, sizeof(status), "Sudden death: %i", (int)ceil (match.until - level.time));
		if (tdm_timelimit->value > 0)
			Com_sprintf (clock, sizeof(clock), "%2i:%02i", (left / 60) % 100, left % 60);
		break;
	default:
		break;
	}

	TDM_Text (TDM_CS_CLOCK, match.clock, sizeof(match.clock), clock, 5, false);
	TDM_Text (TDM_CS_STATUS, match.status, sizeof(match.status), status, TDM_STATUS_LEN, true);
}

// every server frame until the match ends, from CheckDMRules
void TDM_RunFrame (void)
{
	int		people, need = (tdm_minplayers->value > 1) ? (int)tdm_minplayers->value : 1;

	if (!TDM_HasTeams ())
		return;

	people = TDM_People ();

	switch (match.state)
	{
	case TDM_WARMUP:
	case TDM_COUNTDOWN:
		TDM_ZeroScores ();
		if (match.state == TDM_WARMUP && people >= need)
		{
			match.state = TDM_COUNTDOWN;
			match.until = level.time + (tdm_countdown->value > 0 ? tdm_countdown->value : 0);
		}
		else if (match.state == TDM_COUNTDOWN && people < need)
			TDM_BackToWarmup (va("Waiting for players %i/%i", people, need));

		if (match.state == TDM_COUNTDOWN)
		{
			int		left = (int)((match.until - level.time) * 10 + 0.5);

			if (left <= 0)
				TDM_Start ();
			else if (left % 10 == 0)		// the number is in the statusbar
				gi.positioned_sound (vec3_origin, g_edicts, CHAN_AUTO, gi.soundindex ("misc/talk1.wav"), 1, ATTN_NONE, 0);
		}
		break;

	case TDM_MATCH:
		if (people >= need)
		{
			if (match.short_since)
				centerprintall ("The match goes on");
			match.short_since = 0;
		}
		else if (!match.short_since)
		{
			match.short_since = level.time;
			centerprintall ("Waiting for players %i/%i\n\nWithout them the match ends in %i seconds", people, need, (int)tdm_grace->value);
		}
		// with nobody left there is nothing to wait for: the next ones do not come into an old match
		if (match.short_since && (!people || level.time >= match.short_since + tdm_grace->value))
			TDM_BackToWarmup (va("Not enough players: the match does not go on.\n\nWaiting for players %i/%i", people, need));
		else
			TDM_CheckEnd ();
		break;

	default:
		break;
	}

	if (level.intermissiontime)
		return;
	TDM_Balance ();
	TDM_Texts (people, need);
}

// before the entities of the level are there
void TDM_LevelStart (void)
{
	memset (&match, 0, sizeof(match));
	Last_Team_Winner = 99;		// none yet
	initialize_random_seed ();
}

// when the level is ready: what the owner of the server has to know
void TDM_LevelCheck (void)
{
	if (G_IsFFA () && tdm && tdm->value)
		gi.dprintf ("WARNING: ffa and tdm are both 1: this is a Free For All. Set ffa 0 to play Team Deathmatch.\n");
	if (Mode_Teams () && !TDM_HasTeams ())
		gi.dprintf ("WARNING: Team Deathmatch needs a map with two teams (info_team_start) and %s has not: players cannot enter the game\n",
			level.mapname);
}

/*
======================================================================
SCREEN
======================================================================
*/

// the statusbar of the team game with its right column changed. Stats: 22 and 23 his team, 25 and 26 the other one,
// 24 clock, 27 what is going on, 14 his frags, and 2 and 12 credits and level as in the Free For All
char *TDM_Statusbar (char *base)
{
	static char	bar[4096];
	char		*end = strstr (base, "yt 17 ");

	if (!end || end - base > sizeof(bar) - 1024)
	{
		gi.dprintf ("WARNING: the statusbar of the Team Deathmatch could not be built\n");
		return base;
	}

	Com_sprintf (bar, sizeof(bar), "%.*s%s", (int)(end - base), base,
		"dscore 1 "					// our client draws it by itself until "dend"
		"if 24 yt 8 xr -48 stat_string 24 endif "
		"yt 22 xr -80 string2 \"YOUR TEAM\" "
		"if 22 yt 32 xr -40 pic 22 endif "
		"yt 36 xr -98 num 3 23 "
		"yt 70 xr -48 string2 \"ENEMY\" "
		"if 25 yt 80 xr -40 pic 25 endif "
		"yt 84 xr -98 num 3 26 "
		"yt 118 xr -32 string2 \"YOU\" "
		"yt 128 xr -58 num 3 14 "
		"if 1 "
		"yt 158 xr -64 string2 \"CREDITS\" "
		"yt 168 xr -90 num 5 2 "
		"yt 198 xr -48 string2 \"LEVEL\" "
		"yt 208 xr -42 num 2 12 "
		"endif "
		"if 27 yt 98 xv 0 stat_string 27 endif "
		"dend ");
	return bar;
}

void TDM_HudStats (edict_t *ent)
{
	short	*stats = ent->client->ps.stats;
	int		mine = ent->client->resp.team_on ? ent->client->resp.team_on->index : 0, i;

	for (i = 0; i < 2; i++)
	{
		int		team = i ? !mine : mine;
		int		icon = i ? STAT_TEAM1_ICON : STAT_TEAM0_ICON, kills = i ? STAT_TEAM1_KILLS : STAT_TEAM0_KILLS;

		stats[icon] = team_list[team] ? gi.imageindex (va("teams/%s", team_list[team]->teamid)) : 0;
		stats[kills] = team_list[team] ? team_list[team]->kills : 0;

		// at the end the one of the winner blinks
		if (level.intermissiontime && (Last_Team_Winner == team || Last_Team_Winner == -1) && level.framenum % 10 > 4)
			stats[icon] = 0;
	}

	stats[STAT_TEAM0_POINTS] = (match.clock[0] && !level.intermissiontime) ? TDM_CS_CLOCK : 0;
	stats[STAT_TEAM1_POINTS] = (match.status[0] && !level.intermissiontime) ? TDM_CS_STATUS : 0;
	stats[STAT_FRAGS] = ent->client->resp.score;
	stats[STAT_ROUNDS_ICON] = ent->client->pers.credits;
	if (!(stats[STAT_LAYOUTS] & 2))		// the client marks the selected item with this one
		stats[STAT_SELECTED_ITEM] = Soldier_Level (ent);
}

// both teams, one under the other, in the panel of the Free For All (320 x 332, dark from x 23 to 297 and from y 28 to
// 270). A client can have room for 1024 letters only, so the rows are short and there are 16 of them
#define BOARD_Y			-46
#define BOARD_X			40
#define BOARD_PLAYERS	16
#define BOARD_MAX		1000
#define BOARD_VICTORY_H	80		// pics/victory_<team>

static int TDM_Sorted (int team, int *sorted)
{
	int		i, k, n = 0;

	for (i = 0; i < game.maxclients; i++)
	{
		client_respawn_t	*r = &game.clients[i].resp;

		if (!g_edicts[i + 1].inuse || !r->team_on || r->team_on->index != team)
			continue;
		for (k = n++; k > 0 && game.clients[sorted[k - 1]].resp.score < r->score; k--)
			sorted[k] = sorted[k - 1];
		sorted[k] = i;
	}
	return n;
}

void TDM_ScoreboardMessage (edict_t *ent)
{
	static char	*short_class[MAX_MOS] = {"-", "Inf", "Off", "LMG", "HMG", "Sni", "Air", "Eng", "Med", "Fla"};
	char		string[1400], row[128], title[64];
	int			sorted[2][MAX_CLIENTS], total[2], show[2], team, i, y;

	if (!TDM_HasTeams ())
		return;

	for (team = 0; team < 2; team++)
		total[team] = show[team] = TDM_Sorted (team, sorted[team]);
	while (show[0] + show[1] > BOARD_PLAYERS)
		show[show[0] < show[1]]--;

	if (!level.intermissiontime)
		Com_sprintf (title, sizeof(title), "TEAM DEATHMATCH");
	else if (Last_Team_Winner == 0 || Last_Team_Winner == 1)
		Com_sprintf (title, sizeof(title), "%.12s WIN %i - %i", team_list[Last_Team_Winner]->teamname,
			team_list[Last_Team_Winner]->kills, team_list[!Last_Team_Winner]->kills);
	else
		Com_sprintf (title, sizeof(title), "DRAW %i - %i", team_list[0]->kills, team_list[1]->kills);

	Com_sprintf (string, sizeof(string), "xv 0 yv %d picn " FFA_PIC_SCORE " xv %d yv %d string2 \"%s\" "
		"xv %d yv %d string \"Png Name        Cla Lv   K   D\" ",
		BOARD_Y, 160 - 4 * (int)strlen (title), BOARD_Y + 30, title, BOARD_X, BOARD_Y + 44);

	y = BOARD_Y + 58;
	for (team = 0; team < 2; team++)
	{
		Com_sprintf (row, sizeof(row), "yv %d string2 \"%-12.12s (%i)%*i\" ", y, team_list[team]->teamname, total[team],
			(total[team] > 9) ? 13 : 14, team_list[team]->kills);
		strcat (string, row);
		y += 10;

		for (i = 0; i < show[team]; i++, y += 10)
		{
			gclient_t	*cl = &game.clients[sorted[team][i]];
			edict_t		*e = &g_edicts[sorted[team][i] + 1];

			if (e->ai)
				strcpy (title, "BOT");
			else
				Com_sprintf (title, sizeof(title), "%3i", (cl->ping > 999) ? 999 : cl->ping);

			Com_sprintf (row, sizeof(row), "yv %d %s \"%s %-11.11s %-3s %2i %3i %3i\" ", y, (e == ent) ? "string2" : "string",
				title, cl->pers.netname, short_class[(cl->resp.mos > NONE && cl->resp.mos < MAX_MOS) ? cl->resp.mos : 0],
				Soldier_Level (e), cl->resp.ffa_kills, cl->resp.ffa_deaths);
			if (strlen (string) + strlen (row) > BOARD_MAX)
				break;
			strcat (string, row);
		}
		y += 10;
	}

	// over the panel it needs a screen of 500 lines: with few players there is room in it
	if (level.intermissiontime && Last_Team_Winner < 2)
	{
		Com_sprintf (row, sizeof(row), "xv 0 yv %d picn victory_%s ",
			(show[0] + show[1] <= 9) ? BOARD_Y + 270 - BOARD_VICTORY_H : BOARD_Y - BOARD_VICTORY_H - 4,
			(Last_Team_Winner >= 0) ? team_list[Last_Team_Winner]->teamid : "none");
		if (strlen (string) + strlen (row) < sizeof(string))
			strcat (string, row);
	}

	gi.WriteByte (svc_layout);
	gi.WriteString (string);
}

// sv tdm: for the tests
void TDM_Print (void)
{
	static char	*names[] = {"warmup", "countdown", "match", "over"};
	int			i;

	if (!G_IsTDM () || !TDM_HasTeams ())
	{
		gi.dprintf ("This is not a Team Deathmatch.\n");
		return;
	}
	gi.dprintf ("%s%s score %i-%i players %i-%i people %i time %i left %i clock %s status %s\n", names[match.state],
		match.until && match.state == TDM_MATCH ? " sudden" : "", team_list[0]->kills, team_list[1]->kills, TDM_Count (0, false, NULL),
		TDM_Count (1, false, NULL), TDM_People (), (int)level.time, (int)TDM_TimeLeft (), match.clock, match.status);
	for (i = 1; i <= game.maxclients; i++)
	{
		edict_t	*e = &g_edicts[i];

		if (!e->inuse || !e->client || !e->client->resp.team_on)
			continue;
		gi.dprintf ("  %i %s team %i class %i level %i score %i kills %i deaths %i health %i%s%s\n", i - 1, e->client->pers.netname,
			e->client->resp.team_on->index, e->client->resp.mos, Soldier_Level (e), e->client->resp.score, e->client->resp.ffa_kills,
			e->client->resp.ffa_deaths, e->health, e->ai ? " bot" : "", TDM_Playing (e) ? "" : " menu");
	}
}
