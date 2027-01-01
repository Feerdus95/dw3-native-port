/* Writes tools/test_rebalance.inc and tools/test_rebalance_game.inc from the simulator's engine, which is where the rebalance was
   weighed (docs/simulador/src, outside this repository):

       node native/tools/test_rebalance_gen.js <docs/simulador/src> [<out folder>]

   The first is the technique table of the "Rebalance" set, alone and with the elements' rule (DW3.techPresets, DW3.techFor); the
   second, what the engine's formulas give with the "Port default" and the "Rebalance" rules: a turn's wait, a physical hit's
   chance in 128, and the damage of a magic and of a physical hit without an element. tools/test_rebalance.c and
   tools/test_rebalance_game.c hold the port's C to them. Run again when the engine's preset changes. */
const fs = require('fs'), path = require('path'), vm = require('vm');
const src = process.argv[2], out = process.argv[3] || __dirname;
const ctx = {console}; ctx.globalThis = ctx; vm.createContext(ctx);
for (const f of ['data.js', 'engine.js']) vm.runInContext(fs.readFileSync(path.join(src, f), 'utf8'), ctx);
const DW3 = ctx.DW3, I = DW3._internal;
const sets = [DW3.preset('port'), DW3.preset('rebalance')];
const withElements = r => Object.assign({}, r, {extra_elements: true});

/* the techniques: name, then mp, power, element, element power and effect chance as the port has them, with the rebalance, and
   with the rebalance and the elements */
const edits = DW3.techPresets[0].edits, ids = Object.keys(edits).map(Number);
/* the preset's Double Shot is its damage as one hit; the port's hits twice, each of the power */
ids.forEach(id => { if (DW3.techFor(id, sets[0]).name === 'Double Shot') edits[id] = Object.assign({}, edits[id], {power: edits[id].power / 2}); });
const row = t => [t.mp, t.power, t.element, t.elementPower, t.effectChance].join(', ');
const was = {}; ids.forEach(id => { was[id] = DW3.techFor(id, sets[0]); });
DW3.applyTechEdits(edits);
let text = ids.map(id => `{"${was[id].name}", {${row(was[id])}}, {${row(DW3.techFor(id, sets[1]))}}, {${row(DW3.techFor(id, withElements(sets[1])))}}},`).join('\n') + '\n';
DW3.resetTechs();
fs.writeFileSync(path.join(out, 'test_rebalance.inc'), text);

const mods = {accuracy: 0, crit: 0, evasion: 0, weaponFamilies: [], element: 0, elementPower: 0, tcrit: 0, triple: false, damageCut: 0};
const fighter = (s, level) => ({s, res: [100, 100, 100, 100, 100, 100, 100], L: level, fam: 0, m: mods, k: 16, sres: [0, 0, 0, 0, 0]});
const SPEEDS = [1, 20, 45, 60, 80, 100, 120, 150, 200, 300, 450, 999], lines = [];
sets.forEach((r, set) => {
  const rules = I.fillRules(r);
  /* D: the set, the side's speed, the other's, the wait */
  SPEEDS.forEach(own => SPEEDS.forEach(other => lines.push(`D(${set}, ${own}, ${other}, ${I.anaDelay(own, other, rules)})`)));
  /* H: the set, the side (0 the player), the technique's accuracy, the user's speed and level, the target's, the chance in 128 */
  [0, 1].forEach(side => [90, 127].forEach(acc => [[100, 100], [130, 100], [100, 163], [400, 60], [60, 400], [215, 200]].forEach(([a, d]) => [[30, 30], [20, 45], [50, 31]].forEach(([la, ld]) => {
    const p = I.anaHit(side === 0, fighter([100, 100, 100, 100, a], la), fighter([100, 100, 100, 100, d], ld), {icon: 2, accuracy: acc, effect: 1}, rules);
    lines.push(`H(${set}, ${side}, ${acc}, ${a}, ${la}, ${d}, ${ld}, ${Math.round(p * 128)})`);
  }))));
  /* M and P: the set, the side, the power, the user's spirit (strength) and the target's spirit (defense), the damage */
  [0, 1].forEach(side => [120, 300, 640].forEach(power => [[100, 100], [150, 100], [100, 150], [333, 100], [100, 333], [80, 79], [999, 40], [40, 999]].forEach(([a, d]) => {
    const tech = {power, hits: 1, accuracy: 127, element: 1, elementPower: 0, family: 1, effect: 1, effectChance: 0, effectPower: 0, script: 6};
    const m = I.anaTech(side === 0, fighter([100, 100, a, 100, 100], 30), fighter([100, 100, d, 100, 100], 30), Object.assign({icon: 3}, tech), rules);
    const p = I.anaTech(side === 0, fighter([a, 100, 100, 100, 100], 30), fighter([100, d, 100, 100, 100], 30), Object.assign({icon: 2}, tech), rules);
    lines.push(`M(${set}, ${side}, ${power}, ${a}, ${d}, ${Math.floor(m.damage)})`, `P(${set}, ${side}, ${power}, ${a}, ${d}, ${Math.floor(p.damage)})`);
  })));
});
fs.writeFileSync(path.join(out, 'test_rebalance_game.inc'), lines.join('\n') + '\n');
console.log(ids.length + ' techniques, ' + lines.length + ' cases');
