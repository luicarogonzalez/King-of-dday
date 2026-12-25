/*
======================================================================

SPREE: who kills several without dying carries a flag on his back, the one of his country, that everybody can see

It is gone when he dies, watches or changes the map. Only what counts for the score counts here: no warmup, no team mates.
The model has the 302 frames of the soldiers and goes with them (tools/gen_spreeflag.py), so modelindex3 is all it takes.
He does not see his own flag: a message tells him.

======================================================================
*/

#include "g_local.h"
#include "p_soldier.h"

static cvar_t	*spree_kills;
static int		spree_model[2];		// of each team, in this level

void Spree_Init (void)
{
	spree_kills = gi.cvar ("spree_kills", "6", 0);		// in a row to carry the flag: more than 5. 0 = no flags
}

// the flags of the two countries of the map
void Spree_Level (void)
{
	static char		*nations[] = { "usa", "gbr", "rus", "pol", "ita", "jpn", "grm" };
	int				t, i;

	for (t = 0; t < 2; t++)
	{
		char	*nation = t ? "grm" : "usa";		// also for the Marines

		for (i = 0; team_list[t] && i < sizeof(nations) / sizeof(nations[0]); i++)
		{
			if (!Q_stricmp (team_list[t]->teamid, nations[i]))
				nation = nations[i];
		}
		if (team_list[t] && !Q_stricmp (team_list[t]->teamid, "usm"))
			nation = "usa";
		spree_model[t] = gi.modelindex (va("models/objects/spreeflag/%s.md2", nation));
	}
}

static qboolean Spree_HasFlag (edict_t *ent)
{
	return (spree_kills->value > 0 && Soldier_Get (ent)->spree >= (int)spree_kills->value);
}

void Spree_Kill (edict_t *killer, edict_t *victim)
{
	qboolean	had = Spree_HasFlag (killer);

	if (!Soldier_InPlay (killer) || OnSameTeam (killer, victim))		// a trap of somebody who is dead does not begin the next one
		return;

	Soldier_Get (killer)->spree++;
	if (had || !Spree_HasFlag (killer))
		return;

	safe_bprintf (PRINT_HIGH, "%s carries the flag: %i kills without dying.\n", killer->client->pers.netname, Soldier_Get (killer)->spree);
	safe_centerprintf (killer, "You carry the flag\n%i kills without dying\n", Soldier_Get (killer)->spree);
}

// killer: NULL if nobody did it
void Spree_End (edict_t *ent, edict_t *killer)
{
	int		kills = Soldier_Get (ent)->spree;

	if (Spree_HasFlag (ent))
	{
		if (killer && killer->client)
			safe_bprintf (PRINT_HIGH, "%s brought down the flag of %s: %i kills.\n", killer->client->pers.netname, ent->client->pers.netname, kills);
		else
			safe_bprintf (PRINT_HIGH, "%s lost the flag after %i kills.\n", ent->client->pers.netname, kills);
	}
	Soldier_Get (ent)->spree = 0;
}

// every server frame, for players and bots
void Spree_Think (edict_t *ent)
{
	int		model = 0;

	if (!Mode_Classes () || !Soldier_InPlay (ent))
		Soldier_Get (ent)->spree = 0;
	else if (Spree_HasFlag (ent) && ent->client->resp.team_on)
		model = spree_model[ent->client->resp.team_on->index ? 1 : 0];

	// the briefcase of the original modes goes there too
	if (model || (ent->s.modelindex3 && (ent->s.modelindex3 == spree_model[0] || ent->s.modelindex3 == spree_model[1])))
		ent->s.modelindex3 = model;
}

// sv spree <id> [kills]: for the tests
void Spree_Print (edict_t *ent, const char *kills)
{
	if (kills[0])
		Soldier_Get (ent)->spree = atoi (kills);
	gi.dprintf ("%s: spree %i flag %i models %i %i\n", ent->client->pers.netname, Soldier_Get (ent)->spree, ent->s.modelindex3, spree_model[0], spree_model[1]);
}
