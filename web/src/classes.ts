/* The nine classes, as in the game (health and passives: src/p_talents.c) */

export const LEVEL_MAX = 20;

export interface SoldierClass {
  id: string;
  name: string;
  /** the German one, as in the pictures (each nation has its own) */
  weapon: string;
  /** what it does better from the first minute: [english, spanish] */
  perk: [string, string];
  image: string;
}

const images = import.meta.glob<string>("./assets/classes/*.jpg", { eager: true, import: "default" });

const make = (id: string, name: string, weapon: string, en: string, es: string): SoldierClass => ({
  id,
  name,
  weapon,
  perk: [en, es],
  image: images[`./assets/classes/${id}.jpg`],
});

export const CLASSES: SoldierClass[] = [
  make("infantry", "Infantry", "Mauser 98k", "Reloads 12% faster", "Recarga 12% más rápido"),
  make("officer", "Officer", "MP40", "15% more precise without aiming", "15% más preciso sin apuntar"),
  make("light_gunner", "Light Gunner", "MP43", "Slows whoever he hits", "Frena al que le pega"),
  make("heavy_gunner", "Heavy Gunner", "MG42", "Takes 12% less from bullets", "Las balas le quitan 12% menos"),
  make("sniper", "Sniper", "Mauser 98k", "One shot, one kill. Quiet steps", "Un tiro, una baja. Pasos silenciosos"),
  make("airborne", "Airborne", "MP43", "One of every three hits bleeds", "Uno de cada tres tiros deja sangrando"),
  make("engineer", "Engineer", "Panzerschreck", "Lays traps almost twice as often", "Pone trampas casi el doble de seguido"),
  make("medic", "Medic", "Browning Hi-Power", "Heals himself all the time", "Se cura solo todo el tiempo"),
  make("flamethrower", "Flamethrower", "Flamethrower", "Flames that reach 50% further", "Fuego que llega 50% más lejos"),
];

const byId = new Map(CLASSES.map((c) => [c.id, c]));

export const classById = (id: string) => byId.get(id);
/** a class this page does not know yet keeps its id as the name */
export const className = (id: string) => byId.get(id)?.name ?? id;
