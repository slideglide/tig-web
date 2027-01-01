const SCREEN_WIDTH = 480;
const SCREEN_HEIGHT = 320;
const IMAGE_SCALE = 2;
const SIMULATION_FPS = 60;
const MAX_CATCH_UP_FRAMES = 5;
const SAVE_KEY = 'tig-save';

const canvas = document.querySelector('canvas');
const context = canvas.getContext('2d');
const repoLink = document.querySelector('a');

let game;
let scale, left, top;

function resize() {
  canvas.width = canvas.clientWidth * devicePixelRatio;
  canvas.height = canvas.clientHeight * devicePixelRatio;

  scale = Math.min(canvas.width / SCREEN_WIDTH, canvas.height / SCREEN_HEIGHT);
  left = (canvas.width - SCREEN_WIDTH * scale) / 2;
  top = (canvas.height - SCREEN_HEIGHT * scale) / 2;

  game?.set_view(left / scale, top / scale);
}

addEventListener('resize', resize);
resize();

async function loadImage(name) {
  const image = new Image();
  image.src = `assets/${name}.png`;
  await image.decode();

  return [name, {
    image,
    fillsWindow: /^(background|blackrect)/.test(name),
    clipped: !/^((menu|flag|deleteflag)button|practicemodeheader)/.test(name),
  }];
}

const imageList = await fetch('images.txt');
const imageNames = (await imageList.text()).trim().split(/\s+/);
const images = new Map(await Promise.all(imageNames.map(loadImage)));

await document.fonts.load('26px akashi');

if (navigator.audioSession) navigator.audioSession.type = 'playback';

for (const action of ['play', 'pause', 'stop']) {
  navigator.mediaSession?.setActionHandler(action, () => {});
}

const audioContext = new AudioContext();

async function loadSound(file) {
  const response = await fetch(`assets/${file}`);
  return audioContext.decodeAudioData(await response.arrayBuffer());
}

function loadTrack(name) {
  const audio = new Audio(`assets/${name}.mp3`);
  audio.preload = 'auto';
  return audio;
}

const sounds = await Promise.all([
  'boop.wav',
  'explosion.wav',
  'fireworks.mp3',
  'medal.mp3',
].map(loadSound));

const tracks = [
  'menutrack',
  'soundtrack',
  'soundtrack2',
  'soundtrack3',
  'soundtrack4',
  'practicetrack',
].map(loadTrack);

let currentTrack = null;
let musicPaused = false;

const playAudio = audio => audio.play().catch(() => {});

function unlockAudio() {
  audioContext.resume();
  if (currentTrack?.paused && !currentTrack.ended && !musicPaused) playAudio(currentTrack);
}

const clamp = (value, min, max) => Math.max(min, Math.min(max, value));
const hexColor = rgb => '#' + rgb.toString(16).padStart(6, '0');
const canvasX = x => left + x * scale;
const canvasY = y => top + (SCREEN_HEIGHT - y) * scale;

function drawAt(x, y, degrees, alpha, paint, clipped = true) {
  context.save();

  if (clipped) {
    const clipLeft = Math.round(left);
    const clipTop = Math.round(top);
    const clipRight = Math.round(left + SCREEN_WIDTH * scale);
    const clipBottom = Math.round(top + SCREEN_HEIGHT * scale);

    context.beginPath();
    context.rect(clipLeft, clipTop, clipRight - clipLeft, clipBottom - clipTop);
    context.clip();
  }

  context.globalAlpha = clamp(alpha, 0, 255) / 255;
  context.translate(canvasX(x), canvasY(y));
  context.rotate(degrees * Math.PI / 180);
  context.scale(scale / IMAGE_SCALE, scale / IMAGE_SCALE);

  paint();
  context.restore();
}

function readString(pointer) {
  const memory = new Uint8Array(game.memory.buffer);
  return new TextDecoder().decode(memory.subarray(pointer, memory.indexOf(0, pointer)));
}

const spritesByPointer = new Map();

function spriteAt(pointer) {
  let sprite = spritesByPointer.get(pointer);
  if (sprite) return sprite;

  const name = readString(pointer);
  sprite = images.get(name);
  if (!sprite) throw new Error(`Unknown image: ${name}`);

  spritesByPointer.set(pointer, sprite);
  return sprite;
}

const saveData = () => new Int32Array(game.memory.buffer, game.save_ptr(), game.save_len());

function fillWindow(image, alpha) {
  const cover = Math.max(canvas.width / image.width, canvas.height / image.height);
  const width = image.width * cover;
  const height = image.height * cover;

  context.save();
  context.globalAlpha = clamp(alpha, 0, 255) / 255;
  context.drawImage(image, (canvas.width - width) / 2, (canvas.height - height) / 2, width, height);
  context.restore();
}

const imports = {
  image_width: pointer => spriteAt(pointer).image.width,
  image_height: pointer => spriteAt(pointer).image.height,

  draw(pointer, x, y, alpha, degrees, scaleX, scaleY) {
    const { image, fillsWindow, clipped } = spriteAt(pointer);
    if (fillsWindow) return fillWindow(image, alpha);

    drawAt(x, y, degrees, alpha, () => {
      context.scale(scaleX, scaleY);
      context.drawImage(image, -image.width / 2, -image.height / 2);
    }, clipped);
  },

  rect(x, y, halfWidth, halfHeight, degrees, rgb, alpha) {
    drawAt(x, y, degrees, alpha, () => {
      context.fillStyle = hexColor(rgb);
      context.fillRect(-halfWidth, -halfHeight, halfWidth * 2, halfHeight * 2);
    });
  },

  text(pointer, value, x, y, size) {
    const message = readString(pointer).replace('%d', value).replace('%%', '%');

    context.font = `${size * scale}px akashi`;
    context.textAlign = 'center';
    context.textBaseline = 'middle';
    context.fillStyle = '#fff';
    context.fillText(message, canvasX(x), canvasY(y));
  },

  sound(id) {
    const source = audioContext.createBufferSource();
    source.buffer = sounds[id];
    source.connect(audioContext.destination);
    source.start();
  },

  music(id, loop) {
    currentTrack?.pause();
    currentTrack = tracks[id] ?? null;
    musicPaused = false;

    if (!currentTrack) return;

    currentTrack.loop = !!loop;
    currentTrack.currentTime = 0;
    playAudio(currentTrack);
  },

  music_pause(paused) {
    musicPaused = !!paused;
    if (!currentTrack) return;

    if (paused) currentTrack.pause();
    else playAudio(currentTrack);
  },

  music_volume(volume) {
    if (currentTrack) currentTrack.volume = clamp(volume, 0, 1);
  },

  save() {
    try {
      localStorage.setItem(SAVE_KEY, JSON.stringify([...saveData()]));
    } catch { }
  },
};

const { instance } = await WebAssembly.instantiateStreaming(fetch('game.wasm'), { env: imports });
game = instance.exports;

try {
  const stored = JSON.parse(localStorage.getItem(SAVE_KEY));
  if (Array.isArray(stored) && stored.length <= game.save_len()) saveData().set(stored);
} catch { }

game._initialize();
game.init(Date.now() >>> 0);
resize();

const JUMP_KEYS = ['Space', 'ArrowUp'];
const COMMAND_KEYS = { KeyP: 0, Escape: 0, KeyX: 1, KeyC: 2 };

const heldJumps = new Set();

function holdJump(source, held) {
  if (held) heldJumps.add(source);
  else if (!heldJumps.delete(source)) return;
  game.press(heldJumps.size ? 1 : 0);
}

function gamePosition(event) {
  const bounds = canvas.getBoundingClientRect();
  return [
    ((event.clientX - bounds.left) * devicePixelRatio - left) / scale,
    SCREEN_HEIGHT - ((event.clientY - bounds.top) * devicePixelRatio - top) / scale,
  ];
}

let activePointer;

canvas.onpointerdown = event => {
  activePointer = event.pointerId;
  canvas.setPointerCapture(event.pointerId);

  const shouldJump = game.touch_down(...gamePosition(event));
  if (shouldJump) holdJump(event.pointerId, true);
};

canvas.onpointermove = event => {
  if (event.pointerId === activePointer) game.touch_move(...gamePosition(event));
};

canvas.onpointerup = canvas.onpointercancel = event => {
  if (event.pointerId === activePointer) game.touch_up();
  holdJump(event.pointerId, false);
};

canvas.addEventListener('touchstart', event => event.preventDefault(), { passive: false });

onkeydown = event => {
  if (event.repeat) return;

  if (JUMP_KEYS.includes(event.code)) {
    event.preventDefault();
    holdJump(event.code, true);
  } else if (event.code in COMMAND_KEYS) {
    game.key(COMMAND_KEYS[event.code]);
  }
};

onkeyup = event => holdJump(event.code, false);

onblur = () => {
  heldJumps.clear();
  game.press(0);
  game.blur();
};

addEventListener('pointerup', unlockAudio);
addEventListener('keydown', unlockAudio);

document.onvisibilitychange = () => {
  if (document.hidden) game.blur();
};

let previousTime = performance.now();
let framesOwed = 0;

function loop(now) {
  let elapsed = (now - previousTime) * SIMULATION_FPS / 1000;
  const whole = Math.round(elapsed);
  if (whole && Math.abs(elapsed - whole) < 0.1) elapsed = whole;

  framesOwed = Math.min(framesOwed + elapsed, MAX_CATCH_UP_FRAMES);
  previousTime = now;

  const stepped = framesOwed >= 1;
  for (; framesOwed >= 1; framesOwed--) game.update();

  const unlocked = game.unlocked_fps();
  if (stepped || unlocked) {
    context.clearRect(0, 0, canvas.width, canvas.height);
    game.render(unlocked ? 1 - framesOwed : 0);
  }

  const linkAlpha = game.link_alpha();
  repoLink.hidden = !linkAlpha;
  repoLink.style.opacity = linkAlpha / 255;

  requestAnimationFrame(loop);
}

requestAnimationFrame(loop);
