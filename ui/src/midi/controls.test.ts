// R-M3: the panel's controls and the core's 95 assignable controls are the same set.
import { describe, expect, it } from 'vitest';
import fs from 'node:fs';
import path from 'node:path';
import { SECTIONS } from '../layout';
import { controlKey, controlOfKey } from './controls';

// The keys in the order of their numbers, read from the core's table (AC-M3.1 pins it).
function coreKeys(): string[] {
  const src = fs.readFileSync(path.resolve(__dirname, '../../../core/panel/controls.cpp'), 'utf8');
  const table = src.match(/kControlKeys\[CTL_COUNT\] = \{([\s\S]*?)\};/)![1].replace(/\/\/.*/g, '');
  return [...table.matchAll(/"([^"]*)"/g)].map((m) => m[1]);
}
const operable = SECTIONS.flatMap((s) => s.controls).filter((c) => !['display', 'text'].includes(c.kind));

describe('R-M3 panel controls and control keys', () => {
  it('maps the 95 assignable controls one to one onto the core\'s keys', () => {
    const keys = operable.map((c) => controlKey(c.id)).filter(Boolean);
    expect(keys.length).toBe(95);
    expect([...keys].sort()).toEqual(coreKeys().slice(1).sort());
    for (const c of operable) if (controlKey(c.id)) expect(controlOfKey(controlKey(c.id))).toBe(c);
  });

  it('gives each patch field, performance control and button the key of its own number', () => {
    const core = coreKeys();
    const perf: Record<string, string> = {
      volume: 'volume', balance: 'balance', arpRate: 'arp_rate', arpClock: 'arp_clock', tune: 'tune',
      bendVco1Sw: 'bend_vco1_sw', bendVco2Sw: 'bend_vco2_sw', bendVcfSw: 'bend_vcf_sw', modVcoSw: 'mod_vco_sw',
      modVcfSw: 'mod_vcf_sw', bendVco: 'bend_vco', bendVcf: 'bend_vcf', modVco: 'mod_vco', modVcf: 'mod_vcf',
      modRise: 'mod_rise', portaTime: 'porta_time', portaMode: 'porta_mode',
    };
    for (const c of operable) {
      const b = c.binding;
      if (b?.k === 'byte' || b?.k === 'switch') expect(controlKey(c.id), c.id).toBe(core[1 + b.f]);
      else if (b) expect(controlKey(c.id), c.id).toBe(perf[b.key]);
      else if (c.btn !== undefined) expect(controlKey(c.id), c.id).toBe(core[58 + c.btn] ?? '');
    }
    expect([controlKey('pad'), controlKey('lever')]).toEqual(['pad', 'lever']);
  });

  it('leaves out exactly BANK, SETTINGS, the TAPE MEMORY buttons and MIDI itself', () => {
    expect(operable.filter((c) => !controlKey(c.id)).map((c) => c.id))
      .toEqual(['tapeSave', 'tapeVerify', 'tapeLoad', 'bank', 'settings', 'midi']);
  });

  it('the names that the status line shows are unique', () => {
    expect(new Set(operable.map((c) => c.aria)).size).toBe(operable.length);
  });
});
