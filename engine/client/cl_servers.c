/*
cl_servers.c -- the servers of the Play menu

The list is servers.txt of the game's folder (one address a line, // for comments) or MOD_SERVERS
without it, the ones the player added (cvar cl_servers, separated by spaces) and whoever answers in
the local network. Each one is asked with the "status" query any Quake II server answers: its
serverinfo and its players. The time the answer takes is the ping.
*/

#include "client.h"
#include "cl_servers.h"
#ifdef _WIN32
#include <windows.h>
#endif

#define ASK_AGAIN_MS	900			// without an answer
#define ASK_TRIES		3
#define REFRESH_MS		8000		// the ones that answered, to keep the numbers alive
#define SILENT_MS		15000		// the ones that didn't: they may be back

server_t		servers[MAX_SERVERS];
int				num_servers;

static cvar_t	*cl_servers;
static unsigned	lan_asked;			// Sys_Milliseconds of the last question to the local network

static const int	lan_ports[] = {27910, 27950};

#define MAX_LAN		16
static netadr_t	lan_found[MAX_LAN];		// who answered there: asked what it plays before it goes on the list
static unsigned	lan_found_asked[MAX_LAN];
static int		num_lan;

/*
===============================================================================

Names

gethostbyname stops everything until it answers, many seconds when the name server is down: a name
is looked up in a thread of its own. Numbers aren't.

===============================================================================
*/
#define MAX_LOOKUPS		8

typedef struct
{
	char			address[64];
	netadr_t		adr;
	qboolean		found;
	volatile long	busy, done;
} lookup_t;

static lookup_t	lookups[MAX_LOOKUPS];

static qboolean Servers_IsNumber (const char *address)
{
	return strspn (address, "0123456789.:") == strlen (address);
}

#ifdef _WIN32
static DWORD WINAPI Lookup_Thread (LPVOID self)
{
	lookup_t	*l = (lookup_t *)self;

	l->found = NET_StringToAdr (l->address, &l->adr);
	InterlockedExchange (&l->done, 1);
	return 0;
}
#endif

static void Servers_Known (server_t *s, qboolean found, const netadr_t *adr)
{
	if (!found)
	{
		s->state = SRV_BAD;
		return;
	}

	s->adr = *adr;
	if (!s->adr.port)
		s->adr.port = ShortSwap (PORT_SERVER);
	s->state = SRV_ASKING;
	s->tries = 0;
	s->asked = 0;
}

static void Servers_Lookup (server_t *s)
{
	netadr_t	adr;
	int			i;

	s->state = SRV_LOOKUP;
	if (Servers_IsNumber (s->address))
	{
		memset (&adr, 0, sizeof(adr));
		Servers_Known (s, NET_StringToAdr (s->address, &adr), &adr);
		return;
	}

#ifdef _WIN32
	for (i = 0; i < MAX_LOOKUPS; i++)
		if (lookups[i].busy && !strcmp (lookups[i].address, s->address))
			return;		// already on it

	for (i = 0; i < MAX_LOOKUPS; i++)
	{
		HANDLE	thread;

		if (lookups[i].busy)
			continue;
		Q_strncpy (lookups[i].address, s->address, sizeof(lookups[i].address) - 1);
		memset (&lookups[i].adr, 0, sizeof(lookups[i].adr));
		lookups[i].done = 0;
		lookups[i].busy = 1;
		thread = CreateThread (NULL, 0, Lookup_Thread, &lookups[i], 0, NULL);
		if (thread)
		{
			CloseHandle (thread);
			return;
		}
		lookups[i].busy = 0;
		break;
	}
#else
	i = 0;
#endif
	// all of them busy: Servers_Frame tries again
}

static void Servers_CheckLookups (void)
{
	int	i, j;

	for (i = 0; i < MAX_LOOKUPS; i++)
	{
		if (!lookups[i].busy || !lookups[i].done)
			continue;
		for (j = 0; j < num_servers; j++)
			if (servers[j].state == SRV_LOOKUP && !strcmp (servers[j].address, lookups[i].address))
				Servers_Known (&servers[j], lookups[i].found, &lookups[i].adr);
		lookups[i].busy = 0;
	}

	for (j = 0; j < num_servers; j++)
		if (servers[j].state == SRV_LOOKUP)
			Servers_Lookup (&servers[j]);
}

/*
===============================================================================

The list

===============================================================================
*/

static server_t *Servers_Find (const char *address)
{
	int	i;

	for (i = 0; i < num_servers; i++)
		if (!Q_stricmp (servers[i].address, address))
			return &servers[i];
	return NULL;
}

static server_t *Servers_New (const char *address, qboolean own)
{
	server_t	*s;

	if (!address[0] || num_servers == MAX_SERVERS)
		return NULL;
	if ((s = Servers_Find (address)) != NULL)
		return s;

	s = &servers[num_servers++];
	memset (s, 0, sizeof(*s));
	Q_strncpy (s->address, address, sizeof(s->address) - 1);
	s->own = own;
	Servers_Lookup (s);
	return s;
}

// each word of text is an address
static void Servers_NewList (const char *text, qboolean own)
{
	char	word[64];
	int		n;

	while (*text)
	{
		if (*text <= ' ')
		{
			text++;
			continue;
		}
		if (text[0] == '/' && text[1] == '/')
		{
			while (*text && *text != '\n')
				text++;
			continue;
		}
		for (n = 0; *text > ' '; text++)
			if (n < (int)sizeof(word) - 1)
				word[n++] = *text;
		word[n] = 0;
		Servers_New (word, own);
	}
}

void Servers_Refresh (void)
{
	netadr_t	adr;
	server_t	old[MAX_SERVERS];
	void		*file;
	char		*text;
	int			i, j, len, num_old = num_servers;

	NET_Config (NET_CLIENT);

	memcpy (old, servers, sizeof(old));
	num_servers = 0;

	len = FS_LoadFile ("servers.txt", &file);
	if (file && len > 0)
	{
		text = Z_TagMalloc (len + 1, TAGMALLOC_CMDBUFF);
		memcpy (text, file, len);
		text[len] = 0;
		Servers_NewList (text, false);
		Z_Free (text);
	}
	if (file)
		FS_FreeFile (file);
	if (!num_servers)
		Servers_NewList (MOD_SERVERS, false);
	Servers_NewList (cl_servers->string, true);

	// what is known of them stays on the screen until the new answer
	for (i = 0; i < num_old; i++)
	{
		if (old[i].lan)
			continue;
		for (j = 0; j < num_servers; j++)
		{
			if (Q_stricmp (servers[j].address, old[i].address))
				continue;
			if (old[i].state != SRV_ALIVE)
				break;
			old[i].own = servers[j].own;
			old[i].asked = 0;
			old[i].tries = 0;
			servers[j] = old[i];
			break;
		}
	}

	// and the local network
	for (i = 0; i < (int)(sizeof(lan_ports) / sizeof(lan_ports[0])); i++)
	{
		memset (&adr, 0, sizeof(adr));
		adr.type = NA_BROADCAST;
		adr.port = ShortSwap ((short)lan_ports[i]);
		Netchan_OutOfBandPrint (NS_CLIENT, &adr, "info %i\n", PROTOCOL_ORIGINAL);
	}
	lan_asked = Sys_Milliseconds ();
	num_lan = 0;
}

void Servers_Frame (void)
{
	server_t	*s;
	unsigned	now = Sys_Milliseconds ();
	int			i, wait;

	Servers_CheckLookups ();

	for (i = 0, s = servers; i < num_servers; i++, s++)
	{
		if (s->state == SRV_LOOKUP || s->state == SRV_BAD)
			continue;

		if (!s->asked)
			wait = 0;
		else if (s->tries)
			wait = ASK_AGAIN_MS;
		else
			wait = (s->state == SRV_SILENT) ? SILENT_MS : REFRESH_MS;
		if (s->asked && (int)(now - s->asked) < wait)
			continue;

		if (s->tries >= ASK_TRIES)
		{
			s->state = SRV_SILENT;
			s->tries = 0;		// again after SILENT_MS
			continue;
		}

		s->tries++;
		s->asked = now ? now : 1;
		Netchan_OutOfBandPrint (NS_CLIENT, &s->adr, "status\n");
	}
}

static void Servers_Save (void)
{
	char	list[900];
	int		i;

	list[0] = 0;
	for (i = 0; i < num_servers; i++)
	{
		if (!servers[i].own || strlen (list) + strlen (servers[i].address) + 2 > sizeof(list))
			continue;
		if (list[0])
			strcat (list, " ");
		strcat (list, servers[i].address);
	}
	Cvar_Set ("cl_servers", list);
	CL_WriteConfiguration ();
}

qboolean Servers_Add (const char *address, char *error, int error_size)
{
	char		clean[64];
	const char	*p;
	int			n = 0;

	if (!Q_strncasecmp ((char *)address, "quake2://", 9))
		address += 9;
	for (p = address; *p && n < (int)sizeof(clean) - 1; p++)
	{
		if (*p == ' ')
			continue;
		if (*p == '/')
			break;
		if (!isalnum ((unsigned char)*p) && *p != '.' && *p != ':' && *p != '-' && *p != '_')
		{
			Q_strncpy (error, "An address is a name or numbers, like 200.1.2.3:27910", error_size - 1);
			return false;
		}
		clean[n++] = *p;
	}
	clean[n] = 0;

	if (!n)
	{
		Q_strncpy (error, "Type the address first, like 200.1.2.3:27910", error_size - 1);
		return false;
	}
	if (Servers_Find (clean))
	{
		Q_strncpy (error, "That server is already on the list", error_size - 1);
		return false;
	}
	if (!Servers_New (clean, true))
	{
		Q_strncpy (error, "The list is full", error_size - 1);
		return false;
	}
	Servers_Save ();
	return true;
}

void Servers_Remove (const server_t *server)
{
	int	i = (int)(server - servers);

	if (i < 0 || i >= num_servers || !servers[i].own)
		return;
	memmove (&servers[i], &servers[i + 1], (num_servers - i - 1) * sizeof(servers[0]));
	num_servers--;
	Servers_Save ();
}

/*
===============================================================================

The answers

===============================================================================
*/

// what comes from a server goes to the screen: letters only
static void Servers_Text (char *out, int size, const char *in)
{
	int	n = 0, c;

	for (; *in && n < size - 1; in++)
	{
		c = *in & 127;
		if (c >= ' ' && c < 127)
			out[n++] = (char)c;
	}
	out[n] = 0;
}

static void Servers_ParseStatus (server_t *s, char *text)
{
	char	info[MAX_INFO_STRING], *p, *name;
	int		n;

	// the serverinfo is the first line
	while (*text == '\n')
		text++;
	for (n = 0, p = text; *p && *p != '\n'; p++)
		if (n < (int)sizeof(info) - 1)
			info[n++] = *p;
	info[n] = 0;

	Servers_Text (s->name, sizeof(s->name), Info_ValueForKey (info, "hostname"));
	if (!s->name[0] || !Q_stricmp (s->name, "noname") || !Q_strncasecmp (s->name, "Unnamed", 7))
		Q_strncpy (s->name, s->address, sizeof(s->name) - 1);
	Servers_Text (s->map, sizeof(s->map), Info_ValueForKey (info, "mapname"));
	s->maxplayers = atoi (Info_ValueForKey (info, "maxclients"));
	s->bots = atoi (Info_ValueForKey (info, "bots")) != 0;

	if (Q_stricmp (Info_ValueForKey (info, "gamedir"), MOD_GAMEDIR) && Q_stricmp (Info_ValueForKey (info, "game"), MOD_GAMEDIR))
		Servers_Text (s->mode, sizeof(s->mode), "Another game");
	else if (atoi (Info_ValueForKey (info, "ffa")))
		Q_strncpy (s->mode, "Free for all", sizeof(s->mode) - 1);
	else if (atoi (Info_ValueForKey (info, "tdm")))
		Q_strncpy (s->mode, "Team deathmatch", sizeof(s->mode) - 1);
	else
		Q_strncpy (s->mode, "Objectives", sizeof(s->mode) - 1);

	// and every other one a player: score ping "name"
	s->players = 0;
	s->num_list = 0;
	while (*p == '\n')
	{
		int	score, ping;

		p++;
		if (sscanf (p, "%i %i", &score, &ping) != 2)
			break;
		name = strchr (p, '"');
		p = p + strcspn (p, "\n");
		if (!name || name > p)
			continue;

		s->players++;
		if (s->num_list < MAX_SERVER_PLAYERS)
		{
			serverplayer_t	*pl = &s->list[s->num_list++];
			char			one[64];

			for (n = 0, name++; *name && *name != '"' && *name != '\n'; name++)
				if (n < (int)sizeof(one) - 1)
					one[n++] = *name;
			one[n] = 0;
			Servers_Text (pl->name, sizeof(pl->name), one);
			pl->score = score;
			pl->ping = ping;
		}
	}
}

// the serverinfo says it is this mod
static qboolean Servers_IsOurs (const server_t *s)
{
	return strcmp (s->mode, "Another game") != 0;
}

qboolean Servers_Reply (netadr_t *from, char *text)
{
	server_t	*s, found;
	int			i;

	// a "print" may also be the server saying why it doesn't let the player in
	if (text[0] != '\\')
		return false;

	for (i = 0, s = servers; i < num_servers; i++, s++)
	{
		if (!s->tries || s->state == SRV_LOOKUP || s->state == SRV_BAD || !NET_CompareAdr (from, &s->adr))
			continue;
		s->ping = (int)(Sys_Milliseconds () - s->asked);
		s->state = SRV_ALIVE;
		s->tries = 0;
		Servers_ParseStatus (s, text);
		return true;
	}

	for (i = 0; i < num_lan; i++)
	{
		if (!lan_found_asked[i] || !NET_CompareAdr (from, &lan_found[i]))
			continue;
		memset (&found, 0, sizeof(found));
		Q_strncpy (found.address, NET_AdrToString (from), sizeof(found.address) - 1);
		Servers_ParseStatus (&found, text);
		if (Servers_IsOurs (&found) && (s = Servers_New (found.address, false)) != NULL)
		{
			found.lan = true;
			found.adr = *from;
			found.state = SRV_ALIVE;
			found.asked = lan_found_asked[i];
			found.ping = (int)(Sys_Milliseconds () - lan_found_asked[i]);
			*s = found;
		}
		lan_found_asked[i] = 0;
		return true;
	}
	return false;
}

// somebody in the local network answered the broadcast: what does it play?
void Servers_LanReply (netadr_t *from)
{
	int	i;

	if (!lan_asked || (int)(Sys_Milliseconds () - lan_asked) > 3000 || num_lan == MAX_LAN)
		return;
	for (i = 0; i < num_servers; i++)
	{
		if (servers[i].state == SRV_LOOKUP)
			continue;
		if (NET_CompareAdr (from, &servers[i].adr))
			return;
		// this very PC answers from its address in the network too
		if (servers[i].adr.ip[0] == 127 && servers[i].adr.port == from->port)
			return;
	}
	for (i = 0; i < num_lan; i++)
		if (NET_CompareAdr (from, &lan_found[i]))
			return;

	lan_found[num_lan] = *from;
	lan_found_asked[num_lan++] = Sys_Milliseconds ();
	Netchan_OutOfBandPrint (NS_CLIENT, from, "status\n");
}

void Servers_Init (void)
{
	cl_servers = Cvar_Get ("cl_servers", "", CVAR_ARCHIVE);
}
