// AC-M5.2: the preset operations of both hosts over a stand-in for the core (R-M5).
import { describe, expect, it } from 'vitest';
import { midiPresets, type ChosenMidiFile } from './presets';

type Msg = Record<string, unknown>;

function setup(replies: Record<string, Msg | null>, activeName = 'Mine') {
  const asked: Msg[] = [];
  const sent: Msg[] = [];
  const exported: string[][] = [];
  const io = {
    request: async (m: Msg) => (asked.push(m), replies[String(m.op)] ?? null),
    send: async (m: Msg) => (sent.push(m), replies.send ?? {}),
    chooseFile: async () => null as ChosenMidiFile | null,
    saveExport: async (name: string, text: string) => {
      exported.push([name, text]);
      return { name } as { name: string } | { error: string } | null;
    },
    activeName: () => activeName,
  };
  return { io, asked, sent, exported, presets: midiPresets(io) };
}

describe('AC-M5.2 host: map presets', () => {
  it('saving names the active map, but only after the preset is stored', async () => {
    const ok = setup({ save: { name: 'My Oxygen' } });
    expect(await ok.presets.save(' My Oxygen')).toEqual({ name: 'My Oxygen' });
    expect(ok.asked).toEqual([{ t: 'midiPresets', op: 'save', name: ' My Oxygen', replace: false }]);
    expect(ok.sent).toEqual([{ t: 'midiMapName', name: 'My Oxygen' }]);
    for (const failure of [{ error: 'exists', name: 'X' }, { error: 'storage', detail: '/p' }]) {
      const bad = setup({ save: failure });
      expect(await bad.presets.save('x', true)).toEqual(failure);
      expect(bad.sent).toEqual([]);
    }
  });
  it('loading sends the preset to the core and reports a refusal', async () => {
    const get = { name: 'A', text: '{}' };
    const ok = setup({ get, send: { status: 'loaded' } });
    expect(await ok.presets.load('a')).toEqual({ name: 'A' });
    expect(ok.sent).toEqual([{ t: 'midiMapLoad', text: '{}' }]);
    expect(await setup({ get, send: { status: 'busy' } }).presets.load('a')).toEqual({ error: 'busy' });
    const gone = setup({ get: { error: 'missing' } });
    expect(await gone.presets.load('a')).toEqual({ error: 'missing' });
    expect(gone.sent).toEqual([]);
  });
  it('renaming a preset renames an active map of that name only', async () => {
    const rename = { name: 'B', from: 'A' };
    const same = setup({ rename }, 'a');
    expect(await same.presets.rename('A', 'B')).toEqual({ name: 'B' });
    expect(same.sent).toEqual([{ t: 'midiMapName', name: 'B' }]);
    const other = setup({ rename }, 'C');
    await other.presets.rename('A', 'B');
    expect(other.sent).toEqual([]);
  });
  it('a refused import returns the file, so it can be repeated without the dialog', async () => {
    const s = setup({ import: { error: 'exists', name: 'X' } });
    const file = new File(['{"x":1}'], 'x.vsx8midi');
    const source = { file: 'x.vsx8midi', text: '{"x":1}' };
    expect(await s.presets.import(file)).toEqual({ error: 'exists', name: 'X', file: 'x.vsx8midi', source });
    await s.presets.import(source, { replace: true });
    await s.presets.import(source, { as: 'Y' });
    expect(s.asked.map(({ name, replace }) => [name, replace])).toEqual([[undefined, false], [undefined, true], ['Y', false]]);
    expect(s.sent).toEqual([]);  // the active map stays
  });
  it('a cancelled, too large or unreadable file is not imported', async () => {
    const s = setup({ import: { name: 'X' } });
    expect(await s.presets.import()).toBeNull();
    expect(await s.presets.import(new File([' '.repeat((1 << 20) + 1)], 'big.vsx8midi')))
      .toEqual({ file: 'big.vsx8midi', error: 'malformed' });
    const broken = new File([''], 'b.vsx8midi');
    broken.text = () => Promise.reject(new Error('gone'));
    expect(await s.presets.import(broken)).toEqual({ file: 'b.vsx8midi', error: 'unreadable' });
    expect(s.asked).toEqual([]);
  });
  it('exporting writes the file; a failed write names the path; Cancel is null', async () => {
    const s = setup({ export: { file: 'A.vsx8midi', text: 't' } });
    expect(await s.presets.export('A')).toEqual({ file: 'A.vsx8midi' });
    expect(s.exported).toEqual([['A.vsx8midi', 't']]);
    s.io.saveExport = async () => ({ error: '/nope' });
    expect(await s.presets.export()).toEqual({ error: 'storage', detail: '/nope' });
    s.io.saveExport = async () => null;
    expect(await s.presets.export()).toBeNull();
  });
  it('a list without storage still has the factory presets', async () => {
    const factory = { name: 'VSX-8 classic', factory: true, map: {} };
    expect(await setup({ list: { presets: [factory] } }).presets.list()).toEqual({ presets: [factory] });
    expect(await setup({ list: { presets: [factory], error: 'storage', detail: '/p' } }).presets.list())
      .toEqual({ presets: [factory], failure: { error: 'storage', detail: '/p' } });
    expect((await setup({ list: null }).presets.list()).failure?.error).toBe('storage');
  });
});
