// Prints a plan that plays the minigames it is given, by their overlays, and takes ten shots of each: what the
// Widescreen column of docs/minigames.md is read from.
//   node tools/wide_plan.mjs 0x01 0x30 > plan.txt
// N64Recomp-browser's tools/frame_dump.mjs plays it on the Linux build, through tools/remote_frame_dump.sh, at the
// widest window the column speaks of, 32:9 (the shots are <overlay>-<seconds>.png):
//   tools/remote_frame_dump.sh <game dir> MarioParty2Recompiled marioparty2.n64.us.1.0 <rom> plan.txt <out> \
//     --window 1704x480 --no-dump
// Computer players play all four. The log's peek before each shot gives the overlay the game was on: a short minigame's
// later shots can be of the scene after it. Where the picture ends short, N is twice the distance from the window's
// middle to that end, over the window's height. A scene that patches/widescreen.c holds at 4:3 or caps shows no more
// than that: to see where its picture ends, take it off its list in a build to look at.
//
// Each minigame is opened as a board opens it, by its instructions screen (0x5F, or 0x60 from number 30 on): a new
// save's way out of Mario Land goes there instead of a board, and from then on each minigame's way out does
// (patches/survey.c).
import fs from 'node:fs';

const { sections } = JSON.parse(fs.readFileSync(new URL('shader_plan.json', import.meta.url), 'utf8'));
// A minigame's overlay, its number and its players' sides, from the sections that record its shaders.
const minigames = sections.flatMap((s) => {
  const found = [];
  let open = null;
  for (const step of s.steps.map(String)) {
    open = step.match(/minigame\(\S+ (0x\w+), \[([\d, ]+)\]/) ?? open;
    const plays = step.match(/^need,.*=== (0x\w+)/);
    if (!open || !plays) continue;
    found.push({ overlay: +plays[1], number: +open[1], sides: open[2].split(',').map(Number) });
    open = null;
  }
  return found;
});

const picked = process.argv.slice(2).map((arg) => {
  const minigame = minigames.find((m) => m.overlay === Number(arg));
  const known = minigames.map((m) => hex(m.overlay)).join(' ');
  if (!minigame) throw new Error(`${arg}: no minigame's overlay. They are: ${known}`);
  return minigame;
});
if (!picked.length) throw new Error('usage: node tools/wide_plan.mjs <overlay>... > plan.txt');

function hex(n) { return '0x' + (n >>> 0).toString(16).toUpperCase().padStart(2, '0'); }

// The overlay the game is on.
const OVERLAY = '0x800FA63C';
const ALL_COMPUTERS = 0x8000000F;
const sidesWord = (m) => m.sides.reduce((word, side) => word * 256 + side, 0);
const plan = ['0 find survey 0x4D505254,0x53525659 90'];
let t = 0.5;
const line = (text) => plan.push(`${t.toFixed(2)} ${text}`);
const until = (overlay, seconds, key, every) =>
  line(`until ${OVERLAY} 0xFFFFFFFF ${hex(overlay)} ${seconds} ${key} 150 ${every}`);
// Word 8 is what asks, so it is written last.
const survey = (words) => {
  const offsets = Object.keys(words).map(Number).sort((a, b) => (a === 8) - (b === 8) || a - b);
  for (const at of offsets) line(`poke survey+${hex(at)} ${hex(words[at])}`);
};
// The next minigame is asked for early in this one, whose way out takes it, however soon it ends.
const shots = (m, next) => {
  const start = t;
  for (const seconds of [1, 2, 4, 6, 9, 12, 16, 20, 25, 30]) {
    t = start + seconds;
    line(`peek ${OVERLAY}`);
    line(`shot ${hex(m.overlay)}-${String(seconds).padStart(2, '0')}`);
    if (seconds === 4 && next) ask(next, -1);
  }
  t += 0.5;
};
const ask = (m, from) => survey({
  0x0C: from, 0x10: m.number < 30 ? 0x5F : 0x60, 0x14: 0, 0x18: 0x94, 0x28: sidesWord(m), 0x2C: ALL_COMPUTERS,
  0x30: m.number, 0x34: -1, 0x08: 1,
});

until(0x5B, 150, 'Enter', 2.5);
t += 3;
picked.forEach((m, i) => {
  if (i === 0) ask(m, 0x4C);
  until(m.overlay, 400, 'Space', 1.5);
  shots(m, picked[i + 1]);
});
line('end');
console.log(plan.join('\n'));
