/*
product.h -- who this client is

Everything that carries the name of the mod reads it from here: the window's title, the console,
the main menu, the exe's description, the version the servers see. To change the name, change
MOD_NAME. q2.rc includes this file too: only plain #defines of strings and numbers.
*/

#ifndef __PRODUCT_H
#define __PRODUCT_H

#define MOD_NAME			"KINGS OF NORMANDY"		// chosen by the owner on 2026-12-24
#define MOD_VERSION			"0.1.1"
#define MOD_VERSION_RC		0,1,1,0					// the same, for the exe
#define MOD_TAGLINE			"PvP on the front line"

// the folder with the game's files, its config.cfg and its screenshots
#define MOD_GAMEDIR			"dday"

// the servers a new player sees, separated by spaces. servers.txt in the game's folder, when it is
// there, takes their place (one address a line), and the player adds his own (cvar cl_servers)
#define MOD_SERVERS			"34.0.63.141:27950"

// what the game is told (userinfo dday_client, read only): the panels it can send, docs/PANELES.md
#define MOD_CLIENT			"6"			// 2: the pieces s and v, and the command soldier; 3: the piece k; 4: the piece I; 5: the word dhud; 6: the piece H

#endif
