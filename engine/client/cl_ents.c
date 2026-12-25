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
// cl_ents.c -- entity parsing and management

#include "client.h"


extern	struct model_s	*cl_mod_powerscreen;
extern	struct model_s	*cl_mod_whirl_blades;
extern	struct model_s	*cl_mod_whirl_wind;
extern	struct model_s	*cl_mod_whirl_dust;

//PGM
int	vidref_val;
//PGM

/*
=========================================================================

FRAME PARSING

=========================================================================
*/

/*
=================
CL_ParseEntityBits

Returns the entity number and the header bits
=================
*/
//int	bitcounts[32];	/// just for protocol profiling
int CL_ParseEntityBits (uint32 *bits)
{
	uint32		b, total;
	uint32		number;

	total = MSG_ReadByte (&net_message);
	if (total & U_MOREBITS1)
	{
		b = MSG_ReadByte (&net_message);
		total |= b<<8;
	}
	if (total & U_MOREBITS2)
	{
		b = MSG_ReadByte (&net_message);
		total |= b<<16;
	}
	if (total & U_MOREBITS3)
	{
		b = MSG_ReadByte (&net_message);
		total |= b<<24;
	}

	// count the bits for net profiling
	/*for (i=0 ; i<32 ; i++)
		if (total&(1<<i))
			bitcounts[i]++;*/

	if (total & U_NUMBER16)
	{
		number = MSG_ReadShort (&net_message);
		if (number > MAX_EDICTS)
			Com_Error (ERR_DROP, "CL_ParseEntityBits: Bad entity number %u", number);
	}
	else
	{
		number = MSG_ReadByte (&net_message);
	}

	*bits = total;

	return number;
}

/*
==================
CL_ParseDelta

Can go from either a baseline or a previous packet_entity
==================
*/
void CL_ParseDelta (const entity_state_t *from, entity_state_t *to, int number, int bits)
{
	// set everything to the state we are delta'ing from
	*to = *from;

	if (cls.serverProtocol != PROTOCOL_R1Q2)
		FastVectorCopy (from->origin, to->old_origin);
	else if (!(bits & U_OLDORIGIN) && !(from->renderfx & RF_BEAM))
		FastVectorCopy (from->origin, to->old_origin);

	to->number = number;

	if (bits & U_MODEL)
		to->modelindex = MSG_ReadByte (&net_message);
	if (bits & U_MODEL2)
		to->modelindex2 = MSG_ReadByte (&net_message);
	if (bits & U_MODEL3)
		to->modelindex3 = MSG_ReadByte (&net_message);
	if (bits & U_MODEL4)
		to->modelindex4 = MSG_ReadByte (&net_message);
		
	if (bits & U_FRAME8)
		to->frame = MSG_ReadByte (&net_message);
	if (bits & U_FRAME16)
		to->frame = MSG_ReadShort (&net_message);

	if ((bits & U_SKIN8) && (bits & U_SKIN16))		//used for laser colors
		to->skinnum = MSG_ReadLong(&net_message);
	else if (bits & U_SKIN8)
		to->skinnum = MSG_ReadByte(&net_message);
	else if (bits & U_SKIN16)
		to->skinnum = MSG_ReadShort(&net_message);

	if ( (bits & (U_EFFECTS8|U_EFFECTS16)) == (U_EFFECTS8|U_EFFECTS16) )
		to->effects = MSG_ReadLong(&net_message);
	else if (bits & U_EFFECTS8)
		to->effects = MSG_ReadByte(&net_message);
	else if (bits & U_EFFECTS16)
		to->effects = MSG_ReadShort(&net_message);

	if ( (bits & (U_RENDERFX8|U_RENDERFX16)) == (U_RENDERFX8|U_RENDERFX16) )
		to->renderfx = MSG_ReadLong(&net_message);
	else if (bits & U_RENDERFX8)
		to->renderfx = MSG_ReadByte(&net_message);
	else if (bits & U_RENDERFX16)
		to->renderfx = MSG_ReadShort(&net_message);

	if (bits & U_ORIGIN1)
		to->origin[0] = MSG_ReadCoord (&net_message);
	if (bits & U_ORIGIN2)
		to->origin[1] = MSG_ReadCoord (&net_message);
	if (bits & U_ORIGIN3)
		to->origin[2] = MSG_ReadCoord (&net_message);
		
	if (bits & U_ANGLE1)
		to->angles[0] = MSG_ReadAngle(&net_message);
	if (bits & U_ANGLE2)
		to->angles[1] = MSG_ReadAngle(&net_message);
	if (bits & U_ANGLE3)
		to->angles[2] = MSG_ReadAngle(&net_message);

	if (bits & U_OLDORIGIN)
		MSG_ReadPos (&net_message, to->old_origin);

	//if (bits & U_COPYOLD)
	//	VectorCopy (to->origin, to->old_origin);

	if (bits & U_SOUND)
		to->sound = MSG_ReadByte (&net_message);

	if (bits & U_EVENT)
		to->event = MSG_ReadByte (&net_message);
	else
		to->event = 0;

	if (bits & U_SOLID)
	{
		if (cls.protocolVersion >= MINOR_VERSION_R1Q2_32BIT_SOLID)
			to->solid = MSG_ReadLong (&net_message);
		else
			to->solid = MSG_ReadShort (&net_message);
	}

	//if (cl.enhancedServer && bits & U_VELOCITY)
	//	MSG_ReadPos (&net_message, to->velocity);
}

static void CL_SetEntState (centity_t *ent, entity_state_t *state)
{
	// some data changes will force no lerping
	if (state->modelindex != ent->current.modelindex
		|| state->modelindex2 != ent->current.modelindex2
		|| state->modelindex3 != ent->current.modelindex3
		|| state->modelindex4 != ent->current.modelindex4
		|| state->event == EV_PLAYER_TELEPORT
		|| state->event == EV_OTHER_TELEPORT
		|| abs((int)(state->origin[0] - ent->current.origin[0])) > 512
		|| abs((int)(state->origin[1] - ent->current.origin[1])) > 512
		|| abs((int)(state->origin[2] - ent->current.origin[2])) > 512
		)
	{
		ent->serverframe = -99;

		//disable frame lerping
		ent->lerp_time = 0;

		// reset frame lerp state to prevent stale frames from a previous
		// entity (e.g. monster frame 183 applied to gib model with 6 frames)
		ent->frame_lerp_from = state->frame;
		ent->frame_lerp_to = state->frame;
	}

	if (ent->serverframe != cl.frame.serverframe - 1)
	{	
		// wasn't in last update, so initialize some things
		ent->trailcount = 1024;		// for diminishing rocket / grenade trails
		ent->hurt_time = 0;			// Vortex: a new entity (or one back in view) isn't hurt
		// duplicate the current state so lerping doesn't hurt anything
		ent->prev = *state;
		ent->lerp_time = 0;
		if (state->event == EV_OTHER_TELEPORT)
		{
			FastVectorCopy (state->origin, ent->prev.origin);
			FastVectorCopy (state->origin, ent->lerp_origin);
		}
		else
		{
			FastVectorCopy (state->old_origin, ent->prev.origin);
			FastVectorCopy (state->old_origin, ent->lerp_origin);
		}
	}
	else
	{
		// shuffle the last state to previous
		ent->prev = ent->current;
	}

	ent->serverframe = cl.frame.serverframe;
	ent->current = *state;
}


/*
==================
CL_DeltaEntity

Parses deltas from the given base and adds the resulting entity
to the current frame
==================
*/
static void CL_DeltaEntity (frame_t *frame, int newnum, const entity_state_t *old, int bits)
{
	centity_t	*ent;
	entity_state_t	*state;

	ent = &cl_entities[newnum];

	state = &cl_parse_entities[cl.parse_entities & (MAX_PARSE_ENTITIES-1)];
	cl.parse_entities++;
	frame->num_entities++;

	CL_ParseDelta (old, state, newnum, bits);

	if (newnum == cl_test->intvalue)
		Com_DPrintf ("DELTA new origin (%g,%g,%g)\n", state->origin[0], state->origin[1], state->origin[2]);

	CL_SetEntState (ent, state);

	if (newnum == cl_test->intvalue)
		Com_DPrintf ("FRAME old origin (%g,%g,%g) new origin (%g,%g,%g)\n", ent->prev.origin[0],
			ent->prev.origin[1], ent->prev.origin[2], ent->current.origin[0], ent->current.origin[1],
			ent->current.origin[2]);
}

static void ShowBits (uint32 bits)
{
	if (cl_shownet->intvalue < 4 && cl_shownet->intvalue != -2)
		return;

	if (bits &	U_ORIGIN1)
		Com_Printf ("   ...U_ORIGIN1\n", LOG_CLIENT);

	if (bits & U_ORIGIN2)
		Com_Printf ("   ...U_ORIGIN2\n", LOG_CLIENT);

	if (bits & U_ANGLE2)
		Com_Printf ("   ...U_ANGLE2\n", LOG_CLIENT);

	if (bits & U_ANGLE3)
		Com_Printf ("   ...U_ANGLE3\n", LOG_CLIENT);

	if (bits & U_FRAME8)
		Com_Printf ("   ...U_FRAME8\n", LOG_CLIENT);

	if (bits & U_EVENT)
		Com_Printf ("   ...U_EVENT\n", LOG_CLIENT);

	if (bits & U_REMOVE)
		Com_Printf ("   ...U_REMOVE\n", LOG_CLIENT);

	if (bits & U_MOREBITS1)
		Com_Printf ("   ...U_MOREBITS1\n", LOG_CLIENT);

	if (bits & U_NUMBER16)
		Com_Printf ("   ...U_NUMBER16\n", LOG_CLIENT);

	if (bits & U_ORIGIN3)
		Com_Printf ("   ...U_ORIGIN3\n", LOG_CLIENT);

	if (bits & U_ANGLE1)
		Com_Printf ("   ...U_ANGLE1\n", LOG_CLIENT);

	if (bits & U_MODEL)
		Com_Printf ("   ...U_MODEL\n", LOG_CLIENT);

	if (bits & U_RENDERFX8)
		Com_Printf ("   ...U_RENDERFX8\n", LOG_CLIENT);

	if (bits & U_EFFECTS8)
		Com_Printf ("   ...U_EFFECTS8\n", LOG_CLIENT);

	if (bits & U_MOREBITS2)
		Com_Printf ("   ...U_MOREBITS2\n", LOG_CLIENT);

	if (bits & U_SKIN8)
		Com_Printf ("   ...U_SKIN8\n", LOG_CLIENT);

	if (bits & U_FRAME16)
		Com_Printf ("   ...U_FRAME16\n", LOG_CLIENT);

	if (bits & U_RENDERFX16)
		Com_Printf ("   ...U_RENDERFX16\n", LOG_CLIENT);

	if (bits & U_EFFECTS16)
		Com_Printf ("   ...U_EFFECTS16\n", LOG_CLIENT);

	if (bits & U_MODEL2)
		Com_Printf ("   ...U_MODEL2\n", LOG_CLIENT);

	if (bits & U_MODEL3)
		Com_Printf ("   ...U_MODEL3\n", LOG_CLIENT);

	if (bits & U_MODEL4)
		Com_Printf ("   ...U_MODEL4\n", LOG_CLIENT);

	if (bits & U_MOREBITS3)
		Com_Printf ("   ...U_MOREBITS3\n", LOG_CLIENT);

	if (bits & U_OLDORIGIN)
		Com_Printf ("   ...U_OLDORIGIN\n", LOG_CLIENT);

	if (bits & U_SKIN16)
		Com_Printf ("   ...U_SKIN16\n", LOG_CLIENT);

	if (bits & U_SOUND)
		Com_Printf ("   ...U_SOUND\n", LOG_CLIENT);

	if (bits & U_SOLID)
		Com_Printf ("   ...U_SOLID\n", LOG_CLIENT);

	//if (bits & U_VELOCITY)
	//	Com_Printf ("   ...U_VELOCITY\n", LOG_CLIENT);

	/*
	if (bits & U_COPYOLD)
		Com_Printf ("   ...U_COPYOLD\n", LOG_CLIENT);
	*/
}

/*
==================
CL_ParsePacketEntities

An svc_packetentities has just been parsed, deal with the
rest of the data stream.
==================
*/
static void CL_ParsePacketEntities (const frame_t *oldframe, frame_t *newframe)
{
	int				newnum;
	uint32			bits;
	entity_state_t	*oldstate = NULL;
	int				oldindex, oldnum;

	newframe->parse_entities = cl.parse_entities;
	newframe->num_entities = 0;

	// delta from the entities present in oldframe
	oldindex = 0;
	if (!oldframe)
		oldnum = 99999;
	else
	{
		if (oldindex >= oldframe->num_entities)
			oldnum = 99999;
		else
		{
			oldstate = &cl_parse_entities[(oldframe->parse_entities+oldindex) & (MAX_PARSE_ENTITIES-1)];
			oldnum = oldstate->number;
		}
	}

	for (;;)
	{
		newnum = CL_ParseEntityBits (&bits);

		if (net_message.readcount > net_message.cursize)
			Com_Error (ERR_DROP,"CL_ParsePacketEntities: end of message");

		if (!newnum)
			break;

		if (cl_shownet->intvalue >= 4)
			Com_Printf ("%i bytes.\n", LOG_CLIENT, net_message.readcount-1);

		while (oldnum < newnum)
		{	// one or more entities from the old packet are unchanged
			if (cl_shownet->intvalue >= 3)
				Com_Printf ("   unchanged: %i\n", LOG_CLIENT, oldnum);
			CL_DeltaEntity (newframe, oldnum, oldstate, 0);
			
			oldindex++;

			if (oldindex >= oldframe->num_entities)
				oldnum = 99999;
			else
			{
				oldstate = &cl_parse_entities[(oldframe->parse_entities+oldindex) & (MAX_PARSE_ENTITIES-1)];
				oldnum = oldstate->number;
			}
		}

		if (bits & U_REMOVE)
		{	
			// the entity present in oldframe is not in the current frame
			if (!oldframe)
				Com_Error (ERR_DROP, "CL_ParsePacketEntities: U_REMOVE with no oldframe");

			if (cl_shownet->intvalue >= 3)
				Com_Printf ("   remove: %i\n", LOG_CLIENT, newnum);

			if (oldnum != newnum)
				Com_DPrintf ("U_REMOVE: oldnum != newnum\n");

			//reset the baseline.
			//cl_entities[newnum].baseline.number = 0;

			oldindex++;

			if (oldindex >= oldframe->num_entities)
				oldnum = 99999;
			else
			{
				oldstate = &cl_parse_entities[(oldframe->parse_entities+oldindex) & (MAX_PARSE_ENTITIES-1)];
				oldnum = oldstate->number;
			}
			continue;
		}

		if (oldnum == newnum)
		{	// delta from previous state
			if (!oldframe)
				Com_Error (ERR_DROP, "CL_ParsePacketEntities: delta with no oldframe");

			if (cl_shownet->intvalue >= 3)
				Com_Printf ("   delta: %i\n", LOG_CLIENT, newnum);
			CL_DeltaEntity (newframe, newnum, oldstate, bits);

			oldindex++;

			if (oldindex >= oldframe->num_entities)
				oldnum = 99999;
			else
			{
				oldstate = &cl_parse_entities[(oldframe->parse_entities+oldindex) & (MAX_PARSE_ENTITIES-1)];
				oldnum = oldstate->number;
			}
			continue;
		}

		if (oldnum > newnum)
		{	// delta from baseline
			if (cl_shownet->intvalue >= 3)
				Com_Printf ("   baseline: %i\n", LOG_CLIENT, newnum);
			ShowBits (bits);

			CL_DeltaEntity (newframe, newnum, &cl_entities[newnum].baseline, bits);

			continue;
		}
	}

	// any remaining entities in the old frame are copied over
	while (oldnum != 99999)
	{	
		// one or more entities from the old packet are unchanged
		if (cl_shownet->intvalue >= 3)
			Com_Printf ("   unchanged: %i\n", LOG_CLIENT, oldnum);
		CL_DeltaEntity (newframe, oldnum, oldstate, 0);
		
		oldindex++;

		if (oldindex >= oldframe->num_entities)
			oldnum = 99999;
		else
		{
			oldstate = &cl_parse_entities[(oldframe->parse_entities+oldindex) & (MAX_PARSE_ENTITIES-1)];
			oldnum = oldstate->number;
		}
	}
}

/*
==================
MSG_WriteDeltaEntity

Writes part of a packetentities message.
Can delta from either a baseline or a previous packet_entity
==================
*/
void CL_DemoDeltaEntity (const entity_state_t *from, const entity_state_t *to, qboolean force, qboolean newentity)
{
	int		bits;

	if (to == NULL)
	{
		bits = U_REMOVE;
		if (from->number >= 256)
			bits |= U_NUMBER16 | U_MOREBITS1;

		MSG_WriteByte (bits&255 );
		if (bits & 0x0000ff00)
			MSG_WriteByte ((bits>>8)&255 );

		if (bits & U_NUMBER16)
			MSG_WriteShort (from->number);
		else
			MSG_WriteByte (from->number);

		return;
	}

	if (!to->number)
		Com_Error (ERR_FATAL, "Unset entity number");

	if (to->number >= MAX_EDICTS)
		Com_Error (ERR_FATAL, "Entity number >= MAX_EDICTS");

// send an update
	bits = 0;

	if (to->number >= 256)
		bits |= U_NUMBER16;		// number8 is implicit otherwise

	if (to->origin[0] != from->origin[0])
		bits |= U_ORIGIN1;
	if (to->origin[1] != from->origin[1])
		bits |= U_ORIGIN2;
	if (to->origin[2] != from->origin[2])
		bits |= U_ORIGIN3;

	if ( to->angles[0] != from->angles[0] )
		bits |= U_ANGLE1;		
	if ( to->angles[1] != from->angles[1] )
		bits |= U_ANGLE2;
	if ( to->angles[2] != from->angles[2] )
		bits |= U_ANGLE3;
		
	if ( to->skinnum != from->skinnum )
	{
		if ((unsigned)to->skinnum < 256)
			bits |= U_SKIN8;
		else if ((unsigned)to->skinnum < 0x10000)
			bits |= U_SKIN16;
		else
			bits |= (U_SKIN8|U_SKIN16);
	}
		
	if ( to->frame != from->frame )
	{
		if (to->frame < 256)
			bits |= U_FRAME8;
		else
			bits |= U_FRAME16;
	}

	if ( to->effects != from->effects )
	{
		if (to->effects < 256)
			bits |= U_EFFECTS8;
		else if (to->effects < 0x8000)
			bits |= U_EFFECTS16;
		else
			bits |= U_EFFECTS8|U_EFFECTS16;
	}
	
	if ( to->renderfx != from->renderfx )
	{
		if (to->renderfx < 256)
			bits |= U_RENDERFX8;
		else if (to->renderfx < 0x8000)
			bits |= U_RENDERFX16;
		else
			bits |= U_RENDERFX8|U_RENDERFX16;
	}
	
	if ( to->solid != from->solid )
		bits |= U_SOLID;

	// event is not delta compressed, just 0 compressed
	if ( to->event  )
		bits |= U_EVENT;
	
	if ( to->modelindex != from->modelindex )
		bits |= U_MODEL;
	if ( to->modelindex2 != from->modelindex2 )
		bits |= U_MODEL2;
	if ( to->modelindex3 != from->modelindex3 )
		bits |= U_MODEL3;
	if ( to->modelindex4 != from->modelindex4 )
		bits |= U_MODEL4;

	if ( to->sound != from->sound )
		bits |= U_SOUND;

	if (newentity || (to->renderfx & RF_BEAM))
	{
		if (!VectorCompare (from->old_origin, to->old_origin))
			bits |= U_OLDORIGIN;
	}

	//
	// write the message
	//
	if (!bits && !force)
		return;		// nothing to send!

	//----------

	if (bits & 0xff000000)
		bits |= U_MOREBITS3 | U_MOREBITS2 | U_MOREBITS1;
	else if (bits & 0x00ff0000)
		bits |= U_MOREBITS2 | U_MOREBITS1;
	else if (bits & 0x0000ff00)
		bits |= U_MOREBITS1;

	MSG_WriteByte (bits&255 );

	if (bits & 0xff000000)
	{
		MSG_WriteByte ((bits>>8)&255 );
		MSG_WriteByte ((bits>>16)&255 );
		MSG_WriteByte ((bits>>24)&255 );
	}
	else if (bits & 0x00ff0000)
	{
		MSG_WriteByte ((bits>>8)&255 );
		MSG_WriteByte ((bits>>16)&255 );
	}
	else if (bits & 0x0000ff00)
	{
		MSG_WriteByte ((bits>>8)&255 );
	}

	//----------

	if (bits & U_NUMBER16)
		MSG_WriteShort (to->number);
	else
		MSG_WriteByte (to->number);

	if (bits & U_MODEL)
		MSG_WriteByte (to->modelindex);
	if (bits & U_MODEL2)
		MSG_WriteByte (to->modelindex2);
	if (bits & U_MODEL3)
		MSG_WriteByte (to->modelindex3);
	if (bits & U_MODEL4)
		MSG_WriteByte (to->modelindex4);

	if (bits & U_FRAME8)
		MSG_WriteByte (to->frame);
	if (bits & U_FRAME16)
		MSG_WriteShort (to->frame);

	if ((bits & U_SKIN8) && (bits & U_SKIN16))		//used for laser colors
		MSG_WriteLong (to->skinnum);
	else if (bits & U_SKIN8)
		MSG_WriteByte (to->skinnum);
	else if (bits & U_SKIN16)
		MSG_WriteShort (to->skinnum);


	if ( (bits & (U_EFFECTS8|U_EFFECTS16)) == (U_EFFECTS8|U_EFFECTS16) )
		MSG_WriteLong (to->effects);
	else if (bits & U_EFFECTS8)
		MSG_WriteByte (to->effects);
	else if (bits & U_EFFECTS16)
		MSG_WriteShort (to->effects);

	if ( (bits & (U_RENDERFX8|U_RENDERFX16)) == (U_RENDERFX8|U_RENDERFX16) )
		MSG_WriteLong (to->renderfx);
	else if (bits & U_RENDERFX8)
		MSG_WriteByte (to->renderfx);
	else if (bits & U_RENDERFX16)
		MSG_WriteShort (to->renderfx);

	if (bits & U_ORIGIN1)
		MSG_WriteCoord (to->origin[0]);		
	if (bits & U_ORIGIN2)
		MSG_WriteCoord (to->origin[1]);
	if (bits & U_ORIGIN3)
		MSG_WriteCoord (to->origin[2]);

	if (bits & U_ANGLE1)
		MSG_WriteAngle(to->angles[0]);
	if (bits & U_ANGLE2)
		MSG_WriteAngle(to->angles[1]);
	if (bits & U_ANGLE3)
		MSG_WriteAngle(to->angles[2]);

	if (bits & U_OLDORIGIN)
	{
		MSG_WriteCoord (to->old_origin[0]);
		MSG_WriteCoord (to->old_origin[1]);
		MSG_WriteCoord (to->old_origin[2]);
	}

	if (bits & U_SOUND)
		MSG_WriteByte (to->sound);
	if (bits & U_EVENT)
		MSG_WriteByte (to->event);
	if (bits & U_SOLID)
		MSG_WriteShort (to->solid);
}

//r1: this fakes a protocol 34 packetentites write from the clients state instead
//of the server. used to write demo stream regardless of c/s protocol in use.
static void CL_DemoPacketEntities (const frame_t /*@null@*/*from, const frame_t *to)
{
	const entity_state_t	*oldent;
	const entity_state_t	*newent;

	int				oldindex, newindex;
	int				oldnum, newnum;
	int				from_num_entities;

	//r1: pointless waste of byte since this is already inside an svc_frame
	MSG_BeginWriting (svc_packetentities);

	if (!from)
		from_num_entities = 0;
	else
		from_num_entities = from->num_entities;

	newindex = 0;
	oldindex = 0;

	newent = NULL;
	oldent = NULL;

	while (newindex < to->num_entities || oldindex < from_num_entities)
	{
		if (newindex >= to->num_entities)
			newnum = 9999;
		else
		{
			newent = &cl_parse_entities[(to->parse_entities +newindex)&(MAX_PARSE_ENTITIES-1)];
			newnum = newent->number;
		}

		if (oldindex >= from_num_entities)
			oldnum = 9999;
		else
		{
			//Com_Printf ("server: its in old entities!\n");
			oldent = &cl_parse_entities[(from->parse_entities+oldindex)&(MAX_PARSE_ENTITIES-1)];
			oldnum = oldent->number;
		}

		if (newnum == oldnum)
		{	// delta update from old position
			// because the force parm is false, this will not result
			// in any bytes being emited if the entity has not changed at all
			// note that players are always 'newentities', this updates their oldorigin always
			// and prevents warping

			CL_DemoDeltaEntity (oldent, newent, false, newent->number <= cl.maxclients);

			oldindex++;
			newindex++;
			continue;
		}
	
		if (newnum < oldnum)
		{	// this is a new entity, send it from the baseline
			CL_DemoDeltaEntity (&cl_entities[newnum].baseline, newent, true, true);
			newindex++;
			continue;
		}

		if (newnum > oldnum)
		{	// the old entity isn't present in the new message
			CL_DemoDeltaEntity (oldent, NULL, true, false);
			oldindex++;
			continue;
		}
	}

	MSG_WriteShort (0);	// end of packetentities
}

static void CL_DemoDeltaPlayerstate (const frame_t *from, frame_t *to)
{
	int				i;
	int				pflags;
	player_state_t			*ps;
	const player_state_t	*ops;
	static player_state_t	dummy = {{0}};

	ps = &to->playerstate;
	if (!from)
	{
		ops = &dummy;
	}
	else
		ops = &from->playerstate;

	//
	// determine what needs to be sent
	//
	pflags = 0;

	if (ps->pmove.pm_type != ops->pmove.pm_type)
		pflags |= PS_M_TYPE;

	if (ps->pmove.origin[0] != ops->pmove.origin[0]
		|| ps->pmove.origin[1] != ops->pmove.origin[1]
		|| ps->pmove.origin[2] != ops->pmove.origin[2] )
		pflags |= PS_M_ORIGIN;

	if (ps->pmove.velocity[0] != ops->pmove.velocity[0]
		|| ps->pmove.velocity[1] != ops->pmove.velocity[1]
		|| ps->pmove.velocity[2] != ops->pmove.velocity[2] )
		pflags |= PS_M_VELOCITY;

	if (ps->pmove.pm_time != ops->pmove.pm_time)
		pflags |= PS_M_TIME;

	if (ps->pmove.pm_flags != ops->pmove.pm_flags)
		pflags |= PS_M_FLAGS;

	if (ps->pmove.gravity != ops->pmove.gravity)
		pflags |= PS_M_GRAVITY;

	if (ps->pmove.delta_angles[0] != ops->pmove.delta_angles[0]
		|| ps->pmove.delta_angles[1] != ops->pmove.delta_angles[1]
		|| ps->pmove.delta_angles[2] != ops->pmove.delta_angles[2] )
		pflags |= PS_M_DELTA_ANGLES;


	if (ps->viewoffset[0] != ops->viewoffset[0]
		|| ps->viewoffset[1] != ops->viewoffset[1]
		|| ps->viewoffset[2] != ops->viewoffset[2] )
		pflags |= PS_VIEWOFFSET;

	if (ps->viewangles[0] != ops->viewangles[0]
		|| ps->viewangles[1] != ops->viewangles[1]
		|| ps->viewangles[2] != ops->viewangles[2] )
		pflags |= PS_VIEWANGLES;

	if (ps->kick_angles[0] != ops->kick_angles[0]
		|| ps->kick_angles[1] != ops->kick_angles[1]
		|| ps->kick_angles[2] != ops->kick_angles[2] )
		pflags |= PS_KICKANGLES;

	if (ps->blend[0] != ops->blend[0]
		|| ps->blend[1] != ops->blend[1]
		|| ps->blend[2] != ops->blend[2]
		|| ps->blend[3] != ops->blend[3] )
		pflags |= PS_BLEND;

	if (ps->fov != ops->fov)
		pflags |= PS_FOV;

	if (ps->rdflags != ops->rdflags)
		pflags |= PS_RDFLAGS;

	if (ps->gunframe != ops->gunframe)
		pflags |= PS_WEAPONFRAME;

	pflags |= PS_WEAPONINDEX;

	//
	// write it
	//
	MSG_BeginWriting (svc_playerinfo);
	MSG_WriteShort (pflags);

	//
	// write the pmove_state_t
	//
	if (pflags & PS_M_TYPE)
		MSG_WriteByte (ps->pmove.pm_type);

	if (pflags & PS_M_ORIGIN)
	{
		MSG_WriteShort (ps->pmove.origin[0]);
		MSG_WriteShort (ps->pmove.origin[1]);
		MSG_WriteShort (ps->pmove.origin[2]);
	}

	if (pflags & PS_M_VELOCITY)
	{
		MSG_WriteShort (ps->pmove.velocity[0]);
		MSG_WriteShort (ps->pmove.velocity[1]);
		MSG_WriteShort (ps->pmove.velocity[2]);
	}

	if (pflags & PS_M_TIME)
		MSG_WriteByte (ps->pmove.pm_time);

	if (pflags & PS_M_FLAGS)
		MSG_WriteByte (ps->pmove.pm_flags);

	if (pflags & PS_M_GRAVITY)
		MSG_WriteShort (ps->pmove.gravity);

	if (pflags & PS_M_DELTA_ANGLES)
	{
		MSG_WriteShort (ps->pmove.delta_angles[0]);
		MSG_WriteShort (ps->pmove.delta_angles[1]);
		MSG_WriteShort (ps->pmove.delta_angles[2]);
	}

	//
	// write the rest of the player_state_t
	//
	if (pflags & PS_VIEWOFFSET)
	{
		MSG_WriteChar (((int)(ps->viewoffset[0]*4)));
		MSG_WriteChar (((int)(ps->viewoffset[1]*4)));
		MSG_WriteChar (((int)(ps->viewoffset[2]*4)));
	}

	if (pflags & PS_VIEWANGLES)
	{
		MSG_WriteAngle16 (ps->viewangles[0]);
		MSG_WriteAngle16 (ps->viewangles[1]);
		MSG_WriteAngle16 (ps->viewangles[2]);
	}

	if (pflags & PS_KICKANGLES)
	{
		MSG_WriteChar (((int)(ps->kick_angles[0]*4)));
		MSG_WriteChar (((int)(ps->kick_angles[1]*4)));
		MSG_WriteChar (((int)(ps->kick_angles[2]*4)));
	}

	if (pflags & PS_WEAPONINDEX)
	{
		MSG_WriteByte (ps->gunindex);
	}

	if (pflags & PS_WEAPONFRAME)
	{
		MSG_WriteByte (ps->gunframe);
		MSG_WriteChar (((int)(ps->gunoffset[0]*4)));
		MSG_WriteChar (((int)(ps->gunoffset[1]*4)));
		MSG_WriteChar (((int)(ps->gunoffset[2]*4)));
		MSG_WriteChar (((int)(ps->gunangles[0]*4)));
		MSG_WriteChar (((int)(ps->gunangles[1]*4)));
		MSG_WriteChar (((int)(ps->gunangles[2]*4)));
	}

	if (pflags & PS_BLEND)
	{
		MSG_WriteByte (((int)(ps->blend[0]*255)));
		MSG_WriteByte (((int)(ps->blend[1]*255)));
		MSG_WriteByte (((int)(ps->blend[2]*255)));
		MSG_WriteByte (((int)(ps->blend[3]*255)));
	}

	if (pflags & PS_FOV)
		MSG_WriteByte ((int)ps->fov);

	if (pflags & PS_RDFLAGS)
		MSG_WriteByte (ps->rdflags);

	// send stats (single 32-bit bitmask for demo recording in original protocol)
	{
		int statbits_lo = 0;
		for (i=0 ; i<STATS_PER_LONG ; i++)
			if (ps->stats[i] != ops->stats[i])
				statbits_lo |= 1<<i;
		MSG_WriteLong (statbits_lo);
		for (i=0 ; i<STATS_PER_LONG ; i++)
			if (statbits_lo & (1<<i))
				MSG_WriteShort (ps->stats[i]);
	}
}

/*
===================
CL_ParsePlayerstate
===================
*/
static void CL_ParsePlayerstate (const frame_t *oldframe, frame_t *newframe, int extraflags)
{
	int			flags;
	player_state_t	*state;
	int			i;
	qboolean	enhanced;

	state = &newframe->playerstate;
	enhanced = (cls.serverProtocol == PROTOCOL_R1Q2);

	// clear to old value before delta parsing
	if (oldframe)
		*state = oldframe->playerstate;
	else
		memset (state, 0, sizeof(*state));

	flags = MSG_ReadShort (&net_message);

	//
	// parse the pmove_state_t
	//
	if (flags & PS_M_TYPE)
		state->pmove.pm_type = MSG_ReadByte (&net_message);

	if (flags & PS_M_ORIGIN)
	{
		if (!enhanced)
			extraflags |= EPS_PMOVE_ORIGIN2;
		state->pmove.origin[0] = (int16)MSG_ReadShort (&net_message);
		state->pmove.origin[1] = (int16)MSG_ReadShort (&net_message);
	}

	if (extraflags & EPS_PMOVE_ORIGIN2)
		state->pmove.origin[2] = (int16)MSG_ReadShort (&net_message);

	if (flags & PS_M_VELOCITY)
	{
		if (!enhanced)
			extraflags |= EPS_PMOVE_VELOCITY2;
		state->pmove.velocity[0] = (int16)MSG_ReadShort (&net_message);
		state->pmove.velocity[1] = (int16)MSG_ReadShort (&net_message);
	}

	if (extraflags & EPS_PMOVE_VELOCITY2)
		state->pmove.velocity[2] = (int16)MSG_ReadShort (&net_message);

	if (flags & PS_M_TIME)
		state->pmove.pm_time = (byte)MSG_ReadByte (&net_message);

	if (flags & PS_M_FLAGS)
		state->pmove.pm_flags = (byte)MSG_ReadByte (&net_message);

	if (flags & PS_M_GRAVITY)
		state->pmove.gravity = (int16)MSG_ReadShort (&net_message);

	if (flags & PS_M_DELTA_ANGLES)
	{
		state->pmove.delta_angles[0] = (int16)MSG_ReadShort (&net_message);
		state->pmove.delta_angles[1] = (int16)MSG_ReadShort (&net_message);
		state->pmove.delta_angles[2] = (int16)MSG_ReadShort (&net_message);
	}

	if (cl.attractloop)
		state->pmove.pm_type = PM_FREEZE;		// demo playback

	//
	// parse the rest of the player_state_t
	//
	if (flags & PS_VIEWOFFSET)
	{
		state->viewoffset[0] = MSG_ReadChar (&net_message) * 0.25f;
		state->viewoffset[1] = MSG_ReadChar (&net_message) * 0.25f;
		state->viewoffset[2] = MSG_ReadChar (&net_message) * 0.25f;
	}

	if (flags & PS_VIEWANGLES)
	{
		if (!enhanced)
			extraflags |= EPS_VIEWANGLE2;
		state->viewangles[0] = MSG_ReadAngle16 (&net_message);
		state->viewangles[1] = MSG_ReadAngle16 (&net_message);
	}

	if (extraflags & EPS_VIEWANGLE2)
		state->viewangles[2] = MSG_ReadAngle16 (&net_message);

	if (flags & PS_KICKANGLES)
	{
		state->kick_angles[0] = MSG_ReadChar (&net_message) * 0.25f;
		state->kick_angles[1] = MSG_ReadChar (&net_message) * 0.25f;
		state->kick_angles[2] = MSG_ReadChar (&net_message) * 0.25f;
	}

	if (flags & PS_WEAPONINDEX)
	{
		state->gunindex = MSG_ReadByte (&net_message);
	}

	if (flags & PS_WEAPONFRAME)
	{
		if (!enhanced)
			extraflags |= EPS_GUNOFFSET|EPS_GUNANGLES;
		state->gunframe = MSG_ReadByte (&net_message);
	}

	if (extraflags & EPS_GUNOFFSET)
	{
		state->gunoffset[0] = MSG_ReadChar (&net_message)*0.25f;
		state->gunoffset[1] = MSG_ReadChar (&net_message)*0.25f;
		state->gunoffset[2] = MSG_ReadChar (&net_message)*0.25f;
	}

	if (extraflags & EPS_GUNANGLES)
	{
		state->gunangles[0] = MSG_ReadChar (&net_message)*0.25f;
		state->gunangles[1] = MSG_ReadChar (&net_message)*0.25f;
		state->gunangles[2] = MSG_ReadChar (&net_message)*0.25f;
	}

	if (flags & PS_BLEND)
	{
		state->blend[0] = MSG_ReadByte (&net_message)/255.0f;
		state->blend[1] = MSG_ReadByte (&net_message)/255.0f;
		state->blend[2] = MSG_ReadByte (&net_message)/255.0f;
		state->blend[3] = MSG_ReadByte (&net_message)/255.0f;
	}

	if (flags & PS_FOV)
		state->fov = (float)MSG_ReadByte (&net_message);

	if (flags & PS_RDFLAGS)
		state->rdflags = MSG_ReadByte (&net_message);

	//r1q2 extensions
	if (enhanced)
	{
		/*
		if (flags & PS_BBOX)
		{
			int x, zd, zu;
			int solid;

			solid = MSG_ReadShort (&net_message);

			x = 8*(solid & 31);
			zd = 8*((solid>>5) & 31);
			zu = 8*((solid>>10) & 63) - 32;

			state->mins[0] = state->mins[1] = -(float)x;
			state->maxs[0] = state->maxs[1] = (float)x;
			state->mins[2] = -(float)zd;
			state->maxs[2] = (float)zu;
			Com_Printf ("received bbox from server: (%f, %f, %f), (%f, %f, %f)\n", LOG_CLIENT, state->mins[0], state->mins[1], state->mins[2], state->maxs[0], state->maxs[1], state->maxs[2]);
		}*/
	}

	if (!enhanced)
		extraflags |= EPS_STATS;

	// parse stats
	if (extraflags & EPS_STATS)
	{
		int statbits_lo = MSG_ReadLong (&net_message);

		if (enhanced && cls.protocolVersion >= MINOR_VERSION_R1Q2_EXTENDED_STATS)
		{
			// Extended stats: two 32-bit bitmasks for up to 64 stats
			int statbits_hi = MSG_ReadLong (&net_message);

			if (statbits_lo)
			{
				for (i=0 ; i<STATS_PER_LONG ; i++)
					if (statbits_lo & (1<<i))
						state->stats[i] = (int16)MSG_ReadShort(&net_message);
			}
			if (statbits_hi)
			{
				for (i=STATS_PER_LONG ; i<MAX_STATS ; i++)
					if (statbits_hi & (1<<(i-STATS_PER_LONG)))
						state->stats[i] = (int16)MSG_ReadShort(&net_message);
			}
		}
		else
		{
			// Standard stats: single 32-bit bitmask for 32 stats
			for (i=0 ; i<STATS_PER_LONG ; i++)
				if (statbits_lo & (1<<i))
					state->stats[i] = (int16)MSG_ReadShort(&net_message);
		}
	}
}


/*
==================
CL_FireEntityEvents

==================
*/
static void CL_FireEntityEvents (const frame_t *frame)
{
	entity_state_t		*s1;
	int					pnum, num;

	for (pnum = 0 ; pnum<frame->num_entities ; pnum++)
	{
		num = (frame->parse_entities + pnum)&(MAX_PARSE_ENTITIES-1);
		s1 = &cl_parse_entities[num];
		if (s1->event)
			CL_EntityEvent (s1);

		if (s1->effects & EF_TELEPORTER)
			CL_TeleporterParticles (s1);

	}
}

void CL_ParsePlayerUpdate (void)
{
	int				pnum;
	entity_state_t	*s1;
	centity_t		*cent;
	frame_t			*frame;
	int				i;
	float			playerlerp;
	int				framenum;

	//cl.player_updates_received++;

	framenum = MSG_ReadLong (&net_message);

	frame = &cl.frame;
	if (frame->serverframe != framenum)
	{
		Com_DPrintf ("Out of date playerupdate (client frame %u != packet frame %u)", frame->serverframe, framenum);
		return;
	}

	if (!frame->valid)
	{
		Com_Error (ERR_DROP, "CL_ParsePlayerUpdate from invalid frame!\n");
		return;
	}

	playerlerp = 1.0f - ((cl.player_update_time - cl.time) * 0.01f) * (cl.settings[SVSET_PLAYERUPDATES]+1);
	//if (playerlerp > 1.0f)
	//	playerlerp = 1.0f;

	Com_DPrintf  ("Got update for frame %d @ lerp %g (%g)\n", frame->serverframe, cl.playerlerp, playerlerp);

	for (pnum = 0; pnum < frame->num_entities; pnum++)
	{
		s1 = &cl_parse_entities[(frame->parse_entities+pnum)&(MAX_PARSE_ENTITIES-1)];

		if (s1->number <= cl.maxclients)
		{
			cent = &cl_entities[s1->number];
			if (s1->number != cl.playernum + 1)
			{
				//FastVectorCopy (cent->current.origin, cent->prev.origin);
				for (i = 0; i < 3; i++)
				{
					cent->prev.origin[i] += playerlerp * (cent->current.origin[i] - cent->prev.origin[i]);
					//s1->old_origin[i] = cent->prev.origin[i];
				}
				//FastVectorCopy (s1->origin, s1->old_origin);
				MSG_ReadPos (&net_message, cent->current.origin);
				FastVectorCopy (cent->current.origin, s1->origin);
				if (s1->number == cl_test->intvalue)
					Com_DPrintf ("old origin (%g,%g,%g) new origin (%g,%g,%g)\n", cent->prev.origin[0],
						cent->prev.origin[1], cent->prev.origin[2], cent->current.origin[0], cent->current.origin[1],
						cent->current.origin[2]);
			}
		}
	}

	//stale packet perhaps after we turned it off.
	if (cl_player_updates->intvalue)
		cl.player_update_time = cl.time + (100 / (cl.settings[SVSET_PLAYERUPDATES] + 1));
	else
		cl.player_update_time = 0;

	//(cl.lerpfrac * (cl.settings[SVSET_PLAYERUPDATES] + 1)) - cl.player_updates_received;

	//Com_Printf (".", LOG_GENERAL);
}

/*
================
CL_ParseFrame
================
*/
void CL_ParseFrame (int extrabits)
{
	byte		cmd;
	int			len;
	int			extraflags;
	uint32		serverframe;
	frame_t		*old;

	//cl.player_updates_received = 0;
	//cl.playerlerp = 0;
	//Com_DPrintf ("FRAME @ playerlerp %g\n", cl.playerlerp);

	//HACK: we steal last bits of this int for the offset
	//if serverframe gets that high then the server has been on the same map
	//for over 19 days... how often will this legitimately happen, and do we
	//really need the possibility of the server running same map for 13 years...
	serverframe = MSG_ReadLong (&net_message);

	if (cls.serverProtocol != PROTOCOL_R1Q2)
	{
		cl.frame.serverframe = serverframe;
		cl.frame.deltaframe = MSG_ReadLong (&net_message);
	}
	else
	{
		uint32	offset;
		
		offset = serverframe & 0xF8000000;
		offset >>= 27;
		
		serverframe &= 0x07FFFFFF;

		cl.frame.serverframe = serverframe;

		if (offset == 31)
			cl.frame.deltaframe = -1;
		else
			cl.frame.deltaframe = serverframe - offset;
	}

	if (cls.state != ca_active)
		cl.frame.servertime = 0;
	else
	{
		//r1: initial_server_frame is for fixing precision loss with high serverframes
		cl.frame.servertime = (cl.frame.serverframe - cl.initial_server_frame) * (1000 / cl.settings[SVSET_FPS]);
	}

	//HACK UGLY SHIT
	//moving the extrabits from cmd over so that the 4 that come from extraflags (surpressCount) don't conflict
	extraflags = extrabits >> 1;

	// BIG HACK to let old demos continue to work
	if (cls.serverProtocol != 26)
	{
		byte	data;
		data = (byte)MSG_ReadByte (&net_message);

		//r1: HACK to get extra 4 bits of otherwise unused data
		if (cls.serverProtocol == PROTOCOL_R1Q2)
		{
			cl.surpressCount = (data & 0x0F);
			extraflags |= (data & 0xF0) >> 4;
		}
		else
		{
			cl.surpressCount = data;
		}
	}

	if (cl_shownet->intvalue >= 3)
		Com_Printf ("   frame:%i  delta:%i\n", LOG_CLIENT, cl.frame.serverframe,
		cl.frame.deltaframe);

	// If the frame is delta compressed from data that we
	// no longer have available, we must suck up the rest of
	// the frame, but not use it, then ask for a non-compressed
	// message 
	if (cl.frame.deltaframe <= 0)
	{
		cl.frame.valid = true;		// uncompressed frame
		old = NULL;
		cls.demowaiting = false;	// we can start recording now
	}
	else
	{
		old = &cl.frames[cl.frame.deltaframe & UPDATE_MASK];
		if (!old->valid)
		{	// should never happen
			Com_Printf ("Delta from invalid frame (not supposed to happen!).\n", LOG_CLIENT);
		}
		if (old->serverframe != cl.frame.deltaframe)
		{	// The frame that the server did the delta from
			// is too old, so we can't reconstruct it properly.
			Com_DPrintf ("Delta frame too old.\n");
		}
		else if (cl.parse_entities - old->parse_entities > MAX_PARSE_ENTITIES-128)
		{
			Com_DPrintf ("Delta parse_entities too old.\n");
		}
		else
			cl.frame.valid = true;	// valid delta parse
	}

	// clamp time 
	if (cl.time > cl.frame.servertime)
		cl.time = cl.frame.servertime;
	else if (cl.time < cl.frame.servertime - (1000 / cl.settings[SVSET_FPS]))
		cl.time = cl.frame.servertime - (1000 / cl.settings[SVSET_FPS]);

	// read areabits
	len = MSG_ReadByte (&net_message);
	MSG_ReadData (&net_message, &cl.frame.areabits, len);

	// read playerinfo
	if (cls.serverProtocol != PROTOCOL_R1Q2)
	{
		cmd = (byte)MSG_ReadByte (&net_message);
		SHOWNET(svc_strings[cmd]);
		if (cmd != svc_playerinfo)
			Com_Error (ERR_DROP, "CL_ParseFrame: 0x%.2x not playerinfo", cmd);
	}

	CL_ParsePlayerstate (old, &cl.frame, extraflags);

	//r1: allow fov override during demo playback
	//if (cl.attractloop)
	//	cl.frame.playerstate.fov = fov->value;

	// read packet entities
	if (cls.serverProtocol != PROTOCOL_R1Q2)
	{
		cmd = (byte)MSG_ReadByte (&net_message);
		SHOWNET(svc_strings[cmd]);
		if (cmd != svc_packetentities)
			Com_Error (ERR_DROP, "CL_ParseFrame: 0x%.2x not packetentities", cmd);
	}

	CL_ParsePacketEntities (old, &cl.frame);

	//r1: now write protocol 34 compatible delta from our localstate for demo.
	if (!cls.demowaiting && cls.demorecording && cls.serverProtocol != PROTOCOL_ORIGINAL)
	{
		sizebuf_t	fakeMsg;
		byte		fakeDemoFrame[1300];

		//do it
		SZ_Init (&fakeMsg, fakeDemoFrame, sizeof(fakeDemoFrame));
		fakeMsg.allowoverflow = true;

		//svc_frame header shit
		SZ_WriteByte (&fakeMsg, svc_frame);

		SZ_WriteLong (&fakeMsg, cl.frame.serverframe);

		if (!cl.demoLastFrame)
		{
			//no valid demo frame yet, use whatever the server gave us
			SZ_WriteLong (&fakeMsg, cl.frame.deltaframe);
		}
		else
		{
			//we have a valid last demo delta, lets try to write our state from it
			if (!cl.demoLastFrame->valid)
			{	
				// should never happen
				Com_Printf ("Demo delta from invalid frame (not supposed to happen!).\n", LOG_CLIENT);
				cl.demoLastFrame = NULL;
			}
			if (cl.demoLastFrame->serverframe <= cl.frame.deltaframe - UPDATE_BACKUP)
			{	
				// the frame that we planned to delta from is long gone
				Com_DPrintf ("Demo delta frame too old.\n");
				cl.demoLastFrame = NULL;
			}
			else if (cl.parse_entities - cl.demoLastFrame->parse_entities > MAX_PARSE_ENTITIES-128)
			{
				// or the entities in that frame are long gone
				Com_DPrintf ("Demo delta parse_entities too old.\n");
				cl.demoLastFrame = NULL;
			}

			//delta if possible, if not just write uncompressed message
			if (cl.demoLastFrame)
				SZ_WriteLong (&fakeMsg, cl.demoLastFrame->serverframe);
			else
				SZ_WriteLong (&fakeMsg, -1);
		}

		SZ_WriteByte (&fakeMsg, cl.surpressCount);

		//areabits
		SZ_WriteByte (&fakeMsg, len);
		SZ_Write (&fakeMsg, &cl.frame.areabits, len);

		//delta ps
		CL_DemoDeltaPlayerstate (cl.demoLastFrame, &cl.frame);
		MSG_EndWriting (&fakeMsg);

		//delta pe
		CL_DemoPacketEntities (cl.demoLastFrame, &cl.frame);
		MSG_EndWriting (&fakeMsg);

		//copy to demobuff
		if (!fakeMsg.overflowed)
		{
			if (fakeMsg.cursize + cl.demoBuff.cursize > cl.demoBuff.maxsize)
				Com_DPrintf ("Discarded a demoframe of %d bytes.\n", fakeMsg.cursize);
			else
				SZ_Write (&cl.demoBuff, fakeDemoFrame, fakeMsg.cursize);
		}
	}

	// save the frame off in the backup array for later delta comparisons
	cl.frames[cl.frame.serverframe & UPDATE_MASK] = cl.frame;

	if (cl.frame.valid)
	{
		// getting a valid frame message ends the connection process
		if (cls.state != ca_active)
		{
			cls.state = ca_active;

			//r1: fix for precision loss with high serverframes (when map runs for over several hours)
			cl.initial_server_frame = cl.frame.serverframe;
			cl.frame.servertime = (cl.frame.serverframe - cl.initial_server_frame) * (1000 / cl.settings[SVSET_FPS]);

			cl.force_refdef = true;
			cl.predicted_origin[0] = cl.frame.playerstate.pmove.origin[0]*0.125f;
			cl.predicted_origin[1] = cl.frame.playerstate.pmove.origin[1]*0.125f;
			cl.predicted_origin[2] = cl.frame.playerstate.pmove.origin[2]*0.125f;
			FastVectorCopy (cl.frame.playerstate.viewangles, cl.predicted_angles);
			if (cls.disable_servercount != cl.servercount
				&& cl.refresh_prepped)
				SCR_EndLoadingPlaque ();	// get rid of loading plaque

			cl.sound_prepped = true;	// can start mixing ambient sounds
		}
	
		// fire entity events
		CL_FireEntityEvents (&cl.frame);

		//r1: save function call
		if (!(!cl_predict->intvalue || (cl.frame.playerstate.pmove.pm_flags & PMF_NO_PREDICTION)))
			CL_CheckPredictionError ();
	}

	if (cl.settings[SVSET_PLAYERUPDATES])
		cl.player_update_time = cl.time + (100 / (cl.settings[SVSET_PLAYERUPDATES] + 1));
	else
		cl.player_update_time = 0;
}

/*
==========================================================================

INTERPOLATE BETWEEN FRAMES TO GET RENDERING PARMS

==========================================================================
*/

/*struct model_s *S_RegisterSexedModel (entity_state_t *ent, char *base)
{
	int				n;
	char			*p;
	struct model_s	*mdl;
	char			model[MAX_QPATH];
	char			buffer[MAX_QPATH];

	// determine what model the client is using
	model[0] = 0;
	//n = CS_PLAYERSKINS + ent->number - 1;
	n = cl.playernum + CS_PLAYERSKINS;
	if (cl.configstrings[n][0])
	{
		p = strchr(cl.configstrings[n], '\\');
		if (p)
		{
			p += 1;
			strcpy(model, p);
			p = strchr(model, '/');
			if (p)
				*p = 0;
		}
	}
	// if we can't figure it out, they're male
	if (!model[0])
		strcpy(model, "male");

	Com_sprintf (buffer, sizeof(buffer), "players/%s/%s", model, base+1);
	mdl = re.RegisterModel(buffer);
	if (!mdl) {
		// not found, try default weapon model
		Com_sprintf (buffer, sizeof(buffer), "players/%s/weapon.md2", model);
		mdl = re.RegisterModel(buffer);
		if (!mdl) {
			// no, revert to the male model
			Com_sprintf (buffer, sizeof(buffer), "players/%s/%s", "male", base+1);
			mdl = re.RegisterModel(buffer);
			if (!mdl) {
				// last try, default male weapon.md2
				Com_sprintf (buffer, sizeof(buffer), "players/male/weapon.md2");
				mdl = re.RegisterModel(buffer);
			}
		} 
	}

	return mdl;
}*/

/*
===============
CL_AddEntityModel

Vortex: adds one render entity of a packet entity and keeps a copy of it for
the HUD portraits that show that entity (ID target, player's body), so
SCR_DrawCapturedModel draws it again with the same lerped frame, skin and
shells as in the world view. The first-person player is hidden: not drawn,
only captured. The outline flags go to the world view only.
===============
*/
capturedmodel_t	cl_targetmodel;
capturedmodel_t	cl_playermodel;

static void CL_CaptureModel (capturedmodel_t *cap, const entity_t *ent)
{
	if (cap->num_ents < MAX_CAPTURED_ENTS)
		cap->ents[cap->num_ents++] = *ent;
}

// Vortex: < 1 while the player's own model goes in, in third person, when it is
// in the crosshair's way or the camera is pressed against it (V_ThirdPersonView);
// the portraits still get it solid
static float	cl_selffade = 1;

static void CL_AddEntityModel (entity_t *ent, int outline, qboolean hidden, qboolean to_target, qboolean to_player)
{
	if (!hidden && cl_selffade < 1)
	{
		entity_t	faded = *ent;

		faded.alpha = ((faded.flags & RF_TRANSLUCENT) ? faded.alpha : 1) * cl_selffade;
		faded.flags |= RF_TRANSLUCENT | outline;
		V_AddEntity (&faded);
	}
	else if (!hidden)
	{
		ent->flags |= outline;
		V_AddEntity (ent);
		ent->flags &= ~outline;
	}
	if (to_target)
		CL_CaptureModel (&cl_targetmodel, ent);
	if (to_player)
		CL_CaptureModel (&cl_playermodel, ent);
}

/*
===============
CL_AddPacketEntities

===============
*/
#define	POWERSCREEN_FADE	200		// Vortex: ms the power screen shield takes to fade out
#define	HURT_OUTLINE_TIME	5000	// Vortex: ms the red outline stays after this player's last hit

// Vortex optic camo: how see-through the renderer draws it when it can't refract it
// (no GLSL, the HUD portraits)
#define	CAMO_ALPHA			0.15f
#define	CAMO_FLICKER_ALPHA	0.4f
#define	CAMO_FLAGS			(RF_TRANSLUCENT | RF_CAMO | RF_CAMO_FLICKER)

static float CL_CamoAlpha (uint32 renderfx)
{
	return (renderfx & RF_CAMO_FLICKER) ? CAMO_FLICKER_ALPHA : CAMO_ALPHA;
}

/*
===============
CL_WhirlwindEffect

Vortex: the look of a player spinning with Whirlwind (the server sends its
model with RF_SPIN): the blur of the daggers, turning and rocking with the
body; the wind spiralling up round it; the dust it raises off the floor and
the motes in it (models from scripts/tools/gen_whirlwind.py). The wind and the
dust come in over WHIRL_FADE and die out over it after the spin, the blur goes
with the spin. In first person (hidden) only what stays under the eyes: the
dust, the low motes and a fainter blur. scale fades it all (camo).
===============
*/
#define	WHIRL_FADE				250		// ms the wind takes to come in and to die out
#define	WHIRL_WIND_TURN			600		// ms the wind takes to go round (counterclockwise, like the spin)
#define	WHIRL_DUST_TURN			1000
#define	WHIRL_WIND_FRAMES		16		// the wind's loop...
#define	WHIRL_WIND_FRAMETIME	50		// ...ms a frame
#define	WHIRL_FEET				24		// the feet, under the origin
#define	WHIRL_DUST_DROP			64		// the dust lies on a floor up to this far under them

// the blur's frame for the body's: it rocks with the whirl frames (262-269, standing then
// crouched); models without them crouch in crattak (160-168)
static int CL_WhirlBladesFrame (int frame)
{
	if (frame >= 262 && frame < 270)
		return frame - 262;
	if (frame >= 160 && frame <= 168)
		return 4;
	return 0;
}

static void CL_WhirlwindEffect (const centity_t *cent, const entity_t *body, vec3_t origin, qboolean spinning, qboolean hidden, float scale)
{
	entity_t	fx;
	trace_t		tr;
	vec3_t		end;
	float		fade, on, t, floor_z, dust, yaw, c, s, nx, ny;
	int			step;

	fade = 1.0f - (cl.time - cent->whirl_last) / (float)WHIRL_FADE;
	on = (cl.time - cent->whirl_start) / (float)WHIRL_FADE;
	if (on < 1.0f)
		fade *= on;
	fade *= scale;
	if (fade <= 0)
		return;

	memset (&fx, 0, sizeof(fx));
	FastVectorCopy (origin, fx.origin);
	FastVectorCopy (origin, fx.oldorigin);

	if (spinning && cl_mod_whirl_blades)
	{
		fx.model = cl_mod_whirl_blades;
		fx.angles[YAW] = body->angles[YAW];
		fx.frame = CL_WhirlBladesFrame (body->frame);
		fx.oldframe = CL_WhirlBladesFrame (body->oldframe);
		fx.backlerp = body->backlerp;
		fx.flags = RF_TRANSLUCENT | RF_FULLBRIGHT;
		fx.alpha = (hidden ? 0.4f : 0.85f) * fade;
		V_AddEntity (&fx);
	}

	// the wind turns on its own, lit by the spot it is in
	if (!hidden && cl_mod_whirl_wind)
	{
		t = (cl.time % (WHIRL_WIND_FRAMES * WHIRL_WIND_FRAMETIME)) / (float)WHIRL_WIND_FRAMETIME;
		step = (int)t;
		fx.model = cl_mod_whirl_wind;
		fx.angles[YAW] = anglemod ((cl.time % WHIRL_WIND_TURN) * 360.0f / WHIRL_WIND_TURN + cent->current.number * 47);
		fx.oldframe = step;
		fx.frame = (step + 1) % WHIRL_WIND_FRAMES;
		fx.backlerp = 1.0f - (t - step);
		fx.flags = RF_TRANSLUCENT;
		fx.alpha = 0.6f * fade;
		V_AddEntity (&fx);
	}

	// the dust, on the floor under the feet: less of it the higher it is over it
	floor_z = origin[2] - WHIRL_FEET;
	FastVectorCopy (origin, end);
	end[2] -= WHIRL_FEET + WHIRL_DUST_DROP;
	tr = CM_BoxTrace (origin, end, vec3_origin, vec3_origin, 0, MASK_SOLID);
	if (!tr.startsolid && tr.fraction < 1.0f && tr.plane.normal[2] > 0.7f)
	{
		floor_z = tr.endpos[2];
		dust = 1.0f - (origin[2] - WHIRL_FEET - floor_z) / WHIRL_DUST_DROP;
		if (dust > 1.0f)
			dust = 1.0f;
		if (cl_mod_whirl_dust && dust > 0)
		{
			fx.model = cl_mod_whirl_dust;
			VectorMA (tr.endpos, 1.0f, tr.plane.normal, fx.origin);
			FastVectorCopy (fx.origin, fx.oldorigin);
			fx.frame = fx.oldframe = 0;
			fx.backlerp = 0;

			// laid on the slope, turning in it: the renderer turns the yaw first, then the pitch
			// (R_DrawAliasModel negates it), then the roll, so the tilt is the floor's normal
			// seen from the turned model
			yaw = (cl.time % WHIRL_DUST_TURN) * 360.0f / WHIRL_DUST_TURN + cent->current.number * 29;
			c = (float)cos (yaw * M_PI / 180);
			s = (float)sin (yaw * M_PI / 180);
			nx = tr.plane.normal[0] * c + tr.plane.normal[1] * s;
			ny = tr.plane.normal[1] * c - tr.plane.normal[0] * s;
			fx.angles[YAW] = anglemod (yaw);
			fx.angles[PITCH] = (float)(atan2 (nx, tr.plane.normal[2]) * 180 / M_PI);
			fx.angles[ROLL] = (float)(asin (ny) * 180 / M_PI);

			fx.flags = RF_TRANSLUCENT;
			fx.alpha = 0.8f * fade * dust;
			V_AddEntity (&fx);
		}
	}

	CL_WhirlwindParticles (origin, floor_z, cent->current.number, fade, hidden);
}

static void CL_AddPacketEntities (const frame_t *frame)
{
	entity_t				ent;
	const entity_state_t	*s1;
	float					autorotate;
	int						i;
	int						pnum;
	centity_t				*cent;
	int						autoanim;
	const clientinfo_t		*ci;
	uint32					effects, renderfx;
	float					time;
	float					entity_lerp, frame_lerp;
	qboolean				regular;
	int						idtarget, idpart, playerent;
	qboolean				is_idtarget, is_playerent, hidden;
	int						outline;
	entity_t				body;
	int						linked_flags;

	time = (float)cl.time;

	// bonus items rotate at a fixed rate
	autorotate = anglemod (time * 0.1f);

	// brush models can auto animate their frames
	autoanim = 2 * cl.time / 1000;

	memset (&ent, 0, sizeof(ent));

	cl_targetmodel.num_ents = 0;
	cl_targetmodel.has_part = false;
	cl_targetmodel.has_origin = false;
	cl_playermodel.num_ents = 0;
	idtarget = cl.frame.playerstate.stats[STAT_ID_ENT];
	idpart = cl.frame.playerstate.stats[STAT_ID_PART];
	playerent = cl.frame.playerstate.stats[STAT_PLAYER_ENT];

	for (pnum = 0 ; pnum<frame->num_entities ; pnum++)
	{
		s1 = &cl_parse_entities[(frame->parse_entities+pnum)&(MAX_PARSE_ENTITIES-1)];

		cent = &cl_entities[s1->number];

		effects = s1->effects;
		renderfx = s1->renderfx & ~(RF_OUTLINE_BLUE | RF_OUTLINE_RED);

		// the renderer draws camo with the translucent models, after the solid ones,
		// and no shell goes on it
		if (renderfx & RF_CAMO)
		{
			renderfx = (renderfx | RF_TRANSLUCENT) & ~(RF_SHELL_RED | RF_SHELL_GREEN | RF_SHELL_BLUE | RF_SHELL_DOUBLE | RF_SHELL_HALF_DAM);
			effects &= ~EF_COLOR_SHELL;
		}

		// a part of the target's model (sentry stand) goes to its portrait too; never a piece
		// of the map (a door that takes damage): the renderer can't draw a brush model
		// without the world, and crashed in GL_RenderLightmappedPoly
		is_idtarget = (idtarget > 0 && (s1->number == idtarget || s1->number == idpart) && !(renderfx & RF_BEAM)
			&& cl.configstrings[CS_MODELS + s1->modelindex][0] != '*');
		if (is_idtarget && s1->number == idtarget)
		{
			cl_targetmodel.solid = s1->solid;
			cl_targetmodel.modelindex = s1->modelindex;
		}

		is_playerent = (playerent > 0 && s1->number == playerent && !(renderfx & RF_BEAM));
		if (is_playerent)
		{
			cl_playermodel.solid = s1->solid;
			cl_playermodel.modelindex = s1->modelindex;
		}

		// Vortex: blue edge on what the crosshair is on (not on whom a chase cam
		// follows), red on what this player or their summons hit in the last 5 s
		outline = 0;
		if (!(renderfx & RF_BEAM))
		{
			if ((cl_outline->intvalue & 1) && is_idtarget && cl.frame.playerstate.pmove.pm_type < PM_DEAD)
				outline |= RF_OUTLINE_BLUE;
			if ((cl_outline->intvalue & 2) && cent->hurt_time && cl.time - cent->hurt_time < HURT_OUTLINE_TIME)
				outline |= RF_OUTLINE_RED;
		}

		hidden = false;
		cl_selffade = 1;

		regular = false;

		// set frame
		if (effects & EF_ANIM01)
			ent.frame = autoanim & 1;
		else if (effects & EF_ANIM23)
			ent.frame = 2 + (autoanim & 1);
		else if (effects & EF_ANIM_ALL)
			ent.frame = autoanim;
		else if (effects & EF_ANIM_ALLFAST)
			ent.frame = cl.time / (1000 / cl.settings[SVSET_FPS]);
		else
		{
			regular = true;
			ent.frame = s1->frame;
		}

		// quad and pent can do different things on client
		if (effects & EF_PENT)
		{
			effects &= ~EF_PENT;
			effects |= EF_COLOR_SHELL;
			renderfx |= RF_SHELL_RED;
		}

		if (effects & EF_QUAD)
		{
			effects &= ~EF_QUAD;
			effects |= EF_COLOR_SHELL;
			renderfx |= RF_SHELL_BLUE;
		}
//======
// PMM
		if (effects & EF_DOUBLE)
		{
			effects &= ~EF_DOUBLE;
			effects |= EF_COLOR_SHELL;
			renderfx |= RF_SHELL_DOUBLE;
		}

		if (effects & EF_HALF_DAMAGE)
		{
			effects &= ~EF_HALF_DAMAGE;
			effects |= EF_COLOR_SHELL;
			renderfx |= RF_SHELL_HALF_DAM;
		}
// pmm
//======
		

		//hopefully the world never moves :)
		//if (s1->number <= cl.maxclients)
		//	entity_lerp = cl.playerlerp;
		//else
			entity_lerp = cl.lerpfrac;

/*frame_lerp_from;
  frame_lerp_to;
lerp_time;*/

		if (regular)
		{
			if (cent->current.frame != cent->prev.frame)
			{
				//frame was changed on last packetentities

				if (cl.frame.servertime > cent->lerp_time)
				{
					//we're not in the middle of a lerp, start a new one

					if (cl_test3->intvalue == s1->number)
						Com_Printf ("[%d] starting new frame, %d at server time %d\n", LOG_GENERAL, cent->current.number, cent->current.frame, cl.frame.servertime);
					
					cent->lerp_time = cl.frame.servertime + 100 - (1000 / cl.settings[SVSET_FPS]);

					cent->frame_lerp_to = ent.frame;
					cent->frame_lerp_from = cent->prev.frame;

					ent.frame = cent->frame_lerp_to;
					ent.oldframe = cent->frame_lerp_from;
				}
				else
				{
					if (cent->current.frame != cent->frame_lerp_to || cent->prev.frame != cent->frame_lerp_from)
					{
						if (cl_test3->intvalue == s1->number)
							Com_Printf ("[%d] frames changed, was lerping to %d but got new frame, %d\n", LOG_GENERAL, cent->current.number, cent->frame_lerp_to, cent->current.frame);
						
						cent->lerp_time = cl.frame.servertime + 100 - (1000 / cl.settings[SVSET_FPS]);

						cent->frame_lerp_to = ent.frame;
						cent->frame_lerp_from = cent->prev.frame;
					}

					ent.frame = cent->frame_lerp_to;
					ent.oldframe = cent->frame_lerp_from;
				}
			}
			else
			{
				//frame was NOT changed on last update
				if (cl.frame.servertime > cent->lerp_time)
				{
					//and weren't NOT in the middle of a lerp, but we still need run the frame for 100ms, TEST ME
					if (cl_test3->intvalue == s1->number)
						Com_Printf ("[%d] starting frame, %d at server time %d\n", LOG_GENERAL, cent->current.number, cent->current.frame, cl.frame.servertime);
					
					cent->lerp_time = cl.frame.servertime + 100 - (1000 / cl.settings[SVSET_FPS]);

					cent->frame_lerp_to = ent.frame;
					cent->frame_lerp_from = cent->prev.frame;

					ent.frame = cent->frame_lerp_to;
					ent.oldframe = cent->frame_lerp_from;

					//ent.frame = cent->current.frame;
					//ent.oldframe = cent->prev.frame;
				}
				else
				{
					//frame was NOT changed and we're in the middle of a lerp
					ent.frame = cent->frame_lerp_to;
					ent.oldframe = cent->frame_lerp_from;
				}
			}

			if (cl.frame.servertime <= cent->lerp_time)
				frame_lerp = ((float)cent->lerp_time - (float)cl.time) / 100;
			else
				frame_lerp = 1.0f - cl.lerpfrac;

			ent.backlerp = frame_lerp;

			if (cl_test3->intvalue == s1->number)
				Com_Printf ("[%d] entity lerp: %.2f (%.2f), lerpfrac %.2f, servertime: %d, cltime %d, lerping until %d, from frame %d to %d\n", LOG_GENERAL, cent->current.number, ent.backlerp, frame_lerp, cl.lerpfrac, cl.frame.servertime, cl.time, cent->lerp_time, ent.oldframe, ent.frame);
		}
		else
		{
			ent.oldframe = cent->prev.frame;
			ent.backlerp = 1.0f - cl.lerpfrac;
		}

#if 0
		if (effects & EF_ANIM_ALL) {
			//ent.oldframe = ent.frame;
			//r1: updated to become useful. loops between 0 and ent->s.framenum
			//ent.frame = ;

			ent.frame = ent.oldframe = (cl.time/500) % (s1->frame + 1);
			//set previous frame (fix lerping)
			/*if ( != ent.oldframe) {
				ent.oldframe = (cl.time/500) % (s1->frame + 1) - 1;
				ent.frame = (cl.time/500) % (s1->frame + 1);
				Com_Printf ("old %d new %d\n", ent.oldframe, ent.frame);
			}*/
			//	else
			//		ent.oldframe = ((cl.time/500) % (s1->frame + 1)) - 1;
			//} else {
			//	ent.oldframe = 0;
			//}*/
			
		} else if (effects & EF_ANIM_ALLFAST) {
			//r1: updated to become useful. loops between 0 and ent->s.framenum
			ent.frame = (cl.time/100) % (s1->frame + 1);

			//set previous frame (fix lerping)
			if (ent.frame)
				ent.oldframe = ((cl.time/100) % (s1->frame + 1)) - 1;
			else
				ent.oldframe = 0;
		}
#endif

		if (renderfx & (RF_FRAMELERP|RF_BEAM))
		{	// step origin discretely, because the frames
			// do the animation properly

			//r1: beam lerp fix
			if (renderfx & RF_BEAM)
			{
				ent.oldorigin[0] = cent->prev.old_origin[0] + cl.lerpfrac * (cent->current.old_origin[0] - cent->prev.old_origin[0]);
				ent.oldorigin[1] = cent->prev.old_origin[1] + cl.lerpfrac * (cent->current.old_origin[1] - cent->prev.old_origin[1]);
				ent.oldorigin[2] = cent->prev.old_origin[2] + cl.lerpfrac * (cent->current.old_origin[2] - cent->prev.old_origin[2]);

				ent.origin[0] = cent->prev.origin[0] + cl.lerpfrac * (cent->current.origin[0] - cent->prev.origin[0]);
				ent.origin[1] = cent->prev.origin[1] + cl.lerpfrac * (cent->current.origin[1] - cent->prev.origin[1]);
				ent.origin[2] = cent->prev.origin[2] + cl.lerpfrac * (cent->current.origin[2] - cent->prev.origin[2]);
			}
			else
			{
				FastVectorCopy (cent->current.origin, ent.origin);
				FastVectorCopy (cent->current.old_origin, ent.oldorigin);
			}
		}
		else
		{
#ifdef CRAP
			for (i=0 ; i<3 ; i++)
			{
				//cent->prev.origin[i] = cent->current.origin[i];
			
				ent.origin[i] = ent.oldorigin[i] = cent->prev.origin[i] + entity_lerp * 
					(cent->current.origin[i] - cent->prev.origin[i]);
			}

			if (s1->number == cl_test->intvalue)
			{
				static vec3_t last;
				vec3_t	diff;

				Com_DPrintf ("lerp %g lerp origin (%g,%g,%g)\n", entity_lerp, ent.origin[0],
					ent.origin[1], ent.origin[2]);
				/*Com_DPrintf ("lerp %g curr origin (%g,%g,%g)\n", entity_lerp, cent->current.origin[0],
					cent->current.origin[1], cent->current.origin[2]);
				Com_DPrintf ("lerp %g prev origin (%g,%g,%g)\n", entity_lerp, cent->prev.origin[0],
					cent->prev.origin[1], cent->prev.origin[2]);*/
				VectorSubtract (ent.origin, last, diff);
				//if (VectorLength (diff) > 8)
				//	Com_DPrintf ("***************** diff %g *****************\n", VectorLength(diff));

				FastVectorCopy (ent.origin, last);

				ent.frame = ent.oldframe =  0;
				//for (i = 0; i < 3; i++)
				//	ent.origin[i] = ent.oldorigin[i] = cent->current.origin[i];
			}

			//VectorCopy (cent->current.origin, cent->prev.origin);
#else
			for (i=0 ; i<3 ; i++)
			{
				ent.origin[i] = ent.oldorigin[i] = cent->prev.origin[i] + entity_lerp * 
					(cent->current.origin[i] - cent->prev.origin[i]);
			}
#endif

			//Com_Printf ("lerpfrac = %f\n", cl.lerpfrac);
		}

		if (CL_SmokeCloud (s1->number, s1->modelindex, cent->current.origin, cent->prev.frame + (cent->current.frame - cent->prev.frame) * cl.lerpfrac))
			continue;

		// create a new entity
	
		// tweak the color of beams
		if ( renderfx & RF_BEAM )
		{	// the four beam colors are encoded in 32 bits of skinnum (hack)
			ent.alpha = 0.30f;
			ent.skinnum = (s1->skinnum >> ((randomMT() % 4)*8)) & 0xff;
			ent.model = NULL;
		}
		else
		{
			// set skin
			if (s1->modelindex == 255)
			{	
				// use custom player skin
				ent.skinnum = 0;
				ci = &cl.clientinfo[s1->skinnum & 0xff];
				ent.skin = ci->skin;
				ent.model = ci->model;
				if (!ent.skin || !ent.model)
				{
					ent.skin = cl.baseclientinfo.skin;
					ent.model = cl.baseclientinfo.model;
				}
//============
//PGM
				if (renderfx & RF_USE_DISGUISE)
				{
					if(!strncmp((char *)ent.skin, "players/male", 12))
					{
						ent.skin = re.RegisterSkin ("players/male/disguise.pcx");
						ent.model = re.RegisterModel ("players/male/tris.md2");
					}
					else if(!strncmp((char *)ent.skin, "players/female", 14))
					{
						ent.skin = re.RegisterSkin ("players/female/disguise.pcx");
						ent.model = re.RegisterModel ("players/female/tris.md2");
					}
					else if(!strncmp((char *)ent.skin, "players/cyborg", 14))
					{
						ent.skin = re.RegisterSkin ("players/cyborg/disguise.pcx");
						ent.model = re.RegisterModel ("players/cyborg/tris.md2");
					}
				}
//PGM
//============
			}
			else
			{
				ent.skinnum = s1->skinnum;
				ent.skin = NULL;
				ent.model = cl.model_draw[s1->modelindex];
			}
		}

		// only used for black hole model right now, FIXME: do better

		// r1: was ==, why?
		if (renderfx & RF_TRANSLUCENT && !(renderfx & RF_BEAM))
			ent.alpha = 0.70f;

		if (renderfx & RF_CAMO)
			ent.alpha = CL_CamoAlpha (renderfx);

		// render effects (fullbright, translucent, etc)
		if ((effects & EF_COLOR_SHELL))
			ent.flags = 0;	// renderfx go on color shell entity
		else
			ent.flags = renderfx;

		// calculate angles
		if (effects & EF_ROTATE)
		{	// some bonus items auto-rotate
			ent.angles[0] = 0;
			ent.angles[1] = autorotate;
			ent.angles[2] = 0;
		}
		// RAFAEL
		else if (effects & EF_SPINNINGLIGHTS)
		{
			ent.angles[0] = 0;
			ent.angles[1] = anglemod(time/2) + s1->angles[1];
			ent.angles[2] = 180;
			{
				vec3_t forward;
				vec3_t start;

				AngleVectors (ent.angles, forward, NULL, NULL);
				VectorMA (ent.origin, 64, forward, start);
				V_AddLight (start, 100, 1, 0, 0);
			}
		}
		else
		{	// interpolate angles
			float	a1, a2;

			for (i=0 ; i<3 ; i++)
			{
				a1 = cent->current.angles[i];
				a2 = cent->prev.angles[i];
				ent.angles[i] = LerpAngle (a2, a1, cl.lerpfrac);
			}
		}

		if (s1->number == cl.playernum+1)
		{
			// third-person: draw the player model where the view comes from, with
			// the same prediction smoothing, so model and camera stay in sync
			extern cvar_t *cl_thirdperson;
			if (!cl_thirdperson->intvalue)
				ent.flags |= RF_VIEWERMODEL;	// only draw from mirrors
			else
			{
				FastVectorCopy (cl.smoothed_origin, ent.origin);
				FastVectorCopy (cl.smoothed_origin, ent.oldorigin);

				// turn with the mouse, not a server frame later (pitch is a third
				// of the view's like the server sets it, monster morphs send none);
				// RF_SPIN: the server turns it (Whirlwind's spin)
				if (cl.frame.playerstate.pmove.pm_type < PM_DEAD && !(renderfx & RF_SPIN))
				{
					ent.angles[YAW] = cl.base_viewangles[YAW];
					if (cent->current.angles[PITCH])
					{
						float	pitch = anglemod (cl.base_viewangles[PITCH]);

						if (pitch > 180)
							pitch -= 360;
						ent.angles[PITCH] = pitch / 3;
					}
				}
			}

			if (effects & EF_FLAG1)
				V_AddLight (ent.origin, 225, 1.0, 0.1f, 0.1f);
			else if (effects & EF_FLAG2)
				V_AddLight (ent.origin, 225, 0.1f, 0.1f, 1.0);
			else if (effects & EF_TAGTRAIL)						//PGM
				V_AddLight (ent.origin, 225, 1.0, 1.0, 0.0f);	//PGM
			else if (effects & EF_TRACKERTRAIL)					//PGM
				V_AddLight (ent.origin, 225, -1.0f, -1.0f, -1.0f);	//PGM

			// not drawn in first person, but the player frame portrait shows it
			// and Whirlwind's dust and blur go round it; in third person it fades
			// out of the crosshair's way and goes when the camera is in the head
			if (!cl_thirdperson->intvalue || cl.thirdperson_alpha <= 0)
				hidden = true;
			else if (cl.thirdperson_alpha < 1)
				cl_selffade = cl.thirdperson_alpha;
		}

		// if set to invisible, skip
		if (!s1->modelindex)
			continue;

		if (effects & EF_BFG)
		{
			ent.flags |= RF_TRANSLUCENT;
			ent.alpha = 0.30f;
		}

		// RAFAEL
		if (effects & EF_PLASMA)
		{
			ent.flags |= RF_TRANSLUCENT;
			ent.alpha = 0.6f;
		}

		if (effects & EF_SPHERETRANS)
		{
			ent.flags |= RF_TRANSLUCENT;
			// PMM - *sigh*  yet more EF overloading
			if (effects & EF_TRACKERTRAIL)
				ent.alpha = 0.6f;
			else
				ent.alpha = 0.3f;
		}

		//Com_Printf ("%d %d:", s1->modelindex, s1->number);

		// the part is drawn at its offset from the target
		if (is_idtarget)
		{
			if (s1->number == idtarget)
			{
				VectorCopy (ent.origin, cl_targetmodel.origin);
				cl_targetmodel.yaw = ent.angles[1];
				cl_targetmodel.has_origin = true;
			}
			else
				cl_targetmodel.has_part = true;
		}

		// add to refresh list
		CL_AddEntityModel (&ent, outline, hidden, is_idtarget, is_playerent);
		body = ent;

		// color shells generate a seperate entity for the main model
		// Vortex: cl_shell_scale fades them (auras, curses, quad), 0 = none
		if ((effects & EF_COLOR_SHELL) && cl_shell_scale->value > 0)
		{
			ent.flags = renderfx | RF_TRANSLUCENT;
			ent.alpha = 0.30f * (cl_shell_scale->value < 1 ? cl_shell_scale->value : 1);
			CL_AddEntityModel (&ent, 0, hidden, is_idtarget, is_playerent);
		}

		ent.skin = NULL;		// never use a custom skin on others
		ent.skinnum = 0;
		// Vortex: what a camouflaged player holds is camouflaged with them
		linked_flags = renderfx & CAMO_FLAGS;
		if (!(linked_flags & RF_CAMO))
			linked_flags = 0;
		ent.flags = linked_flags;
		ent.alpha = linked_flags ? CL_CamoAlpha (renderfx) : 0;

		// duplicate for linked models
		if (s1->modelindex2)
		{
			if (s1->modelindex2 == 255)
			{	
				// custom weapon
				ci = &cl.clientinfo[s1->skinnum & 0xff];
				i = (s1->skinnum >> 8); // 0 is default weapon model
				if (!cl_vwep->intvalue || i > MAX_CLIENTWEAPONMODELS - 1)
					i = 0;
				ent.model = ci->weaponmodel[i];
				if (!ent.model)
				{
					if (i != 0)
						ent.model = ci->weaponmodel[0];
					if (!ent.model)
						ent.model = cl.baseclientinfo.weaponmodel[0];
				}
			}
			else
				ent.model = cl.model_draw[s1->modelindex2];

			// PMM - check for the defender sphere shell .. make it translucent
			// replaces the previous version which used the high bit on modelindex2 to determine transparency
			if (!Q_stricmp (cl.configstrings[CS_MODELS+(s1->modelindex2)], "models/items/shell/tris.md2"))
			{
				ent.alpha = 0.32f;
				ent.flags = RF_TRANSLUCENT;
			}
			// pmm

			CL_AddEntityModel (&ent, outline, hidden, is_idtarget, is_playerent);

			//PGM - make sure these get reset.
			ent.flags = linked_flags;
			ent.alpha = linked_flags ? CL_CamoAlpha (renderfx) : 0;
			//PGM
		}

		if (s1->modelindex3)
		{
			ent.model = cl.model_draw[s1->modelindex3];
			CL_AddEntityModel (&ent, outline, hidden, is_idtarget, is_playerent);
		}

		if (s1->modelindex4)
		{
			ent.model = cl.model_draw[s1->modelindex4];
			CL_AddEntityModel (&ent, outline, hidden, is_idtarget, is_playerent);
		}

		if ( effects & EF_POWERSCREEN )
		{
			// Vortex: a hit after the shield faded out starts it again
			if (!cent->powerscreen_last || cl.time - cent->powerscreen_last > POWERSCREEN_FADE)
				cent->powerscreen_start = cl.time;
			cent->powerscreen_last = cl.time;

			if (cl_powerscreen_fx->intvalue)
			{
				// the portraits can't draw the particle shield, a green shell shows it there
				if (is_idtarget || is_playerent)
				{
					body.flags = RF_TRANSLUCENT | RF_SHELL_GREEN;
					body.alpha = 0.30f;
					CL_AddEntityModel (&body, 0, true, is_idtarget, is_playerent);
				}
			}
			else
			{
				ent.model = cl_mod_powerscreen;
				ent.oldframe = 0;
				ent.frame = 0;
				ent.flags |= (RF_TRANSLUCENT | RF_SHELL_GREEN);
				ent.alpha = 0.30f;
				CL_AddEntityModel (&ent, 0, hidden, is_idtarget, is_playerent);
			}
		}

		// Vortex: Whirlwind's blur, wind and dust round a spinning player
		if (renderfx & RF_SPIN)
		{
			if (!cent->whirl_last || cl.time - cent->whirl_last > WHIRL_FADE)
				cent->whirl_start = cl.time;
			cent->whirl_last = cl.time;
		}
		if (cl_whirlwind_fx->intvalue && cent->whirl_last && cl.time - cent->whirl_last < WHIRL_FADE && body.model)
			CL_WhirlwindEffect (cent, &body, s1->number == cl.playernum + 1 ? cl.smoothed_origin : body.origin,
				(renderfx & RF_SPIN) != 0, hidden, (renderfx & RF_CAMO) ? 0.3f : 1.0f);

		// the first-person player only came this far for the player frame and the above
		if (hidden)
			continue;

		// Vortex: the power screen shield, flashing when it comes on and fading out after it goes off
		if (cl_powerscreen_fx->intvalue && cent->powerscreen_last && cl.time - cent->powerscreen_last < POWERSCREEN_FADE)
		{
			float	on, alpha;

			on = (float)(cl.time - cent->powerscreen_start);
			alpha = 1.0f - (cl.time - cent->powerscreen_last) / (float)POWERSCREEN_FADE;
			if (on < 250)
				alpha *= 1.8f - 0.8f * on / 250;

			CL_PowerScreenParticles (&ent, s1->solid, alpha);

			// the body glows green while the shield is up, with the same flash and fade
			if (cl_shell_scale->value > 0 && body.model)
			{
				body.flags = RF_TRANSLUCENT | RF_SHELL_GREEN;
				body.alpha = 0.30f * alpha * (cl_shell_scale->value < 1 ? cl_shell_scale->value : 1);
				CL_AddEntityModel (&body, 0, false, false, false);
			}
		}

		//r1: moved teleporter here so effect doesn't stop on ploss
		//Com_Printf ("ft = %f\n", cls.realtime/10.0);

		// add automatic particle trails
		if ( (effects&~EF_ROTATE) )
		{
			if (effects & EF_ROCKET)
			{
				CL_RocketTrail (cent->lerp_origin, ent.origin, cent);
				if (cl_original_dlights->intvalue)
					V_AddLight (ent.origin, 200, 1, 1, 0);
				else
					V_AddLight (ent.origin, 200, 1, 0.23f, 0);
			}
			// PGM - Do not reorder EF_BLASTER and EF_HYPERBLASTER. 
			// EF_BLASTER | EF_TRACKER is a special case for EF_BLASTER2... Cheese!
			else if (effects & EF_BLASTER)
			{
//				CL_BlasterTrail (cent->lerp_origin, ent.origin);
//PGM
				if (effects & EF_TRACKER)	// lame... problematic?
				{
					CL_BlasterTrail2 (cent->lerp_origin, ent.origin);
					V_AddLight (ent.origin, 200, 0, 1, 0);		
				}
				else
				{
					CL_BlasterTrail (cent->lerp_origin, ent.origin);
					V_AddLight (ent.origin, 200, 1, 1, 0);
				}
//PGM
			}
			else if (effects & EF_HYPERBLASTER)
			{
				if (effects & EF_TRACKER)						// PGM	overloaded for blaster2.
					V_AddLight (ent.origin, 200, 0, 1, 0);		// PGM
				else											// PGM
				{
					if (cl_original_dlights->intvalue)
						V_AddLight (ent.origin, 250, 1, 1, 0);
					else
						V_AddLight (ent.origin, 250, 1, 1, 1);
				}
			}
			else if (effects & EF_GIB)
			{
				CL_DiminishingTrail (cent->lerp_origin, ent.origin, cent, effects);
			}
			else if (effects & EF_GRENADE)
			{
				CL_DiminishingTrail (cent->lerp_origin, ent.origin, cent, effects);
			}
			else if (effects & EF_FLIES)
			{
				CL_FlyEffect (cent, ent.origin);
			}
			else if (effects & EF_BFG)
			{
				float j;
				static float bfg_lightramp[6] = {300.0, 400.0, 600.0, 300.0, 150.0, 75.0};

				if (effects & EF_ANIM_ALLFAST)
				{
					CL_BfgParticles (&ent);
					j = 200.0;
				}
				else
				{
					//r1: protect against access violation
					uint32 frameindex;

					frameindex = s1->frame;
					if (frameindex > 6)
						frameindex = 6;

					j = bfg_lightramp[frameindex];
				}
				V_AddLight (ent.origin, j, 0, 1, 0);
			}
			// RAFAEL
			else if (effects & EF_TRAP)
			{
				float j;
				ent.origin[2] += 32;
				CL_TrapParticles (&ent);
				j = (float)((randomMT()%100) + 100);
				V_AddLight (ent.origin, j, 1, 0.8f, 0.1f);
			}
			else if (effects & EF_FLAG1)
			{
				CL_FlagTrail (cent->lerp_origin, ent.origin, 242);
				V_AddLight (ent.origin, 225, 1, 0.1f, 0.1f);
			}
			else if (effects & EF_FLAG2)
			{
				CL_FlagTrail (cent->lerp_origin, ent.origin, 115);
				V_AddLight (ent.origin, 225, 0.1f, 0.1f, 1);
			}
//======
//ROGUE
			else if (effects & EF_TAGTRAIL)
			{
				CL_TagTrail (cent->lerp_origin, ent.origin, 220);
				V_AddLight (ent.origin, 225, 1.0, 1.0, 0.0);
			}
			else if (effects & EF_TRACKERTRAIL)
			{
				if (effects & EF_TRACKER)
				{
					float intensity;

					intensity = 50 + (500 * ((float)sin(time/500.0f) + 1.0f));
					// FIXME - check out this effect in rendition
					if(vidref_val == VIDREF_GL)
						V_AddLight (ent.origin, intensity, -1.0, -1.0, -1.0);
					else
						V_AddLight (ent.origin, -1.0f * intensity, 1.0, 1.0, 1.0);
					}
				else
				{
					CL_Tracker_Shell (cent->lerp_origin);
					V_AddLight (ent.origin, 155, -1.0, -1.0, -1.0);
				}
			}
			else if (effects & EF_TRACKER)
			{
				CL_TrackerTrail (cent->lerp_origin, ent.origin, 0);
				// FIXME - check out this effect in rendition
				if(vidref_val == VIDREF_GL)
					V_AddLight (ent.origin, 200, -1, -1, -1);
				else
					V_AddLight (ent.origin, -200, 1, 1, 1);
			}
//ROGUE
//======
			// RAFAEL
			else if (effects & EF_GREENGIB)
			{
				CL_DiminishingTrail (cent->lerp_origin, ent.origin, cent, effects);				
			}
			// RAFAEL
			else if (effects & EF_IONRIPPER)
			{
				CL_IonripperTrail (cent->lerp_origin, ent.origin);
				V_AddLight (ent.origin, 100, 1, 0.5, 0.5);
			}
			// RAFAEL
			else if (effects & EF_BLUEHYPERBLASTER)
			{
				V_AddLight (ent.origin, 200, 0, 0, 1);
			}
			// RAFAEL
			else if (effects & EF_PLASMA)
			{
				if (effects & EF_ANIM_ALLFAST)
				{
					CL_BlasterTrail (cent->lerp_origin, ent.origin);
				}
				V_AddLight (ent.origin, 130, 1, 0.5, 0.5);
			}
		}

		FastVectorCopy (ent.origin, cent->lerp_origin);
	}
}



/*
==============
CL_AddViewWeapon
==============
*/
static void CL_AddViewWeapon (const player_state_t *ps, const player_state_t *ops)
{
	entity_t		gun;		// view model
	int				i;
	float			gunlerp;

	// allow the gun to be completely removed
	if (!cl_gun->intvalue)
		return;

	// hide view weapon in third-person mode
	{
		extern cvar_t *cl_thirdperson;
		if (cl_thirdperson->intvalue)
			return;
	}

	// don't draw gun if in wide angle view
	//if (ps->fov > 90)
	//	return;

	memset (&gun, 0, sizeof(gun));

	if (gun_model)
		gun.model = gun_model;	// development tool
	else
		gun.model = cl.model_draw[ps->gunindex];

	if (!gun.model)
		return;

	if (gun_frame)
	{
		gun.frame = gun_frame;	// development tool
		gun.oldframe = gun_frame;	// development tool
	}
	else
	{
		/*gun.frame = ps->gunframe;
		if (gun.frame == 0)
			gun.oldframe = 0;	// just changed weapons, don't lerp from old
		else
			gun.oldframe = ops->gunframe;*/
	}

	if (ps->gunframe != ops->gunframe)
	{
		//frame changed
		if (cl.frame.servertime > cl.gunlerp_end)
		{
			//starting a new lerp
			if (cl_test2->intvalue)
				Com_Printf ("GUN: starting new frame, %d\n", LOG_GENERAL, ps->gunframe);
			
			cl.gunlerp_end = cl.frame.servertime + 100 - (1000 / cl.settings[SVSET_FPS]);
			cl.gunlerp_frame_to = ps->gunframe;
			
			if (cl.gunlerp_frame_to == 0)
			{
				gun.oldframe = 0;
				gun.frame = 0;
				cl.gunlerp_frame_from = 0;
			}
			else
			{
				cl.gunlerp_frame_from = ops->gunframe;
				gun.frame = cl.gunlerp_frame_to;
				gun.oldframe = ops->gunframe;
			}
		}
		else
		{
			//continue a lerp
			if (cl.gunlerp_frame_to != 0 && (ps->gunframe != cl.gunlerp_frame_to || ops->gunframe != cl.gunlerp_frame_from))
			{
				//Com_Printf ("gun: changed frames in the middle of a lerp, from %d -> %d to %d -> %d\n", LOG_GENERAL, cl.gunlerp_frame_from, cl.gunlerp_frame_to, ops->gunframe, ps->gunframe);
			}
			gun.frame = cl.gunlerp_frame_to;
			gun.oldframe = cl.gunlerp_frame_from;
		}
	}
	else
	{
		if (cl.frame.servertime > cl.gunlerp_end)
		{
			gun.frame = ps->gunframe;
			gun.oldframe = ops->gunframe;
		}
		else
		{
			gun.frame = cl.gunlerp_frame_to;
			gun.oldframe = cl.gunlerp_frame_from;
		}
	}

	if (cl.frame.servertime <= cl.gunlerp_end)
		gunlerp = ((float)cl.gunlerp_end - (float)cl.time) / 100;
	else
		gunlerp = 1.0f - cl.lerpfrac;

	gun.backlerp = gunlerp;

	// set up gun position
	for (i=0 ; i<3 ; i++)
	{
		gun.origin[i] = cl.refdef.vieworg[i] + ops->gunoffset[i]
			+ cl.lerpfrac * (ps->gunoffset[i] - ops->gunoffset[i]);
		gun.angles[i] = cl.refdef.viewangles[i] + LerpAngle (ops->gunangles[i],
			ps->gunangles[i], cl.lerpfrac);
	}

	gun.flags = RF_MINLIGHT | RF_DEPTHHACK | RF_WEAPONMODEL;

	// Vortex: the own weapon shows the optic camo is on
	{
		const centity_t	*self = &cl_entities[cl.playernum + 1];

		if (self->serverframe == cl.frame.serverframe && (self->current.renderfx & RF_CAMO))
		{
			gun.flags |= (self->current.renderfx & CAMO_FLAGS) | RF_TRANSLUCENT;
			gun.alpha = CL_CamoAlpha (self->current.renderfx);
		}
	}

	FastVectorCopy (gun.origin, gun.oldorigin);	// don't lerp at all

	if (cl_test2->intvalue > 1)
		Com_Printf ("Gun lerp: %.2f (%.2f), lerpfrac %.2f, servertime: %d, cltime %d, lerping until %d, from frame %d to %d (%.1f, %.1f, %.1f), %d\n", LOG_GENERAL, gun.backlerp, gunlerp, cl.lerpfrac, cl.frame.servertime, cl.time, cl.gunlerp_end, gun.oldframe, gun.frame, gun.origin[0], gun.origin[1], gun.origin[2], ps->gunindex);

	V_AddEntity (&gun);
}

extern int keydown[];

/*
===============
CL_CalcViewValues

Sets cl.refdef view values
===============
*/
static void CL_CalcViewValues (void)
{
	int			i;
	float		lerp, backlerp, kicklerp;
	vec3_t		kicklerp_from, kicklerp_to;
//	centity_t	*ent;
	const frame_t		*oldframe;
	const player_state_t	*ps, *ops;

	// find the previous frame to interpolate from
	ps = &cl.frame.playerstate;
	i = (cl.frame.serverframe - 1) & UPDATE_MASK;
	oldframe = &cl.frames[i];
	if (oldframe->serverframe != cl.frame.serverframe-1 || !oldframe->valid)
		oldframe = &cl.frame;		// previous frame was dropped or invalid
	ops = &oldframe->playerstate;

	// see if the player entity was teleported this frame
	if ( fabs(ops->pmove.origin[0] - ps->pmove.origin[0]) > 256*8
		|| abs(ops->pmove.origin[1] - ps->pmove.origin[1]) > 256*8
		|| abs(ops->pmove.origin[2] - ps->pmove.origin[2]) > 256*8)
		ops = ps;		// don't interpolate

	//ent = &cl_entities[cl.playernum+1];
	if (cl_nolerp->intvalue)
		lerp = 1.0;
	else
		lerp = cl.lerpfrac;

	// calculate the origin
	if ((cl_predict->intvalue) && !(cl.frame.playerstate.pmove.pm_flags & PMF_NO_PREDICTION))
	{	// use predicted values
		uint32	delta;

		if (cl_backlerp->intvalue)
			backlerp = 1.0f - lerp;
		else
			backlerp = 1.0;

		for (i=0 ; i<3 ; i++)
		{
			cl.refdef.vieworg[i] = cl.predicted_origin[i] + ops->viewoffset[i] 
				+ cl.lerpfrac * (ps->viewoffset[i] - ops->viewoffset[i])
				- backlerp * cl.prediction_error[i];
		}

		// smooth out stair climbing
		delta = cls.realtime - cl.predicted_step_time;
		if (delta < 100)
		{
#ifdef _DEBUG
			//Com_Printf ("delta = %d\n", delta);
#endif
			cl.refdef.vieworg[2] -= cl.predicted_step * (100 - delta) * 0.01f;
		}
	}
	else
	{	// just use interpolated values
		for (i=0 ; i<3 ; i++)
			cl.refdef.vieworg[i] = ops->pmove.origin[i]*0.125f + ops->viewoffset[i] 
				+ lerp * (ps->pmove.origin[i]*0.125f + ps->viewoffset[i] 
				- (ops->pmove.origin[i]*0.125f + ops->viewoffset[i]) );
	}

	// if not running a demo or on a locked frame, add the local angle movement
	if (Com_ServerState() == ss_demo)
	{
		if (!keydown[K_SHIFT])
		{
			cl.refdef.viewangles[0] = LerpAngle (ops->viewangles[0], ps->viewangles[0], lerp);
			cl.refdef.viewangles[1] = LerpAngle (ops->viewangles[1], ps->viewangles[1], lerp);
			cl.refdef.viewangles[2] = LerpAngle (ops->viewangles[2], ps->viewangles[2], lerp);
		}
		else
		{
			FastVectorCopy (cl.predicted_angles, cl.refdef.viewangles);
		}
	}
	else if ( cl.frame.playerstate.pmove.pm_type < PM_DEAD)
	{	
		// use predicted values
		FastVectorCopy (cl.predicted_angles, cl.refdef.viewangles);
	}
	else
	{	
		// just use interpolated values
		if (cl.frame.playerstate.pmove.pm_type >= PM_DEAD && ops->pmove.pm_type < PM_DEAD)
		{
			//r1: fix for server no longer sending viewangles every frame.
			cl.refdef.viewangles[0] = LerpAngle (cl.predicted_angles[0], ps->viewangles[0], lerp);
			cl.refdef.viewangles[1] = LerpAngle (cl.predicted_angles[1], ps->viewangles[1], lerp);
			cl.refdef.viewangles[2] = LerpAngle (cl.predicted_angles[2], ps->viewangles[2], lerp);
		}
		else
		{
			cl.refdef.viewangles[0] = LerpAngle (ops->viewangles[0], ps->viewangles[0], lerp);
			cl.refdef.viewangles[1] = LerpAngle (ops->viewangles[1], ps->viewangles[1], lerp);
			cl.refdef.viewangles[2] = LerpAngle (ops->viewangles[2], ps->viewangles[2], lerp);
		}
	}

	// Vortex: what the third-person camera and body are placed from
	for (i=0 ; i<3 ; i++)
		cl.smoothed_origin[i] = cl.refdef.vieworg[i] - (ops->viewoffset[i] + lerp * (ps->viewoffset[i] - ops->viewoffset[i]));
	FastVectorCopy (cl.refdef.viewangles, cl.base_viewangles);

	//yet another hack for variable fps - we don't know on the server if the client will be continuing to
	//fire their weapon (which runs at 10hz), so we have to also send kick info at 10hz to avoid the client
	//jerking back and forth between lerps. eg kick -2 (none) -2 (none) -2 (none) and so on
	if (!VectorCompare (ops->kick_angles, ps->kick_angles))
	{
		if (cl.frame.servertime > cl.kicklerp_end)
		{
			if (cl_test3->intvalue)
				Com_Printf ("starting new kick, %.1f %.1f %.1f\n", LOG_GENERAL, ps->kick_angles[0], ps->kick_angles[1], ps->kick_angles[2]);
			
			cl.kicklerp_end = cl.frame.servertime + 100 - (1000 / cl.settings[SVSET_FPS]);
			VectorCopy (ps->kick_angles, cl.kicklerp_to);
			VectorCopy (ops->kick_angles, cl.kicklerp_from);
		}
		VectorCopy (cl.kicklerp_to, kicklerp_to);
		VectorCopy (cl.kicklerp_from, kicklerp_from);
	}
	else
	{
		if (cl.frame.servertime > cl.kicklerp_end)
		{
			VectorCopy (ps->kick_angles, kicklerp_to);
			VectorCopy (ops->kick_angles, kicklerp_from);
		}
		else
		{
			VectorCopy (cl.kicklerp_to, kicklerp_to);
			VectorCopy (cl.kicklerp_from, kicklerp_from);
		}
	}

	if (cl.frame.servertime <= cl.kicklerp_end)
		kicklerp = 1.0f - ((float)cl.kicklerp_end - (float)cl.time) / 100;
	else
		kicklerp = 1.0f - cl.lerpfrac;

	//if (cl_test3->intvalue)
	//	Com_Printf ("Kick lerp: %.2f, lerpfrac %.2f, servertime: %d, cltime %d, lerping until %d (%.1f, %.1f, %.1f) -> (%.1f, %.1f, %.1f)\n", LOG_GENERAL, kicklerp, cl.lerpfrac, cl.frame.servertime, cl.time, cl.kicklerp_end, kicklerp_from[0], kicklerp_from[1], kicklerp_from[2], kicklerp_to[0], kicklerp_to[1], kicklerp_to[2]);

	cl.refdef.viewangles[0] += LerpAngle (kicklerp_from[0], kicklerp_to[0], kicklerp);
	cl.refdef.viewangles[1] += LerpAngle (kicklerp_from[1], kicklerp_to[1], kicklerp);
	cl.refdef.viewangles[2] += LerpAngle (kicklerp_from[2], kicklerp_to[2], kicklerp);

	AngleVectors (cl.refdef.viewangles, cl.v_forward, cl.v_right, cl.v_up);

	// interpolate field of view
	cl.refdef.fov_x = ops->fov + lerp * (ps->fov - ops->fov);

	// don't interpolate blend color
	cl.refdef.blend[0] = ps->blend[0];
	cl.refdef.blend[1] = ps->blend[1];
	cl.refdef.blend[2] = ps->blend[2];
	cl.refdef.blend[3] = ps->blend[3];

	// add the weapon
	CL_AddViewWeapon (ps, ops);
}

void CL_AddLocalEnts (void);

extern cvar_t *cl_lents;

/*
===============
CL_AddEntities

Emits all entities, particles, and lights to the refresh
===============
*/
void CL_AddEntities (void)
{
	//entity_t *currententity;

	//int i;
	if (cls.state != ca_active)
		return;

	if (cl.time > cl.frame.servertime)
	{
		if (cl_showclamp->intvalue)
			Com_Printf ("high clamp %i\n", LOG_CLIENT, cl.time - cl.frame.servertime);
		cl.time = cl.frame.servertime;
		cl.lerpfrac = 1.0f;
		cl.playerlerp = 1.0f;
		cl.modelfrac = 1.0f;
	}
	else if (cl.time < cl.frame.servertime - (1000 / cl.settings[SVSET_FPS]))
	{
		if (cl_showclamp->intvalue)
			Com_Printf ("low clamp %i\n", LOG_CLIENT, cl.frame.servertime - (1000 / cl.settings[SVSET_FPS]) - cl.time);
		cl.time = cl.frame.servertime - (1000 / cl.settings[SVSET_FPS]);
		cl.lerpfrac = 0;
		cl.playerlerp = 0;
		cl.modelfrac = 0;
	}
	else
	{
		cl.modelfrac = 0.5f - ((int)(cl.frame.servertime / 100) * 100 - cl.time) * (float)(10.0f/1000.0f);
		cl.lerpfrac = 1.0f - (cl.frame.servertime - cl.time) * (float)(cl.settings[SVSET_FPS]/1000.0f);
		//Com_Printf ("Lerpfrac %.2f, modelfrac: %.2f (stime: %d, faketime %d, ctime: %d)\n", LOG_GENERAL, cl.lerpfrac, cl.modelfrac, cl.frame.servertime, (int)(cl.frame.servertime / 100) * 100, cl.time);

		if (cl.player_update_time)
			cl.playerlerp = 1.0f - ((cl.player_update_time - cl.time) * 0.01f) * (cl.settings[SVSET_PLAYERUPDATES]+1);
		else
			cl.playerlerp = cl.lerpfrac;

		//Com_DPrintf ("playerlerp = %g\n", cl.playerlerp);
	}

	if (cl_timedemo->intvalue || cl_nolerp->intvalue)
	{
		cl.playerlerp = 1.0f;
		cl.lerpfrac = 1.0f;
	}

//	CL_AddPacketEntities (&cl.frame);
//	CL_AddTEnts ();
//	CL_AddParticles ();
//	CL_AddDLights ();
//	CL_AddLightStyles ();

	CL_CalcViewValues ();
	// PMM - moved this here so the heat beam has the right values for the vieworg, and can lock the beam to the gun
	CL_AddPacketEntities (&cl.frame);
	if (cl_lents->intvalue)
		CL_AddLocalEnts ();
	CL_AddTEnts ();
	CL_AddParticles ();
	CL_AddDLights ();
	CL_AddLightStyles ();
}



/*
===============
CL_GetEntityOrigin

Called to get the sound spatialization origin
===============
*/
void CL_GetEntityOrigin (int ent, vec3_t origin)
{
	/*centity_t	*old;

	if (ent < 0 || ent >= MAX_EDICTS)
		Com_Error (ERR_DROP, "CL_GetEntityOrigin: bad ent");

	if (ent == (cl.playernum+1))
	{
		VectorCopy (cl.refdef.vieworg, org);
	}
	else
	{
		old = &cl_entities[ent];
		VectorCopy (old->lerp_origin, org);
	}

	// FIXME: bmodel issues...*/
	centity_t	*cent;
	cmodel_t	*cmodel;
	vec3_t		midPoint;

	if (ent < 0 || ent >= MAX_EDICTS)
		Com_Error(ERR_DROP, "CL_GetEntityOrigin: ent = %i", ent);

	cent = &cl_entities[ent];

	// Player entity
	if (ent == cl.playernum + 1 && !cent->current.event)
	{
		FastVectorCopy (cl.predicted_origin, *origin);
		return;
	}

	if (cent->current.renderfx & (RF_FRAMELERP|RF_BEAM))
	{
		// Calculate origin
		origin[0] = cent->current.old_origin[0] + (cent->current.origin[0] - cent->current.old_origin[0]) * cl.lerpfrac;
		origin[1] = cent->current.old_origin[1] + (cent->current.origin[1] - cent->current.old_origin[1]) * cl.lerpfrac;
		origin[2] = cent->current.old_origin[2] + (cent->current.origin[2] - cent->current.old_origin[2]) * cl.lerpfrac;
	}
	else
	{
		// Calculate origin
		origin[0] = cent->prev.origin[0] + (cent->current.origin[0] - cent->prev.origin[0]) * cl.lerpfrac;
		origin[1] = cent->prev.origin[1] + (cent->current.origin[1] - cent->prev.origin[1]) * cl.lerpfrac;
		origin[2] = cent->prev.origin[2] + (cent->current.origin[2] - cent->prev.origin[2]) * cl.lerpfrac;
	}

	// If a brush model, offset the origin
	if (cent->current.solid == 31)
	{
		cmodel = cl.model_clip[cent->current.modelindex];
		if (!cmodel)
			return;

		VectorAverage(cmodel->mins, cmodel->maxs, midPoint);
		VectorAdd(origin, midPoint, origin);
	}
}
