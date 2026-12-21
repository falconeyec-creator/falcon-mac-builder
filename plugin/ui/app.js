import { StudioAudioEngine } from './audioEngine.js';
import { SVG_ICONS } from './icons.js';

const isNativePlugin = Boolean(window.__JUCE__ && window.__JUCE__.backend);
const sendNative = (cmd, data = {}) => {
  if (isNativePlugin) {
    window.__JUCE__.backend.emitEvent('uiCmd', { cmd, ...data });
  }
};

const rawAudioEngine = new StudioAudioEngine();
const audio = isNativePlugin ? {
  fxDetail: rawAudioEngine.fxDetail,
  busFx: rawAudioEngine.busFx,
  mods: rawAudioEngine.mods,
  keyRoot: -1,
  speedIndex: 1,
  bufferCache: rawAudioEngine.bufferCache,
  getOrCreateFallbackBuffer: (i) => rawAudioEngine.getOrCreateFallbackBuffer(i),
  decodeWavBase64: (k, b) => rawAudioEngine.decodeWavBase64(k, b),
  triggerSlot(slot, _slots, vel = 0.9) {
    if (!slot) return;
    sendNative('padOn', { slot: slot.slotIndex, vel });
  },
  stopSlot(slotIdx) { sendNative('padOff', { slot: slotIdx }); },
  stopAll() { sendNative('stopAll'); },
  setMacros(m) { sendNative('setMacros', m); },
  setFXDetail(fx) {
    Object.assign(this.fxDetail, fx);
    sendNative('setFxDetail', fx);
  },
  setBusFX(bus) {
    Object.assign(this.busFx, bus);
    sendNative('setBusFx', bus);
  },
  onModifiersUpdated() { sendNative('setModifiers', this.mods); },
  setMasterGain(gainDb) { sendNative('setMasterGain', { gainDb }); },
  getActiveSlotMask: () => (state.nativeRt
    ? { lo: (state.nativeRt.activeMaskLo ?? state.nativeRt.activeMask ?? 0) >>> 0, hi: (state.nativeRt.activeMaskHi ?? 0) >>> 0 }
    : { lo: 0, hi: 0 }),
  getSlotPlayheads: () => (state.nativeRt ? state.nativeRt.playheads : new Array(36).fill(0)),
  getMeters: () => (state.nativeRt
    ? { l: state.nativeRt.meterL, r: state.nativeRt.meterR, bars: state.nativeRt.bars }
    : { l: 0, r: 0, bars: new Array(16).fill(0) })
} : rawAudioEngine;

const api = window.panchathuryaStudio || {
  getEnvironmentInfo: async () => ({
    rootDir: '', vst3TemplateAvailable: true, vst3TemplatePath: 'Native Embedded Engine',
    demoWavsDir: '', defaultStagePath: '/stage_bg.png', defaultExportDir: ''
  }),
  pickWavFiles: async () => { sendNative('pickSlotWav', { slot: state.selectedSlot }); return []; },
  pickWavFolder: async () => { sendNative('importFolder'); return null; },
  pickStageImage: async () => { sendNative('pickStageBg'); return ''; },
  scanWavFolder: async () => [],
  readFileBase64: async () => '',
  saveProjectJson: async () => { sendNative('savePack'); return null; },
  loadProjectJson: async () => { sendNative('loadPack'); return null; },
  launchStandalone: async () => ({ ok: false }),
  pickExportFolder: async () => null,
  exportPlugin: async () => ({}),
  openFolder: async () => false,
  onExportLog: () => {}
};

const NOTE_NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
const DEFAULT_SLOT_NAMES = [
  'Horanawa Alap', 'Flute Phrase 1', 'Veena Motif', 'Sitar Drone',
  'Kandyan Chant', 'Low Folk Pad', 'Flute Phrase 2', 'Temple Bell Loop',
  'Esraj Melody', 'Bansuri Call', 'Santoor Shimmer', 'Conch Drone',
  'Geta Bera Loop', 'Yak Bera Pulse', 'Dawula Groove', 'Thammattama Roll',
  'Udakkiya Sync', 'Rabana Ensemble', 'Thalampata 4/4', 'Full Pancha Kit',
  'Magul Bera 4/4', 'Devol Rhythm', 'Lowland Groove', 'Perahera Cadence',
  'Geta Bera Thon', 'Geta Bera Jhi', 'Dawula Hit', 'Thammattama Rim',
  'Udakkiya Slap', 'Thalampata Ting', 'Hakgediya Conch', 'Yak Bera Flam',
  'Bera Bass Boom', 'Hand Clap Accent', 'Temple Gong', 'Stick Click'
];

const CATEGORIES = [
  'Song Starter Series',
  'Panchathurya Classics',
  'Temple & Perahera',
  'All Presets',
  'My Favourites',
  'User Presets'
];

function hydrateSvgIcons() {
  document.querySelectorAll('[data-icon]').forEach((el) => {
    const key = el.dataset.icon;
    if (SVG_ICONS[key]) el.innerHTML = SVG_ICONS[key];
  });
}

function defaultMidiForSlot(i) {
  return 48 + i;
}

function midiToName(m) {
  return NOTE_NAMES[m % 12] + (Math.floor(m / 12) - 2);
}

function spacedTitle(str) {
  return str.toUpperCase().split('').map((ch) => (ch === ' ' ? '\u00A0\u00A0' : ch)).join(' ');
}

const TIME_SIGNATURES = {
  '4/4':  { steps: 16, beats: [0, 4, 8, 12] },
  '3/4':  { steps: 12, beats: [0, 4, 8] },
  '2/4':  { steps: 8,  beats: [0, 4] },
  '5/4':  { steps: 20, beats: [0, 4, 8, 12, 16] },
  '6/4':  { steps: 24, beats: [0, 4, 8, 12, 16, 20] },
  '7/4':  { steps: 28, beats: [0, 4, 8, 12, 16, 20, 24] },
  '3/8':  { steps: 6,  beats: [0, 2, 4] },
  '5/8':  { steps: 10, beats: [0, 4] },
  '6/8':  { steps: 12, beats: [0, 6] },
  '7/8':  { steps: 14, beats: [0, 4, 8] },
  '9/8':  { steps: 18, beats: [0, 6, 12] },
  '10/8': { steps: 20, beats: [0, 4, 10, 14] },
  '11/8': { steps: 22, beats: [0, 6, 12, 18] },
  '12/8': { steps: 24, beats: [0, 6, 12, 18] },
  '13/8': { steps: 26, beats: [0, 6, 12, 18, 22] },
  '14/8': { steps: 28, beats: [0, 6, 14, 20] },
  '15/8': { steps: 30, beats: [0, 6, 12, 18, 24] },
  '16/8': { steps: 32, beats: [0, 8, 16, 24] },
  '2/2':  { steps: 8,  beats: [0, 4] },
  '4/2':  { steps: 16, beats: [0, 4, 8, 12] },
  '6/16': { steps: 6,  beats: [0, 3] },
  '12/16':{ steps: 12, beats: [0, 3, 6, 9] }
};

function createThalaPattern(style = 0) {
  if (style === 1) {
    return {
      rateDivision: 1, swing: 0.08, timeSignature: '6/8', stepCount: 12,
      lanes: [
        { targetSlot: 31, muted: false, solo: false, steps: [2,0,0,1,0,0,2,0,1,0,0,0] },
        { targetSlot: 26, muted: false, solo: false, steps: [0,1,0,0,1,0,0,1,0,1,0,0] },
        { targetSlot: 28, muted: false, solo: false, steps: [0,0,1,0,0,1,0,0,1,0,1,0] },
        { targetSlot: 29, muted: false, solo: false, steps: [2,0,0,1,0,0,2,0,0,1,0,0] }
      ]
    };
  }
  if (style === 2) {
    return {
      rateDivision: 1, swing: 0.05, timeSignature: '4/4', stepCount: 16,
      lanes: [
        { targetSlot: 27, muted: false, solo: false, steps: [2,0,1,0,2,0,1,1,2,0,1,0,2,1,2,0] },
        { targetSlot: 26, muted: false, solo: false, steps: [2,0,0,0,2,0,0,0,2,0,0,0,2,0,1,0] },
        { targetSlot: 29, muted: false, solo: false, steps: [1,0,1,0,1,0,1,0,1,0,1,0,1,0,1,0] },
        { targetSlot: 30, muted: false, solo: false, steps: [2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0] }
      ]
    };
  }
  return {
    rateDivision: 1, swing: 0.08, timeSignature: '4/4', stepCount: 16,
    lanes: [
      { targetSlot: 24, muted: false, solo: false, steps: [2,0,0,0,1,0,1,0,2,0,0,1,1,0,2,0] },
      { targetSlot: 25, muted: false, solo: false, steps: [0,0,1,0,0,1,0,0,0,0,1,0,0,1,0,1] },
      { targetSlot: 27, muted: false, solo: false, steps: [0,1,0,1,0,0,1,0,0,1,0,0,1,0,0,1] },
      { targetSlot: 29, muted: false, solo: false, steps: [2,0,0,0,2,0,0,0,2,0,0,0,2,0,0,0] }
    ]
  };
}

function createBlankSlot(i, instrument = 'Temple Ensemble', variation = 'Loops') {
  return {
    slotIndex: i,
    name: `Empty ${midiToName(defaultMidiForSlot(i))}`,
    instrument,
    variation: variation || 'Loops',
    sourceFilePath: '',
    cacheKey: '',
    midiNote: defaultMidiForSlot(i),
    rootMidiNote: 60,
    originalBpm: 120,
    isLoop: variation !== 'Oneshot',
    isPitched: true,
    reverse: false,
    gainDb: 0,
    pan: 0,
    tuneSemitones: 0,
    startNorm: 0,
    endNorm: 1,
    attackMs: 2,
    releaseMs: 140,
    loCutHz: 20,
    cutoffHz: 20000,
    resonance: 0.7,
    filterMode: 0,
    chokeGroup: 0,
    slotSpeed: 1.0
  };
}

function createBlankPreset(idx = 1, instrument = 'Geta Bera', variation = 'Loops', customTitle = '', _bpm = 120) {
  const slots = Array.from({ length: 36 }, (_, i) => createBlankSlot(i, instrument, variation));
  return {
    id: `preset_${Date.now()}_${idx}`,
    name: customTitle || `${instrument} - ${variation}`,
    instrument,
    variation,
    category: 'User Presets',
    favorite: false,
    keyRoot: -1,
    keyScale: 0,
    speedIndex: 1,
    lofi: 0.08,
    transient: 0.35,
    width: 0.55,
    reverb: 0.38,
    sequencer: createThalaPattern(0),
    slots
  };
}

function createDefaultPreset(idx = 1, category = 'Song Starter Series', instrument = 'Temple Ensemble', variation = 'Loops') {
  const slots = Array.from({ length: 36 }, (_, i) => ({
    ...createBlankSlot(i, instrument, variation || (i < 24 ? 'Loops' : 'Oneshot')),
    name: DEFAULT_SLOT_NAMES[i],
    variation: variation || (i < 24 ? 'Loops' : 'Oneshot'),
    isLoop: variation === 'Oneshot' ? false : (i < 24)
  }));

  return {
    id: `preset_${idx}`,
    name: idx === 1 ? 'PT - Temple Ensemble (120 A)' : `${instrument} - ${variation}`,
    instrument,
    variation,
    category,
    favorite: idx === 1,
    keyRoot: 9,
    keyScale: 0, // 0=Minor, 1=Major
    speedIndex: 1,
    lofi: 0.08,
    transient: 0.35,
    width: 0.55,
    reverb: 0.38,
    sequencer: createThalaPattern(0),
    slots
  };
}

const state = {
  pluginTitle: 'PANCHATHURYA v3',
  packTitle: 'PANCHATHURYA PACK',
  seqTitle: 'SRI LANKAN THALA ENGINE',
  author: 'Panchathurya Audio',
  version: '3.0.0',
  pluginCode: 'Pn3v',
  stageImagePath: '',
  projectFilePath: '',
  aboutNote: 'Authentic Sri Lankan Percussion & Folk VST Instrument crafted for producers worldwide.',
  credits: [
    { name: 'Panchathurya Audio', role: 'Producer & Sound Design' }
  ],
  awardTitle: 'Best Cultural Audio Innovation — 2020',
  awardDescription: 'Honored at the 2020 Music Technology & Heritage Showcase for authentic Sri Lankan percussion sampling.',
  awardImagePath: '',
  hasAwardImage: false,
  masterGainDb: 0,
  presets: [
    { ...createBlankPreset(1, 'Unassigned', 'Loops', 'Empty Studio — Add Instrument & WAVs'), isPlaceholder: true }
  ],
  activePresetIdx: 0,
  activeCategory: 'All Instruments',
  activeVariation: 'All',
  selectedSlot: 0,
  viewMode: 'stage', // 'stage' | 'edit' | 'fx' | 'settings' | 'seq'
  drawerTab: 'keys', // 'keys' | 'wavs'
  tempoMode: 'host', // 'host' | 'manual'
  falconProductId: 'panchathurya3',
  libraryFiles: [],
  seqPlaying: false,
  seqStep: -1,
  seqTimer: null,
  seqBpm: 120,
  savedThalaPatterns: (() => {
    try { return JSON.parse(localStorage.getItem('panchathurya3_saved_thala') || '[]'); } catch (_) { return []; }
  })(),
  midiAccess: null,
  midiConnectedName: '',
  keyTabScale: 0,
  customerLocked: false,
  falconLocked: false,
  nativeRt: { activeMask: 0, playheads: new Array(36).fill(0), meterL: 0, meterR: 0, bars: new Array(16).fill(0) },
  env: null
};

function currentPreset() {
  return state.presets[state.activePresetIdx] || state.presets[0];
}

let _toastTimer = null;
function showToast(msg, durationMs = 2600) {
  const el = document.getElementById('studioToast');
  if (!el) return;
  el.textContent = msg;
  el.classList.remove('hidden');
  if (_toastTimer) clearTimeout(_toastTimer);
  _toastTimer = setTimeout(() => el.classList.add('hidden'), durationMs);
}

function buildProjectPayload() {
  return {
    schemaVersion: 3,
    savedAt: new Date().toISOString(),
    pluginTitle: state.pluginTitle,
    packTitle: state.packTitle,
    seqTitle: state.seqTitle,
    author: state.author,
    version: state.version,
    pluginCode: state.pluginCode,
    stageImagePath: state.stageImagePath,
    aboutNote: state.aboutNote,
    credits: state.credits,
    awardTitle: state.awardTitle,
    awardDescription: state.awardDescription,
    awardImagePath: state.awardImagePath,
    masterGainDb: state.masterGainDb,
    presets: state.presets,
    activePresetIdx: state.activePresetIdx,
    seqBpm: state.seqBpm,
    tempoMode: state.tempoMode,
    savedThalaPatterns: state.savedThalaPatterns,
    falconProductId: state.falconProductId
  };
}

let _autosaveTimer = null;
function triggerAutoSave() {
  if (isNativePlugin || state.customerLocked || !api || typeof api.autosaveProject !== 'function') return;
  if (_autosaveTimer) clearTimeout(_autosaveTimer);
  _autosaveTimer = setTimeout(() => {
    try {
      api.autosaveProject(buildProjectPayload());
    } catch (_) {}
  }, 450);
}

async function saveProjectFlow(forcePrompt = false) {
  if (isNativePlugin) return;
  const payload = buildProjectPayload();
  const savedPath = (!forcePrompt && state.projectFilePath && api.saveProjectDirect)
    ? await api.saveProjectDirect(state.projectFilePath, payload)
    : await api.saveProjectJson(payload);
  if (savedPath) {
    state.projectFilePath = savedPath;
    triggerAutoSave();
    const shortName = savedPath.split(/[\\/]/).pop();
    showToast(`Project saved: ${shortName}`);
  }
}

async function restoreProjectData(loaded, silent = false) {
  if (!loaded || !Array.isArray(loaded.presets) || loaded.presets.length === 0) return false;
  state.pluginTitle = loaded.pluginTitle || state.pluginTitle;
  state.packTitle = loaded.packTitle || state.packTitle;
  state.seqTitle = loaded.seqTitle || state.seqTitle;
  state.author = loaded.author || state.author;
  state.version = loaded.version || state.version;
  state.pluginCode = loaded.pluginCode || state.pluginCode;
  state.stageImagePath = loaded.stageImagePath || state.stageImagePath || '';
  if (loaded.aboutNote !== undefined) state.aboutNote = String(loaded.aboutNote || '');
  if (Array.isArray(loaded.credits)) state.credits = loaded.credits;
  if (loaded.awardTitle !== undefined) state.awardTitle = String(loaded.awardTitle || '');
  if (loaded.awardDescription !== undefined) state.awardDescription = String(loaded.awardDescription || '');
  if (loaded.awardImagePath !== undefined) state.awardImagePath = String(loaded.awardImagePath || '');
  if (loaded.masterGainDb !== undefined) {
    state.masterGainDb = Number(loaded.masterGainDb || 0);
    audio.setMasterGain(state.masterGainDb);
  }
  if (loaded._openedFilePath) state.projectFilePath = loaded._openedFilePath;
  if (loaded.seqBpm) state.seqBpm = Number(loaded.seqBpm);
  if (loaded.tempoMode) state.tempoMode = loaded.tempoMode;
  if (Array.isArray(loaded.savedThalaPatterns)) {
    state.savedThalaPatterns = loaded.savedThalaPatterns;
    try { localStorage.setItem('panchathurya3_saved_thala', JSON.stringify(state.savedThalaPatterns)); } catch (_) {}
  }

  state.presets = loaded.presets.map((p, idx) => ({
    ...createBlankPreset(idx + 1, p.instrument || 'Temple Ensemble', p.variation || 'Loops', p.name),
    ...p,
    slots: Array.from({ length: 36 }, (_, si) => ({
      ...createBlankSlot(si, p.instrument || 'Temple Ensemble', p.variation || 'Loops'),
      ...((p.slots && p.slots[si]) || {})
    }))
  }));
  state.activePresetIdx = Math.max(0, Math.min(state.presets.length - 1, Number(loaded.activePresetIdx || 0)));

  if (state.stageImagePath) {
    const url = `url("file:///${state.stageImagePath.replace(/\\/g, '/')}")`;
    document.getElementById('stageBg').style.backgroundImage = url;
    document.getElementById('libPackThumb').style.backgroundImage = url;
  }

  for (const p of state.presets) {
    for (const s of p.slots) {
      if (s.sourceFilePath) {
        try {
          const b64 = await api.readFileBase64(s.sourceFilePath);
          s.cacheKey = `wav_${s.sourceFilePath}`;
          await audio.decodeWavBase64(s.cacheKey, b64);
        } catch (_) {}
      }
    }
  }

  syncDrawerInputsToPreset();
  refreshUI();
  if (!silent) showToast(`Project loaded (${state.presets.length} instrument banks)`);
  return true;
}

function syncDrawerInputsToPreset() {
  const p = currentPreset();
  if (!p) return;
  const di = document.getElementById('drawerInstInput');
  const dv = document.getElementById('drawerVarSelect');
  const ai = document.getElementById('authorInstInput');
  const av = document.getElementById('authorVarSelect');
  const val = p.isPlaceholder ? '' : (p.instrument || '');
  if (di) di.value = val;
  if (dv && p.variation) dv.value = p.variation;
  if (ai) ai.value = val;
  if (av && p.variation) av.value = p.variation;
}

function ensureInstrumentBank(typedInst, variation = 'Loops', forceNew = false, customTitle = '') {
  const inst = (typedInst || '').trim();
  const varName = (variation || currentPreset()?.variation || 'Loops').trim();
  const norm = (v) => (v || '').trim().toLowerCase();
  const cur = currentPreset();

  // If Studio started with empty placeholder and user hasn't loaded WAVs yet, convert it directly
  if (!forceNew && cur && cur.isPlaceholder && !cur.slots.some((s) => s && s.sourceFilePath)) {
    const targetInst = (inst && norm(inst) !== 'unassigned') ? inst : 'Geta Bera';
    cur.isPlaceholder = false;
    cur.instrument = targetInst;
    cur.variation = varName;
    cur.category = 'User Presets';
    cur.name = customTitle || `${targetInst} - ${varName}`;
    cur.slots.forEach((s, si) => {
      s.instrument = targetInst;
      s.variation = varName;
      s.isLoop = varName !== 'Oneshot';
      s.name = `Empty ${midiToName(defaultMidiForSlot(si))}`;
    });
    syncDrawerInputsToPreset();
    triggerAutoSave();
    refreshUI();
    return false;
  }

  if (!forceNew) {
    if (!inst) return false;
    if (norm(inst) === norm(cur.instrument) && norm(varName) === norm(cur.variation)) return false;

    const existingIdx = state.presets.findIndex((p) =>
      !p.isPlaceholder && norm(p.instrument) === norm(inst) && norm(p.variation) === norm(varName)
    );

    if (existingIdx >= 0) {
      audio.stopAll();
      state.activePresetIdx = existingIdx;
      state.selectedSlot = 0;
      state.activeCategory = state.presets[existingIdx].instrument;
      showToast(`Switched to ${state.presets[existingIdx].name} (previous bank kept)`);
      refreshUI();
      return true;
    }
  }

  const targetInst = (inst && norm(inst) !== 'unassigned') ? inst : (cur && !cur.isPlaceholder ? cur.instrument : 'Geta Bera');
  const baseTitle = customTitle || `${targetInst} - ${varName}`;
  let finalName = baseTitle;
  let dup = 2;
  while (state.presets.some((p) => !p.isPlaceholder && norm(p.name) === norm(finalName))) {
    finalName = `${baseTitle} #${dup++}`;
  }

  audio.stopAll();
  const newBank = createBlankPreset(state.presets.length + 1, targetInst, varName, finalName);
  newBank.isPlaceholder = false;
  if (state.presets.length === 1 && state.presets[0].isPlaceholder && !state.presets[0].slots.some((s) => s.sourceFilePath)) {
    state.presets[0] = newBank;
    state.activePresetIdx = 0;
  } else {
    state.presets.push(newBank);
    state.activePresetIdx = state.presets.length - 1;
  }
  state.selectedSlot = 0;
  state.activeCategory = targetInst;
  state.activeVariation = 'All';
  syncDrawerInputsToPreset();
  triggerAutoSave();
  showToast(`New blank instrument bank created: ${newBank.name}`);
  refreshUI();
  return true;
}

function detectMetadataFromFilename(name, slot) {
  const low = name.toLowerCase();
  const bpmMatch = low.match(/(?:^|[^0-9])(6\d|7\d|8\d|9\d|1\d\d|200)(?:bpm|[^0-9]|$)/i);
  if (bpmMatch) slot.originalBpm = Number(bpmMatch[1]);
  if (/(fill|roll|chalan|tihai)/i.test(low)) {
    slot.variation = 'Fills';
  } else if (/(loop|groove|phrase|alap|thala)/i.test(low)) {
    slot.isLoop = true;
    slot.variation = 'Loops';
  } else if (/(hit|shot|rim|slap|thon|flam)/i.test(low)) {
    slot.isLoop = false;
    slot.variation = 'Oneshot';
  } else {
    slot.variation = slot.isLoop ? 'Loops' : 'Oneshot';
  }

  if (/geta/i.test(low)) slot.instrument = 'Geta Bera';
  else if (/yak/i.test(low)) slot.instrument = 'Yak Bera';
  else if (/dawul/i.test(low)) slot.instrument = 'Dawula';
  else if (/thammatt/i.test(low)) slot.instrument = 'Thammattama';
  else if (/udakki/i.test(low)) slot.instrument = 'Udakkiya';
  else if (/rabana/i.test(low)) slot.instrument = 'Rabana';
  else if (/thalampata/i.test(low)) slot.instrument = 'Thalampata';
  else if (/horanawa/i.test(low)) slot.instrument = 'Horanawa';
  else if (/flute/i.test(low)) slot.instrument = 'Bansuri Flute';
  else if (/sitar/i.test(low)) slot.instrument = 'Sitar';
  else if (/veena/i.test(low)) slot.instrument = 'Veena';

  const keyMap = { c: 0, 'c#': 1, db: 1, d: 2, 'd#': 3, eb: 3, e: 4, f: 5, 'f#': 6, gb: 6, g: 7, 'g#': 8, ab: 8, a: 9, 'a#': 10, bb: 10, b: 11 };
  const tokens = low.split(/[\s_\-()[\].,]+/).filter(Boolean);
  for (let i = tokens.length - 1; i >= 0; i--) {
    let tok = tokens[i];
    if (tok.endsWith('maj') && tok.length > 3) tok = tok.slice(0, -3);
    else if (tok.endsWith('min') && tok.length > 3) tok = tok.slice(0, -3);
    else if (tok.endsWith('m') && tok.length >= 2 && tok.length <= 3) tok = tok.slice(0, -1);
    if (Object.prototype.hasOwnProperty.call(keyMap, tok)) {
      slot.rootMidiNote = 60 + keyMap[tok];
      break;
    }
  }
  slot.isPitched = true;
}

function polarToCartesian(cx, cy, r, angleDeg) {
  const rad = ((angleDeg - 90) * Math.PI) / 180;
  return { x: cx + r * Math.cos(rad), y: cy + r * Math.sin(rad) };
}
function describeArc(cx, cy, r, startAngle, endAngle) {
  const s = polarToCartesian(cx, cy, r, endAngle);
  const e = polarToCartesian(cx, cy, r, startAngle);
  const large = endAngle - startAngle <= 180 ? '0' : '1';
  return `M ${s.x} ${s.y} A ${r} ${r} 0 ${large} 0 ${e.x} ${e.y}`;
}

function renderKnobs() {
  const p = currentPreset();
  document.querySelectorAll('.macro-knob').forEach((el) => {
    const param = el.dataset.param;
    const val = Number(p[param] ?? 0);
    el.querySelector('.knob-track').setAttribute('d', describeArc(50, 50, 42, -135, 135));
    const endAng = -135 + val * 270;
    el.querySelector('.knob-arc').setAttribute('d', val > 0.005 ? describeArc(50, 50, 42, -135, endAng) : '');
    el.querySelector('.knob-val').textContent = `${Math.round(val * 100)}%`;
  });
  audio.setMacros({ lofi: p.lofi, transient: p.transient, width: p.width, reverb: p.reverb });
  renderAllRotaryKnobs();
}

function getRotaryValue(el) {
  if (el.dataset.fx) return audio.fxDetail[el.dataset.fx] ?? 0;
  if (el.dataset.bus) return audio.busFx[el.dataset.bus] ?? 0;
  if (el.dataset.slotprop) return currentPreset().slots[state.selectedSlot][el.dataset.slotprop] ?? 0;
  return 0;
}

function setRotaryValue(el, val) {
  if (el.dataset.fx) {
    const k = el.dataset.fx;
    audio.setFXDetail({ [k]: val });
    if (k === 'lofiBit' || k === 'lofiFreq') currentPreset().lofi = val;
    if (k === 'transAttack') currentPreset().transient = val;
    if (k === 'width') currentPreset().width = val;
    if (k === 'revMix') currentPreset().reverb = val;
    renderKnobs();
  } else if (el.dataset.bus) {
    audio.setBusFX({ [el.dataset.bus]: val });
    if (el.dataset.bus === 'revSize') audio.setFXDetail({ revSize: val });
    if (el.dataset.bus === 'revPreDelay') audio.setFXDetail({ revPreDelay: val });
    renderAllRotaryKnobs();
  } else if (el.dataset.slotprop) {
    currentPreset().slots[state.selectedSlot][el.dataset.slotprop] = val;
    sendNative('updateSlot', { slot: currentPreset().slots[state.selectedSlot] });
    renderAllRotaryKnobs();
  }
}

function formatRotaryVal(el, val) {
  const prop = el.dataset.slotprop;
  if (prop === 'gainDb') return `${val.toFixed(1)} dB`;
  if (prop === 'tuneSemitones') return `${val.toFixed(1)} st`;
  if (prop === 'cutoffHz' || prop === 'loCutHz') return val >= 1000 ? `${(val / 1000).toFixed(1)}k` : `${Math.round(val)} Hz`;
  if (prop === 'attackMs' || prop === 'releaseMs') return `${Math.round(val)} ms`;
  if (prop === 'pan' || prop === 'resonance') return val.toFixed(2);
  return `${Math.round(val * 100)}%`;
}

function drawFxVisualizers() {
  // 1. LoFi Transfer / Bit-Crush Curve
  const cvL = document.getElementById('cvLofi');
  if (cvL) {
    const c = cvL.getContext('2d'), W = cvL.width, H = cvL.height;
    c.clearRect(0, 0, W, H);
    c.strokeStyle = 'rgba(255,255,255,0.08)';
    c.beginPath(); c.moveTo(0, H / 2); c.lineTo(W, H / 2); c.stroke();
    const steps = Math.max(3, Math.round(28 - audio.fxDetail.lofiBit * 23));
    c.strokeStyle = '#ffd878'; c.lineWidth = 2;
    c.beginPath();
    for (let x = 0; x < W; x++) {
      const ph = (x / W) * Math.PI * 2;
      let y = Math.sin(ph) * (1 + (audio.fxDetail.lofiDrive || 0) * 1.2);
      y = Math.tanh(y);
      y = Math.round(y * steps) / steps;
      const py = H / 2 - y * (H * 0.38);
      if (x === 0) c.moveTo(x, py); else c.lineTo(x, py);
    }
    c.stroke();
  }

  // 2. Transient Attack/Sustain Envelope
  const cvT = document.getElementById('cvTrans');
  if (cvT) {
    const c = cvT.getContext('2d'), W = cvT.width, H = cvT.height;
    c.clearRect(0, 0, W, H);
    const attPk = 0.45 + audio.fxDetail.transAttack * 0.50;
    const susLvl = 0.15 + audio.fxDetail.transSustain * 0.55;
    c.fillStyle = 'rgba(228, 180, 72, 0.18)';
    c.strokeStyle = '#ffd878'; c.lineWidth = 2;
    c.beginPath();
    c.moveTo(8, H - 8);
    c.lineTo(36, H - 8 - attPk * (H - 16));
    c.quadraticCurveTo(78, H - 8 - susLvl * (H - 16), W - 10, H - 10);
    c.stroke();
    c.lineTo(W - 10, H - 8); c.closePath(); c.fill();
  }

  // 3. Stereo Width Vectorscope
  const cvW = document.getElementById('cvWidth');
  if (cvW) {
    const c = cvW.getContext('2d'), W = cvW.width, H = cvW.height;
    c.clearRect(0, 0, W, H);
    const rx = 10 + audio.fxDetail.width * (W * 0.38);
    const ry = H * 0.36;
    c.strokeStyle = 'rgba(62, 196, 196, 0.45)'; c.lineWidth = 1.5;
    c.beginPath(); c.ellipse(W / 2, H / 2, rx, ry, 0, 0, Math.PI * 2); c.stroke();
    c.strokeStyle = '#ffd878'; c.lineWidth = 1.6;
    c.beginPath(); c.ellipse(W / 2, H / 2, rx * 0.68, ry * 0.68, 0.3, 0, Math.PI * 2); c.stroke();
  }

  // 4. Reverb Room Decay Impulse Graph
  const cvR = document.getElementById('cvReverb');
  if (cvR) {
    const c = cvR.getContext('2d'), W = cvR.width, H = cvR.height;
    c.clearRect(0, 0, W, H);
    const preX = 10 + audio.fxDetail.revPreDelay * 45;
    const tailW = (W - preX - 10) * (0.35 + audio.fxDetail.revSize * 0.65);
    c.fillStyle = 'rgba(255, 216, 120, 0.22)';
    c.strokeStyle = '#ffd878'; c.lineWidth = 1.8;
    c.beginPath();
    c.moveTo(preX, H - 8);
    c.lineTo(preX + 8, 12);
    c.quadraticCurveTo(preX + tailW * 0.35, H * 0.55, preX + tailW, H - 8);
    c.stroke();
    c.lineTo(preX, H - 8); c.closePath(); c.fill();
  }
}

function renderAllRotaryKnobs() {
  drawFxVisualizers();
  document.querySelectorAll('.rotary-knob').forEach((el) => {
    const min = el.dataset.min !== undefined ? Number(el.dataset.min) : 0;
    const max = el.dataset.max !== undefined ? Number(el.dataset.max) : 1;
    const val = Math.max(min, Math.min(max, Number(getRotaryValue(el))));
    const norm = (val - min) / Math.max(1e-6, max - min);
    const endAng = -135 + norm * 270;
    const dotPos = polarToCartesian(50, 50, 22, endAng);

    const track = el.querySelector('.rk-track');
    const arc = el.querySelector('.rk-arc');
    const dot = el.querySelector('.rk-dot');
    const valEl = el.querySelector('.rk-val');
    if (!track) return;
    track.setAttribute('d', describeArc(50, 50, 38, -135, 135));
    arc.setAttribute('d', norm > 0.005 ? describeArc(50, 50, 38, -135, endAng) : '');
    dot.setAttribute('cx', dotPos.x);
    dot.setAttribute('cy', dotPos.y);
    valEl.textContent = formatRotaryVal(el, val);
  });
}

function initRotaryKnobs() {
  document.querySelectorAll('.rotary-knob').forEach((el) => {
    const lbl = el.dataset.label || '';
    el.innerHTML = `<span class="rk-val"></span>
      <svg viewBox="0 0 100 100">
        <circle class="rk-bg" cx="50" cy="50" r="30"></circle>
        <path class="rk-track" d=""></path>
        <path class="rk-arc" d=""></path>
        <circle class="rk-dot" cx="50" cy="50" r="4"></circle>
      </svg>
      ${lbl ? `<span class="rk-lbl">${lbl}</span>` : ''}`;

    el.addEventListener('mousedown', (e) => {
      e.preventDefault();
      el.classList.add('dragging');
      const min = el.dataset.min !== undefined ? Number(el.dataset.min) : 0;
      const max = el.dataset.max !== undefined ? Number(el.dataset.max) : 1;
      const startY = e.clientY;
      const startVal = Number(getRotaryValue(el));

      const onMove = (ev) => {
        const normDelta = (startY - ev.clientY) / 140;
        const nextVal = Math.max(min, Math.min(max, startVal + normDelta * (max - min)));
        setRotaryValue(el, nextVal);
      };
      const onUp = () => {
        el.classList.remove('dragging');
        window.removeEventListener('mousemove', onMove);
        window.removeEventListener('mouseup', onUp);
      };
      window.addEventListener('mousemove', onMove);
      window.addEventListener('mouseup', onUp);
    });

    el.addEventListener('dblclick', () => {
      if (el.dataset.default !== undefined) setRotaryValue(el, Number(el.dataset.default));
    });
  });
  renderAllRotaryKnobs();
}

function setupKnobInteractions() {
  document.querySelectorAll('.macro-knob').forEach((el) => {
    const param = el.dataset.param;
    el.addEventListener('mousedown', (e) => {
      e.preventDefault();
      el.classList.add('dragging');
      const startY = e.clientY;
      const startVal = currentPreset()[param];

      const onMove = (ev) => {
        const delta = (startY - ev.clientY) / 150;
        currentPreset()[param] = Math.max(0, Math.min(1, startVal + delta));
        renderKnobs();
      };
      const onUp = () => {
        el.classList.remove('dragging');
        window.removeEventListener('mousemove', onMove);
        window.removeEventListener('mouseup', onUp);
      };
      window.addEventListener('mousemove', onMove);
      window.addEventListener('mouseup', onUp);
    });
  });
}

function buildVisualizerBars() {
  const wrap = document.getElementById('vizBars');
  wrap.innerHTML = '';
  for (let i = 0; i < 16; i++) {
    const b = document.createElement('div');
    b.className = 'viz-bar';
    wrap.appendChild(b);
  }
}

function buildHexMatrix() {
  const container = document.getElementById('hexGroups');
  container.innerHTML = '';

  const groupMeta = [
    {
      label: 'C2', iconSvg: SVG_ICONS.hexNote,
      leftMods: [{ id: 'halfTime', html: '/2' }, { id: 'doubleTime', html: 'x2' }],
      rightMods: [{ id: 'reverse', html: SVG_ICONS.modArrowLeft }, { id: 'pitchDrop', html: SVG_ICONS.modArrowDown }, { id: 'octaveUp', html: SVG_ICONS.modArrowUp }]
    },
    {
      label: 'C3', iconSvg: SVG_ICONS.hexDrum,
      leftMods: [{ id: 'stutter8', html: SVG_ICONS.modChevSingle }, { id: 'stutter16', html: SVG_ICONS.modChevDouble }],
      rightMods: [{ id: 'var0', html: 'I', varVal: 0 }, { id: 'var1', html: 'II', varVal: 1 }, { id: 'var2', html: 'III', varVal: 2 }]
    },
    {
      label: 'C4', iconSvg: SVG_ICONS.hexWave,
      leftMods: [{ id: 'tapeStop', html: SVG_ICONS.modSlideDown }, { id: 'pitchRise', html: SVG_ICONS.modSlideUp }],
      rightMods: [{ id: 'art0', html: 'I<sub>t</sub>', artVal: 0 }, { id: 'art1', html: 'II<sub>t</sub>', artVal: 1 }, { id: 'art2', html: 'III<sub>t</sub>', artVal: 2 }]
    }
  ];

  const hexLayout = [
    { x: 0,     y: 38, upper: false }, // C
    { x: 24.5,  y: 1,  upper: true  }, // C#
    { x: 49,    y: 38, upper: false }, // D
    { x: 73.5,  y: 1,  upper: true  }, // D#
    { x: 98,    y: 38, upper: false }, // E
    { x: 147,   y: 38, upper: false }, // F
    { x: 171.5, y: 1,  upper: true  }, // F#
    { x: 196,   y: 38, upper: false }, // G
    { x: 220.5, y: 1,  upper: true  }, // G#
    { x: 245,   y: 38, upper: false }, // A
    { x: 269.5, y: 1,  upper: true  }, // A#
    { x: 294,   y: 38, upper: false }  // B
  ];

  groupMeta.forEach((gm, gIdx) => {
    const groupEl = document.createElement('div');
    groupEl.className = 'hex-group';

    const modRow = document.createElement('div');
    modRow.className = 'mod-row';
    const mkModPair = (items) => {
      const wrap = document.createElement('div');
      wrap.className = 'mod-group-pair';
      items.forEach((m) => {
        const btn = document.createElement('button');
        btn.className = 'mod-btn';
        btn.innerHTML = m.html;
        btn.dataset.modId = m.id;
        if (m.varVal !== undefined) btn.dataset.varVal = m.varVal;
        if (m.artVal !== undefined) btn.dataset.artVal = m.artVal;
        btn.addEventListener('click', () => toggleModifier(m));
        wrap.appendChild(btn);
      });
      return wrap;
    };
    modRow.appendChild(mkModPair(gm.leftMods));
    modRow.appendChild(mkModPair(gm.rightMods));
    groupEl.appendChild(modRow);

    const kb = document.createElement('div');
    kb.className = 'hex-keyboard';

    for (let k = 0; k < 12; k++) {
      const slotIdx = gIdx * 12 + k;
      const pos = hexLayout[k];
      const pad = document.createElement('div');
      pad.className = `hex-pad ${pos.upper ? 'upper' : ''}`;
      pad.style.left = `${pos.x}px`;
      pad.style.top = `${pos.y}px`;
      pad.dataset.slot = slotIdx;
      const noteName = midiToName(defaultMidiForSlot(slotIdx));
      pad.innerHTML = `<span class="hex-fill"></span><span class="hex-ico">${gm.iconSvg}</span><span class="hex-note">${noteName}</span>`;

      pad.addEventListener('mousedown', (e) => {
        if (e.button === 2) {
          if (state.customerLocked) return;
          selectSlot(slotIdx);
          browseWavForSlot(slotIdx);
          return;
        }
        selectSlot(slotIdx);
        audio.triggerSlot(currentPreset().slots[slotIdx], currentPreset().slots);
      });
      pad.addEventListener('mouseup', () => {
        const s = currentPreset().slots[slotIdx];
        if (s.isLoop) audio.stopSlot(slotIdx);
      });
      pad.addEventListener('mouseenter', () => updateSlotHint(slotIdx));
      pad.addEventListener('contextmenu', (e) => e.preventDefault());

      pad.addEventListener('dragover', (e) => { e.preventDefault(); pad.classList.add('drag-over'); });
      pad.addEventListener('dragleave', () => pad.classList.remove('drag-over'));
      pad.addEventListener('drop', async (e) => {
        e.preventDefault();
        pad.classList.remove('drag-over');
        if (state.customerLocked) return;
        const libPath = e.dataTransfer.getData('text/panchathurya-wav');
        if (libPath) { await loadWavPathIntoSlot(slotIdx, libPath); return; }

        const files = Array.from(e.dataTransfer.files || []).filter((f) => /\.(wav|aif|aiff|flac)$/i.test(f.name));
        if (files.length > 0) {
          const typedInst = document.getElementById('drawerInstInput')?.value.trim();
          const selVar = document.getElementById('drawerVarSelect')?.value || 'Loops';
          const switched = ensureInstrumentBank(typedInst, selVar, false);
          const startIdx = switched ? 0 : slotIdx;
          for (let i = 0; i < files.length && startIdx + i < 36; i++) {
            const wavPath = api.getPathForFile(files[i]) || files[i].path;
            if (wavPath) await loadWavPathIntoSlot(startIdx + i, wavPath, true);
          }
          triggerAutoSave();
        }
      });

      kb.appendChild(pad);
    }

    const octLbl = document.createElement('div');
    octLbl.className = 'octave-label';
    octLbl.textContent = gm.label;
    kb.appendChild(octLbl);

    groupEl.appendChild(kb);
    container.appendChild(groupEl);
  });
}

function toggleModifier(m) {
  if (m.varVal !== undefined) audio.mods.variation = m.varVal;
  else if (m.artVal !== undefined) audio.mods.articulation = m.artVal;
  else {
    audio.mods[m.id] = !audio.mods[m.id];
    if (m.id === 'halfTime' && audio.mods.halfTime) audio.mods.doubleTime = false;
    if (m.id === 'doubleTime' && audio.mods.doubleTime) audio.mods.halfTime = false;
    if (m.id === 'pitchDrop' && audio.mods.pitchDrop) audio.mods.octaveUp = false;
    if (m.id === 'octaveUp' && audio.mods.octaveUp) audio.mods.pitchDrop = false;
    if (m.id === 'stutter8' && audio.mods.stutter8) audio.mods.stutter16 = false;
    if (m.id === 'stutter16' && audio.mods.stutter16) audio.mods.stutter8 = false;
  }
  refreshModifierButtons();
  audio.onModifiersUpdated(currentPreset().slots);
}

function refreshModifierButtons() {
  document.querySelectorAll('.mod-btn').forEach((btn) => {
    const id = btn.dataset.modId;
    let on = false;
    if (btn.dataset.varVal !== undefined) on = audio.mods.variation === Number(btn.dataset.varVal);
    else if (btn.dataset.artVal !== undefined) on = audio.mods.articulation === Number(btn.dataset.artVal);
    else on = Boolean(audio.mods[id]);
    btn.classList.toggle('active', on);
  });
}

async function loadWavPathIntoSlot(slotIndex, filePath, skipBankCheck = false) {
  if (!skipBankCheck) {
    const typedInst = document.getElementById('drawerInstInput')?.value.trim();
    const selVar = document.getElementById('drawerVarSelect')?.value || 'Loops';
    ensureInstrumentBank(typedInst, selVar, false);
  }

  const b64 = await api.readFileBase64(filePath);
  const cacheKey = `wav_${filePath}`;
  await audio.decodeWavBase64(cacheKey, b64);

  const curP = currentPreset();
  curP.isPlaceholder = false;
  const slot = curP.slots[slotIndex];
  const baseName = filePath.split(/[\\/]/).pop().replace(/\.[^.]+$/, '');
  slot.sourceFilePath = filePath;
  slot.cacheKey = cacheKey;
  slot.name = baseName;
  slot.rootMidiNote = -1;
  detectMetadataFromFilename(baseName, slot);
  if (slot.rootMidiNote < 0) {
    const det = typeof audio.detectPitchRootMidi === 'function'
      ? audio.detectPitchRootMidi(audio.bufferCache.get(cacheKey))
      : -1;
    slot.rootMidiNote = det >= 0 ? det : 60;
  }

  // Respect producer's typed Instrument & selected Variation if set in My Library drawer
  const typedInst = document.getElementById('drawerInstInput')?.value.trim();
  const selVar = document.getElementById('drawerVarSelect')?.value;
  if (typedInst) {
    slot.instrument = typedInst;
    if (!curP.instrument) curP.instrument = typedInst;
  }
  if (selVar) {
    slot.variation = selVar;
    if (selVar === 'Oneshot') slot.isLoop = false;
  }

  selectSlot(slotIndex);
  refreshUI();
  triggerAutoSave();
}

async function browseWavForSlot(slotIndex) {
  const files = await api.pickWavFiles();
  if (files && files.length > 0) {
    const typedInst = document.getElementById('drawerInstInput')?.value.trim();
    const selVar = document.getElementById('drawerVarSelect')?.value || 'Loops';
    const switched = ensureInstrumentBank(typedInst, selVar, false);
    const startIdx = switched ? 0 : slotIndex;
    for (let i = 0; i < files.length && startIdx + i < 36; i++) {
      await loadWavPathIntoSlot(startIdx + i, files[i], true);
    }
    triggerAutoSave();
  }
}

async function autoMapLibraryToPreset() {
  if (!state.libraryFiles.length) return;
  const typedInst = document.getElementById('drawerInstInput')?.value.trim();
  const selVar = document.getElementById('drawerVarSelect')?.value || 'Loops';
  ensureInstrumentBank(typedInst, selVar, false);
  let c2 = 0, c3 = 12, c4 = 24;
  for (const item of state.libraryFiles) {
    if (c2 >= 12 && c3 >= 24 && c4 >= 36) break;
    const low = item.name.toLowerCase();
    let target = -1;
    if (/(horanawa|flute|sitar|veena|phrase|melod|alap)/i.test(low) && c2 < 12) target = c2++;
    else if (/(hit|shot|rim|thon|slap|thalampata)/i.test(low) && c4 < 36) target = c4++;
    else if (c3 < 24) target = c3++;
    else if (c4 < 36) target = c4++;
    else if (c2 < 12) target = c2++;
    if (target >= 0) await loadWavPathIntoSlot(target, item.path, true);
  }
  triggerAutoSave();
}

function clearSlotWav(slotIndex) {
  if (state.customerLocked || isNativePlugin) return;
  const curP = currentPreset();
  const s = curP?.slots?.[slotIndex];
  if (!s) return;
  audio.stopSlot(slotIndex, 0.01);
  const noteName = midiToName(defaultMidiForSlot(slotIndex));
  curP.slots[slotIndex] = createBlankSlot(slotIndex, curP.instrument, curP.variation);
  refreshUI();
  triggerAutoSave();
  showToast(`Cleared WAV on key ${noteName}`);
}

function deletePresetAt(idx) {
  if (state.customerLocked || isNativePlugin) return;
  const removed = state.presets[idx];
  if (!removed || removed.isPlaceholder) return;
  audio.stopAll();
  state.presets.splice(idx, 1);
  if (state.presets.length === 0) {
    state.presets = [{ ...createBlankPreset(1, 'Unassigned', 'Loops', 'Empty Studio — Add Instrument & WAVs'), isPlaceholder: true }];
    state.activePresetIdx = 0;
  } else if (state.activePresetIdx >= state.presets.length) {
    state.activePresetIdx = Math.max(0, state.presets.length - 1);
  } else if (idx < state.activePresetIdx) {
    state.activePresetIdx--;
  }
  syncDrawerInputsToPreset();
  refreshUI();
  renderPresetPopover();
  triggerAutoSave();
  showToast(`Deleted bank: ${removed.name}`);
}

function deleteInstrumentByName(instName) {
  if (state.customerLocked || isNativePlugin) return;
  const norm = (v) => (v || '').trim().toLowerCase();
  const target = norm(instName);
  const remaining = state.presets.filter((p) => !p.isPlaceholder && norm(p.instrument || '') !== target);
  const removedCount = state.presets.filter((p) => !p.isPlaceholder).length - remaining.length;
  if (removedCount <= 0) return;
  audio.stopAll();
  const activeId = currentPreset()?.id;
  state.presets = remaining.length > 0
    ? remaining
    : [{ ...createBlankPreset(1, 'Unassigned', 'Loops', 'Empty Studio — Add Instrument & WAVs'), isPlaceholder: true }];
  const keptIdx = state.presets.findIndex((p) => p.id === activeId);
  state.activePresetIdx = keptIdx >= 0 ? keptIdx : 0;
  if (norm(state.activeCategory) === target) state.activeCategory = 'All Instruments';
  syncDrawerInputsToPreset();
  refreshUI();
  renderPresetPopover();
  triggerAutoSave();
  showToast(`Deleted instrument "${instName}" (${removedCount} bank${removedCount > 1 ? 's' : ''})`);
}

function renderLibraryList() {
  const q = document.getElementById('libSearchInput').value.trim().toLowerCase();
  const list = document.getElementById('drawerLibList');
  list.innerHTML = '';

  const tabKeys = document.getElementById('tabLibKeys');
  const tabWavs = document.getElementById('tabLibWavs');
  if (tabKeys && tabWavs) {
    tabKeys.classList.toggle('active', state.drawerTab === 'keys');
    tabWavs.classList.toggle('active', state.drawerTab === 'wavs');
  }

  if (state.drawerTab === 'keys') {
    const groups = [
      { title: 'C2 • Phrases (C2–B2)', start: 0, end: 12 },
      { title: 'C3 • Percussion Loops (C3–B3)', start: 12, end: 24 },
      { title: 'C4 • One-Shots & Hits (C4–B4)', start: 24, end: 36 }
    ];
    const slots = currentPreset().slots;

    groups.forEach((grp) => {
      const items = slots.slice(grp.start, grp.end).filter((s) => {
        const lbl = `${midiToName(s.midiNote)} ${s.name}`.toLowerCase();
        return !q || lbl.includes(q);
      });
      if (!items.length) return;

      const hdr = document.createElement('div');
      hdr.className = 'drawer-group-hdr';
      hdr.textContent = grp.title;
      list.appendChild(hdr);

      items.forEach((s) => {
        const row = document.createElement('div');
        row.className = 'lib-item';
        const noteLbl = midiToName(s.midiNote);
        const delBtnHtml = s.sourceFilePath && !state.customerLocked && !isNativePlugin
          ? `<button class="lib-del-btn" title="Delete WAV from ${noteLbl}">&times;</button>`
          : '';
        row.innerHTML = `<span class="lib-play-progress"></span>
                         <span class="lib-name" title="Hold to play ${s.name}">${SVG_ICONS.wavWave}<span>${s.name}</span></span>
                         <span class="lib-key-pill ${s.isLoop ? 'is-loop' : ''}">${noteLbl}</span>
                         ${delBtnHtml}`;

        const delEl = row.querySelector('.lib-del-btn');
        if (delEl) {
          delEl.addEventListener('mousedown', (e) => e.stopPropagation());
          delEl.addEventListener('click', (e) => {
            e.stopPropagation();
            clearSlotWav(s.slotIndex);
          });
        }

        const stopHold = () => {
          row.classList.remove('playing-audition');
          audio.stopSlot(s.slotIndex, 0.04);
        };
        row.addEventListener('mousedown', (e) => {
          if (e.button !== 0) return;
          selectSlot(s.slotIndex);
          row.classList.add('playing-audition');
          audio.triggerSlot(s, currentPreset().slots);
        });
        row.addEventListener('mouseup', stopHold);
        row.addEventListener('mouseleave', () => {
          if (row.classList.contains('playing-audition')) stopHold();
        });
        list.appendChild(row);
      });
    });
    return;
  }

  const filtered = state.libraryFiles.filter((f) => !q || f.name.toLowerCase().includes(q));
  if (filtered.length === 0) {
    list.innerHTML = '<div style="padding:12px;font-size:11.5px;color:var(--muted);">Click Refresh or "+ Add WAVs" above to scan your WAV folder.</div>';
    return;
  }

  const targetNote = midiToName(defaultMidiForSlot(state.selectedSlot));
  filtered.forEach((f) => {
    const row = document.createElement('div');
    row.className = 'lib-item';
    row.draggable = true;
    row.innerHTML = `<span class="lib-play-progress"></span>
                     <span class="lib-name" title="Hold to audition ${f.name}">${SVG_ICONS.wavWave}<span>${f.name}</span></span>
                     <button class="lib-assign-btn" title="Assign to ${targetNote}">${SVG_ICONS.arrowRight}<span>${targetNote}</span></button>
                     <button class="lib-del-btn" title="Remove ${f.name} from WAV list">&times;</button>`;

    row.addEventListener('dragstart', (e) => e.dataTransfer.setData('text/panchathurya-wav', f.path));

    let holdActive = false;
    const nameEl = row.querySelector('.lib-name');
    const stopWavHold = () => {
      holdActive = false;
      row.classList.remove('playing-audition');
      audio.stopPreview();
    };
    nameEl.addEventListener('mousedown', async (e) => {
      if (e.button !== 0) return;
      holdActive = true;
      row.classList.add('playing-audition');
      const b64 = await api.readFileBase64(f.path);
      const buf = await audio.decodeWavBase64(`wav_${f.path}`, b64);
      if (holdActive) audio.previewBuffer(buf, 1.0, false);
    });
    nameEl.addEventListener('mouseup', stopWavHold);
    nameEl.addEventListener('mouseleave', () => {
      if (holdActive) stopWavHold();
    });

    row.querySelector('.lib-assign-btn').addEventListener('click', async (e) => {
      e.stopPropagation();
      await loadWavPathIntoSlot(state.selectedSlot, f.path);
    });
    row.querySelector('.lib-del-btn').addEventListener('click', (e) => {
      e.stopPropagation();
      state.libraryFiles = state.libraryFiles.filter((item) => item.path !== f.path);
      renderLibraryList();
      showToast(`Removed from WAV Pool: ${f.name}`);
    });
    row.addEventListener('dblclick', () => loadWavPathIntoSlot(state.selectedSlot, f.path));
    list.appendChild(row);
  });
}

function selectSlot(slotIdx) {
  state.selectedSlot = slotIdx;
  refreshEditPanel();
  renderLibraryList();
  updateSlotHint(slotIdx);
  document.querySelectorAll('.hex-pad').forEach((el) => {
    el.classList.toggle('selected', Number(el.dataset.slot) === slotIdx);
  });
}

function updateSlotHint(slotIdx) {
  const s = currentPreset().slots[slotIdx];
  if (state.customerLocked) {
    document.getElementById('slotStatusText').textContent =
      `${midiToName(s.midiNote)} • ${s.name} • Play MIDI Keyboard or [Z-M] C2 • [A-K] C3 • [Q-Y] C4`;
    return;
  }
  const presetHasWavs = currentPreset().slots.some((sl) => sl && sl.sourceFilePath);
  const srcTag = s.sourceFilePath ? `WAV: ${s.name}` : (presetHasWavs ? `${s.name} (Empty Key)` : `${s.name} (Demo)`);
  document.getElementById('slotStatusText').textContent =
    `${midiToName(s.midiNote)} • ${srcTag} • Drop .WAV(s) or use My Library drawer`;
}

function refreshEditPanel() {
  const s = currentPreset().slots[state.selectedSlot];
  const iconSvg = s.slotIndex < 12 ? SVG_ICONS.hexNote : (s.slotIndex < 24 ? SVG_ICONS.hexDrum : SVG_ICONS.hexWave);
  document.getElementById('editNoteBadge').innerHTML = `${iconSvg}<span>${midiToName(s.midiNote)}</span>`;
  document.getElementById('editSlotName').value = s.name;
  const instEl = document.getElementById('editSlotInst');
  if (instEl) instEl.value = s.instrument || currentPreset().instrument || 'Temple Ensemble';
  const varEl = document.getElementById('editSlotVar');
  if (varEl) varEl.value = s.variation || (s.isLoop ? 'Loops' : 'Oneshot');
  document.getElementById('chkLoop').checked = s.isLoop;
  document.getElementById('chkPitched').checked = s.isPitched;
  const rkEl = document.getElementById('editSlotRootKey');
  if (rkEl) {
    const pc = (((Number(s.rootMidiNote ?? 60)) % 12) + 12) % 12;
    rkEl.value = String(60 + pc);
  }
  document.getElementById('editPlayMode').value = s.isLoop ? 'hold' : 'oneshot';
  document.getElementById('editPathMode').value = s.reverse ? 'rev' : 'fwd';
  document.getElementById('editSlotSpeed').value = String(s.slotSpeed || 1);
  document.getElementById('editChokeGroup').value = String(s.chokeGroup || 0);
  document.getElementById('editFadeReadout').textContent = `${Math.max(1, Math.round(s.attackMs || 4))}ms`;

  renderAllRotaryKnobs();
  drawWaveform(s);
}

function drawWaveform(slot) {
  const canvas = document.getElementById('waveformCanvas');
  const ctx = canvas.getContext('2d');
  const W = canvas.width, H = canvas.height;
  ctx.clearRect(0, 0, W, H);
  ctx.fillStyle = '#25241e';
  ctx.fillRect(0, 0, W, H);

  // Beat grid lines
  const gridDiv = Number(document.getElementById('editGridSelect')?.value || 4);
  if (gridDiv > 0) {
    ctx.strokeStyle = 'rgba(255,255,255,0.06)';
    ctx.lineWidth = 1;
    for (let i = 1; i < gridDiv * 4; i++) {
      const gx = (i / (gridDiv * 4)) * W;
      ctx.beginPath(); ctx.moveTo(gx, 0); ctx.lineTo(gx, H); ctx.stroke();
    }
  }

  const presetHasRealWav = currentPreset().slots.some((sl) => sl && (sl.sourceFilePath || sl.cacheKey));
  if (presetHasRealWav && !slot.sourceFilePath && !slot.cacheKey) {
    ctx.strokeStyle = 'rgba(255,255,255,0.18)';
    ctx.lineWidth = 1.5;
    ctx.beginPath(); ctx.moveTo(0, H / 2); ctx.lineTo(W, H / 2); ctx.stroke();
    ctx.fillStyle = 'rgba(154,161,173,0.65)';
    ctx.font = '600 12px Inter, sans-serif';
    ctx.textAlign = 'center';
    ctx.fillText('EMPTY KEY — Drop a WAV or click "Load WAV..."', W / 2, H / 2 - 10);
    return;
  }

  const buf = (slot.cacheKey && audio.bufferCache.get(slot.cacheKey)) || audio.getOrCreateFallbackBuffer(slot.slotIndex);
  const data = buf.getChannelData(0);
  const xStart = (slot.startNorm || 0) * W;
  const xEnd = (slot.endNorm ?? 1) * W;

  ctx.fillStyle = 'rgba(232, 212, 138, 0.14)';
  ctx.fillRect(xStart, 0, Math.max(1, xEnd - xStart), H);

  const step = Math.max(1, Math.floor(data.length / W));
  for (let x = 0; x < W; x++) {
    const idx = Math.floor((x / W) * data.length);
    let pk = 0;
    for (let j = 0; j < step && idx + j < data.length; j += Math.max(1, Math.floor(step / 8))) {
      pk = Math.max(pk, Math.abs(data[idx + j]));
    }
    ctx.strokeStyle = (x >= xStart && x <= xEnd) ? '#e8d48a' : 'rgba(154,161,173,0.3)';
    ctx.beginPath();
    ctx.moveTo(x, H / 2 - pk * (H * 0.44));
    ctx.lineTo(x, H / 2 + pk * (H * 0.44));
    ctx.stroke();
  }

  ctx.strokeStyle = '#ffd878';
  ctx.lineWidth = 2.5;
  ctx.beginPath();
  ctx.moveTo(xStart, 0); ctx.lineTo(xStart, H);
  ctx.moveTo(xEnd, 0); ctx.lineTo(xEnd, H);
  ctx.stroke();
  ctx.fillStyle = '#ffd878';
  ctx.fillRect(xStart, 0, 8, 12);
  ctx.fillRect(xEnd - 8, 0, 8, 12);
}

function renderPresetPopover() {
  const realPresets = state.presets.filter((p) => !p.isPlaceholder);
  const uniqueInsts = [];
  realPresets.forEach((p) => {
    const inst = (p.instrument || '').trim();
    if (inst && !uniqueInsts.includes(inst)) uniqueInsts.push(inst);
  });

  const catList = document.getElementById('presetCatList');
  catList.innerHTML = '';
  const navEntries = [
    { key: 'All Instruments', label: 'All Instruments', count: realPresets.length },
    { key: 'My Favourites', label: 'My Favourites', count: realPresets.filter((p) => p.favorite).length, fav: true },
    ...uniqueInsts.map((inst) => ({
      key: inst,
      label: inst,
      count: realPresets.filter((p) => (p.instrument || '') === inst).length
    }))
  ];

  const canDelAny = !state.customerLocked && !isNativePlugin;
  navEntries.forEach((entry) => {
    const canDelInst = canDelAny && entry.key !== 'All Instruments' && entry.key !== 'My Favourites' && uniqueInsts.length > 0;
    const el = document.createElement('div');
    el.className = `cat-item ${state.activeCategory === entry.key ? 'active' : ''}`;
    el.innerHTML = `<span class="cat-lbl">${entry.fav ? SVG_ICONS.heartFilled : ''}<span>${entry.label}</span></span>
                    <span class="cat-right">
                      <span class="cat-cnt">${entry.count}</span>
                      ${canDelInst ? `<button class="cat-del" title="Delete entire ${entry.label} instrument">&times;</button>` : ''}
                    </span>`;
    if (canDelInst) {
      el.querySelector('.cat-del').addEventListener('click', (e) => {
        e.stopPropagation();
        deleteInstrumentByName(entry.key);
      });
    }
    el.addEventListener('click', (e) => {
      e.stopPropagation();
      state.activeCategory = entry.key;
      const instInp = document.getElementById('authorInstInput');
      if (instInp && entry.key !== 'All Instruments' && entry.key !== 'My Favourites')
        instInp.value = entry.key;
      renderPresetPopover();
    });
    catList.appendChild(el);
  });

  document.querySelectorAll('#varFilterPills .var-pill').forEach((btn) => {
    btn.classList.toggle('active', btn.dataset.var === (state.activeVariation || 'All'));
  });

  const itemsList = document.getElementById('presetItemsList');
  itemsList.innerHTML = '';
  if (realPresets.length === 0) {
    itemsList.innerHTML = `<div style="padding:18px 12px;text-align:center;color:var(--muted);font-size:11.5px;line-height:1.5;">No Instruments added yet.<br>Open <strong style="color:var(--gold-bright);">My Library</strong>, type an Instrument name &amp; add WAV files.</div>`;
    return;
  }

  let shownCount = 0;
  state.presets.forEach((p, idx) => {
    if (p.isPlaceholder) return;
    const pInst = (p.instrument || '').trim();
    const pVar = p.variation || 'Loops';
    if (state.activeCategory === 'My Favourites' && !p.favorite) return;
    if (state.activeCategory !== 'All Instruments' && state.activeCategory !== 'My Favourites' && pInst !== state.activeCategory) return;
    if (state.activeVariation && state.activeVariation !== 'All' && pVar !== state.activeVariation) return;

    shownCount++;
    const varCls = pVar === 'Fills' ? 'v-fills' : (pVar === 'Oneshot' ? 'v-oneshot' : 'v-loops');
    const wavCnt = (p.slots || []).filter((sl) => sl && sl.sourceFilePath).length;
    const canDel = !state.customerLocked && !isNativePlugin;
    const row = document.createElement('div');
    row.className = `preset-row ${idx === state.activePresetIdx ? 'active' : ''}`;
    row.innerHTML = `<span class="p-heart ${p.favorite ? 'fav' : ''}">${p.favorite ? SVG_ICONS.heartFilled : SVG_ICONS.heartOutline}</span>
                     <div class="p-meta"><strong>${p.name}</strong><small>${pInst} • ${wavCnt > 0 ? `${wavCnt} WAVs` : 'Empty Bank'}</small></div>
                     <span class="var-badge ${varCls}">${pVar}</span>
                     ${canDel ? '<button class="p-del" title="Remove this instrument bank">&times;</button>' : ''}`;
    row.querySelector('.p-heart').addEventListener('click', (e) => {
      e.stopPropagation();
      p.favorite = !p.favorite;
      sendNative('toggleFavorite', { idx });
      refreshPresetsDisplay();
      renderPresetPopover();
      triggerAutoSave();
    });
    if (canDel) {
      row.querySelector('.p-del').addEventListener('click', (e) => {
        e.stopPropagation();
        deletePresetAt(idx);
      });
    }
    row.addEventListener('click', () => {
      audio.stopAll();
      state.activePresetIdx = idx;
      document.getElementById('presetPopover').classList.add('hidden');
      sendNative('selectPreset', { idx });
      syncDrawerInputsToPreset();
      refreshUI();
    });
    itemsList.appendChild(row);
  });

  if (shownCount === 0) {
    itemsList.innerHTML = `<div style="padding:18px 12px;text-align:center;color:var(--muted);font-size:11.5px;">No presets match "${state.activeCategory}" (${state.activeVariation}).</div>`;
  }
}

function renderKeyPopover() {
  const p = currentPreset();
  const scaleName = state.keyTabScale === 1 ? 'Major' : 'Minor';
  document.getElementById('keyTabMajor').classList.toggle('active', state.keyTabScale === 1);
  document.getElementById('keyTabMinor').classList.toggle('active', state.keyTabScale === 0);

  const list = document.getElementById('keyList');
  list.innerHTML = '';

  const origItem = document.createElement('div');
  origItem.className = `key-opt ${p.keyRoot < 0 ? 'active' : ''}`;
  origItem.style.gridColumn = '1 / -1';
  origItem.textContent = 'Original (Default WAV Tone)';
  origItem.addEventListener('click', () => {
    p.keyRoot = -1;
    audio.keyRoot = -1;
    audio.onModifiersUpdated(p.slots);
    document.getElementById('keyPopover').classList.add('hidden');
    sendNative('setKey', { keyRoot: -1, keyScale: state.keyTabScale });
    refreshUI();
    triggerAutoSave();
  });
  list.appendChild(origItem);

  NOTE_NAMES.forEach((n, idx) => {
    const item = document.createElement('div');
    const isSel = p.keyRoot === idx && p.keyScale === state.keyTabScale;
    item.className = `key-opt ${isSel ? 'active' : ''}`;
    item.textContent = `${n} ${scaleName}`;
    item.addEventListener('click', () => {
      p.keyRoot = idx;
      p.keyScale = state.keyTabScale;
      audio.keyRoot = idx;
      audio.keyScale = state.keyTabScale;
      audio.onModifiersUpdated(p.slots);
      document.getElementById('keyPopover').classList.add('hidden');
      sendNative('setKey', { keyRoot: idx, keyScale: state.keyTabScale });
      refreshUI();
      triggerAutoSave();
    });
    list.appendChild(item);
  });
}

function refreshPresetsDisplay() {
  const p = currentPreset();
  document.getElementById('btnPresetDropdown').textContent = p.isPlaceholder ? 'Add Instrument & WAVs...' : p.name;
  const favBtn = document.getElementById('btnFav');
  favBtn.innerHTML = p.favorite ? SVG_ICONS.heartFilled : SVG_ICONS.heartOutline;
  favBtn.classList.toggle('fav-on', p.favorite);
  const badge = document.getElementById('activeBankBadge');
  if (badge) {
    const wavCnt = (p.slots || []).filter((s) => s && s.sourceFilePath).length;
    badge.textContent = p.isPlaceholder
      ? 'No Instrument Added Yet'
      : `Bank: ${p.instrument || 'Instrument'} • ${p.variation || 'Loops'} (${wavCnt}/36 WAVs)`;
  }
}

function dbToMeterNorm(db) {
  const clamped = Math.max(-60, Math.min(6, Number(db) || 0));
  return clamped <= 0 ? ((clamped + 60) / 60) * 0.85 : 0.85 + (clamped / 6) * 0.15;
}

function meterNormToDb(norm) {
  const n = Math.max(0, Math.min(1, norm));
  return n <= 0.85 ? -60 + (n / 0.85) * 60 : ((n - 0.85) / 0.15) * 6;
}

function renderMasterVolumeUI() {
  const db = Number(state.masterGainDb || 0);
  const norm = dbToMeterNorm(db);
  const thumb = document.getElementById('masterVolThumb');
  const tip = document.getElementById('masterVolTip');
  const fill = document.getElementById('masterVolFill');
  if (thumb) thumb.style.left = `${Math.round(norm * 96)}%`;
  if (fill) fill.style.width = `${Math.round(norm * 100)}%`;
  if (tip) tip.textContent = db <= -59.5 ? '-∞ dB' : `${db >= 0 ? '+' : ''}${db.toFixed(1)} dB`;
}

function setMasterVolumeDb(db) {
  state.masterGainDb = Math.max(-60, Math.min(6, Math.round(db * 10) / 10));
  audio.setMasterGain(state.masterGainDb);
  renderMasterVolumeUI();
  triggerAutoSave();
}

function setupMasterVolumeMeter() {
  const box = document.getElementById('masterMeterBox');
  if (!box) return;
  const applyFromClientX = (clientX) => {
    const r = box.getBoundingClientRect();
    const norm = (clientX - r.left) / Math.max(1, r.width);
    setMasterVolumeDb(meterNormToDb(norm));
  };
  box.addEventListener('mousedown', (e) => {
    e.preventDefault();
    box.classList.add('dragging');
    applyFromClientX(e.clientX);
    const onMove = (ev) => applyFromClientX(ev.clientX);
    const onUp = () => {
      box.classList.remove('dragging');
      window.removeEventListener('mousemove', onMove);
      window.removeEventListener('mouseup', onUp);
    };
    window.addEventListener('mousemove', onMove);
    window.addEventListener('mouseup', onUp);
  });
  box.addEventListener('wheel', (e) => {
    e.preventDefault();
    setMasterVolumeDb((state.masterGainDb || 0) + (e.deltaY < 0 ? 1.5 : -1.5));
  }, { passive: false });
  box.addEventListener('dblclick', () => setMasterVolumeDb(0));
  renderMasterVolumeUI();
}

function renderAboutModal() {
  const brandEl = document.getElementById('aboutPluginName');
  const subEl = document.getElementById('aboutSubMeta');
  const noteEl = document.getElementById('aboutNoteDisplay');
  const noteInp = document.getElementById('aboutNoteInput');
  const awardSec = document.getElementById('aboutAwardSection');
  const awardImg = document.getElementById('aboutAwardImg');
  const awardPh = document.getElementById('aboutAwardPlaceholder');
  const awardTitleEl = document.getElementById('aboutAwardTitleDisplay');
  const awardDescEl = document.getElementById('aboutAwardDescDisplay');
  const awardTitleInp = document.getElementById('awardTitleInput');
  const awardDescInp = document.getElementById('awardDescInput');
  const awardStatusEl = document.getElementById('awardImgStatus');
  const listEl = document.getElementById('aboutCreditsList');

  if (brandEl) brandEl.textContent = state.pluginTitle || 'PANCHATHURYA v3';
  if (subEl) subEl.textContent = `Version ${state.version || '3.0.0'} • ${state.author || 'Panchathurya Audio'}`;
  if (noteEl) noteEl.textContent = state.aboutNote || '';
  if (noteInp && document.activeElement !== noteInp) noteInp.value = state.aboutNote || '';

  const aTitle = state.awardTitle || '';
  const aDesc = state.awardDescription || '';
  if (awardTitleEl) awardTitleEl.textContent = aTitle;
  if (awardDescEl) awardDescEl.textContent = aDesc;
  if (awardTitleInp && document.activeElement !== awardTitleInp) awardTitleInp.value = aTitle;
  if (awardDescInp && document.activeElement !== awardDescInp) awardDescInp.value = aDesc;

  const imgSrc = isNativePlugin
    ? (state.hasAwardImage ? `/award_img.png?v=${Date.now()}` : '')
    : (state.awardImagePath ? `file:///${state.awardImagePath.replace(/\\/g, '/')}` : '');
  if (awardImg && awardPh) {
    if (imgSrc) {
      awardImg.src = imgSrc;
      awardImg.classList.remove('hidden');
      awardPh.classList.add('hidden');
    } else {
      awardImg.removeAttribute('src');
      awardImg.classList.add('hidden');
      awardPh.classList.remove('hidden');
    }
  }
  if (awardStatusEl) {
    awardStatusEl.textContent = state.awardImagePath
      ? state.awardImagePath.split(/[\\/]/).pop()
      : (state.hasAwardImage ? 'Bundled 2020 Award Image' : 'No image selected');
  }
  if (awardSec) {
    const showAward = !state.customerLocked || Boolean(imgSrc || aTitle.trim() || aDesc.trim());
    awardSec.classList.toggle('hidden', !showAward);
  }

  if (!listEl) return;

  listEl.innerHTML = '';
  const creds = Array.isArray(state.credits) ? state.credits : [];
  if (creds.length === 0) {
    listEl.innerHTML = '<div style="grid-column:1/-1;text-align:center;color:var(--muted);font-size:11.5px;padding:10px;">No contributor credits added yet.</div>';
    return;
  }
  const canEdit = !state.customerLocked && !isNativePlugin;
  creds.forEach((c, idx) => {
    const card = document.createElement('div');
    card.className = 'credit-item';
    card.innerHTML = `<div class="credit-meta"><strong>${c.name || 'Team Member'}</strong><small>${c.role || 'Contributor'}</small></div>
                      ${canEdit ? '<button class="lib-del-btn" title="Remove contributor">&times;</button>' : ''}`;
    if (canEdit) {
      card.querySelector('.lib-del-btn').addEventListener('click', () => {
        state.credits.splice(idx, 1);
        renderAboutModal();
        triggerAutoSave();
      });
    }
    listEl.appendChild(card);
  });
}

function normalizeSeqPattern(seq) {
  const s = seq || createThalaPattern(0);
  const ts = TIME_SIGNATURES[s.timeSignature] ? s.timeSignature : '4/4';
  const stepCount = s.stepCount || TIME_SIGNATURES[ts].steps;
  s.timeSignature = ts;
  s.stepCount = Math.max(2, Math.min(32, Number(stepCount) || 16));
  if (!Array.isArray(s.lanes) || s.lanes.length === 0) {
    s.lanes = createThalaPattern(0).lanes;
  }
  s.lanes = s.lanes.map((ln, idx) => {
    const raw = Array.isArray(ln.steps) ? ln.steps : [];
    const steps = Array.from({ length: s.stepCount }, (_, i) => Number(raw[i] || 0));
    return {
      targetSlot: Number(ln.targetSlot ?? (24 + (idx % 12))),
      muted: Boolean(ln.muted),
      solo: Boolean(ln.solo),
      steps
    };
  });
  return s;
}

function persistSavedThalaPatterns() {
  try { localStorage.setItem('panchathurya3_saved_thala', JSON.stringify(state.savedThalaPatterns)); } catch (_) {}
  renderSavedPatternsDropdown();
  triggerAutoSave();
}

function renderSavedPatternsDropdown() {
  const sel = document.getElementById('seqSavedSelect');
  if (!sel) return;
  const prev = sel.value;
  sel.innerHTML = `<option value="">Saved Thala (${state.savedThalaPatterns.length})</option>`;
  state.savedThalaPatterns.forEach((pat) => {
    const opt = document.createElement('option');
    opt.value = pat.id;
    opt.textContent = `${pat.name} [${pat.timeSignature || '4/4'}]`;
    sel.appendChild(opt);
  });
  if (state.savedThalaPatterns.some((p) => p.id === prev)) sel.value = prev;
}

function syncLaunchpadLeds() {
  if (!state.midiAccess) return;
  const seq = normalizeSeqPattern(currentPreset().sequencer);
  const outs = Array.from(state.midiAccess.outputs.values());
  if (!outs.length) return;
  // Map first 4 lanes x first 8 steps to Launchpad notes (36..67 and Programmer 81..88 / 71..78 / 61..68 / 51..58)
  const progRows = [81, 71, 61, 51];
  for (const out of outs) {
    for (let r = 0; r < Math.min(4, seq.lanes.length); r++) {
      for (let c = 0; c < Math.min(8, seq.stepCount); c++) {
        const lvl = seq.lanes[r].steps[c] || 0;
        const isPlay = state.seqStep === c;
        const vel = isPlay ? 5 : (lvl === 2 ? 9 : (lvl === 1 ? 21 : 0)); // Launchpad RGB palette: 5=Red, 9=Amber, 21=Green
        try { out.send([0x90, progRows[r] + c, vel]); } catch (_) {}
      }
    }
  }
}

async function initLaunchpadMidi(fromUserClick = false) {
  const btn = document.getElementById('btnLaunchpadSync');
  const lbl = document.getElementById('launchpadStatus');
  if (!navigator.requestMIDIAccess) {
    if (fromUserClick) showToast('Web MIDI not supported in this host; DAW MIDI In still active');
    return;
  }
  try {
    const access = await navigator.requestMIDIAccess({ sysex: false });
    state.midiAccess = access;
    const attach = () => {
      const inputs = Array.from(access.inputs.values());
      inputs.forEach((inp) => {
        const isLaunchpad = /launchpad/i.test(inp.name || '');
        inp.onmidimessage = (ev) => {
          const [status, d1, d2] = ev.data || [];
          const cmd = status & 0xf0;
          if (cmd === 0x90 && d2 > 0) {
            // Launchpad Play/Stop toggle (note 89 or 19)
            if (isLaunchpad && (d1 === 89 || d1 === 19)) { toggleSequencerPlay(); return; }
            // Launchpad Programmer 8x8 step toggle ONLY for actual Launchpad hardware while Sequencer is open
            if (isLaunchpad && state.viewMode === 'seq') {
              const progRows = [81, 71, 61, 51];
              for (let r = 0; r < progRows.length; r++) {
                if (d1 >= progRows[r] && d1 < progRows[r] + 8) {
                  const seq = normalizeSeqPattern(currentPreset().sequencer);
                  const col = d1 - progRows[r];
                  if (r < seq.lanes.length && col < seq.stepCount) {
                    seq.lanes[r].steps[col] = (seq.lanes[r].steps[col] + 1) % 3;
                    sendNative('updateSeq', { sequencer: seq });
                    renderSequencerGrid();
                    syncLaunchpadLeds();
                    return;
                  }
                }
              }
            }
            // Avoid double-triggering notes inside DAW plugins (DAW MIDI already routes directly to C++ processBlock)
            if (isNativePlugin) return;
            // Lane triggers (notes 24..35)
            const seq = normalizeSeqPattern(currentPreset().sequencer);
            if (d1 >= 24 && d1 < 24 + seq.lanes.length) {
              const slotIdx = seq.lanes[d1 - 24].targetSlot;
              audio.triggerSlot(currentPreset().slots[slotIdx], currentPreset().slots, d2 / 127);
              return;
            }
            // Standard 36-pad triggers (C2..B4 = 48..83)
            if (d1 >= 48 && d1 <= 83) {
              const slotIdx = d1 - 48;
              selectSlot(slotIdx);
              audio.triggerSlot(currentPreset().slots[slotIdx], currentPreset().slots, d2 / 127);
            }
          } else if (cmd === 0x80 || (cmd === 0x90 && d2 === 0)) {
            if (!isNativePlugin && d1 >= 48 && d1 <= 83) {
              const slotIdx = d1 - 48;
              if (currentPreset().slots[slotIdx]?.isLoop) audio.stopSlot(slotIdx);
            }
          } else if (cmd === 0xb0 && d1 === 104 && d2 >= 64) {
            if (!isNativePlugin || isLaunchpad) toggleSequencerPlay();
          }
        };
      });
      if (inputs.length > 0) {
        state.midiConnectedName = inputs[0].name || 'MIDI Launchpad';
        btn?.classList.add('connected');
        if (lbl) lbl.textContent = `MIDI: ${state.midiConnectedName.slice(0, 16)}`;
        syncLaunchpadLeds();
      } else {
        state.midiConnectedName = '';
        btn?.classList.remove('connected');
        if (lbl) lbl.textContent = 'Launchpad MIDI';
      }
    };
    attach();
    access.onstatechange = attach;
    if (fromUserClick) {
      showToast(state.midiConnectedName ? `Launchpad connected: ${state.midiConnectedName}` : 'Listening for MIDI Launchpad / Controller...');
    }
  } catch (err) {
    if (fromUserClick) showToast('MIDI access denied or unavailable');
  }
}

function renderSequencerGrid() {
  const seq = normalizeSeqPattern(currentPreset().sequencer);
  currentPreset().sequencer = seq;

  const tsMeta = TIME_SIGNATURES[seq.timeSignature] || TIME_SIGNATURES['4/4'];
  const seqOverlay = document.getElementById('seqOverlay');
  if (seqOverlay) seqOverlay.style.setProperty('--seq-steps', String(seq.stepCount));

  const tsSel = document.getElementById('seqTimeSigSelect');
  if (tsSel) tsSel.value = seq.timeSignature;
  const rtSel = document.getElementById('seqRateSelect');
  if (rtSel) rtSel.value = String(seq.rateDivision ?? 1);

  renderSavedPatternsDropdown();

  const ruler = document.getElementById('seqRuler');
  if (ruler) {
    ruler.innerHTML = `<span class="seq-ruler-lbl">THALA LANES (${seq.timeSignature} • ${seq.lanes.length})</span>`;
    for (let s = 0; s < seq.stepCount; s++) {
      const isBeat = tsMeta.beats.includes(s);
      const led = document.createElement('div');
      led.className = `seq-led ${isBeat ? 'beat' : ''} ${state.seqStep === s ? 'playing' : ''}`;
      led.dataset.step = s;
      led.textContent = s + 1;
      ruler.appendChild(led);
    }
  }

  const grid = document.getElementById('seqGrid');
  grid.innerHTML = '';

  const swRange = document.getElementById('seqSwingRange');
  const swVal = document.getElementById('seqSwingVal');
  if (swRange && swVal) {
    const swPct = Math.round((seq.swing || 0) * 100);
    swRange.value = String(swPct);
    swVal.textContent = `${swPct}%`;
  }

  seq.lanes.forEach((lane, lIdx) => {
    const row = document.createElement('div');
    row.className = 'seq-lane';
    row.dataset.lane = lIdx;

    const muteBtn = document.createElement('button');
    muteBtn.className = `lane-ms-btn ${lane.muted ? 'mute-on' : ''}`;
    muteBtn.textContent = 'M';
    muteBtn.title = 'Mute Lane';
    muteBtn.addEventListener('click', () => {
      lane.muted = !lane.muted;
      sendNative('updateSeq', { sequencer: seq });
      renderSequencerGrid();
    });
    row.appendChild(muteBtn);

    const soloBtn = document.createElement('button');
    soloBtn.className = `lane-ms-btn ${lane.solo ? 'solo-on' : ''}`;
    soloBtn.textContent = 'S';
    soloBtn.title = 'Solo Lane';
    soloBtn.addEventListener('click', () => {
      lane.solo = !lane.solo;
      sendNative('updateSeq', { sequencer: seq });
      renderSequencerGrid();
    });
    row.appendChild(soloBtn);

    const sel = document.createElement('select');
    currentPreset().slots.forEach((s) => {
      const opt = document.createElement('option');
      opt.value = s.slotIndex;
      opt.textContent = `${midiToName(s.midiNote)} ${s.name}`;
      sel.appendChild(opt);
    });
    sel.value = String(lane.targetSlot);
    sel.addEventListener('change', (e) => {
      lane.targetSlot = Number(e.target.value);
      sendNative('updateSeq', { sequencer: seq });
      triggerAutoSave();
    });
    row.appendChild(sel);

    const delBtn = document.createElement('button');
    delBtn.className = 'lane-del-btn';
    delBtn.textContent = '×';
    delBtn.title = seq.lanes.length > 1 ? 'Remove this row' : 'At least 1 row required';
    delBtn.disabled = seq.lanes.length <= 1;
    delBtn.addEventListener('click', () => {
      if (seq.lanes.length <= 1) return;
      seq.lanes.splice(lIdx, 1);
      sendNative('updateSeq', { sequencer: seq });
      renderSequencerGrid();
      triggerAutoSave();
    });
    row.appendChild(delBtn);

    lane.steps.forEach((lvl, sIdx) => {
      const isBeat = tsMeta.beats.includes(sIdx);
      const cell = document.createElement('div');
      cell.className = `seq-cell ${isBeat ? 'beat-start' : ''} ${lvl === 1 ? 'lvl-1' : lvl === 2 ? 'lvl-2' : ''} ${state.seqStep === sIdx ? 'playing' : ''}`;
      cell.dataset.step = sIdx;
      cell.addEventListener('click', () => {
        lane.steps[sIdx] = (lane.steps[sIdx] + 1) % 3;
        sendNative('updateSeq', { sequencer: seq });
        renderSequencerGrid();
        syncLaunchpadLeds();
        triggerAutoSave();
      });
      row.appendChild(cell);
    });
    grid.appendChild(row);
  });
}

function toggleSequencerPlay() {
  state.seqPlaying = !state.seqPlaying;
  const btn = document.getElementById('btnSeqPlay');
  btn.innerHTML = state.seqPlaying ? `${SVG_ICONS.stop}<span>Stop Thala</span>` : `${SVG_ICONS.play}<span>Play Thala</span>`;

  if (isNativePlugin) {
    sendNative('setSeqPlay', { playing: state.seqPlaying });
    return;
  }

  if (state.seqTimer) { clearTimeout(state.seqTimer); state.seqTimer = null; }
  if (!state.seqPlaying) { state.seqStep = -1; renderSequencerGrid(); syncLaunchpadLeds(); return; }

  const tickStep = () => {
    if (!state.seqPlaying) return;
    const seq = normalizeSeqPattern(currentPreset().sequencer);
    const divMult = [2, 4, 6][seq.rateDivision || 1];
    const baseMs = (60000 / Math.max(40, state.seqBpm)) / divMult;
    state.seqStep = (state.seqStep + 1) % seq.stepCount;

    const anySolo = seq.lanes.some((l) => l.solo);
    const laneEls = document.querySelectorAll('.seq-lane');
    seq.lanes.forEach((lane, lIdx) => {
      let fired = false;
      if (!lane.muted && (!anySolo || lane.solo)) {
        const st = lane.steps[state.seqStep];
        if (st > 0 && currentPreset().slots[lane.targetSlot]) {
          audio.triggerSlot(currentPreset().slots[lane.targetSlot], currentPreset().slots, st === 2 ? 1.0 : 0.62);
          fired = true;
        }
      }
      if (laneEls[lIdx]) laneEls[lIdx].classList.toggle('lane-firing', fired);
    });

    document.querySelectorAll('.seq-cell').forEach((c) => c.classList.toggle('playing', Number(c.dataset.step) === state.seqStep));
    document.querySelectorAll('.seq-led').forEach((l) => l.classList.toggle('playing', Number(l.dataset.step) === state.seqStep));
    syncLaunchpadLeds();

    const swingAmt = (seq.swing || 0) * baseMs * 0.65;
    const nextDelay = (state.seqStep % 2 === 0) ? (baseMs + swingAmt) : Math.max(28, baseMs - swingAmt);
    state.seqTimer = setTimeout(tickStep, nextDelay);
  };
  tickStep();
}

function setViewMode(mode) {
  state.viewMode = mode;
  document.getElementById('btnStage').classList.toggle('active', mode === 'stage');
  document.getElementById('btnEditToggle').classList.toggle('active', mode === 'edit');
  document.getElementById('btnSettingsOpen').classList.toggle('active', mode === 'settings');

  document.getElementById('stageControls').classList.toggle('hidden', mode !== 'stage' && mode !== 'fx');
  document.getElementById('editOverlay').classList.toggle('hidden', mode !== 'edit');
  document.getElementById('fxOverlay').classList.toggle('hidden', mode !== 'fx');
  document.getElementById('settingsOverlay').classList.toggle('hidden', mode !== 'settings');
  document.getElementById('seqOverlay').classList.toggle('hidden', mode !== 'seq');
}

function refreshUI() {
  const p = currentPreset();
  audio.keyRoot = p.keyRoot;
  audio.speedIndex = p.speedIndex;

  const scaleLbl = p.keyScale === 1 ? 'Major' : 'Minor';
  document.getElementById('keyDisplayText').textContent = (p.keyRoot < 0 || p.keyRoot === undefined)
    ? 'Original'
    : `${NOTE_NAMES[p.keyRoot]} ${scaleLbl}`;
  const speedLabels = ['1/2x', '1x', '2x', 'Sync'];
  document.getElementById('speedDisplayText').textContent = speedLabels[p.speedIndex] || '1x';
  document.querySelectorAll('.speed-opt').forEach((el) => el.classList.toggle('active', Number(el.dataset.speed) === p.speedIndex));

  document.getElementById('brandLogo').textContent = spacedTitle(state.pluginTitle);
  document.getElementById('packTitleDisplay').textContent = spacedTitle(state.packTitle);
  const seqTitleEl = document.getElementById('seqEngineTitle');
  if (seqTitleEl && !seqTitleEl.querySelector('input')) {
    seqTitleEl.textContent = (state.seqTitle || 'SRI LANKAN THALA ENGINE').toUpperCase();
  }

  refreshPresetsDisplay();
  renderKnobs();
  refreshModifierButtons();
  refreshEditPanel();
  renderSequencerGrid();
  renderLibraryList();
  updateSlotHint(state.selectedSlot);

  document.querySelectorAll('.hex-pad').forEach((el) => {
    const idx = Number(el.dataset.slot);
    el.classList.toggle('has-wav', Boolean(p.slots[idx].sourceFilePath));
    el.classList.toggle('selected', idx === state.selectedSlot);
  });
}

function bindEvents() {
  // Navigation & Overlays
  document.getElementById('btnStage').addEventListener('click', () => setViewMode('stage'));
  document.getElementById('btnEditToggle').addEventListener('click', () => setViewMode(state.viewMode === 'edit' ? 'stage' : 'edit'));
  document.getElementById('btnCloseEdit').addEventListener('click', () => setViewMode('stage'));
  document.getElementById('btnFxPanelOpen').addEventListener('click', () => setViewMode(state.viewMode === 'fx' ? 'stage' : 'fx'));
  document.getElementById('btnCloseFx').addEventListener('click', () => setViewMode('stage'));
  document.getElementById('btnSettingsOpen').addEventListener('click', () => setViewMode(state.viewMode === 'settings' ? 'stage' : 'settings'));
  document.getElementById('btnOptions').addEventListener('click', () => setViewMode(state.viewMode === 'settings' ? 'stage' : 'settings'));
  document.getElementById('btnCloseSettings').addEventListener('click', () => setViewMode('stage'));
  document.getElementById('btnOpenSeqFromEdit').addEventListener('click', () => setViewMode('seq'));
  document.getElementById('btnOpenSeqFromSettings').addEventListener('click', () => setViewMode('seq'));
  document.getElementById('btnSeqTop')?.addEventListener('click', () => setViewMode(state.viewMode === 'seq' ? 'stage' : 'seq'));
  document.getElementById('btnCloseSeq').addEventListener('click', () => setViewMode('stage'));
  document.getElementById('btnOpenFalconAccess')?.addEventListener('click', () => {
    const msgEl = document.getElementById('falconStatusMsg');
    if (msgEl) msgEl.textContent = 'Opening Falcon Access... Waiting for activation signal...';
    sendNative('openFalconAccess', {});
  });
  document.getElementById('btnCopyMachineId')?.addEventListener('click', () => {
    const id = state.falconMachineId || '';
    if (!id) return;
    if (isNativePlugin) {
      sendNative('copyMachineId', {});
    } else if (navigator.clipboard?.writeText) {
      navigator.clipboard.writeText(id).catch(() => {
        const ta = document.createElement('textarea');
        ta.value = id;
        ta.style.position = 'fixed';
        ta.style.opacity = '0';
        document.body.appendChild(ta);
        ta.select();
        try { document.execCommand('copy'); } catch (_) {}
        ta.remove();
      });
    } else {
      const ta = document.createElement('textarea');
      ta.value = id;
      ta.style.position = 'fixed';
      ta.style.opacity = '0';
      document.body.appendChild(ta);
      ta.select();
      try { document.execCommand('copy'); } catch (_) {}
      ta.remove();
    }
    const btn = document.getElementById('btnCopyMachineId');
    if (btn) {
      btn.textContent = 'Copied!';
      setTimeout(() => { btn.textContent = 'Copy Machine ID'; }, 1500);
    }
  });

  // Left My Library Drawer
  const toggleDrawer = () => {
    const dr = document.getElementById('leftDrawer');
    dr.classList.toggle('open');
    document.querySelector('#drawerTab .tab-chev').innerHTML = dr.classList.contains('open') ? SVG_ICONS.chevronLeft : SVG_ICONS.chevronRight;
  };
  document.getElementById('drawerTab').addEventListener('click', toggleDrawer);
  document.getElementById('btnAtlas').addEventListener('click', toggleDrawer);
  document.getElementById('libPackCard').addEventListener('click', toggleDrawer);

  const pickFolderHandler = async () => {
    const res = await api.pickWavFolder();
    if (res && res.files) {
      state.libraryFiles = res.files;
      document.getElementById('libPathDisplay').value = res.folderPath;
      renderLibraryList();
      if (!document.getElementById('leftDrawer').classList.contains('open')) toggleDrawer();
    }
  };
  document.getElementById('btnScanFolder').addEventListener('click', pickFolderHandler);
  document.getElementById('btnDrawerPickFolder').addEventListener('click', pickFolderHandler);
  document.getElementById('btnRelocateLib').addEventListener('click', pickFolderHandler);
  document.getElementById('btnAutoMapFolder').addEventListener('click', autoMapLibraryToPreset);
  document.getElementById('tabLibKeys').addEventListener('click', () => { state.drawerTab = 'keys'; renderLibraryList(); });
  document.getElementById('tabLibWavs').addEventListener('click', () => { state.drawerTab = 'wavs'; renderLibraryList(); });
  document.getElementById('libSearchInput').addEventListener('input', renderLibraryList);
  document.getElementById('btnLibSearchToggle').addEventListener('click', () => document.getElementById('libSearchInput').focus());

  // Preset Popover
  document.getElementById('btnPresetDropdown').addEventListener('click', () => {
    const pop = document.getElementById('presetPopover');
    pop.classList.toggle('hidden');
    if (!pop.classList.contains('hidden')) renderPresetPopover();
  });
  document.getElementById('btnFav').addEventListener('click', () => {
    currentPreset().favorite = !currentPreset().favorite;
    sendNative('toggleFavorite', { idx: state.activePresetIdx });
    refreshPresetsDisplay();
  });
  document.getElementById('btnPrevPreset').addEventListener('click', () => {
    audio.stopAll(); state.activePresetIdx = (state.activePresetIdx - 1 + state.presets.length) % state.presets.length;
    sendNative('selectPreset', { idx: state.activePresetIdx });
    syncDrawerInputsToPreset();
    refreshUI();
  });
  document.getElementById('btnNextPreset').addEventListener('click', () => {
    audio.stopAll(); state.activePresetIdx = (state.activePresetIdx + 1) % state.presets.length;
    sendNative('selectPreset', { idx: state.activePresetIdx });
    syncDrawerInputsToPreset();
    refreshUI();
  });
  const createInstrumentBank = (cloneCurrentSlots = false, sourceEl = 'author') => {
    const inst = sourceEl === 'drawer'
      ? ((document.getElementById('drawerInstInput')?.value || '').trim() || 'Geta Bera')
      : ((document.getElementById('authorInstInput')?.value || '').trim() || (document.getElementById('drawerInstInput')?.value || '').trim() || 'Geta Bera');
    const variation = sourceEl === 'drawer'
      ? (document.getElementById('drawerVarSelect')?.value || 'Loops')
      : (document.getElementById('authorVarSelect')?.value || 'Loops');
    const customTitle = sourceEl === 'author' ? (document.getElementById('authorPresetInput')?.value || '').trim() : '';
    if (cloneCurrentSlots) {
      const name = customTitle || `${inst} - ${variation}`;
      const base = createDefaultPreset(state.presets.length + 1, 'User Presets', inst, variation);
      base.slots = currentPreset().slots.map((s) => ({ ...s, instrument: inst, variation }));
      base.name = name;
      state.presets.push(base);
      state.activePresetIdx = state.presets.length - 1;
      state.activeCategory = inst;
      state.activeVariation = 'All';
      syncDrawerInputsToPreset();
      triggerAutoSave();
      renderPresetPopover();
      refreshUI();
    } else {
      ensureInstrumentBank(inst, variation, true, customTitle);
      renderPresetPopover();
    }
    if (document.getElementById('authorPresetInput')) document.getElementById('authorPresetInput').value = '';
  };

  document.querySelectorAll('#varFilterPills .var-pill').forEach((btn) => {
    btn.addEventListener('click', (e) => {
      e.stopPropagation();
      state.activeVariation = btn.dataset.var;
      renderPresetPopover();
    });
  });

  document.getElementById('btnNewPreset').addEventListener('click', (e) => {
    e.stopPropagation();
    createInstrumentBank(false, 'author');
  });
  document.getElementById('btnCreateInstWavs').addEventListener('click', async (e) => {
    e.stopPropagation();
    createInstrumentBank(false, 'author');
    await browseWavForSlot(0);
  });
  document.getElementById('btnDrawerNewInst')?.addEventListener('click', () => {
    createInstrumentBank(false, 'drawer');
  });
  document.getElementById('btnDrawerDelInst')?.addEventListener('click', () => {
    deletePresetAt(state.activePresetIdx);
  });
  document.getElementById('btnNewInstTop')?.addEventListener('click', () => {
    const dr = document.getElementById('leftDrawer');
    if (dr && !dr.classList.contains('open')) toggleDrawer();
    const di = document.getElementById('drawerInstInput');
    const dv = document.getElementById('drawerVarSelect')?.value || 'Loops';
    const typed = di ? di.value.trim() : '';
    if (typed && typed.toLowerCase() !== (currentPreset().instrument || '').toLowerCase()) {
      ensureInstrumentBank(typed, dv, true);
    } else {
      const nextNum = state.presets.length + 1;
      ensureInstrumentBank(`New Instrument ${nextNum}`, dv, true);
    }
    if (di) { di.focus(); di.select(); }
  });
  document.getElementById('drawerInstInput')?.addEventListener('keydown', (e) => {
    if (e.key === 'Enter') {
      e.preventDefault();
      createInstrumentBank(false, 'drawer');
    }
  });
  document.getElementById('drawerInstInput')?.addEventListener('input', (e) => {
    const cur = currentPreset();
    const val = e.target.value.trim();
    if (val && /^New Instrument \d+$/i.test(cur.instrument || '') && !cur.slots.some((s) => s.sourceFilePath)) {
      cur.instrument = val;
      cur.name = `${val} - ${cur.variation || 'Loops'}`;
      cur.slots.forEach((s) => { s.instrument = val; });
      refreshPresetsDisplay();
      triggerAutoSave();
    }
  });

  // KEY Popover (Major / Minor)
  document.getElementById('btnKeyPicker').addEventListener('click', () => {
    const pop = document.getElementById('keyPopover');
    pop.classList.toggle('hidden');
    if (!pop.classList.contains('hidden')) {
      state.keyTabScale = currentPreset().keyScale;
      renderKeyPopover();
    }
  });
  document.getElementById('keyTabMajor').addEventListener('click', () => { state.keyTabScale = 1; renderKeyPopover(); });
  document.getElementById('keyTabMinor').addEventListener('click', () => { state.keyTabScale = 0; renderKeyPopover(); });

  // SPEED Popover
  document.getElementById('btnSpeedPicker').addEventListener('click', () => {
    document.getElementById('speedPopover').classList.toggle('hidden');
  });
  document.querySelectorAll('.speed-opt').forEach((el) => {
    el.addEventListener('click', () => {
      currentPreset().speedIndex = Number(el.dataset.speed);
      sendNative('setSpeed', { speedIndex: currentPreset().speedIndex });
      document.getElementById('speedPopover').classList.add('hidden');
      refreshUI();
    });
  });

  // Close popovers on outside click
  document.addEventListener('click', (e) => {
    if (!e.target.closest('.preset-bar') && !e.target.closest('#presetPopover'))
      document.getElementById('presetPopover').classList.add('hidden');
    if (!e.target.closest('.key-wrap'))
      document.getElementById('keyPopover').classList.add('hidden');
    if (!e.target.closest('.speed-wrap'))
      document.getElementById('speedPopover').classList.add('hidden');
  });

  // Edit Sample Bindings
  document.getElementById('btnBatchWav').addEventListener('click', () => browseWavForSlot(state.selectedSlot));
  document.getElementById('btnLoadSlotWav').addEventListener('click', () => browseWavForSlot(state.selectedSlot));
  document.getElementById('btnClearSlotWav')?.addEventListener('click', () => clearSlotWav(state.selectedSlot));
  document.getElementById('btnAuditionSlot').addEventListener('click', () => audio.triggerSlot(currentPreset().slots[state.selectedSlot], currentPreset().slots));
  document.getElementById('btnStopAll').addEventListener('click', () => audio.stopAll());
  document.getElementById('btnPrevSlotEdit').addEventListener('click', () => selectSlot((state.selectedSlot + 35) % 36));
  document.getElementById('btnNextSlotEdit').addEventListener('click', () => selectSlot((state.selectedSlot + 1) % 36));

  const bindSlotField = (elId, prop, isBool = false, isNum = false) => {
    document.getElementById(elId).addEventListener('input', (e) => {
      const s = currentPreset().slots[state.selectedSlot];
      s[prop] = isBool ? e.target.checked : (isNum ? Number(e.target.value) : e.target.value);
      sendNative('updateSlot', { slot: s });
      if (prop === 'isPitched' || prop === 'rootMidiNote') {
        audio.onModifiersUpdated(currentPreset().slots);
      }
      refreshEditPanel();
      triggerAutoSave();
    });
  };
  bindSlotField('editSlotName', 'name');
  bindSlotField('editSlotInst', 'instrument');
  bindSlotField('editSlotVar', 'variation');
  bindSlotField('chkLoop', 'isLoop', true);
  bindSlotField('chkPitched', 'isPitched', true);
  bindSlotField('editSlotRootKey', 'rootMidiNote', false, true);
  bindSlotField('editChokeGroup', 'chokeGroup', false, true);
  bindSlotField('editSlotSpeed', 'slotSpeed', false, true);
  document.getElementById('editGridSelect').addEventListener('change', () => drawWaveform(currentPreset().slots[state.selectedSlot]));

  // Interactive Waveform Start/End Trim Dragging directly on Canvas
  const wfCanvas = document.getElementById('waveformCanvas');
  wfCanvas.addEventListener('mousedown', (e) => {
    const rect = wfCanvas.getBoundingClientRect();
    const s = currentPreset().slots[state.selectedSlot];
    const normX = Math.max(0, Math.min(1, (e.clientX - rect.left) / rect.width));
    const dragEnd = Math.abs(normX - (s.endNorm ?? 1)) < Math.abs(normX - (s.startNorm || 0));
    const onMove = (ev) => {
      const x = Math.max(0, Math.min(1, (ev.clientX - rect.left) / rect.width));
      if (dragEnd) s.endNorm = Math.max((s.startNorm || 0) + 0.03, x);
      else s.startNorm = Math.min((s.endNorm ?? 1) - 0.03, x);
      drawWaveform(s);
    };
    const onUp = () => {
      window.removeEventListener('mousemove', onMove);
      window.removeEventListener('mouseup', onUp);
    };
    window.addEventListener('mousemove', onMove);
    window.addEventListener('mouseup', onUp);
  });

  document.getElementById('editPlayMode').addEventListener('change', (e) => {
    currentPreset().slots[state.selectedSlot].isLoop = (e.target.value === 'hold');
    refreshEditPanel();
  });
  document.getElementById('editPathMode').addEventListener('change', (e) => {
    currentPreset().slots[state.selectedSlot].reverse = (e.target.value === 'rev');
    refreshEditPanel();
  });

  // Inline Click-to-Rename Plugin Name, Pack Title & Thala Sequencer Title (locked after export)!
  const attachInlineRename = (elId, stateKey, uppercase = true) => {
    const el = document.getElementById(elId);
    if (!el) return;
    el.addEventListener('click', () => {
      if (state.customerLocked || isNativePlugin || el.querySelector('input')) return;
      const inp = document.createElement('input');
      inp.type = 'text';
      inp.className = 'dark-input';
      inp.value = state[stateKey];
      inp.style.textAlign = 'center';
      el.textContent = '';
      el.appendChild(inp);
      inp.focus();
      inp.select();
      let committed = false;
      const commit = () => {
        if (committed) return;
        committed = true;
        const val = inp.value.trim();
        if (val) state[stateKey] = uppercase ? val.toUpperCase() : val;
        inp.remove();
        refreshUI();
        triggerAutoSave();
      };
      inp.addEventListener('blur', commit);
      inp.addEventListener('keydown', (ev) => { if (ev.key === 'Enter') commit(); });
    });
  };
  attachInlineRename('brandLogo', 'pluginTitle');
  attachInlineRename('packTitleDisplay', 'packTitle');
  attachInlineRename('seqEngineTitle', 'seqTitle');

  // Bus Send Toggles & Delay Sync / Ping Pong
  ['1', '2', '3', '4'].forEach((n) => {
    document.getElementById(`chkBus${n}`).addEventListener('change', (e) => {
      audio.setBusFX({ [`bus${n}On`]: e.target.checked });
    });
  });
  document.getElementById('btnDelaySync').addEventListener('click', (e) => {
    e.target.classList.toggle('active');
    audio.setBusFX({ delaySync: e.target.classList.contains('active') });
  });
  document.getElementById('btnDelayPingPong').addEventListener('click', (e) => {
    e.target.classList.toggle('active');
    audio.setBusFX({ delayPingPong: e.target.classList.contains('active') });
  });
  document.getElementById('fxDelayDiv').addEventListener('change', (e) => {
    audio.setBusFX({ delayDiv: Number(e.target.value) });
  });
  document.getElementById('btnQuickSeqPlay').addEventListener('click', (e) => {
    toggleSequencerPlay();
    const btn = e.currentTarget;
    btn.innerHTML = state.seqPlaying ? `${SVG_ICONS.stop}<span>Stop Thala</span>` : `${SVG_ICONS.play}<span>Play Thala</span>`;
  });

  // FX Panel Mode Preset Pills (Vinyl/Cassette/Temple, Bera Punch/Snap/Soft, Mono/Stereo/3D Aura, Reverb Spaces)
  document.querySelectorAll('.fx-mode-pills .fx-pill').forEach((btn) => {
    btn.addEventListener('click', () => {
      const group = btn.parentElement;
      group.querySelectorAll('.fx-pill').forEach((b) => b.classList.remove('active'));
      btn.classList.add('active');
      const p = btn.dataset.preset;
      if (p === 'vinyl') audio.setFXDetail({ lofiBit: 0.18, lofiFreq: 0.22, lofiFlutter: 0.25, lofiDrive: 0.2 });
      else if (p === 'cassette') audio.setFXDetail({ lofiBit: 0.35, lofiFreq: 0.48, lofiFlutter: 0.55, lofiDrive: 0.45 });
      else if (p === 'temple') audio.setFXDetail({ lofiBit: 0.10, lofiFreq: 0.15, lofiFlutter: 0.08, lofiDrive: 0.35 });
      else if (p === 'bera') audio.setFXDetail({ transAttack: 0.72, transSustain: 0.35, transGain: 0.62, transClip: 0.35 });
      else if (p === 'snap') audio.setFXDetail({ transAttack: 0.90, transSustain: 0.15, transGain: 0.55, transClip: 0.5 });
      else if (p === 'soft') audio.setFXDetail({ transAttack: 0.15, transSustain: 0.65, transGain: 0.45, transClip: 0.1 });
      else if (p === 'mono') audio.setFXDetail({ width: 0.0, monoBass: 1.0, haasMs: 0.0 });
      else if (p === 'stereo') audio.setFXDetail({ width: 0.55, monoBass: 0.35, haasMs: 0.3 });
      else if (p === 'aura') audio.setFXDetail({ width: 0.95, monoBass: 0.5, haasMs: 0.85 });
      else if (p === 'hall') audio.setFXDetail({ revMix: 0.45, revEarly: 0.4, revSize: 0.82, revLpf: 0.7, revPreDelay: 0.22 });
      else if (p === 'shrine') audio.setFXDetail({ revMix: 0.62, revEarly: 0.55, revSize: 0.92, revLpf: 0.55, revPreDelay: 0.35 });
      else if (p === 'room') audio.setFXDetail({ revMix: 0.25, revEarly: 0.65, revSize: 0.35, revLpf: 0.85, revPreDelay: 0.05 });
      else if (p === 'shimmer') audio.setFXDetail({ revMix: 0.72, revEarly: 0.3, revSize: 0.96, revLpf: 0.92, revPreDelay: 0.28 });
      currentPreset().lofi = audio.fxDetail.lofiBit;
      currentPreset().transient = audio.fxDetail.transAttack;
      currentPreset().width = audio.fxDetail.width;
      currentPreset().reverb = audio.fxDetail.revMix;
      renderKnobs();
    });
  });

  // Bus 1 Reverb Space Pills
  document.querySelectorAll('[data-buspreset]').forEach((btn) => {
    btn.addEventListener('click', () => {
      btn.parentElement.querySelectorAll('.gold-mini-pill').forEach((b) => b.classList.remove('active'));
      btn.classList.add('active');
      const p = btn.dataset.buspreset;
      if (p === 'hall') audio.setBusFX({ revSize: 0.78, revDensity: 0.65, revPreDelay: 0.20, revDamp: 0.55 });
      else if (p === 'temple') audio.setBusFX({ revSize: 0.92, revDensity: 0.85, revPreDelay: 0.35, revDamp: 0.42 });
      else if (p === 'plate') audio.setBusFX({ revSize: 0.48, revDensity: 0.90, revPreDelay: 0.06, revDamp: 0.78 });
      renderAllRotaryKnobs();
    });
  });

  // Sequencer & Tempo Controls (Host / Manual Sync + Default Reset)
  const applyTempoBpm = (bpmVal, mode = null) => {
    state.seqBpm = Math.max(40, Math.min(240, Math.round(Number(bpmVal) || 120)));
    if (mode) state.tempoMode = mode;
    const stIn = document.getElementById('stageTempoInput');
    const sqIn = document.getElementById('seqBpmInput');
    const seqTopIn = document.getElementById('seqTempoInput');
    if (stIn) stIn.value = String(state.seqBpm);
    if (sqIn) sqIn.value = String(state.seqBpm);
    if (seqTopIn) seqTopIn.value = String(state.seqBpm);
    const modeBtn = document.getElementById('btnTempoMode');
    const seqModeBtn = document.getElementById('btnSeqTempoMode');
    [modeBtn, seqModeBtn].forEach((b) => {
      if (!b) return;
      b.textContent = state.tempoMode === 'manual' ? 'MAN' : 'HOST';
      b.classList.toggle('manual', state.tempoMode === 'manual');
    });
    audio.setBusFX({ bpm: state.seqBpm });
    audio.onModifiersUpdated(currentPreset().slots);
    sendNative('setTempo', { bpm: state.seqBpm, mode: state.tempoMode });
  };

  document.getElementById('stageTempoInput').addEventListener('change', (e) => applyTempoBpm(e.target.value, 'manual'));
  document.getElementById('stageTempoInput').addEventListener('keydown', (e) => {
    if (e.key === 'Enter') {
      e.preventDefault();
      applyTempoBpm(e.target.value, 'manual');
      e.target.blur();
    }
  });
  document.getElementById('btnTempoMode').addEventListener('click', () => applyTempoBpm(state.seqBpm, state.tempoMode === 'manual' ? 'host' : 'manual'));
  document.getElementById('btnTempoReset').addEventListener('click', () => applyTempoBpm(120, 'host'));
  document.getElementById('btnResetTempoSettings').addEventListener('click', () => applyTempoBpm(120, 'host'));
  document.getElementById('btnBpmMinus').addEventListener('click', () => applyTempoBpm(state.seqBpm - 2, 'manual'));
  document.getElementById('btnBpmPlus').addEventListener('click', () => applyTempoBpm(state.seqBpm + 2, 'manual'));

  let lastTapMs = 0;
  document.getElementById('btnTapTempo').addEventListener('click', () => {
    const now = performance.now();
    if (lastTapMs > 0 && now - lastTapMs < 1800) {
      const bpm = Math.round(60000 / Math.max(250, now - lastTapMs));
      applyTempoBpm(bpm, 'manual');
    }
    lastTapMs = now;
  });

  document.querySelectorAll('[data-fade]').forEach((b) => {
    b.addEventListener('click', () => {
      b.parentElement.querySelectorAll('.gold-mini-pill').forEach((x) => x.classList.remove('active'));
      b.classList.add('active');
    });
  });

  document.getElementById('btnSeqPlay').addEventListener('click', toggleSequencerPlay);
  document.getElementById('btnSeqTempoMode')?.addEventListener('click', () => applyTempoBpm(state.seqBpm, state.tempoMode === 'manual' ? 'host' : 'manual'));
  document.getElementById('btnSeqBpmMinus')?.addEventListener('click', () => applyTempoBpm(state.seqBpm - 2, 'manual'));
  document.getElementById('btnSeqBpmPlus')?.addEventListener('click', () => applyTempoBpm(state.seqBpm + 2, 'manual'));
  document.getElementById('seqTempoInput')?.addEventListener('change', (e) => applyTempoBpm(e.target.value, 'manual'));
  document.getElementById('seqTempoInput')?.addEventListener('keydown', (e) => {
    if (e.key === 'Enter') { e.preventDefault(); applyTempoBpm(e.target.value, 'manual'); e.target.blur(); }
  });
  document.getElementById('seqTimeSigSelect')?.addEventListener('change', (e) => {
    const ts = e.target.value;
    const seq = normalizeSeqPattern(currentPreset().sequencer);
    seq.timeSignature = ts;
    seq.stepCount = TIME_SIGNATURES[ts]?.steps || 16;
    currentPreset().sequencer = normalizeSeqPattern(seq);
    sendNative('updateSeq', { sequencer: currentPreset().sequencer });
    renderSequencerGrid();
    triggerAutoSave();
  });
  document.getElementById('btnSeqAddLane')?.addEventListener('click', () => {
    const seq = normalizeSeqPattern(currentPreset().sequencer);
    if (seq.lanes.length >= 12) { showToast('Maximum 12 Thala lanes reached'); return; }
    const nextSlot = (24 + seq.lanes.length) % 36;
    seq.lanes.push({ targetSlot: nextSlot, muted: false, solo: false, steps: new Array(seq.stepCount).fill(0) });
    sendNative('updateSeq', { sequencer: seq });
    renderSequencerGrid();
    triggerAutoSave();
  });
  document.getElementById('btnSeqSavePattern')?.addEventListener('click', () => {
    const nameEl = document.getElementById('seqPatternName');
    const seq = normalizeSeqPattern(currentPreset().sequencer);
    const name = (nameEl?.value.trim()) || `Thala ${seq.timeSignature} #${state.savedThalaPatterns.length + 1}`;
    const entry = {
      id: `thala_${Date.now()}`,
      name,
      timeSignature: seq.timeSignature,
      stepCount: seq.stepCount,
      rateDivision: seq.rateDivision,
      swing: seq.swing,
      lanes: JSON.parse(JSON.stringify(seq.lanes))
    };
    state.savedThalaPatterns.push(entry);
    if (nameEl) nameEl.value = '';
    persistSavedThalaPatterns();
    const sel = document.getElementById('seqSavedSelect');
    if (sel) sel.value = entry.id;
    showToast(`Saved Thala: ${name}`);
  });
  document.getElementById('seqSavedSelect')?.addEventListener('change', (e) => {
    const pat = state.savedThalaPatterns.find((p) => p.id === e.target.value);
    if (!pat) return;
    currentPreset().sequencer = normalizeSeqPattern(JSON.parse(JSON.stringify(pat)));
    sendNative('updateSeq', { sequencer: currentPreset().sequencer });
    renderSequencerGrid();
    syncLaunchpadLeds();
    showToast(`Loaded Thala: ${pat.name}`);
  });
  document.getElementById('btnSeqDelPattern')?.addEventListener('click', () => {
    const sel = document.getElementById('seqSavedSelect');
    const id = sel?.value;
    if (!id) { showToast('Select a saved Thala to delete'); return; }
    const idx = state.savedThalaPatterns.findIndex((p) => p.id === id);
    if (idx < 0) return;
    const removed = state.savedThalaPatterns.splice(idx, 1)[0];
    persistSavedThalaPatterns();
    showToast(`Deleted Thala: ${removed.name}`);
  });
  document.getElementById('btnLaunchpadSync')?.addEventListener('click', () => initLaunchpadMidi(true));

  document.getElementById('seqStyleSelect')?.addEventListener('change', (e) => {
    currentPreset().sequencer = createThalaPattern(Number(e.target.value));
    sendNative('loadThalaStyle', { style: Number(e.target.value) });
    renderSequencerGrid();
  });
  document.getElementById('seqRateSelect').addEventListener('change', (e) => {
    currentPreset().sequencer.rateDivision = Number(e.target.value);
    sendNative('updateSeq', { sequencer: currentPreset().sequencer });
    if (state.seqPlaying) { toggleSequencerPlay(); toggleSequencerPlay(); }
  });
  document.getElementById('seqSwingRange').addEventListener('input', (e) => {
    const pct = Number(e.target.value);
    currentPreset().sequencer.swing = pct / 100;
    document.getElementById('seqSwingVal').textContent = `${pct}%`;
    sendNative('updateSeq', { sequencer: currentPreset().sequencer });
  });
  document.getElementById('btnSeqEuclid').addEventListener('click', () => {
    const seq = normalizeSeqPattern(currentPreset().sequencer);
    const hits = [5, 7, 3, 4, 6, 5, 7, 3];
    const n = seq.stepCount;
    seq.lanes.forEach((ln, idx) => {
      const k = Math.min(n, hits[idx % hits.length]);
      ln.steps = Array.from({ length: n }, (_, i) => ((i * k) % n < k ? (i % 4 === 0 ? 2 : 1) : 0));
    });
    sendNative('updateSeq', { sequencer: seq });
    renderSequencerGrid();
    syncLaunchpadLeds();
  });
  document.getElementById('btnSeqRandom').addEventListener('click', () => {
    const seq = normalizeSeqPattern(currentPreset().sequencer);
    const n = seq.stepCount;
    seq.lanes.forEach((ln) => {
      ln.steps = Array.from({ length: n }, (_, i) => (i % 4 === 0 && Math.random() > 0.35 ? 2 : (Math.random() > 0.72 ? 1 : 0)));
    });
    sendNative('updateSeq', { sequencer: seq });
    renderSequencerGrid();
    syncLaunchpadLeds();
  });
  document.getElementById('btnSeqClear').addEventListener('click', () => {
    const seq = normalizeSeqPattern(currentPreset().sequencer);
    seq.lanes.forEach((ln) => { ln.steps = new Array(seq.stepCount).fill(0); });
    sendNative('updateSeq', { sequencer: seq });
    renderSequencerGrid();
    syncLaunchpadLeds();
  });
  document.getElementById('seqBpmInput').addEventListener('input', (e) => {
    applyTempoBpm(e.target.value, 'manual');
  });
  document.getElementById('chkAutoTempoSync').addEventListener('change', (e) => {
    applyTempoBpm(state.seqBpm, e.target.checked ? 'host' : 'manual');
  });
  document.getElementById('selOctaveShift')?.addEventListener('change', (e) => {
    sendNative('setOctaveShift', { offset: Number(e.target.value) });
  });
  document.querySelectorAll('input[name="uiScale"]').forEach((r) => {
    r.addEventListener('change', (e) => {
      const sc = Number(e.target.value) / 100;
      if (isNativePlugin) sendNative('setScale', { scale: sc });
      else document.getElementById('app').style.zoom = `${sc}`;
    });
  });

  // Custom Stage Background + Project Save/Load
  const pickBgHandler = async () => {
    const imgPath = await api.pickStageImage();
    if (imgPath) {
      state.stageImagePath = imgPath;
      const url = `url("file:///${imgPath.replace(/\\/g, '/')}")`;
      document.getElementById('stageBg').style.backgroundImage = url;
      document.getElementById('libPackThumb').style.backgroundImage = url;
      triggerAutoSave();
    }
  };
  document.getElementById('btnChangeBg').addEventListener('click', pickBgHandler);
  document.getElementById('btnQuickBg').addEventListener('click', pickBgHandler);

  document.querySelector('.stage-container').addEventListener('dragover', (e) => e.preventDefault());
  document.querySelector('.stage-container').addEventListener('drop', (e) => {
    const files = Array.from(e.dataTransfer.files || []);
    const img = files.find((f) => /\.(png|jpe?g|webp)$/i.test(f.name));
    if (img) {
      e.preventDefault();
      const imgPath = api.getPathForFile(img) || img.path;
      if (imgPath) {
        state.stageImagePath = imgPath;
        const url = `url("file:///${imgPath.replace(/\\/g, '/')}")`;
        document.getElementById('stageBg').style.backgroundImage = url;
        document.getElementById('libPackThumb').style.backgroundImage = url;
      }
    }
  });

  document.getElementById('btnSaveProject').addEventListener('click', () => saveProjectFlow(false));
  document.getElementById('btnSaveProjTop')?.addEventListener('click', () => saveProjectFlow(false));
  const openProjectHandler = async () => {
    const loaded = await api.loadProjectJson();
    if (loaded) {
      await restoreProjectData(loaded, false);
      triggerAutoSave();
    }
  };
  document.getElementById('btnLoadProject').addEventListener('click', openProjectHandler);
  document.getElementById('btnOpenProjTop')?.addEventListener('click', openProjectHandler);

  window.addEventListener('keydown', (e) => {
    if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 's' && !isNativePlugin) {
      e.preventDefault();
      saveProjectFlow(e.shiftKey);
    }
  });
  window.addEventListener('beforeunload', () => {
    if (!isNativePlugin && !state.customerLocked && api && typeof api.autosaveProject === 'function') {
      try { api.autosaveProject(buildProjectPayload()); } catch (_) {}
    }
  });
  document.getElementById('btnLaunchStandalone').addEventListener('click', async () => {
    const res = await api.launchStandalone();
    if (!res.ok) alert(res.error);
  });

  // Export Modal
  const modal = document.getElementById('exportModal');
  document.getElementById('btnExportOpen').addEventListener('click', () => {
    document.getElementById('expPluginTitle').value = state.pluginTitle;
    document.getElementById('expPackTitle').value = state.packTitle;
    document.getElementById('expAuthor').value = state.author;
    document.getElementById('expVersion').value = state.version;
    document.getElementById('expCode').value = state.pluginCode;
    modal.classList.remove('hidden');
  });
  document.getElementById('btnCloseExport').addEventListener('click', () => modal.classList.add('hidden'));

  // Master Volume Meter + About Modal Bindings
  setupMasterVolumeMeter();
  const aboutModal = document.getElementById('aboutModal');
  document.getElementById('btnAboutOpen')?.addEventListener('click', () => {
    renderAboutModal();
    aboutModal?.classList.remove('hidden');
  });
  document.getElementById('btnCloseAbout')?.addEventListener('click', () => aboutModal?.classList.add('hidden'));
  aboutModal?.addEventListener('click', (e) => {
    if (e.target === aboutModal) aboutModal.classList.add('hidden');
  });
  document.getElementById('aboutNoteInput')?.addEventListener('input', (e) => {
    state.aboutNote = e.target.value;
    const disp = document.getElementById('aboutNoteDisplay');
    if (disp) disp.textContent = state.aboutNote;
    triggerAutoSave();
  });
  document.getElementById('awardTitleInput')?.addEventListener('input', (e) => {
    state.awardTitle = e.target.value;
    const disp = document.getElementById('aboutAwardTitleDisplay');
    if (disp) disp.textContent = state.awardTitle;
    triggerAutoSave();
  });
  document.getElementById('awardDescInput')?.addEventListener('input', (e) => {
    state.awardDescription = e.target.value;
    const disp = document.getElementById('aboutAwardDescDisplay');
    if (disp) disp.textContent = state.awardDescription;
    triggerAutoSave();
  });
  document.getElementById('btnPickAwardImg')?.addEventListener('click', async () => {
    if (!api.pickAwardImage) return;
    const imgPath = await api.pickAwardImage();
    if (imgPath) {
      state.awardImagePath = imgPath;
      renderAboutModal();
      triggerAutoSave();
      showToast('2020 Award image added');
    }
  });
  document.getElementById('btnClearAwardImg')?.addEventListener('click', () => {
    state.awardImagePath = '';
    state.hasAwardImage = false;
    renderAboutModal();
    triggerAutoSave();
  });
  document.getElementById('btnAddCredit')?.addEventListener('click', () => {
    const nEl = document.getElementById('credNameInput');
    const rEl = document.getElementById('credRoleInput');
    const name = nEl?.value.trim() || '';
    const role = rEl?.value.trim() || '';
    if (!name && !role) return;
    if (!Array.isArray(state.credits)) state.credits = [];
    state.credits.push({ name: name || 'Team Member', role: role || 'Contributor' });
    if (nEl) nEl.value = '';
    if (rEl) rEl.value = '';
    renderAboutModal();
    triggerAutoSave();
    showToast(`Added contributor: ${name || role}`);
  });
  document.getElementById('btnPickOutDir').addEventListener('click', async () => {
    const d = await api.pickExportFolder();
    if (d) document.getElementById('expOutputDir').value = d;
  });

  let lastOutDir = '';
  document.getElementById('btnOpenExportDir').addEventListener('click', () => api.openFolder(lastOutDir));
  api.onExportLog((msg) => {
    const logEl = document.getElementById('exportLog');
    logEl.classList.remove('hidden');
    logEl.textContent += msg;
    logEl.scrollTop = logEl.scrollHeight;
  });

  document.getElementById('btnRunExport').addEventListener('click', async () => {
    const btn = document.getElementById('btnRunExport');
    const logEl = document.getElementById('exportLog');
    logEl.classList.remove('hidden');
    logEl.textContent = 'Exporting Panchathurya 3 plugin & WAV pack...\n';
    btn.disabled = true;

    state.pluginTitle = document.getElementById('expPluginTitle').value.trim() || 'Panchathurya 3';
    state.packTitle = document.getElementById('expPackTitle').value.trim() || 'PANCHATHURYA PACK';
    state.author = document.getElementById('expAuthor').value.trim() || 'Panchathurya Audio';
    state.version = document.getElementById('expVersion').value.trim() || '3.0.0';
    state.pluginCode = document.getElementById('expCode').value.trim() || 'Pn3v';
    refreshUI();

    const mode = document.querySelector('input[name="exportMode"]:checked').value;
    const outputDir = document.getElementById('expOutputDir').value.trim();
    lastOutDir = outputDir;

    try {
      const falconMode = document.querySelector('input[name="falconMode"]:checked')?.value || 'bypass';
      const falconProductId = document.getElementById('expFalconProductId').value.trim() || 'panchathurya3';
      const res = await api.exportPlugin({
        outputDir, pluginTitle: state.pluginTitle, packTitle: state.packTitle, seqTitle: state.seqTitle, author: state.author,
        version: state.version, pluginCode: state.pluginCode, stageImagePath: state.stageImagePath,
        presets: state.presets, savedThalaPatterns: state.savedThalaPatterns, exportMode: mode,
        includeVst3: document.getElementById('chkExpVst3').checked,
        includeStandalone: document.getElementById('chkExpStandalone').checked,
        includeWindowsAax: document.getElementById('chkExpWinAax').checked,
        buildWindowsInstaller: document.getElementById('chkExpInstaller').checked,
        buildMacPkgKit: document.getElementById('chkExpMacPkg')?.checked !== false,
        autoMacCloud: document.getElementById('chkAutoMacCloud')?.checked !== false,
        falconRequired: falconMode === 'require',
        falconProductId,
        defaultBpm: state.seqBpm,
        aboutNote: state.aboutNote,
        credits: state.credits,
        awardTitle: state.awardTitle,
        awardDescription: state.awardDescription,
        awardImagePath: state.awardImagePath,
        installToCommonVst3: document.getElementById('chkInstallCommon').checked,
        customerLocked: document.getElementById('chkCustomerLock').checked
      });
      logEl.textContent += `\nSUCCESS!\nPack: ${res.packOutDir}\n`;
      if (res.vst3OutPath) logEl.textContent += `Windows VST3: ${res.vst3OutPath}\n`;
      if (res.standaloneOutPath) logEl.textContent += `Windows Standalone EXE: ${res.standaloneOutPath}\n`;
      if (res.aaxOutPath) logEl.textContent += `Windows Pro Tools AAX: ${res.aaxOutPath}\n`;
      if (res.installerExePath) logEl.textContent += `Windows Setup Installer: ${res.installerExePath}\n`;
      if (res.macPkgPath) logEl.textContent += `macOS AU + VST3 + AAX + App Installer (.pkg): ${res.macPkgPath}\n`;
      if (res.installedVst3Path) logEl.textContent += `Installed to DAW VST3: ${res.installedVst3Path}\n`;
      if (res.kitOutDir) logEl.textContent += `macOS AU / VST3 GitHub Actions Kit: ${res.kitOutDir}\n`;
      res.log.forEach((l) => (logEl.textContent += `${l}\n`));
      document.getElementById('btnOpenExportDir').classList.remove('hidden');
    } catch (err) {
      logEl.textContent += `\nERROR: ${err.message}\n`;
    } finally {
      btn.disabled = false;
    }
  });

  // Computer Keyboard Play
  const keyMap = {
    z: 0, s: 1, x: 2, d: 3, c: 4, v: 5, g: 6, b: 7, h: 8, n: 9, j: 10, m: 11,
    a: 12, k: 14, l: 16, ';': 17,
    q: 24, '2': 25, w: 26, '3': 27, e: 28, r: 29, '5': 30, t: 31, '6': 32, y: 33, '7': 34, u: 35
  };
  const heldKeys = new Set();
  window.addEventListener('keydown', (e) => {
    if (e.target.tagName === 'INPUT' || e.target.tagName === 'SELECT' || e.target.tagName === 'TEXTAREA' || e.target.isContentEditable || state.falconLocked) return;
    if ((e.key === 'Delete' || e.key === 'Backspace') && !state.customerLocked && !isNativePlugin) {
      e.preventDefault();
      clearSlotWav(state.selectedSlot);
      return;
    }
    if (e.key === ' ') { audio.stopAll(); return; }
    const k = e.key.toLowerCase();
    if (keyMap[k] !== undefined && !heldKeys.has(k)) {
      heldKeys.add(k);
      const slotIdx = keyMap[k];
      selectSlot(slotIdx);
      audio.triggerSlot(currentPreset().slots[slotIdx], currentPreset().slots);
    }
  });
  window.addEventListener('keyup', (e) => {
    const k = e.key.toLowerCase();
    if (heldKeys.has(k)) {
      heldKeys.delete(k);
      const slotIdx = keyMap[k];
      if (currentPreset().slots[slotIdx].isLoop) audio.stopSlot(slotIdx);
    }
  });
}

function startMeterLoop() {
  const barEls = Array.from(document.querySelectorAll('.viz-bar'));
  const tick = () => {
    const mask = audio.getActiveSlotMask();
    const maskLo = typeof mask === 'object' ? (mask.lo >>> 0) : (mask >>> 0);
    const maskHi = typeof mask === 'object' ? (mask.hi >>> 0) : 0;
    const playheads = audio.getSlotPlayheads();
    document.querySelectorAll('.hex-pad').forEach((el) => {
      const idx = Number(el.dataset.slot);
      const isPlaying = idx < 32
        ? ((maskLo & (1 << idx)) !== 0)
        : ((maskHi & (1 << (idx - 32))) !== 0);
      el.classList.toggle('active', isPlaying);
      const fillEl = el.querySelector('.hex-fill');
      if (fillEl) fillEl.style.height = isPlaying ? `${Math.round((0.06 + (playheads[idx] || 0) * 0.94) * 100)}%` : '0%';
    });
    const m = audio.getMeters();
    document.getElementById('meterL').style.width = `${Math.min(100, m.l * 130)}%`;
    document.getElementById('meterR').style.width = `${Math.min(100, m.r * 130)}%`;
    const grEl = document.getElementById('grBar');
    if (grEl) grEl.style.width = `${Math.min(100, (m.l + m.r) * 55 * (audio.busFx.compThresh + 0.3))}%`;
    barEls.forEach((b, i) => { b.style.height = `${2 + (m.bars[i] || 0) * 20}px`; });
    requestAnimationFrame(tick);
  };
  requestAnimationFrame(tick);
}

async function init() {
  hydrateSvgIcons();
  initRotaryKnobs();
  buildVisualizerBars();
  buildHexMatrix();
  setupKnobInteractions();
  bindEvents();

  if (isNativePlugin) {
    document.body.classList.add('is-native-plugin');
    const bgUrl = `url("/stage_bg.png?v=${Date.now()}")`;
    document.getElementById('stageBg').style.backgroundImage = bgUrl;
    document.getElementById('libPackThumb').style.backgroundImage = bgUrl;

    window.__JUCE__.backend.addEventListener('fullState', (st) => {
      if (!st) return;
      state.pluginTitle = st.pluginTitle || state.pluginTitle;
      state.packTitle = st.packTitle || state.packTitle;
      state.seqTitle = st.seqTitle || state.seqTitle;
      state.author = st.author || state.author;
      state.version = st.version || state.version;
      state.customerLocked = Boolean(st.customerLocked);
      state.falconLocked = Boolean(st.falconLocked);
      state.falconProductId = st.falconProductId || state.falconProductId;
      state.tempoMode = st.tempoMode === 'manual' ? 'manual' : 'host';
      state.seqBpm = Math.round(Number(st.bpm || 120));
      if (st.outputGainDb !== undefined) {
        state.masterGainDb = Number(st.outputGainDb || 0);
        renderMasterVolumeUI();
      }
      if (st.aboutNote !== undefined) state.aboutNote = String(st.aboutNote || '');
      if (Array.isArray(st.credits)) state.credits = st.credits;
      if (st.awardTitle !== undefined) state.awardTitle = String(st.awardTitle || '');
      if (st.awardDescription !== undefined) state.awardDescription = String(st.awardDescription || '');
      if (st.hasAwardImage !== undefined) state.hasAwardImage = Boolean(st.hasAwardImage);
      if (Array.isArray(st.savedThalaPatterns) && st.savedThalaPatterns.length > 0) {
        const existingIds = new Set(st.savedThalaPatterns.map((p) => p && p.id).filter(Boolean));
        const userOnly = (state.savedThalaPatterns || []).filter((p) => p && p.id && !existingIds.has(p.id));
        state.savedThalaPatterns = [...st.savedThalaPatterns, ...userOnly];
        renderSavedPatternsDropdown();
      }
      renderAboutModal();

      document.body.classList.toggle('customer-locked', state.customerLocked);

      const gate = document.getElementById('falconGateModal');
      if (gate) {
        gate.classList.toggle('hidden', !state.falconLocked);
        const ptEl = document.getElementById('falconProductTitle');
        if (ptEl) ptEl.textContent = (state.pluginTitle || 'Panchathurya 3').toUpperCase();
        const descEl = document.getElementById('falconProductDescName');
        if (descEl) descEl.textContent = state.pluginTitle || 'Panchathurya 3';
        if (st.falconMachineId) {
          state.falconMachineId = String(st.falconMachineId);
          const midEl = document.getElementById('falconMachineIdText');
          if (midEl) midEl.textContent = state.falconMachineId.slice(0, 14) + '...';
        }
        const msgEl = document.getElementById('falconStatusMsg');
        if (msgEl && st.falconMessage) msgEl.textContent = st.falconMessage;
      }

      if (Array.isArray(st.presets) && st.presets.length > 0) {
        state.presets = st.presets.map((p, i) => ({
          ...createDefaultPreset(i + 1, p.category || 'Song Starter Series', p.instrument || 'Temple Ensemble', p.variation || 'Loops'),
          ...p,
          slots: (p.slots || []).map((s, si) => ({
            ...createDefaultPreset(1).slots[si],
            ...s,
            sourceFilePath: s.hasAudio ? (s.relativeWavPath || s.name) : ''
          }))
        }));
      }
      state.activePresetIdx = Math.max(0, Math.min(state.presets.length - 1, Number(st.activePresetIdx || 0)));

      if (st.fx) Object.assign(audio.fxDetail, st.fx);
      if (st.bus) Object.assign(audio.busFx, st.bus);
      if (st.modifiers && typeof st.modifiers === 'object') {
        Object.assign(audio.mods, st.modifiers);
        refreshModifierButtons();
      }
      if (st.octaveShift !== undefined) {
        const octEl = document.getElementById('selOctaveShift');
        if (octEl) octEl.value = String(st.octaveShift);
      }
      if (st.seqPlay !== undefined) {
        state.seqPlaying = Boolean(st.seqPlay);
        const seqBtn = document.getElementById('btnSeqPlay');
        if (seqBtn) {
          seqBtn.innerHTML = state.seqPlaying ? `${SVG_ICONS.stop}<span>Stop Thala</span>` : `${SVG_ICONS.play}<span>Play Thala</span>`;
          seqBtn.classList.toggle('active', state.seqPlaying);
        }
      }

      const stIn = document.getElementById('stageTempoInput');
      const sqIn = document.getElementById('seqBpmInput');
      const seqTopIn = document.getElementById('seqTempoInput');
      if (stIn) stIn.value = String(state.seqBpm);
      if (sqIn) sqIn.value = String(state.seqBpm);
      if (seqTopIn) seqTopIn.value = String(state.seqBpm);
      [document.getElementById('btnTempoMode'), document.getElementById('btnSeqTempoMode')].forEach((mb) => {
        if (!mb) return;
        mb.textContent = state.tempoMode === 'manual' ? 'MAN' : 'HOST';
        mb.classList.toggle('manual', state.tempoMode === 'manual');
      });

      const freshBg = `url("/stage_bg.png?v=${Date.now()}")`;
      document.getElementById('stageBg').style.backgroundImage = freshBg;
      document.getElementById('libPackThumb').style.backgroundImage = freshBg;
      document.getElementById('libPathDisplay').value = st.packPath || 'Bundled Pack';
      document.getElementById('envStatusBadge').textContent = `${state.author} • Native WebView2 Engine`;

      const falcBadge = document.getElementById('falconEnvBadge');
      if (falcBadge) {
        falcBadge.textContent = st.falconRequired
          ? (state.falconLocked ? `Locked • ${state.falconProductId}` : `Licensed • ${state.falconProductId}`)
          : `Unlocked • VST3 + AAX + Standalone`;
      }

      refreshUI();

      if (st.initTab) {
        if (st.initTab === 'edit' && !state.customerLocked) setViewMode('edit');
        else if (st.initTab === 'fx') setViewMode('fx');
        else if (st.initTab === 'seq') setViewMode('seq');
        else if (st.initTab === 'settings') setViewMode('settings');
        else if (st.initTab === 'preset') {
          document.getElementById('presetPopover').classList.remove('hidden');
          renderPresetPopover();
        } else if (st.initTab === 'about') {
          renderAboutModal();
          document.getElementById('aboutModal')?.classList.remove('hidden');
        }
      }
    });

    window.__JUCE__.backend.addEventListener('rtTick', (rt) => {
      if (!rt) return;
      state.nativeRt.activeMask = rt.activeMask || 0;
      state.nativeRt.activeMaskLo = rt.activeMaskLo ?? rt.activeMask ?? 0;
      state.nativeRt.activeMaskHi = rt.activeMaskHi ?? 0;
      if (Array.isArray(rt.playheads)) state.nativeRt.playheads = rt.playheads;
      state.nativeRt.meterL = rt.meterL || 0;
      state.nativeRt.meterR = rt.meterR || 0;
      if (Array.isArray(rt.bars)) state.nativeRt.bars = rt.bars;

      if (rt.seqStep !== undefined && rt.seqStep !== state.seqStep) {
        state.seqStep = rt.seqStep;
        document.querySelectorAll('.seq-cell').forEach((c) => c.classList.toggle('playing', Number(c.dataset.step) === state.seqStep));
        document.querySelectorAll('.seq-led').forEach((l) => l.classList.toggle('playing', Number(l.dataset.step) === state.seqStep));
        const curSeq = currentPreset()?.sequencer;
        if (curSeq && Array.isArray(curSeq.lanes)) {
          const anySolo = curSeq.lanes.some((l) => Boolean(l && l.solo));
          document.querySelectorAll('.seq-lane').forEach((row, li) => {
            const ln = curSeq.lanes[li];
            const fired = Boolean(ln && !ln.muted && (!anySolo || ln.solo) && (ln.steps?.[state.seqStep] || 0) > 0);
            row.classList.toggle('lane-firing', fired);
          });
        }
        syncLaunchpadLeds();
      }

      if (rt.bpm) {
        const b = Math.round(rt.bpm);
        [document.getElementById('stageTempoInput'), document.getElementById('seqTempoInput')].forEach((inp) => {
          if (inp && document.activeElement !== inp && Number(inp.value) !== b) inp.value = String(b);
        });
      }
    });

    sendNative('ready');
    refreshUI();
    startMeterLoop();
    return;
  }

  const env = await api.getEnvironmentInfo();
  state.env = env;
  document.getElementById('expOutputDir').value = env.defaultExportDir;

  if (env.defaultStagePath) {
    state.stageImagePath = env.defaultStagePath;
    const url = `url("file:///${env.defaultStagePath.replace(/\\/g, '/')}")`;
    document.getElementById('stageBg').style.backgroundImage = url;
    document.getElementById('libPackThumb').style.backgroundImage = url;
  }

  if (env.demoWavsDir) {
    state.libraryFiles = await api.scanWavFolder(env.demoWavsDir);
    document.getElementById('libPathDisplay').value = env.demoWavsDir;
    renderLibraryList();
  }

  document.getElementById('envStatusBadge').textContent = env.vst3TemplateAvailable
    ? `Native VST3 Ready • ${env.vst3TemplatePath}`
    : 'Native VST3 template not built yet.';

  if (typeof api.loadAutosave === 'function') {
    try {
      const autoSaved = await api.loadAutosave();
      if (autoSaved && Array.isArray(autoSaved.presets) && autoSaved.presets.length > 0) {
        await restoreProjectData(autoSaved, true);
        showToast(`Restored auto-saved session (${state.presets.length} banks)`, 3200);
      }
    } catch (_) {}
  }

  refreshUI();
  startMeterLoop();
}

init();
