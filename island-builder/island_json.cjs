// Dumps the Isla Neón layout (from the website's deterministic generator) as JSON for the builder.
'use strict';
const fs = require('fs'), path = require('path'), vm = require('vm');
const SRC = path.join(__dirname, '..', '..', 'isla-neon', 'public', 'js', 'island.js');
const ctx = { window: {}, Math, Set, Map, Uint8Array, Int16Array, Float32Array, Infinity };
vm.createContext(ctx);
vm.runInContext(fs.readFileSync(SRC, 'utf8'), ctx);
const W = ctx.window.ISLAND.generate();
const out = {
  N: W.N, T: W.T, tiles: Array.from(W.tiles),
  roads: W.roads.edges.map(e => ({ kind: e.kind, name: e.name, pts: e.pts })),
  buildings: W.buildings, houses: W.houses, villa: W.villa, palms: W.palms, bushes: W.bushes,
  ramps: W.ramps, pier: W.pier, runway: W.runway, volcano: W.VOLCANO, roundabout: W.ROUNDABOUT,
  lookout: W.LOOKOUT, spawn: W.spawn, city: W.city, center: W.center, cassettes: W.cassettes,
};
fs.writeFileSync(path.join(__dirname, 'island.json'), JSON.stringify(out));
console.log('ok', out.roads.length, 'roads', out.buildings.length, 'buildings', out.houses.length, 'houses', out.palms.length, 'palms');
