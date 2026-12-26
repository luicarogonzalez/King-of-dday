export const number = (n: number) => n.toLocaleString("en-US");

/** 5000 seconds: "1h 23m" */
export function played(seconds: number): string {
  const minutes = Math.floor(seconds / 60);
  if (minutes < 60) return `${minutes}m`;
  const hours = Math.floor(minutes / 60);
  if (hours >= 24) return `${Math.floor(hours / 24)}d ${hours % 24}h`;
  return minutes % 60 ? `${hours}h ${minutes % 60}m` : `${hours}h`;
}
