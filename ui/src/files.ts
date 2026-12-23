// What the overlays share about files (SPEC §4.6, §5.5): reading one that was chosen in the page or
// dropped, and its name in a notice.
import type { Host } from './bridge';

export const MAX_FILE_BYTES = 1 << 20;  // §4.6: a larger file is malformed

// Reads a patch or bank file and loads it (F-13). With the status `loaded` the result follows as the
// notice `req`.
export async function loadFile(send: Host['send'], f: File): Promise<{ status: string; req: number }> {
  const req = Math.floor(Math.random() * 1e9);
  let text = '';
  if (f.size > MAX_FILE_BYTES) {
    await send({ t: 'fileError' });
    return { status: 'malformed', req };
  }
  try {
    text = await f.text();
  } catch {
    await send({ t: 'fileError' });
    return { status: 'unreadable', req };
  }
  const r = await send({ t: 'loadFile', name: f.name, text, req });
  return { status: String(r?.status ?? 'malformed'), req };
}

// File names longer than 40 characters are shortened in the middle (§5.5).
export function shorten(name: string): string {
  const chars = [...name];
  if (chars.length <= 40) return name;
  return chars.slice(0, 20).join('') + '…' + chars.slice(chars.length - 19).join('');
}
