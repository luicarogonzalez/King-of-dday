-- Progress of the soldiers (src/p_store.c). PostgreSQL 15 and 16.
-- scripts/setup-db.ps1 applies this file in one transaction. It can be applied again at any time: it never deletes.
--
-- For a change on a database already in use: add another block at the end of this file, as the one of version 2,
-- and raise DB_SCHEMA in p_store.c when the game cannot run without it.

CREATE EXTENSION IF NOT EXISTS pgcrypto;

CREATE TABLE IF NOT EXISTS schema_version (
	version		integer PRIMARY KEY,
	applied		timestamptz NOT NULL DEFAULT now(),
	note		text NOT NULL
);

CREATE TABLE IF NOT EXISTS soldiers (
	id				bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
	-- the name he came in with, in lower case; what is not a letter or a number, as _xx (Soldier_Key in p_soldier.c)
	key				text NOT NULL UNIQUE CHECK (key ~ '^[a-z0-9_]{1,63}$'),
	name			text NOT NULL CHECK (length(name) BETWEEN 1 AND 32),
	-- never empty: only a bcrypt hash of pgcrypto fits
	password_hash	text NOT NULL CHECK (password_hash ~ '^\$2[abxy]\$[0-9]{2}\$.{53}$'),
	credits			integer NOT NULL DEFAULT 0 CHECK (credits >= 0),
	seconds_played	bigint NOT NULL DEFAULT 0 CHECK (seconds_played >= 0),
	created			timestamptz NOT NULL DEFAULT now(),
	last_seen		timestamptz NOT NULL DEFAULT now()
);

-- progress in each class. class: the ids of class_ids in p_store.c
CREATE TABLE IF NOT EXISTS soldier_classes (
	soldier_id	bigint NOT NULL REFERENCES soldiers ON DELETE CASCADE,
	class		text NOT NULL CHECK (class ~ '^[a-z0-9_]{1,32}$'),
	level		integer NOT NULL DEFAULT 0 CHECK (level BETWEEN 0 AND 1000),
	xp			integer NOT NULL DEFAULT 0 CHECK (xp >= 0),
	kills		integer NOT NULL DEFAULT 0 CHECK (kills >= 0),
	deaths		integer NOT NULL DEFAULT 0 CHECK (deaths >= 0),
	PRIMARY KEY (soldier_id, class)
);

-- points spent, one row each. id: the string of the tables of the game (skill_info, upgrade_info, talent_info).
-- The game only touches the ids it knows, so a rank that a build does not have is still here for the next one
CREATE TABLE IF NOT EXISTS soldier_ranks (
	soldier_id	bigint NOT NULL,
	class		text NOT NULL,
	kind		text NOT NULL CHECK (kind IN ('skill', 'upgrade', 'talent')),
	id			text NOT NULL CHECK (id ~ '^[a-z0-9_]{1,32}$'),
	rank		integer NOT NULL CHECK (rank BETWEEN 1 AND 1000),
	PRIMARY KEY (soldier_id, class, kind, id),
	FOREIGN KEY (soldier_id, class) REFERENCES soldier_classes ON DELETE CASCADE
);

-- for a web page or a menu: without keys or passwords
CREATE OR REPLACE VIEW ranking_classes AS
SELECT rank() OVER (PARTITION BY c.class ORDER BY c.level DESC, c.xp DESC, c.kills DESC) AS place, c.class, s.name,
	c.level, c.xp, c.kills, c.deaths, round(c.kills::numeric / greatest(c.deaths, 1), 2) AS kd, s.last_seen
FROM soldier_classes c JOIN soldiers s ON s.id = c.soldier_id;

CREATE OR REPLACE VIEW ranking AS
SELECT rank() OVER (ORDER BY sum(c.level) DESC, sum(c.kills) DESC) AS place, s.name, sum(c.level) AS levels,
	(array_agg(c.class ORDER BY c.level DESC, c.xp DESC))[1] AS best_class, max(c.level) AS best_level,
	sum(c.kills) AS kills, sum(c.deaths) AS deaths,
	round(sum(c.kills)::numeric / greatest(sum(c.deaths), 1), 2) AS kd, s.credits, s.seconds_played, s.last_seen
FROM soldiers s JOIN soldier_classes c ON c.soldier_id = s.id
GROUP BY s.id;

-- the role of the game: reads and writes the progress, cannot delete soldiers or change the tables
DO $$ BEGIN
	IF NOT EXISTS (SELECT FROM pg_roles WHERE rolname = 'dday') THEN
		CREATE ROLE dday LOGIN;
	END IF;
END $$;
GRANT SELECT ON schema_version, soldiers, soldier_classes, soldier_ranks, ranking, ranking_classes TO dday;
GRANT INSERT, UPDATE ON soldiers, soldier_classes, soldier_ranks TO dday;
GRANT DELETE ON soldier_ranks TO dday;

-- the role of the web page: it reads the two views and nothing else. Without a password it cannot come in; whoever installs
-- the database gives it one
DO $$ BEGIN
	IF NOT EXISTS (SELECT FROM pg_roles WHERE rolname = 'dday_web') THEN
		CREATE ROLE dday_web LOGIN CONNECTION LIMIT 25;
	END IF;
END $$;
GRANT SELECT ON ranking, ranking_classes TO dday_web;

INSERT INTO schema_version (version, note) VALUES (1, 'soldiers, classes, ranks') ON CONFLICT DO NOTHING;

-- session: a random number of each visit of a soldier to a server; revision: the saves of that visit, 1, 2, 3...
-- A save only goes over the one it comes from: an old one (the file of a server that closed without database, or a
-- second server) never replaces a newer one
DO $$ BEGIN
	IF NOT EXISTS (SELECT FROM schema_version WHERE version = 2) THEN
		ALTER TABLE soldiers ADD COLUMN session bigint NOT NULL DEFAULT 0,
			ADD COLUMN revision bigint NOT NULL DEFAULT 0 CHECK (revision >= 0);
		INSERT INTO schema_version (version, note) VALUES (2, 'session and revision of the last save');
	END IF;
END $$;

-- what he wears and his backpack (p_gear.c). place: 0 to 4 what he wears, one for each kind; from 5 the backpack.
-- affixes: "damage 5 headshot 33". The game writes all the places of a soldier each time
DO $$ BEGIN
	IF NOT EXISTS (SELECT FROM schema_version WHERE version = 3) THEN
		CREATE TABLE soldier_gear (
			soldier_id	bigint NOT NULL REFERENCES soldiers ON DELETE CASCADE,
			place		integer NOT NULL CHECK (place BETWEEN 0 AND 999),
			kind		text NOT NULL CHECK (kind ~ '^[a-z0-9_]{1,32}$'),
			quality		integer NOT NULL CHECK (quality BETWEEN 1 AND 100),
			affixes		text NOT NULL CHECK (affixes ~ '^([a-z0-9_]+ [0-9]+( |$))*$' AND length(affixes) <= 200),
			PRIMARY KEY (soldier_id, place)
		);
		GRANT SELECT, INSERT, UPDATE, DELETE ON soldier_gear TO dday;
		INSERT INTO schema_version (version, note) VALUES (3, 'gear');
	END IF;
END $$;
