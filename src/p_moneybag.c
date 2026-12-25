/*
======================================================================

MONEY BAG

A player killed by another one drops a bag. Whoever walks over it takes the credits, except the dead player himself:
the kill has to be collected, and anybody can get there first. With teams, only the enemies of the dead player: his team
mates walk over it and it stays there. Credits stay with the player between maps.

  bag_credits		credits in the bag of a player (0 = no bags)
  bag_credits_bot	credits in the bag of a bot
  bag_time			seconds a bag stays on the ground

======================================================================
*/

#include "g_local.h"

#define BAG_MODEL	"models/items/moneybag/tris.md2"
#define BAG_SOUND	"items/pkup.wav"
#define MAX_CREDITS	32000	// the HUD number is a short

static cvar_t	*bag_credits, *bag_credits_bot, *bag_time;

void MoneyBag_Init (void)
{
	bag_credits = gi.cvar ("bag_credits", "10", 0);
	bag_credits_bot = gi.cvar ("bag_credits_bot", "5", 0);
	bag_time = gi.cvar ("bag_time", "30", 0);
}

void MoneyBag_Precache (void)
{
	gi.modelindex (BAG_MODEL);
	gi.soundindex (BAG_SOUND);
}

static void moneybag_touch (edict_t *ent, edict_t *other, cplane_t *plane, csurface_t *surf)
{
	int		count;

	if (!other->client || other == ent->owner)
		return;

	if (other->health < 1 || other->deadflag || other->flyingnun || other->client->limbo_mode)
		return;

	// the team that he had when he died
	if (Mode_Teams () && (!other->client->resp.team_on || other->client->resp.team_on->index == ent->obj_owner))
		return;

	count = ent->count;
	other->client->pers.credits += count;
	if (other->client->pers.credits > MAX_CREDITS)
		other->client->pers.credits = MAX_CREDITS;

	if (!other->ai)
		safe_cprintf (other, PRINT_HIGH, "+%i credits\n", count);
	if (death_msg->value == 3)	// as the obituaries: log to the server console
		gi.dprintf ("%s took a bag: +%i credits (%i)\n", other->client->pers.netname, count, other->client->pers.credits);

	Soldier_Loot (other);
	gi.sound (other, CHAN_ITEM, gi.soundindex (BAG_SOUND), 1, ATTN_NORM, 0);
	G_FreeEdict (ent);
}

// called once per death, from player_die
void MoneyBag_Drop (edict_t *self, edict_t *attacker)
{
	edict_t	*bag, *e;
	int		i, credits;

	if (!deathmatch->value || !bag_credits || bag_credits->value <= 0 || !Mode_Counts ())
		return;

	if (meansOfDeath == MOD_CHANGETEAM || meansOfDeath == MOD_CHANGETEAM_WOUNDED)
		return;

	// somebody else has to be behind the death (also when the victim bleeds out): a suicide gives no money
	if (!attacker || !attacker->client || attacker == self)
		attacker = self->client->last_wound_inflictor;
	if (!attacker || !attacker->client || attacker == self)
		return;

	credits = (int)(self->ai ? bag_credits_bot->value : bag_credits->value);
	if (credits <= 0)
		return;

	// one bag per player on the ground: the new one replaces the old one
	for (i = game.maxclients + 1; i < globals.num_edicts; i++)
	{
		e = &g_edicts[i];
		if (e->inuse && e->owner == self && e->touch == moneybag_touch)
			G_FreeEdict (e);
	}

	bag = G_Spawn ();
	bag->classname = "moneybag";
	bag->owner = self;
	bag->obj_owner = self->client->resp.team_on ? self->client->resp.team_on->index : -1;
	bag->count = credits;
	bag->movetype = MOVETYPE_TOSS;
	bag->solid = SOLID_TRIGGER;
	// never bigger than the space the player was using, so it cannot start inside a wall and stay in the air
	VectorSet (bag->mins, -15, -15, -6);
	VectorSet (bag->maxs, 15, 15, 14);
	gi.setmodel (bag, BAG_MODEL);

	VectorCopy (self->s.origin, bag->s.origin);
	bag->s.origin[2] -= 16;
	bag->s.angles[YAW] = random() * 360;
	bag->s.effects |= EF_ROTATE;
	bag->velocity[2] = 150;

	bag->touch = moneybag_touch;
	bag->think = G_FreeEdict;
	bag->nextthink = level.time + (bag_time->value > 1 ? bag_time->value : 1);
	gi.linkentity (bag);
}
