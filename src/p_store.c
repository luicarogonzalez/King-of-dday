/*
======================================================================

STORE: where the progress of the soldiers is kept

With the cvar db_host, in PostgreSQL (sql/schema.sql, scripts/setup-db.ps1). One thread does all the work with the
database, on its own connection, so that the game never waits for a save:

- Store_Save copies the soldier and comes back at once. The thread writes the copy in one transaction; if there are
  two of the same soldier only the last one matters. Without database they wait in memory until it is back.
- Store_Load asks the thread and waits for the answer: some 20 ms, DB_LOAD_WAIT at most, nothing if there is no
  database. The thread first writes what is waiting of that soldier, so he always finds his last save. Without an
  answer he plays as a guest and nothing is written.
- Store_Shutdown first puts what is left in files, in <basedir>/db_spool, because the server can be killed at any
  moment from there on. Then the thread has some time to write it in the database, deleting the files, and ends: the
  library is unloaded afterwards. What stays in db_spool goes back to the list in the next Store_Init.

Every save carries the visit it belongs to and its number (store_row_t). The database takes it only if it follows the
one that is there: a file of the last time, or another server, never goes over something newer.

The thread cannot call gi.*: it leaves its messages in db_messages and Store_RunFrame prints them. And r1q2 closes the
server from inside the handler of SIGTERM, wherever the game was: the functions of the game that lock db_mutex hold
those signals until they end (Signals_Hold).

A name belongs to the first one who uses it with a password: set soldier_pw "..." u in the client. The database only
keeps the hash. After some wrong ones for a name from the same address, the next ones from there wait a minute, and an
address can only make some new names per hour (new_soldiers).

The password of the database is in the variable DDAY_DB_PASSWORD, or in the file that DDAY_DB_PASSWORD_FILE says
(<basedir>/db_password if there is none), never in a cvar.

Without db_host, a text file per player, dday/soldiers/<key>.txt, and no passwords: only for local tests.

======================================================================
*/

#define _GNU_SOURCE		// getaddrinfo_a
#include "g_local.h"
#include "p_soldier.h"
#include "p_panel.h"
#include <errno.h>
#ifdef _WIN32
#include <direct.h>
#define MakeDir(p)	_mkdir (p)
#else
#include <sys/stat.h>
#define MakeDir(p)	mkdir (p, 0755)
#endif

#define PASSWORD_KEY	"soldier_pw"
#define PASSWORD_SIZE	64				// MAX_INFO_VALUE

static char		passwords[MAX_CLIENTS][PASSWORD_SIZE];	// what each client sent, until his soldier is loaded
static char		addresses[MAX_CLIENTS][32];				// without the port
static qboolean	use_db;

static void Store_Rank (const soldier_info_t *info, int count, int *ranks, char *id, int rank)
{
	int		i;

	for (i = 0; i < count; i++)
	{
		if (info[i].id && !strcmp (info[i].id, id))
			ranks[i] = rank;
	}
}

/*
======================================================================
TEXT FILES
======================================================================
*/

static void File_Path (soldier_t *s, char *path, int size, char *ext)
{
	char	*base = sys_homedir->string[0] ? sys_homedir->string : sys_basedir->string;

	Com_sprintf (path, size, "%s/%s/soldiers", base[0] ? base : ".", GAMEVERSION);
	MakeDir (path);
	Com_sprintf (path + strlen(path), size - strlen(path), "/%s.%s", s->key, ext);
}

// credits, time, classes and gear of a soldier, one thing per line
static void File_Write (FILE *f, int credits, int seconds, const soldier_class_t *mos, const gear_t *gear)
{
	char	text[128];
	int		i, k;

	fprintf (f, "credits %i\nseconds %i\n", credits, seconds);
	for (i = 1; i < MAX_MOS; i++)
	{
		const soldier_class_t	*c = &mos[i];

		if (!c->xp && !c->level && !c->kills && !c->deaths)
			continue;
		fprintf (f, "class %i %i %i %i %i\n", i, c->xp, c->level, c->kills, c->deaths);
		for (k = 0; k < SKILL_COUNT; k++)
			if (c->skill[k])
				fprintf (f, "skill %i %s %i\n", i, skill_info[k].id, c->skill[k]);
		for (k = 0; k < UPGRADE_COUNT; k++)
			if (c->upgrade[k])
				fprintf (f, "upgrade %i %s %i\n", i, upgrade_info[k].id, c->upgrade[k]);
		for (k = 0; k < TALENTS_PER_CLASS; k++)
			if (c->talent[k] && talent_info[i][k].id)
				fprintf (f, "talent %i %s %i\n", i, talent_info[i][k].id, c->talent[k]);
	}
	for (i = 0; i < GEAR_PLACES; i++)
	{
		if (!gear[i].quality)
			continue;
		Gear_Write (&gear[i], text, sizeof(text));
		fprintf (f, "gear %i %s %i %s\n", i, gear_info[gear[i].kind].id, gear[i].quality, text);
	}
}

static void File_Line (const char *line, int *credits, int *seconds, soldier_class_t *mos, gear_t *gear)
{
	char	id[32];
	int		i, a, b, kills = 0, deaths = 0;		// the first files did not have these two

	if (sscanf (line, "credits %i", &a) == 1)
		*credits = a;
	else if (sscanf (line, "seconds %i", &a) == 1)
		*seconds = a;
	else if (sscanf (line, "class %i %i %i %i %i", &i, &a, &b, &kills, &deaths) >= 3 && i > NONE && i < MAX_MOS)
	{
		mos[i].xp = a;
		mos[i].level = b;
		mos[i].kills = kills;
		mos[i].deaths = deaths;
	}
	else if (sscanf (line, "skill %i %31s %i", &i, id, &a) == 3 && i > NONE && i < MAX_MOS)
		Store_Rank (skill_info, SKILL_COUNT, mos[i].skill, id, a);
	else if (sscanf (line, "upgrade %i %31s %i", &i, id, &a) == 3 && i > NONE && i < MAX_MOS)
		Store_Rank (upgrade_info, UPGRADE_COUNT, mos[i].upgrade, id, a);
	else if (sscanf (line, "talent %i %31s %i", &i, id, &a) == 3 && i > NONE && i < MAX_MOS)
		Store_Rank (talent_info[i], TALENTS_PER_CLASS, mos[i].talent, id, a);
	else if (sscanf (line, "gear %i %31s %i%n", &i, id, &a, &b) == 3 && i >= 0 && i < GEAR_PLACES)
		Gear_Read (&gear[i], id, a, line + b);
}

static void File_Save (edict_t *ent, soldier_t *s)
{
	char		path[MAX_OSPATH], tmp[MAX_OSPATH];
	FILE		*f;
	qboolean	ok;

	// written apart and renamed: a crash in the middle does not leave half a file
	File_Path (s, path, sizeof(path), "txt");
	File_Path (s, tmp, sizeof(tmp), "tmp");

	f = fopen (tmp, "w");
	if (!f)
	{
		gi.dprintf ("Store_Save: cannot write %s (%s)\n", tmp, strerror(errno));
		return;
	}

	fprintf (f, "soldier 2\n");
	File_Write (f, ent->client->pers.credits, Soldier_Seconds (s), s->mos, s->gear);
	ok = !ferror (f);
	if (fclose (f) || !ok)
	{
		gi.dprintf ("Store_Save: error writing %s\n", tmp);
		return;
	}
#ifdef _WIN32
	remove (path);		// rename does not replace there
#endif
	if (rename (tmp, path))
		gi.dprintf ("Store_Save: cannot rename %s (%s)\n", tmp, strerror(errno));
}

static store_result_t File_Load (edict_t *ent, soldier_t *s)
{
	char	path[MAX_OSPATH], line[256];
	FILE	*f;

	File_Path (s, path, sizeof(path), "txt");
	f = fopen (path, "r");
	if (!f)
	{
		if (errno == ENOENT)
			return STORE_NEW;
		gi.dprintf ("Store_Load: cannot read %s (%s)\n", path, strerror(errno));
		return STORE_ERROR;
	}

	while (fgets (line, sizeof(line), f))
		File_Line (line, &ent->client->pers.credits, &s->seconds, s->mos, s->gear);
	fclose (f);
	return STORE_LOADED;
}

/*
======================================================================
DATABASE
======================================================================
*/

#ifdef STORE_PG

#include <libpq-fe.h>
#include <arpa/inet.h>
#include <dirent.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <sys/random.h>
#include <unistd.h>

#define DB_SCHEMA		3			// version of sql/schema.sql this code needs
#define DB_LOAD_WAIT	1500		// milliseconds, all of them
#define DB_QUERY_WAIT	3000
#define DB_CLOSE_WAIT	3000
#define DB_CLOSE_SAFE	1000		// the same, when everything is already in db_spool
#define DB_RETRY		200			// first wait after a failure; twice as much each time...
#define DB_RETRY_MAX	5000		// ...up to this
#define DB_MESSAGES		16

// for the database: never change them
static const char	*class_ids[MAX_MOS] =
{
	NULL, "infantry", "officer", "light_gunner", "heavy_gunner", "sniper", "airborne", "engineer", "medic", "flamethrower"
};

typedef struct db_save_s
{
	struct db_save_s	*next;
	char				key[MAX_QPATH];
	store_row_t			row;
	int					credits, seconds;
	soldier_class_t		mos[MAX_MOS];
	gear_t				gear[GEAR_PLACES];
	qboolean			spooled;		// this is in a file of db_spool, until it is written (with the mutex locked)
} db_save_t;

typedef struct
{
	char			key[MAX_QPATH];
	char			name[32];
	char			password[PASSWORD_SIZE * 2];	// in UTF-8
	qboolean		done;							// by the thread
	qboolean		abandoned;						// the game got tired of waiting: the thread frees it
	qboolean		may_create;						// if nobody has the name
	store_result_t	result;
	store_row_t		row;							// session is set by the game, the rest by the thread
	int				credits, seconds;
	soldier_class_t	mos[MAX_MOS];
	gear_t			gear[GEAR_PLACES];
} db_load_t;

// set before the thread starts, read only after that
static struct
{
	char		host[128], port[16], name[64], user[64], password[128];
	char		spool[MAX_OSPATH];		// folder
	qboolean	debug;
} db_config;

// shared by the game and the thread, with db_mutex
static pthread_mutex_t	db_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t	db_work;		// for the thread: something to do
static pthread_cond_t	db_answer;		// for the game: the load is done
static db_save_t		*db_saves;		// waiting to be written, the oldest first
static db_save_t		*db_writing;	// the thread took it from there and is writing it: nobody changes it
static db_load_t		*db_load;		// waiting for the thread
static long long		db_closing;		// not 0: when the thread has to be finished
static qboolean			db_down;		// known to be without database: a load does not even wait
static qboolean			db_safe;		// closing, and everything that waits is in db_spool
static char				db_messages[DB_MESSAGES][256];
static int				db_message_count;

// only of the game
static qboolean			db_running;
static pthread_t		db_thread;
static cvar_t			*new_soldiers;	// how many names can be made from an address in an hour, 0 = no limit

// only of the thread
static PGconn			*db;
static qboolean			db_refused;		// the last query failed because of its data: no use in trying again
static long long		db_retry;		// not before this time
static int				db_pause;
static struct db_lookup_s	*db_lookup;	// of the name of the machine, if it has not ended

// for the functions of the game that lock the mutex or change a soldier with what comes from the thread
static void Signals_Hold (sigset_t *old)
{
	sigset_t	set;

	sigemptyset (&set);
	sigaddset (&set, SIGTERM);
	sigaddset (&set, SIGINT);
	sigaddset (&set, SIGHUP);
	pthread_sigmask (SIG_BLOCK, &set, old);
}

static void Signals_Release (sigset_t *old)
{
	pthread_sigmask (SIG_SETMASK, old, NULL);
}

// somebody wants to close the server
static qboolean Signals_Waiting (void)
{
	sigset_t	set;

	return !sigpending (&set) && (sigismember (&set, SIGTERM) == 1 || sigismember (&set, SIGINT) == 1 || sigismember (&set, SIGHUP) == 1);
}

static long long Db_Now (void)
{
	struct timespec	t;

	clock_gettime (CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1000LL + t.tv_nsec / 1000000;
}

// waits with the mutex locked; end 0 = for ever. False when the time is over
static qboolean Db_Sleep (pthread_cond_t *cond, long long end)
{
	struct timespec	t;

	if (!end)
		return !pthread_cond_wait (cond, &db_mutex);

	t.tv_sec = end / 1000;
	t.tv_nsec = (end % 1000) * 1000000;
	return !pthread_cond_timedwait (cond, &db_mutex, &t);
}

static void Db_Message (const char *format, ...)
{
	va_list		args;
	char		text[256];

	va_start (args, format);
	vsnprintf (text, sizeof(text), format, args);
	va_end (args);

	pthread_mutex_lock (&db_mutex);
	if (db_message_count < DB_MESSAGES)
		strcpy (db_messages[db_message_count++], text);
	pthread_mutex_unlock (&db_mutex);
}

static void Db_PrintMessages (void)
{
	char		text[DB_MESSAGES][256];
	int			i, count;
	sigset_t	old;

	Signals_Hold (&old);
	pthread_mutex_lock (&db_mutex);
	count = db_message_count;
	if (count)
		memcpy (text, db_messages, sizeof(text));
	db_message_count = 0;
	pthread_mutex_unlock (&db_mutex);
	Signals_Release (&old);

	for (i = 0; i < count; i++)
		gi.dprintf ("%s\n", text[i]);
}

// returns how it was before
static qboolean Db_SetDown (qboolean down)
{
	qboolean	old;

	pthread_mutex_lock (&db_mutex);
	old = db_down;
	db_down = down;
	pthread_mutex_unlock (&db_mutex);
	return old;
}

static void Db_Close (void)
{
	if (db)
		PQfinish (db);
	db = NULL;
}

// the connection is of no use: later with another one
static void Db_Fail (const char *why)
{
	if (!Db_SetDown (true))
		Db_Message ("Store: no database, the progress waits in memory: %.*s", (int)strcspn (why, "\n"), why);
	Db_Close ();
	db_pause = !db_pause ? DB_RETRY : (db_pause * 2 > DB_RETRY_MAX) ? DB_RETRY_MAX : db_pause * 2;
	db_retry = Db_Now () + db_pause;
}

// milliseconds until the time given or the one to close, 100 at most: the server may close in the meantime. 0 = over
static int Db_Left (long long end)
{
	long long	closing, left;

	pthread_mutex_lock (&db_mutex);
	closing = db_closing;
	pthread_mutex_unlock (&db_mutex);

	left = ((closing && closing < end) ? closing : end) - Db_Now ();
	return (left <= 0) ? 0 : (left > 100) ? 100 : (int)left;
}

// waits for the network
static qboolean Db_Poll (int events, long long end)
{
	struct pollfd	p;
	int				r, left;

	p.fd = PQsocket (db);
	p.events = events;
	while (1)
	{
		left = Db_Left (end);
		if (!left)
			return false;
		r = poll (&p, 1, left);
		if (r > 0)
			return true;
		if (r < 0 && errno != EINTR)
			return false;
	}
}

// one statement with its parameters. NULL if it failed, with the connection closed unless db_refused
static PGresult *Db_Query (const char *sql, int count, const char *const *values)
{
	PGresult		*res = NULL, *next;
	ExecStatusType	status;
	const char		*code;
	long long		end = Db_Now () + DB_QUERY_WAIT;

	db_refused = false;
	if (!PQsendQueryParams (db, sql, count, NULL, values, NULL, NULL, 0))
	{
		Db_Fail (PQerrorMessage (db));
		return NULL;
	}

	while (1)
	{
		while (PQisBusy (db))
		{
			if (!Db_Poll (POLLIN, end) || !PQconsumeInput (db))
			{
				PQclear (res);
				Db_Fail (PQerrorMessage (db)[0] ? PQerrorMessage (db) : "it does not answer");
				return NULL;
			}
		}
		next = PQgetResult (db);
		if (!next)
			break;
		PQclear (res);
		res = next;
	}

	status = PQresultStatus (res);
	if (status == PGRES_COMMAND_OK || status == PGRES_TUPLES_OK)
		return res;

	// classes 21, 22 and 23: the data does not fit in the tables. The rest (closing, no space, too slow...) may pass
	code = PQresultErrorField (res, PG_DIAG_SQLSTATE);
	if (code && code[0] == '2' && code[1] >= '1' && code[1] <= '3')
	{
		db_refused = true;
		Db_Message ("Store: refused by the database: %s", PQresultErrorField (res, PG_DIAG_MESSAGE_PRIMARY));
	}
	else
		Db_Fail (PQresultErrorMessage (res));
	PQclear (res);
	return NULL;
}

// for the statements that return nothing
static qboolean Db_Run (const char *sql, int count, const char *const *values)
{
	PGresult	*res = Db_Query (sql, count, values);

	PQclear (res);
	return res != NULL;
}

typedef struct db_lookup_s
{
	struct gaicb	request;
	struct addrinfo	hints;
	char			host[128];
} db_lookup_t;

// libpq looks for the name of the machine without a time limit: many seconds if the DNS does not answer, and the server
// could not close. Here it goes apart, and libpq gets the addresses ("a,b") with the name repeated for each one ("h,h").
// Empty = as they are, there is nothing to look for
static qboolean Db_Resolve (char *hosts, char *numbers, int size, long long end)
{
	struct in6_addr		number;
	struct addrinfo		*a;
	struct gaicb		*list[1];
	struct timespec		t = { 0, 0 };
	char				text[64];
	int					left, n = 0;

	Com_sprintf (hosts, size, "%s", db_config.host);
	numbers[0] = 0;
	if (db_config.host[0] == '/' || inet_pton (AF_INET, db_config.host, &number) == 1 || inet_pton (AF_INET6, db_config.host, &number) == 1)
		return true;

	if (!db_lookup)
	{
		db_lookup = calloc (1, sizeof(*db_lookup));
		if (!db_lookup)
			return false;
		strcpy (db_lookup->host, db_config.host);
		db_lookup->hints.ai_family = AF_UNSPEC;
		db_lookup->hints.ai_socktype = SOCK_STREAM;
		db_lookup->request.ar_name = db_lookup->host;
		db_lookup->request.ar_request = &db_lookup->hints;
		list[0] = &db_lookup->request;
		if (getaddrinfo_a (GAI_NOWAIT, list, 1, NULL))
		{
			free (db_lookup);
			db_lookup = NULL;
			return false;
		}
	}

	list[0] = &db_lookup->request;
	while (gai_error (list[0]) == EAI_INPROGRESS)
	{
		left = Db_Left (end);
		if (!left)
			return false;		// it goes on by itself: the next attempt waits for the same one
		t.tv_nsec = left * 1000000L;
		gai_suspend ((const struct gaicb *const *)list, 1, &t);
	}

	hosts[0] = 0;
	for (a = gai_error (list[0]) ? NULL : list[0]->ar_result; a && n < 4; a = a->ai_next)
	{
		if (getnameinfo (a->ai_addr, a->ai_addrlen, text, sizeof(text), NULL, 0, NI_NUMERICHOST))
			continue;
		snprintf (hosts + strlen (hosts), size - strlen (hosts), "%s%s", n ? "," : "", db_config.host);
		snprintf (numbers + strlen (numbers), size - strlen (numbers), "%s%s", n ? "," : "", text);
		n++;
	}
	if (list[0]->ar_result)
		freeaddrinfo (list[0]->ar_result);
	free (db_lookup);
	db_lookup = NULL;
	return n > 0;
}

static qboolean Db_Connect (void)
{
	char		hosts[600], numbers[600];
	const char	*keys[] = { "host", "hostaddr", "port", "dbname", "user", "password", "application_name", "client_encoding",
		"gssencmode", "tcp_user_timeout", "options", NULL };
	const char	*values[] = { hosts, numbers, db_config.port, db_config.name, db_config.user, db_config.password, "dday",
		"UTF8", "disable", "5000", "-c statement_timeout=2500 -c lock_timeout=2000", NULL };
	PostgresPollingStatusType	state = PGRES_POLLING_WRITING;
	PGresult	*res;
	long long	end = Db_Now () + DB_QUERY_WAIT;
	char		text[128];
	int			version;

	Db_Close ();
	if (!Db_Resolve (hosts, numbers, sizeof(hosts), end))
	{
		Db_Fail ("the name of its machine cannot be found");
		return false;
	}
	db = PQconnectStartParams (keys, values, 0);
	if (!db || PQstatus (db) == CONNECTION_BAD)
		state = PGRES_POLLING_FAILED;
	while (state != PGRES_POLLING_OK && state != PGRES_POLLING_FAILED)
	{
		if (!Db_Poll ((state == PGRES_POLLING_READING) ? POLLIN : POLLOUT, end))
			break;
		state = PQconnectPoll (db);
	}
	if (state != PGRES_POLLING_OK)
	{
		Db_Fail ((db && PQerrorMessage (db)[0]) ? PQerrorMessage (db) : "it does not answer");
		return false;
	}

	res = Db_Query ("SELECT max(version) FROM schema_version", 0, NULL);
	if (!res)
		return false;
	version = atoi (PQgetvalue (res, 0, 0));
	PQclear (res);
	if (version < DB_SCHEMA)
	{
		snprintf (text, sizeof(text), "its tables are version %i and the game needs %i, run scripts/setup-db.ps1", version, DB_SCHEMA);
		Db_Fail (text);
		return false;
	}

	Db_Message ("Store: connected to the database %s on %s:%s", db_config.name, db_config.host, db_config.port);
	Db_SetDown (false);
	db_pause = 0;
	db_retry = 0;
	return true;
}

// ---- save

// a parameter with many values: {"a","b"}. What goes in are ids of the tables of the game and numbers
typedef struct
{
	char	text[MAX_MOS * (SKILL_COUNT + UPGRADE_COUNT + TALENTS_PER_CLASS) * 36 + 4];
	int		len;
} db_array_t;

static void Array_Add (db_array_t *a, const char *value)
{
	a->len += snprintf (a->text + a->len, sizeof(a->text) - a->len, "%c\"%.64s\"", a->len ? ',' : '{', value);
}

static void Array_AddInt (db_array_t *a, int value)
{
	char	text[16];

	snprintf (text, sizeof(text), "%i", value);
	Array_Add (a, text);
}

static const char *Array_End (db_array_t *a)
{
	strcpy (a->text + a->len, a->len ? "}" : "{}");
	return a->text;
}

static db_array_t	rank_class, rank_kind, rank_id, rank_value;		// too big for the stack

static void Save_Ranks (int mos, const char *kind, const soldier_info_t *info, int count, int *ranks)
{
	int		i;

	for (i = 0; i < count; i++)
	{
		if (!info[i].id)
			continue;
		Array_Add (&rank_class, class_ids[mos]);
		Array_Add (&rank_kind, kind);
		Array_Add (&rank_id, info[i].id);
		Array_AddInt (&rank_value, ranks[i]);
	}
}

// all of it, each piece in its place: the ones that are not there any more leave
static qboolean Db_WriteGear (const char *id, const gear_t *gear)
{
	db_array_t	place, kind, quality, affixes;
	const char	*values[5];
	char		text[128];
	int			i;

	place.len = kind.len = quality.len = affixes.len = 0;
	for (i = 0; i < GEAR_PLACES; i++)
	{
		if (!gear[i].quality)
			continue;
		Array_AddInt (&place, i);
		Array_Add (&kind, gear_info[gear[i].kind].id);
		Array_AddInt (&quality, gear[i].quality);
		Gear_Write (&gear[i], text, sizeof(text));
		Array_Add (&affixes, text);
	}
	values[0] = id;
	values[1] = Array_End (&place);
	values[2] = Array_End (&kind);
	values[3] = Array_End (&quality);
	values[4] = Array_End (&affixes);
	return Db_Run ("DELETE FROM soldier_gear WHERE soldier_id = $1::bigint AND place <> ALL ($2::int[])", 2, values) &&
		Db_Run ("INSERT INTO soldier_gear AS g (soldier_id, place, kind, quality, affixes) "
			"SELECT $1::bigint, u.* FROM unnest($2::int[], $3::text[], $4::int[], $5::text[]) u "
			"ON CONFLICT (soldier_id, place) DO UPDATE SET kind = EXCLUDED.kind, quality = EXCLUDED.quality, affixes = EXCLUDED.affixes "
			"WHERE (g.kind, g.quality, g.affixes) <> (EXCLUDED.kind, EXCLUDED.quality, EXCLUDED.affixes)", 5, values);
}

static qboolean Db_WriteSoldier (db_save_t *s)
{
	db_array_t	class, level, xp, kills, deaths;
	char		id[24], credits[16], seconds[16], row[4][24];
	const char	*values[9];
	PGresult	*res;
	int			i, rows;

	class.len = level.len = xp.len = kills.len = deaths.len = 0;
	rank_class.len = rank_kind.len = rank_id.len = rank_value.len = 0;
	for (i = 1; i < MAX_MOS; i++)
	{
		soldier_class_t	*c = &s->mos[i];

		if (!c->xp && !c->level && !c->kills && !c->deaths)
			continue;
		Array_Add (&class, class_ids[i]);
		Array_AddInt (&level, c->level);
		Array_AddInt (&xp, c->xp);
		Array_AddInt (&kills, c->kills);
		Array_AddInt (&deaths, c->deaths);
		Save_Ranks (i, "skill", skill_info, SKILL_COUNT, c->skill);
		Save_Ranks (i, "upgrade", upgrade_info, UPGRADE_COUNT, c->upgrade);
		Save_Ranks (i, "talent", talent_info[i], TALENTS_PER_CLASS, c->talent);
	}

	if (!Db_Run ("BEGIN", 0, NULL))
		return false;

	snprintf (id, sizeof(id), "%lld", s->row.id);
	snprintf (credits, sizeof(credits), "%i", s->credits);
	snprintf (seconds, sizeof(seconds), "%i", s->seconds);
	snprintf (row[0], sizeof(row[0]), "%lld", s->row.session);
	snprintf (row[1], sizeof(row[1]), "%lld", s->row.revision);
	snprintf (row[2], sizeof(row[2]), "%lld", s->row.base_session);
	snprintf (row[3], sizeof(row[3]), "%lld", s->row.base_revision);
	values[0] = id;
	values[1] = credits;
	values[2] = seconds;
	for (i = 0; i < 4; i++)
		values[3 + i] = row[i];
	values[7] = s->key;
	// it follows one of its own visit (or it is the same one: the answer to a COMMIT can get lost), or the one the visit
	// began with
	res = Db_Query ("UPDATE soldiers SET credits = $2, seconds_played = $3, session = $4, revision = $5, last_seen = now() "
		"WHERE id = $1 AND key = $8 AND ((session = $4 AND revision <= $5) OR (session = $6 AND revision = $7))", 8, values);
	if (!res)
		return false;
	rows = atoi (PQcmdTuples (res));
	PQclear (res);
	if (!rows)
	{
		db_refused = true;
		Db_Message ("Store: the database has something newer of %s, or he is no longer there", s->key);
		return false;
	}

	values[1] = Array_End (&class);
	values[2] = Array_End (&level);
	values[3] = Array_End (&xp);
	values[4] = Array_End (&kills);
	values[5] = Array_End (&deaths);
	if (!Db_Run ("INSERT INTO soldier_classes (soldier_id, class, level, xp, kills, deaths) "
		"SELECT $1::bigint, u.* FROM unnest($2::text[], $3::int[], $4::int[], $5::int[], $6::int[]) u "
		"ON CONFLICT (soldier_id, class) DO UPDATE SET level = EXCLUDED.level, xp = EXCLUDED.xp, "
		"kills = EXCLUDED.kills, deaths = EXCLUDED.deaths", 6, values))
		return false;

	// only the ids of this build: the ones it does not know stay as they are
	values[1] = Array_End (&rank_class);
	values[2] = Array_End (&rank_kind);
	values[3] = Array_End (&rank_id);
	values[4] = Array_End (&rank_value);
	if (!Db_Run ("INSERT INTO soldier_ranks AS r (soldier_id, class, kind, id, rank) "
		"SELECT $1::bigint, u.* FROM unnest($2::text[], $3::text[], $4::text[], $5::int[]) u (class, kind, id, rank) "
		"WHERE u.rank > 0 ON CONFLICT (soldier_id, class, kind, id) DO UPDATE SET rank = EXCLUDED.rank "
		"WHERE r.rank <> EXCLUDED.rank", 5, values))
		return false;
	if (!Db_Run ("DELETE FROM soldier_ranks r USING "
		"unnest($2::text[], $3::text[], $4::text[], $5::int[]) u (class, kind, id, rank) "
		"WHERE u.rank <= 0 AND r.soldier_id = $1::bigint AND r.class = u.class AND r.kind = u.kind AND r.id = u.id", 5, values))
		return false;

	return Db_WriteGear (id, s->gear) && Db_Run ("COMMIT", 0, NULL);
}

// the first save waiting, or the one of a soldier. With the mutex locked
static db_save_t *Saves_Take (const char *key)
{
	db_save_t	**p, *s;

	for (p = &db_saves; (s = *p) != NULL; p = &s->next)
	{
		if (!key || !strcmp (s->key, key))
		{
			*p = s->next;
			return s;
		}
	}
	return NULL;
}

// takes the place of the one of the same soldier, or goes last. With the mutex locked
static void Saves_Put (db_save_t *s, qboolean newer)
{
	db_save_t	**p, *old;

	for (p = &db_saves; (old = *p) != NULL; p = &old->next)
	{
		if (old->row.id != s->row.id)
			continue;
		if (newer)
		{
			s->next = old->next;
			*p = s;
			s = old;
		}
		free (s);
		return;
	}
	s->next = NULL;
	*p = s;
}

// ---- what was waiting when the server closed

static void Spool_Path (char *path, int size, long long id, const char *ext)
{
	snprintf (path, size, "%s/%lld.%s", db_config.spool, id, ext);
}

// only the owner of the server can read it, and there are no passwords in it
static qboolean Spool_Write (db_save_t *s)
{
	char		path[MAX_OSPATH + 32], tmp[MAX_OSPATH + 32];
	FILE		*f;
	int			fd;
	qboolean	ok;

	mkdir (db_config.spool, 0700);
	Spool_Path (path, sizeof(path), s->row.id, "txt");
	Spool_Path (tmp, sizeof(tmp), s->row.id, "tmp");
	remove (tmp);
	fd = open (tmp, O_WRONLY | O_CREAT | O_EXCL, 0600);
	f = (fd < 0) ? NULL : fdopen (fd, "w");
	if (!f)
	{
		gi.dprintf ("Store: cannot write %s (%s)\n", tmp, strerror(errno));
		return false;
	}

	fprintf (f, "spool 1\nkey %s\nrow %lld %lld %lld %lld %lld\n", s->key, s->row.id, s->row.session, s->row.revision,
		s->row.base_session, s->row.base_revision);
	File_Write (f, s->credits, s->seconds, s->mos, s->gear);
	fprintf (f, "end\n");
	ok = !fflush (f) && !ferror (f) && !fsync (fd);
	ok = !fclose (f) && ok && !rename (tmp, path);
	if (!ok)
	{
		gi.dprintf ("Store: error writing %s (%s)\n", path, strerror(errno));
		remove (tmp);
		return false;
	}
	return true;
}

// the server closes: everything that is not in the database goes to files, before anything that can take time. False if
// something could not be written. With the mutex locked: meanwhile the thread cannot finish with any of them
static qboolean Spool_WriteAll (void)
{
	db_save_t	*s;
	qboolean	ok = true;
	int			fd;

	for (s = db_saves; s; s = s->next)
	{
		if (!s->spooled)
			s->spooled = Spool_Write (s);
		ok &= s->spooled;
	}

	// the one the thread has in its hands, unless there is a newer one of the same soldier: there is one file for each
	if (db_writing && !db_writing->spooled)
	{
		for (s = db_saves; s && s->row.id != db_writing->row.id; s = s->next)
			;
		if (!s)
			db_writing->spooled = Spool_Write (db_writing);
		ok &= (s || db_writing->spooled);
	}

	fd = open (db_config.spool, O_RDONLY);		// the names of the files have to reach the disk too
	if (fd >= 0)
	{
		fsync (fd);
		close (fd);
	}
	return ok;
}

// before the thread starts: they wait as any other save, and nobody is loaded before his is written
static void Spool_Read (void)
{
	DIR				*dir = opendir (db_config.spool);
	struct dirent	*e;
	db_save_t		*s;
	char			path[MAX_OSPATH + 260], line[256];
	FILE			*f;
	qboolean		whole;
	int				len;

	if (!dir)
		return;

	while ((e = readdir (dir)) != NULL)
	{
		len = strlen (e->d_name);
		if (len < 5 || strcmp (e->d_name + len - 4, ".txt"))
			continue;
		snprintf (path, sizeof(path), "%s/%s", db_config.spool, e->d_name);
		f = fopen (path, "r");
		s = f ? calloc (1, sizeof(*s)) : NULL;
		if (!s)
		{
			gi.dprintf ("Store: cannot read %s (%s)\n", path, strerror(errno));
			if (f)
				fclose (f);
			continue;
		}

		whole = false;
		while (fgets (line, sizeof(line), f))
		{
			if (!strcmp (line, "end\n"))
				whole = true;
			else if (sscanf (line, "key %63s", s->key) != 1 && sscanf (line, "row %lld %lld %lld %lld %lld", &s->row.id,
				&s->row.session, &s->row.revision, &s->row.base_session, &s->row.base_revision) != 5)
				File_Line (line, &s->credits, &s->seconds, s->mos, s->gear);
		}
		fclose (f);

		// the name is the number of the soldier: Spool_Done looks for it by that
		if (!whole || !s->key[0] || s->row.id != atoll (e->d_name))
		{
			gi.dprintf ("Store: %s is not complete, it is left there\n", path);
			free (s);
			continue;
		}
		s->spooled = true;
		gi.dprintf ("Store: %s did not get to the database the last time, it goes now\n", s->key);
		Saves_Put (s, true);
	}
	closedir (dir);
}

// by the thread. What the database did not want is kept with another name, in case somebody has to look at it
static void Spool_Done (db_save_t *s, qboolean written)
{
	char	path[MAX_OSPATH + 32], old[MAX_OSPATH + 32];

	Spool_Path (path, sizeof(path), s->row.id, "txt");
	Spool_Path (old, sizeof(old), s->row.id, "old");
	if (written ? remove (path) : rename (path, old))
		Db_Message ("Store: cannot remove %s (%s)", path, strerror(errno));
}

// writes a save taken from the list. False if there is no database: it goes back to the list
static qboolean Db_Write (db_save_t *s)
{
	struct timespec	a, b;
	qboolean		ok, spooled;

	clock_gettime (CLOCK_MONOTONIC, &a);
	ok = Db_WriteSoldier (s);
	if (!ok && db_refused)
	{
		Db_Message ("Store: %sprogress of %s was NOT saved", s->spooled ? "the old " : "the ", s->key);
		Db_Run ("ROLLBACK", 0, NULL);
	}
	else if (!ok)
	{
		pthread_mutex_lock (&db_mutex);
		db_writing = NULL;
		Saves_Put (s, false);
		pthread_mutex_unlock (&db_mutex);
		return false;
	}
	else if (db_config.debug)
	{
		clock_gettime (CLOCK_MONOTONIC, &b);
		Db_Message ("Store: %s written in %.1f ms", s->key, (b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6);
	}
	pthread_mutex_lock (&db_mutex);
	db_writing = NULL;
	spooled = s->spooled;
	pthread_mutex_unlock (&db_mutex);
	if (spooled)
		Spool_Done (s, ok);
	free (s);
	return true;
}

// ---- load

static qboolean Db_ReadClasses (db_load_t *l)
{
	PGresult		*res;
	soldier_class_t	*c;
	const char		*values[1];
	char			id[24], *kind;
	int				i, mos, rank;

	snprintf (id, sizeof(id), "%lld", l->row.id);
	values[0] = id;

	res = Db_Query ("SELECT class, level, xp, kills, deaths FROM soldier_classes WHERE soldier_id = $1", 1, values);
	if (!res)
		return false;
	for (i = 0; i < PQntuples (res); i++)
	{
		for (mos = 1; mos < MAX_MOS; mos++)
		{
			if (strcmp (class_ids[mos], PQgetvalue (res, i, 0)))
				continue;
			c = &l->mos[mos];
			c->level = atoi (PQgetvalue (res, i, 1));
			c->xp = atoi (PQgetvalue (res, i, 2));
			c->kills = atoi (PQgetvalue (res, i, 3));
			c->deaths = atoi (PQgetvalue (res, i, 4));
		}
	}
	PQclear (res);

	res = Db_Query ("SELECT class, kind, id, rank FROM soldier_ranks WHERE soldier_id = $1", 1, values);
	if (!res)
		return false;
	for (i = 0; i < PQntuples (res); i++)
	{
		kind = PQgetvalue (res, i, 1);
		rank = atoi (PQgetvalue (res, i, 3));
		for (mos = 1; mos < MAX_MOS; mos++)
		{
			if (strcmp (class_ids[mos], PQgetvalue (res, i, 0)))
				continue;
			c = &l->mos[mos];
			if (!strcmp (kind, "skill"))
				Store_Rank (skill_info, SKILL_COUNT, c->skill, PQgetvalue (res, i, 2), rank);
			else if (!strcmp (kind, "upgrade"))
				Store_Rank (upgrade_info, UPGRADE_COUNT, c->upgrade, PQgetvalue (res, i, 2), rank);
			else if (!strcmp (kind, "talent"))
				Store_Rank (talent_info[mos], TALENTS_PER_CLASS, c->talent, PQgetvalue (res, i, 2), rank);
		}
	}
	PQclear (res);
	return true;
}

static qboolean Db_ReadGear (db_load_t *l)
{
	PGresult	*res;
	const char	*values[1];
	char		id[24];
	int			i, place;

	snprintf (id, sizeof(id), "%lld", l->row.id);
	values[0] = id;
	res = Db_Query ("SELECT place, kind, quality, affixes FROM soldier_gear WHERE soldier_id = $1", 1, values);
	if (!res)
		return false;
	for (i = 0; i < PQntuples (res); i++)
	{
		place = atoi (PQgetvalue (res, i, 0));
		if (place >= 0 && place < GEAR_PLACES)
			Gear_Read (&l->gear[place], PQgetvalue (res, i, 1), atoi (PQgetvalue (res, i, 2)), PQgetvalue (res, i, 3));
	}
	PQclear (res);
	return true;
}

// false if a query failed
static qboolean Db_ReadSoldier (db_load_t *l)
{
	const char	*values[4];
	char		id[24], session[24];
	PGresult	*res;
	qboolean	ok;

	values[0] = l->key;
	values[1] = l->password;
	res = Db_Query ("SELECT id, credits, seconds_played, "
		"CASE WHEN $2::text = '' THEN false ELSE password_hash = crypt($2::text, password_hash) END, session, revision "
		"FROM soldiers WHERE key = $1", 2, values);
	if (!res)
		return false;

	if (!PQntuples (res))
	{
		PQclear (res);
		if (!l->password[0] || !l->may_create)
		{
			l->result = l->password[0] ? STORE_MANY : STORE_FREE;
			return true;
		}
		values[1] = l->name;
		values[2] = l->password;
		snprintf (session, sizeof(session), "%lld", l->row.session);
		values[3] = session;
		res = Db_Query ("INSERT INTO soldiers (key, name, password_hash, session) "
			"VALUES ($1, $2, crypt($3::text, gen_salt('bf', 8)), $4) RETURNING id", 4, values);
		if (!res)
			return false;
		l->row.id = atoll (PQgetvalue (res, 0, 0));
		l->row.base_session = l->row.session;
		l->result = STORE_NEW;
		PQclear (res);
		return true;
	}

	ok = (PQgetvalue (res, 0, 3)[0] == 't');
	l->row.id = atoll (PQgetvalue (res, 0, 0));
	l->row.base_session = atoll (PQgetvalue (res, 0, 4));
	l->row.base_revision = atoll (PQgetvalue (res, 0, 5));
	l->credits = atoi (PQgetvalue (res, 0, 1));
	l->seconds = atoi (PQgetvalue (res, 0, 2));
	PQclear (res);
	if (!ok)
	{
		l->result = l->password[0] ? STORE_WRONG : STORE_LOCKED;
		return true;
	}

	snprintf (id, sizeof(id), "%lld", l->row.id);
	values[0] = id;
	values[1] = l->name;
	if (!Db_Run ("UPDATE soldiers SET name = $2, last_seen = now() WHERE id = $1", 2, values) || !Db_ReadClasses (l) ||
		!Db_ReadGear (l))
		return false;
	l->result = STORE_LOADED;
	return true;
}

static void Db_Read (db_load_t *l)
{
	db_save_t	*s;
	int			i;

	l->result = STORE_ERROR;

	// twice: a connection that was idle when the database restarted fails the first time
	for (i = 0; i < 2; i++)
	{
		if (!db && ((!i && Db_Now () < db_retry) || !Db_Connect ()))
			return;

		// he left a moment ago and his progress is not there yet
		pthread_mutex_lock (&db_mutex);
		s = db_writing = Saves_Take (l->key);
		pthread_mutex_unlock (&db_mutex);

		if ((!s || Db_Write (s)) && Db_ReadSoldier (l))
			return;
		memset (l->mos, 0, sizeof(l->mos));
		memset (l->gear, 0, sizeof(l->gear));
		if (db)
			return;
	}
}

// ---- the thread

static void *Db_Thread (void *unused)
{
	db_load_t	*l;
	db_save_t	*s;

	Db_Connect ();

	pthread_mutex_lock (&db_mutex);
	while (1)
	{
		if (db_load)
		{
			l = db_load;
			db_load = NULL;
			pthread_mutex_unlock (&db_mutex);
			Db_Read (l);
			pthread_mutex_lock (&db_mutex);
			explicit_bzero (l->password, sizeof(l->password));
			if (l->abandoned)
				free (l);
			else
			{
				l->done = true;
				pthread_cond_signal (&db_answer);
			}
			continue;
		}

		if (db_closing)
		{
			if (!db_saves || Db_Now () >= db_closing || (db_down && db_safe))
				break;
			if (db_retry > Db_Now () + 200)
				db_retry = Db_Now () + 200;
		}

		if (!db && Db_Now () < db_retry)
			Db_Sleep (&db_work, db_retry);
		else if (!db)
		{
			pthread_mutex_unlock (&db_mutex);
			Db_Connect ();
			pthread_mutex_lock (&db_mutex);
		}
		else if ((s = Saves_Take (NULL)) != NULL)
		{
			db_writing = s;
			pthread_mutex_unlock (&db_mutex);
			Db_Write (s);
			pthread_mutex_lock (&db_mutex);
		}
		else
			Db_Sleep (&db_work, 0);
	}
	pthread_mutex_unlock (&db_mutex);

	Db_Close ();
	return NULL;
}

// ---- the game

static qboolean Db_Password (void)
{
	char	path[MAX_OSPATH], *text = getenv ("DDAY_DB_PASSWORD");
	FILE	*f;

	if (text && text[0])
	{
		Com_sprintf (db_config.password, sizeof(db_config.password), "%s", text);
		return true;
	}

	text = getenv ("DDAY_DB_PASSWORD_FILE");
	if (text && text[0])
		Com_sprintf (path, sizeof(path), "%s", text);
	else	// out of the folder of the mod: the clients download files from there
		Com_sprintf (path, sizeof(path), "%s/db_password", sys_basedir->string[0] ? sys_basedir->string : ".");

	f = fopen (path, "r");
	if (!f)
	{
		gi.dprintf ("Store: there is no password for the database: %s (%s)\n", path, strerror(errno));
		return false;
	}
	if (!fgets (db_config.password, sizeof(db_config.password), f))
		db_config.password[0] = 0;
	db_config.password[strcspn (db_config.password, "\r\n")] = 0;
	fclose (f);
	return true;
}

static qboolean Db_Start (void)
{
	pthread_condattr_t	attr;
	sigset_t			all, old;
	int					error;

	if (!Db_Password ())
		return false;

	Com_sprintf (db_config.spool, sizeof(db_config.spool), "%s/db_spool", sys_basedir->string[0] ? sys_basedir->string : ".");
	db_saves = NULL;
	db_writing = NULL;
	db_load = NULL;
	db_lookup = NULL;
	db_closing = 0;
	db_message_count = 0;
	db = NULL;
	db_down = false;
	db_safe = false;
	db_retry = 0;
	db_pause = 0;

	pthread_condattr_init (&attr);
	pthread_condattr_setclock (&attr, CLOCK_MONOTONIC);
	pthread_cond_init (&db_work, &attr);
	pthread_cond_init (&db_answer, &attr);
	pthread_condattr_destroy (&attr);
	Spool_Read ();

	// the signals are for the server, not for this thread
	sigfillset (&all);
	pthread_sigmask (SIG_SETMASK, &all, &old);
	error = pthread_create (&db_thread, NULL, Db_Thread, NULL);
	pthread_sigmask (SIG_SETMASK, &old, NULL);
	if (error)
		gi.dprintf ("Store: cannot create the thread (%s)\n", strerror(error));
	return !error;
}

static void Db_Stop (void)
{
	db_save_t	*s;
	sigset_t	old;

	Signals_Hold (&old);
	db_running = false;			// if a signal closes the server again when this ends, there is nothing left to do

	pthread_mutex_lock (&db_mutex);
	db_safe = Spool_WriteAll ();
	db_closing = Db_Now () + (db_safe ? DB_CLOSE_SAFE : DB_CLOSE_WAIT);
	pthread_cond_signal (&db_work);
	pthread_mutex_unlock (&db_mutex);
	pthread_join (db_thread, NULL);

	Db_PrintMessages ();
	while ((s = Saves_Take (NULL)) != NULL)
	{
		if (s->spooled)
			gi.dprintf ("Store: no database, what %s did waits in %s for the next start\n", s->key, db_config.spool);
		else
			gi.dprintf ("Store: no database, LOST what %s did since his last save\n", s->key);
		free (s);
	}
	// the conditions are not destroyed: that waits for whoever is waiting in them, and it is not needed
	explicit_bzero (&db_config, sizeof(db_config));
	Signals_Release (&old);
}

static void Db_Save (edict_t *ent, soldier_t *s)
{
	db_save_t	*save;
	sigset_t	old;

	if (!s->row.id)
		return;
	Signals_Hold (&old);
	save = calloc (1, sizeof(*save));
	if (!save)
	{
		Signals_Release (&old);
		return;
	}
	Com_sprintf (save->key, sizeof(save->key), "%s", s->key);
	s->row.revision++;
	save->row = s->row;
	save->credits = ent->client->pers.credits;
	save->seconds = Soldier_Seconds (s);
	memcpy (save->mos, s->mos, sizeof(save->mos));
	memcpy (save->gear, s->gear, sizeof(save->gear));
	if (db_config.debug)
		gi.dprintf ("Store: %s to save in frame %i, number %i\n", s->key, level.framenum, (int)s->row.revision);

	pthread_mutex_lock (&db_mutex);
	Saves_Put (save, true);
	pthread_cond_signal (&db_work);
	pthread_mutex_unlock (&db_mutex);
	Signals_Release (&old);
}

// ---- wrong passwords and new names

#define LIMIT_WRONG			5		// wrong passwords for a name from an address...
#define LIMIT_WRONG_ALL		20		// ...and for all the names together, for who tries one password with everybody
#define LIMIT_WRONG_TIME	60		// seconds without looking at the ones that come after
#define LIMIT_NEW_TIME		3600

typedef struct
{
	char	who[MAX_QPATH + 48];
	int		count;
	int		since;		// Soldier_Clock of the first one, or of the one that reached the limit
} limit_t;

#define LIMITS				256

static limit_t	limits_wrong[LIMITS], limits_new[LIMITS];

// by name and address and never by name alone: anybody could leave the owner of a name out. The one that is not there
// takes the place of the oldest
static limit_t *Limit_Find (limit_t *list, const char *what, const char *address)
{
	limit_t	*oldest = list;
	char	who[sizeof(list->who)];
	int		i;

	Com_sprintf (who, sizeof(who), "%s %s", what, address);
	for (i = 0; i < LIMITS; i++)
	{
		if (!strcmp (list[i].who, who))
			return &list[i];
		if (list[i].since < oldest->since)
			oldest = &list[i];
	}

	memset (oldest, 0, sizeof(*oldest));
	strcpy (oldest->who, who);
	oldest->since = Soldier_Clock ();
	return oldest;
}

static qboolean Limit_Reached (limit_t *list, const char *what, const char *address, int max, int seconds)
{
	limit_t	*l = Limit_Find (list, what, address);

	if (Soldier_Clock () - l->since >= seconds)
		l->count = 0;
	return l->count >= max;
}

static void Limit_Count (limit_t *list, const char *what, const char *address, int max)
{
	limit_t	*l = Limit_Find (list, what, address);

	l->count++;
	if (l->count == 1 || l->count == max)
		l->since = Soldier_Clock ();
}

static qboolean Limit_Passwords (const char *key, const char *address)
{
	return Limit_Reached (limits_wrong, key, address, LIMIT_WRONG, LIMIT_WRONG_TIME) ||
		Limit_Reached (limits_wrong, "*", address, LIMIT_WRONG_ALL, LIMIT_WRONG_TIME);
}

static qboolean Limit_New (const char *address)
{
	return new_soldiers->value > 0 && Limit_Reached (limits_new, "+", address, (int)new_soldiers->value, LIMIT_NEW_TIME);
}

static void Limit_Result (const char *key, const char *address, store_result_t result)
{
	if (result == STORE_WRONG)
	{
		Limit_Count (limits_wrong, key, address, LIMIT_WRONG);
		Limit_Count (limits_wrong, "*", address, LIMIT_WRONG_ALL);
	}
	else if (result == STORE_NEW)
		Limit_Count (limits_new, "+", address, (int)new_soldiers->value);
	else if (result == STORE_LOADED)
		Limit_Find (limits_wrong, key, address)->count = 0;
}

static store_result_t Db_LoadHeld (edict_t *ent, soldier_t *s, char *password, qboolean may_create)
{
	db_load_t		*l = calloc (1, sizeof(*l));
	store_result_t	result;
	long long		start = Db_Now (), now;
	char			*c;
	int				n;

	if (!l)
		return STORE_ERROR;

	Com_sprintf (l->key, sizeof(l->key), "%s", s->key);
	l->may_create = may_create;

	// a number nobody else has, for the saves of this visit
	if (getrandom (&l->row.session, sizeof(l->row.session), 0) != sizeof(l->row.session))
		l->row.session = ((long long)time (NULL) << 24) ^ rand ();
	l->row.session &= 0x7fffffffffffffffLL;
	l->row.session |= 1;		// never 0: that is the one of a soldier from before there were sessions

	// as it is seen in the game: the characters over 127 are the same ones in another colour
	for (c = ent->client->pers.netname, n = 0; *c && n < sizeof(l->name) - 1; c++)
		l->name[n++] = ((*c & 127) < 32 || (*c & 127) == 127) ? '.' : *c & 127;

	// the client sends bytes, the database only takes valid UTF-8
	for (c = password, n = 0; *c; c++)
	{
		if (*c & 128)
		{
			l->password[n++] = 0xc0 | ((byte)*c >> 6);
			l->password[n++] = 0x80 | (*c & 63);
		}
		else
			l->password[n++] = *c;
	}

	pthread_mutex_lock (&db_mutex);
	if (db_down)
	{
		pthread_mutex_unlock (&db_mutex);
		explicit_bzero (l->password, sizeof(l->password));
		free (l);
		return STORE_ERROR;
	}
	db_load = l;
	pthread_cond_signal (&db_work);
	while (!l->done)
	{
		now = Db_Now ();
		if (now >= start + DB_LOAD_WAIT || Signals_Waiting ())
			break;
		Db_Sleep (&db_answer, (now + 100 < start + DB_LOAD_WAIT) ? now + 100 : start + DB_LOAD_WAIT);
	}
	if (!l->done)
	{
		if (db_load == l)		// the thread did not even see it
		{
			db_load = NULL;
			explicit_bzero (l->password, sizeof(l->password));
			free (l);
		}
		else
			l->abandoned = true;
		pthread_mutex_unlock (&db_mutex);
		gi.dprintf ("Store: the database took too long to load %s\n", s->key);
		return STORE_ERROR;
	}
	pthread_mutex_unlock (&db_mutex);

	result = l->result;
	if (result == STORE_LOADED || result == STORE_NEW)
	{
		s->row = l->row;
		s->seconds = l->seconds;
		memcpy (s->mos, l->mos, sizeof(s->mos));
		memcpy (s->gear, l->gear, sizeof(s->gear));
		ent->client->pers.credits = l->credits;
	}
	free (l);
	if (db_config.debug)
		gi.dprintf ("Store: %s read in %i ms, result %i\n", s->key, (int)(Db_Now () - start), result);
	return result;
}

// a signal cannot close the server with the soldier half loaded: it would save that
static store_result_t Db_Load (edict_t *ent, soldier_t *s, char *password, qboolean may_create)
{
	sigset_t		old;
	store_result_t	result;

	Signals_Hold (&old);
	result = Db_LoadHeld (ent, s, password, may_create);
	Signals_Release (&old);
	return result;
}

#endif

/*
======================================================================
INTERFACE
======================================================================
*/

void Store_Init (void)
{
	cvar_t	*host = gi.cvar ("db_host", "", 0);

	memset (passwords, 0, sizeof(passwords));
	use_db = (host->string[0] != 0);
	if (!use_db)
	{
		gi.dprintf ("Store: no db_host, the progress goes to text files and without passwords\n");
		return;
	}

#ifdef STORE_PG
	Com_sprintf (db_config.host, sizeof(db_config.host), "%s", host->string);
	Com_sprintf (db_config.port, sizeof(db_config.port), "%s", gi.cvar ("db_port", "5432", 0)->string);
	Com_sprintf (db_config.name, sizeof(db_config.name), "%s", gi.cvar ("db_name", "dday", 0)->string);
	Com_sprintf (db_config.user, sizeof(db_config.user), "%s", gi.cvar ("db_user", "dday", 0)->string);
	db_config.debug = (gi.cvar ("db_debug", "0", 0)->value != 0);	// says how long each save and load takes
	new_soldiers = gi.cvar ("new_soldiers", "5", 0);
	db_running = Db_Start ();
#else
	gi.dprintf ("Store: this library was built without PostgreSQL, so db_host is of no use: everybody plays as a guest\n");
#endif
}

void Store_Shutdown (void)
{
#ifdef STORE_PG
	if (db_running)
		Db_Stop ();
	db_running = false;
#endif
}

void Store_RunFrame (void)
{
#ifdef STORE_PG
	if (db_running)
		Db_PrintMessages ();
#endif
}

void Store_Save (edict_t *ent, soldier_t *s)
{
	if (!use_db)
		File_Save (ent, s);
#ifdef STORE_PG
	else if (db_running)
		Db_Save (ent, s);
#endif
}

qboolean Store_Passwords (void)
{
	return use_db;
}

// the password goes from the userinfo to here and nowhere else: neither the engine (dumpuser) nor the rest of the
// game see it. connecting: somebody new in this slot
void Store_Userinfo (edict_t *ent, char *userinfo, qboolean connecting)
{
	char	*password = passwords[ent - g_edicts - 1];
	char	*pair, *value, *next;
	int		len;

	if (connecting)
	{
		memset (password, 0, PASSWORD_SIZE);
		value = addresses[ent - g_edicts - 1];
		Com_sprintf (value, sizeof(addresses[0]), "%s", Info_ValueForKey (userinfo, "ip"));	// the engine sets it
		value[strcspn (value, ":")] = 0;
	}

	for (pair = userinfo; *pair == '\\'; pair = next)
	{
		value = strchr (pair + 1, '\\');
		if (!value)
			return;
		value++;
		next = value + strcspn (value, "\\");

		if (value - pair - 2 != strlen (PASSWORD_KEY) || strncmp (pair + 1, PASSWORD_KEY, strlen (PASSWORD_KEY)))
			continue;

		len = next - value;
		if (len > PASSWORD_SIZE - 1)
			len = PASSWORD_SIZE - 1;
		memcpy (password, value, len);
		password[len] = 0;

		len = strlen (next);
		memmove (pair, next, len);
		memset (pair + len, 0, next - pair);
		next = pair;
	}
}

store_result_t Store_Load (edict_t *ent, soldier_t *s)
{
	char			*password = passwords[ent - g_edicts - 1];
	char			*address = addresses[ent - g_edicts - 1];
	char			*name = ent->client->pers.netname;
	store_result_t	result = STORE_ERROR;
	qboolean		limited = false, ours = Panel_HasClient (ent);		// our client has a page for the password, and keeps it

	s->since = Soldier_Clock ();
	if (!use_db)
		return File_Load (ent, s);

#ifdef STORE_PG
	limited = password[0] && Limit_Passwords (s->key, address);
	if (limited)
		result = STORE_WRONG;
	else if (db_running)
	{
		result = Db_Load (ent, s, password, !Limit_New (address));
		Limit_Result (s->key, address, result);
	}
#endif
	memset (password, 0, PASSWORD_SIZE);

	switch (result)
	{
	case STORE_NEW:
		safe_cprintf (ent, PRINT_HIGH, "Soldier \"%s\" created: from now on this name needs your password.\n%s", name,
			ours ? "" : "Keep the line \"set " PASSWORD_KEY "\" in your autoexec.cfg.\n");
		break;
	case STORE_FREE:
		if (ours)
		{
			safe_cprintf (ent, PRINT_HIGH, "You play as a GUEST: your progress will NOT be saved.\n"
				"The name \"%s\" is free. To make it yours: ESC, Soldier, and write a password.\n", name);
			break;
		}
		safe_cprintf (ent, PRINT_HIGH, "You play as a GUEST: your progress will NOT be saved.\n"
			"The name \"%s\" is free. To make it yours, type in the console:\n"
			"  set " PASSWORD_KEY " \"a password\" u\n  reconnect\n"
			"and put the first line in your autoexec.cfg too. Only letters and numbers.\n", name);
		break;
	case STORE_LOCKED:
		if (ours)
		{
			safe_cprintf (ent, PRINT_HIGH, "You play as a GUEST: your progress will NOT be saved.\n"
				"The name \"%s\" belongs to somebody. If it is you: ESC, Soldier, and write your password.\n"
				"If not, choose another name there.\n", name);
			break;
		}
		safe_cprintf (ent, PRINT_HIGH, "You play as a GUEST: your progress will NOT be saved.\n"
			"The name \"%s\" belongs to somebody. If it is you, type in the console:\n"
			"  set " PASSWORD_KEY " \"your password\" u\n  reconnect\nIf not, choose another name.\n", name);
		break;
	case STORE_MANY:
		gi.dprintf ("Store: %s cannot make the new name %s yet\n", address, name);
		safe_cprintf (ent, PRINT_HIGH, "You play as a GUEST: your progress will NOT be saved.\n"
			"Too many new names came from your address. Come back later to make \"%s\" yours.\n", name);
		break;
	case STORE_WRONG:
		gi.dprintf ("Store: %s for the name %s from %s\n", limited ? "too many wrong passwords" : "wrong password", name, address);
		if (limited)
		{
			safe_cprintf (ent, PRINT_HIGH, "You play as a GUEST: your progress will NOT be saved.\n"
				"There were too many WRONG PASSWORDS from your address.\nWait a minute and type \"reconnect\".\n");
			break;
		}
		safe_cprintf (ent, PRINT_HIGH, "WRONG PASSWORD for the name \"%s\".\n"
			"You play as a GUEST: your progress will NOT be saved.\n%s", name, ours ?
			"To write it again: ESC, Soldier.\n" :
			"Type in the console:\n  set " PASSWORD_KEY " \"your password\" u\n  reconnect\n");
		break;
	default:
		break;
	}
	return result;
}

// somebody who types the password without "set": it cannot end as a message for everybody
void Cmd_SoldierPassword_f (edict_t *ent)
{
	safe_cprintf (ent, PRINT_HIGH, "Type it with \"set\":\n  set " PASSWORD_KEY " \"your password\" u\n  reconnect\n");
}
