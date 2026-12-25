/*
cl_servers.h -- the servers of the Play menu
*/

#ifndef __CL_SERVERS_H
#define __CL_SERVERS_H

#define MAX_SERVERS			48
#define MAX_SERVER_PLAYERS	32

typedef enum
{
	SRV_LOOKUP,			// the name is being looked up
	SRV_BAD,			// no such address
	SRV_ASKING,
	SRV_ALIVE,
	SRV_SILENT			// it didn't answer
} serverstate_t;

typedef struct
{
	char	name[32];
	int		score, ping;
} serverplayer_t;

typedef struct
{
	char			address[64];	// as the player or servers.txt wrote it
	netadr_t		adr;			// once looked up
	serverstate_t	state;
	qboolean		own;			// added by the player: he can take it out
	qboolean		lan;			// it answered in the local network

	int				tries;
	unsigned		asked;			// Sys_Milliseconds of the last question
	int				ping;			// milliseconds, of the last answer
	char			name[64];
	char			map[32];
	char			mode[32];
	int				players, maxplayers;
	qboolean		bots;
	int				num_list;
	serverplayer_t	list[MAX_SERVER_PLAYERS];
} server_t;

extern server_t	servers[MAX_SERVERS];
extern int		num_servers;

void Servers_Init (void);
void Servers_Refresh (void);			// reads the list again and asks them all
void Servers_Frame (void);				// while the menu shows them: resends, gives up, asks again
qboolean Servers_Add (const char *address, char *error, int error_size);	// to the player's list
void Servers_Remove (const server_t *server);
qboolean Servers_Reply (netadr_t *from, char *text);	// a status answer: true if one was waiting for it
void Servers_LanReply (netadr_t *from);

#endif
