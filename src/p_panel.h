// The menus with the mouse of our own client (p_panel.c). What travels is in docs/PANELES.md.

#ifndef __P_PANEL_H__
#define __P_PANEL_H__

typedef enum
{
	PANEL_SOLDIER, PANEL_CLASS, PANEL_SKILLS, PANEL_WEAPON, PANEL_TALENTS, PANEL_GEAR, PANEL_TEAM, PANEL_VOTE, PANEL_HELP, PANEL_DEATH, PANEL_TABS,
	PANEL_LAST			// the one he had open the last time
} panel_tab_t;

typedef enum { PANEL_KEY_NEXT, PANEL_KEY_PREV, PANEL_KEY_USE, PANEL_KEY_DROP } panel_key_t;

qboolean Panel_Open (edict_t *ent, panel_tab_t tab);	// false: he has not our client, so he gets the menu of text
qboolean Panel_Toggle (edict_t *ent, panel_tab_t tab);	// a key of his: true if it was open there, and closes it
qboolean Panel_IsOpen (edict_t *ent);
qboolean Panel_HasClient (edict_t *ent);		// he plays with our client
qboolean Panel_HasHud (edict_t *ent);			// and it draws the bars of health and stamina
void Panel_Skin (edict_t *ent, const char *skin);	// how the others see him: "usa/class_medic"
void Panel_Look (edict_t *ent, char *skin, int skin_size, char *hands, int hands_size);	// that, and what he has in his hands
qboolean Panel_OpenDeath (edict_t *ent);		// what killed him. It does not make him wait, unless he does something with it
qboolean Panel_Passing (edict_t *ent);			// it is open like that: he comes in, and it closes
qboolean Panel_JustDied (edict_t *ent);
void Panel_Reopen (edict_t *ent);				// as it was, after PutClientInServer
void Panel_Closed (edict_t *ent);				// only from PMenu_Close
void Panel_Key (edict_t *ent, panel_key_t key);
void Panel_RunFrame (void);
void Cmd_PanelClick_f (edict_t *ent);			// pclick <id> <element> <part>
void Cmd_PanelHover_f (edict_t *ent);			// phover <id> <element>
void Panel_Print (edict_t *ent);				// sv panel: for the tests

#endif
