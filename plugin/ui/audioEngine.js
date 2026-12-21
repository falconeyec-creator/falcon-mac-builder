// Complete Sonic-Atlas-Grade Web Audio API Engine for Panchathurya 3 Studio
export class StudioAudioEngine {
  constructor() {
    this.ctx = null;
    this.masterGain = null;
    this.analyserL = null;
    this.analyserR = null;
    this.freqData = null;

    // Macro FX nodes
    this.lofiCrusher = null;
    this.lofiFilter = null;
    this.flutterDelay = null;
    this.flutterLfo = null;
    this.flutterDepth = null;
    this.shaperNode = null;
    this.transientGain = null;
    this.monoBassFilter = null;

    // Resonator (Bus 4)
    this.resonatorFilter = null;
    this.resonatorMix = null;

    // Stereo Width (Mid/Side + Haas)
    this.widthSplitter = null;
    this.widthMerger = null;
    this.haasDelay = null;

    // Delay (Bus 2)
    this.delayL = null;
    this.delayR = null;
    this.delayFbL = null;
    this.delayFbR = null;
    this.delayWet = null;

    // Compressor (Bus 3)
    this.compressor = null;

    // Reverb (Bus 1)
    this.dryGain = null;
    this.earlyGain = null;
    this.earlyDelay = null;
    this.wetGain = null;
    this.revPreDelay = null;
    this.revLpf = null;
    this.revHpf = null;
    this.convolver = null;

    this.activeVoices = new Map();
    this.previewSource = null;
    this.bufferCache = new Map();
    this.stutterTimer = null;

    this.macros = { lofi: 0.08, transient: 0.35, width: 0.55, reverb: 0.38 };
    this.fxDetail = {
      lofiBit: 0.08, lofiFreq: 0.08, lofiFlutter: 0.12, lofiDrive: 0.15,
      transAttack: 0.35, transSustain: 0.3, transGain: 0.5, transClip: 0.2,
      width: 0.55, monoBass: 0.35, haasMs: 0.3,
      revMix: 0.38, revEarly: 0.35, revSize: 0.65, revLpf: 0.72, revPreDelay: 0.15, revHpf: 0.12
    };
    this.busFx = {
      bus1On: true, bus2On: true, bus3On: true, bus4On: true,
      revSize: 0.65, revDensity: 0.6, revPreDelay: 0.15, revDamp: 0.55,
      delaySync: true, delayPingPong: true, delayDiv: 1, delayMix: 0.14, delayFb: 0.32, delayHiCut: 0.75,
      compThresh: 0.3, compRatio: 0.4, compAtt: 0.2, compRel: 0.4,
      resFreq: 0.45, resDrive: 0.15, resQ: 0.35, eqAir: 0.5,
      bpm: 120
    };
    this.keyRoot = -1; // -1 = Original WAV pitch (no transpose)
    this.keyScale = 0;
    this.speedIndex = 1;
    this.mods = {
      halfTime: false, doubleTime: false, reverse: false, pitchDrop: false, octaveUp: false,
      stutter8: false, stutter16: false, variation: 0,
      tapeStop: false, pitchRise: false, articulation: 0
    };
    this.masterGainDb = 0;
  }

  setMasterGain(gainDb) {
    this.masterGainDb = Math.max(-60, Math.min(6, Number(gainDb) || 0));
    if (this.masterGain && this.ctx) {
      const lin = this.masterGainDb <= -59.5 ? 0 : Math.pow(10, this.masterGainDb / 20);
      this.masterGain.gain.setTargetAtTime(lin, this.ctx.currentTime, 0.015);
    }
  }

  ensureContext() {
    if (this.ctx) {
      if (this.ctx.state === 'suspended') this.ctx.resume();
      return;
    }
    this.ctx = new (window.AudioContext || window.webkitAudioContext)();

    this.inputBus = this.ctx.createGain();
    this.shaperNode = this.ctx.createWaveShaper();
    this.lofiCrusher = this.ctx.createWaveShaper();
    this.lofiFilter = this.ctx.createBiquadFilter();
    this.lofiFilter.type = 'lowpass';
    this.flutterDelay = this.ctx.createDelay(0.05);
    this.flutterDelay.delayTime.value = 0.004;
    this.flutterLfo = this.ctx.createOscillator();
    this.flutterLfo.type = 'sine';
    this.flutterLfo.frequency.value = 4.8;
    this.flutterDepth = this.ctx.createGain();
    this.flutterDepth.gain.value = 0.0004;
    this.flutterLfo.connect(this.flutterDepth);
    this.flutterDepth.connect(this.flutterDelay.delayTime);
    this.flutterLfo.start();
    this.transientGain = this.ctx.createGain();
    this.monoBassFilter = this.ctx.createBiquadFilter();
    this.monoBassFilter.type = 'lowshelf';
    this.monoBassFilter.frequency.value = 180;
    this.monoBassFilter.gain.value = 0;

    // Resonator (Bus 4)
    this.resonatorFilter = this.ctx.createBiquadFilter();
    this.resonatorFilter.type = 'bandpass';
    this.resonatorFilter.frequency.value = 950;
    this.resonatorFilter.Q.value = 3.0;
    this.resonatorMix = this.ctx.createGain();
    this.resonatorMix.gain.value = 0.0;

    // Stereo Width
    this.widthSplitter = this.ctx.createChannelSplitter(2);
    this.widthMerger = this.ctx.createChannelMerger(2);
    this.haasDelay = this.ctx.createDelay(0.05);

    // Ping-Pong Delay (Bus 2)
    this.delayL = this.ctx.createDelay(2.0);
    this.delayR = this.ctx.createDelay(2.0);
    this.delayFbL = this.ctx.createGain();
    this.delayFbR = this.ctx.createGain();
    this.delayWet = this.ctx.createGain();

    // Compressor (Bus 3)
    this.compressor = this.ctx.createDynamicsCompressor();

    // Reverb (Bus 1)
    this.dryGain = this.ctx.createGain();
    this.earlyDelay = this.ctx.createDelay(0.15);
    this.earlyDelay.delayTime.value = 0.018;
    this.earlyGain = this.ctx.createGain();
    this.revPreDelay = this.ctx.createDelay(0.25);
    this.revHpf = this.ctx.createBiquadFilter();
    this.revHpf.type = 'highpass';
    this.revLpf = this.ctx.createBiquadFilter();
    this.revLpf.type = 'lowpass';
    this.convolver = this.ctx.createConvolver();
    this.convolver.buffer = this._createImpulseResponse(2.2, 2.8);
    this.wetGain = this.ctx.createGain();

    this.masterGain = this.ctx.createGain();
    this.masterGain.gain.value = this.masterGainDb <= -59.5 ? 0 : Math.pow(10, (this.masterGainDb ?? 0) / 20);

    const meterSplit = this.ctx.createChannelSplitter(2);
    this.analyserL = this.ctx.createAnalyser();
    this.analyserR = this.ctx.createAnalyser();
    this.analyserL.fftSize = 128;
    this.analyserR.fftSize = 128;
    this.freqData = new Uint8Array(this.analyserL.frequencyBinCount);

    // Routing
    this.inputBus.connect(this.shaperNode);
    this.shaperNode.connect(this.lofiCrusher);
    this.lofiCrusher.connect(this.lofiFilter);
    this.lofiFilter.connect(this.flutterDelay);
    this.flutterDelay.connect(this.transientGain);
    this.transientGain.connect(this.monoBassFilter);

    // Parallel Resonator
    this.monoBassFilter.connect(this.resonatorFilter);
    this.resonatorFilter.connect(this.resonatorMix);

    this.monoBassFilter.connect(this.widthSplitter);
    this.resonatorMix.connect(this.widthSplitter);

    this.widthSplitter.connect(this.widthMerger, 0, 0);
    this.widthSplitter.connect(this.haasDelay, 1);
    this.haasDelay.connect(this.widthMerger, 0, 1);

    this.widthMerger.connect(this.compressor);

    // Parallel Delay (Bus 2)
    this.widthMerger.connect(this.delayL);
    this.delayL.connect(this.delayFbL);
    this.delayFbL.connect(this.delayR);
    this.delayR.connect(this.delayFbR);
    this.delayFbR.connect(this.delayL);
    this.delayL.connect(this.delayWet);
    this.delayR.connect(this.delayWet);
    this.delayWet.connect(this.compressor);

    // Reverb & Early Reflections (Bus 1)
    this.compressor.connect(this.dryGain);
    this.compressor.connect(this.earlyDelay);
    this.earlyDelay.connect(this.earlyGain);
    this.earlyGain.connect(this.masterGain);

    this.compressor.connect(this.revPreDelay);
    this.revPreDelay.connect(this.revHpf);
    this.revHpf.connect(this.convolver);
    this.convolver.connect(this.revLpf);
    this.revLpf.connect(this.wetGain);

    this.dryGain.connect(this.masterGain);
    this.wetGain.connect(this.masterGain);

    this.masterGain.connect(meterSplit);
    meterSplit.connect(this.analyserL, 0);
    meterSplit.connect(this.analyserR, 1);
    this.masterGain.connect(this.ctx.destination);

    this.applyAllFX();
  }

  _makeSaturationCurve(amount) {
    const n = 256;
    const curve = new Float32Array(n);
    const k = amount * 22;
    for (let i = 0; i < n; i++) {
      const x = (i * 2) / n - 1;
      curve[i] = k <= 0.01 ? x : ((1 + k) * x) / (1 + k * Math.abs(x));
    }
    return curve;
  }

  _makeBitCrushCurve(bitAmount) {
    const n = 512;
    const curve = new Float32Array(n);
    if (bitAmount <= 0.02) {
      for (let i = 0; i < n; i++) curve[i] = (i * 2) / n - 1;
      return curve;
    }
    const levels = Math.pow(2, 12 - bitAmount * 9.5);
    for (let i = 0; i < n; i++) {
      const x = (i * 2) / n - 1;
      curve[i] = Math.round(x * levels) / levels;
    }
    return curve;
  }

  _createImpulseResponse(duration, decay) {
    const sr = this.ctx.sampleRate;
    const len = Math.max(1024, Math.floor(sr * duration));
    const buf = this.ctx.createBuffer(2, len, sr);
    for (let ch = 0; ch < 2; ch++) {
      const d = buf.getChannelData(ch);
      for (let i = 0; i < len; i++) {
        d[i] = (Math.random() * 2 - 1) * Math.pow(1 - i / len, decay);
      }
    }
    return buf;
  }

  setMacros(macros) {
    this.macros = { ...macros };
    this.fxDetail.lofiBit = macros.lofi;
    this.fxDetail.lofiFreq = macros.lofi;
    this.fxDetail.transAttack = macros.transient;
    this.fxDetail.width = macros.width;
    this.fxDetail.revMix = macros.reverb;
    this.applyAllFX();
  }

  setFXDetail(patch) {
    Object.assign(this.fxDetail, patch);
    this.applyAllFX();
  }

  setBusFX(patch) {
    Object.assign(this.busFx, patch);
    this.applyAllFX();
  }

  applyAllFX() {
    if (!this.ctx) return;
    const now = this.ctx.currentTime;

    // 1. LoFi (Bit + Freq + Flutter)
    this.lofiCrusher.curve = this._makeBitCrushCurve(this.fxDetail.lofiBit);
    const lpFreq = 20000 - this.fxDetail.lofiFreq * 18500;
    this.lofiFilter.frequency.setTargetAtTime(Math.max(900, lpFreq), now, 0.02);
    if (this.flutterDepth) {
      this.flutterDepth.gain.setTargetAtTime((this.fxDetail.lofiFlutter || 0) * 0.0022, now, 0.02);
    }

    // 2. Transient & Drive (Attack, Sustain, Gain, Soft Clip)
    this.shaperNode.curve = this._makeSaturationCurve(
      this.fxDetail.lofiBit * 0.35 + (this.fxDetail.lofiDrive || 0) * 0.45 + (this.fxDetail.transClip || 0) * 0.3 + (this.busFx.bus4On ? this.busFx.resDrive * 0.8 : 0)
    );
    const sustainFactor = 0.85 + (this.fxDetail.transSustain ?? 0.3) * 0.45;
    this.transientGain.gain.setTargetAtTime((0.75 + this.fxDetail.transGain * 0.55) * sustainFactor, now, 0.02);
    if (this.monoBassFilter) {
      this.monoBassFilter.gain.setTargetAtTime(((this.fxDetail.monoBass ?? 0.35) - 0.35) * 4.5, now, 0.03);
    }

    // 3. Resonator (Bus 4)
    const resHz = 120 * Math.pow(35, this.busFx.resFreq);
    this.resonatorFilter.frequency.setTargetAtTime(resHz, now, 0.02);
    this.resonatorFilter.Q.setTargetAtTime(0.8 + this.busFx.resQ * 10, now, 0.02);
    this.resonatorMix.gain.setTargetAtTime(this.busFx.bus4On ? this.busFx.resDrive * 0.6 : 0, now, 0.02);

    // 4. Width & Haas
    const haasAmt = (this.fxDetail.width - 0.3) * 0.012 + (this.fxDetail.haasMs || 0) * 0.012;
    this.haasDelay.delayTime.setTargetAtTime(Math.max(0, haasAmt), now, 0.02);

    // 5. Delay (Bus 2)
    const divBeats = [1.0, 0.5, 0.75, 0.25];
    const baseSec = this.busFx.delaySync
      ? (60 / Math.max(40, this.busFx.bpm || 120)) * (divBeats[this.busFx.delayDiv] || 0.5)
      : 0.32;
    this.delayL.delayTime.setTargetAtTime(baseSec, now, 0.02);
    this.delayR.delayTime.setTargetAtTime(this.busFx.delayPingPong ? baseSec * 0.5 : baseSec, now, 0.02);
    const fb = this.busFx.bus2On ? Math.min(0.82, this.busFx.delayFb) : 0;
    this.delayFbL.gain.setTargetAtTime(fb, now, 0.02);
    this.delayFbR.gain.setTargetAtTime(fb, now, 0.02);
    this.delayWet.gain.setTargetAtTime(this.busFx.bus2On ? Math.min(0.85, this.busFx.delayMix) : 0, now, 0.02);

    // 6. Compressor (Bus 3)
    if (this.busFx.bus3On) {
      this.compressor.threshold.setTargetAtTime(-4 - this.busFx.compThresh * 26, now, 0.02);
      this.compressor.ratio.setTargetAtTime(1.5 + (this.busFx.compRatio || 0.4) * 8.5, now, 0.02);
      this.compressor.attack.setTargetAtTime(0.002 + this.busFx.compAtt * 0.05, now, 0.02);
      this.compressor.release.setTargetAtTime(0.04 + this.busFx.compRel * 0.4, now, 0.02);
    } else {
      this.compressor.threshold.setTargetAtTime(0, now, 0.02);
      this.compressor.ratio.setTargetAtTime(1, now, 0.02);
    }

    // 7. Reverb (Bus 1)
    const revMix = this.busFx.bus1On ? this.fxDetail.revMix : 0;
    this.dryGain.gain.setTargetAtTime(1.0 - revMix * 0.2, now, 0.02);
    this.wetGain.gain.setTargetAtTime(revMix * 0.65, now, 0.02);
    this.earlyGain.gain.setTargetAtTime(revMix * this.fxDetail.revEarly * 0.35, now, 0.02);
    this.revPreDelay.delayTime.setTargetAtTime(this.fxDetail.revPreDelay * 0.14, now, 0.02);
    this.revLpf.frequency.setTargetAtTime(1200 + this.fxDetail.revLpf * 16800, now, 0.02);
    this.revHpf.frequency.setTargetAtTime(20 + this.fxDetail.revHpf * 650, now, 0.02);
  }

  async decodeWavBase64(cacheKey, base64Data) {
    this.ensureContext();
    if (this.bufferCache.has(cacheKey)) return this.bufferCache.get(cacheKey);
    const bin = atob(base64Data);
    const bytes = new Uint8Array(bin.length);
    for (let i = 0; i < bin.length; i++) bytes[i] = bin.charCodeAt(i);
    const audioBuf = await this.ctx.decodeAudioData(bytes.buffer);
    this.bufferCache.set(cacheKey, audioBuf);
    return audioBuf;
  }

  previewBuffer(buf, rate = 1.0, loop = false) {
    this.ensureContext();
    this.stopPreview();
    const src = this.ctx.createBufferSource();
    src.buffer = buf;
    src.loop = Boolean(loop);
    src.playbackRate.value = Math.max(0.25, Math.min(4.0, rate));
    const g = this.ctx.createGain();
    g.gain.setValueAtTime(0.001, this.ctx.currentTime);
    g.gain.linearRampToValueAtTime(1.0, this.ctx.currentTime + 0.008);
    src.connect(g);
    g.connect(this.inputBus);
    src.start();
    src.onended = () => {
      if (this.previewSource?.src === src) this.previewSource = null;
    };
    this.previewSource = { src, gain: g };
  }

  stopPreview() {
    if (!this.previewSource || !this.ctx) return;
    const { src, gain } = this.previewSource;
    const now = this.ctx.currentTime;
    try {
      gain.gain.cancelScheduledValues(now);
      gain.gain.setValueAtTime(Math.max(0.0001, gain.gain.value), now);
      gain.gain.exponentialRampToValueAtTime(0.0001, now + 0.03);
      src.stop(now + 0.035);
    } catch (_) {}
    this.previewSource = null;
  }

  getOrCreateFallbackBuffer(slotIndex) {
    this.ensureContext();
    const key = `fallback_${slotIndex}`;
    if (this.bufferCache.has(key)) return this.bufferCache.get(key);

    const sr = this.ctx.sampleRate;
    const isLoop = slotIndex < 24;
    const dur = isLoop ? 2.0 : 0.65;
    const len = Math.floor(sr * dur);
    const buf = this.ctx.createBuffer(2, len, sr);
    const L = buf.getChannelData(0);
    const R = buf.getChannelData(1);

    if (slotIndex < 12) {
      const freqs = [220, 233.08, 246.94, 261.63, 277.18, 293.66, 311.13, 329.63, 349.23, 369.99, 392, 440];
      const f0 = freqs[slotIndex];
      for (let i = 0; i < len; i++) {
        const t = i / sr;
        const env = Math.sin((Math.PI * t) / dur);
        const w = 0.55 * Math.sin(2 * Math.PI * f0 * t) + 0.25 * Math.sin(4 * Math.PI * f0 * t);
        L[i] = w * env * 0.35; R[i] = w * env * 0.35;
      }
    } else if (slotIndex < 24) {
      const idx = slotIndex - 12;
      const beats = 4 + (idx % 4) * 2;
      const step = dur / beats;
      for (let b = 0; b < beats; b++) {
        const s0 = Math.floor(b * step * sr);
        const f0 = b % 2 === 0 ? 95 + idx * 8 : 170 + idx * 14;
        for (let j = 0; j < Math.floor(0.2 * sr) && s0 + j < len; j++) {
          const t = j / sr;
          const p = f0 * (1 + 1.4 * Math.exp(-t * 38));
          const env = Math.exp(-t * (b % 2 === 0 ? 11 : 18));
          const s = (0.65 * Math.sin(2 * Math.PI * p * t) + (Math.random() * 2 - 1) * 0.18 * Math.exp(-t * 40)) * env * 0.65;
          L[s0 + j] += s; R[s0 + j] += s;
        }
      }
    } else {
      const idx = slotIndex - 24;
      const metallic = idx === 5 || idx === 6;
      const f0 = metallic ? 1150 + idx * 140 : 115 + idx * 24;
      for (let i = 0; i < len; i++) {
        const t = i / sr;
        const env = Math.exp(-t * (metallic ? 6.5 : 13));
        const sig = metallic
          ? 0.5 * Math.sin(2 * Math.PI * f0 * t) + 0.3 * Math.sin(2 * Math.PI * f0 * 1.47 * t)
          : 0.75 * Math.sin(2 * Math.PI * f0 * (1 + 1.7 * Math.exp(-t * 42)) * t);
        L[i] = sig * env * 0.65; R[i] = sig * env * 0.65;
      }
    }
    this.bufferCache.set(key, buf);
    return buf;
  }

  getReversedBuffer(buf) {
    const rev = this.ctx.createBuffer(buf.numberOfChannels, buf.length, buf.sampleRate);
    for (let ch = 0; ch < buf.numberOfChannels; ch++) {
      const src = buf.getChannelData(ch);
      const dst = rev.getChannelData(ch);
      for (let i = 0; i < buf.length; i++) dst[i] = src[buf.length - 1 - i];
    }
    return rev;
  }

  _computeRateForSlot(slot) {
    const speedTable = [0.5, 1.0, 2.0, 1.0];
    let rate = (speedTable[this.speedIndex] || 1.0) * (slot.slotSpeed || 1.0);
    // Loops ALWAYS tempo-sync to Studio/Host BPM automatically!
    const effBpm = this.busFx.bpm || 120;
    const origBpm = slot.originalBpm || 120;
    if ((slot.isLoop || this.speedIndex === 3) && origBpm > 10 && effBpm > 10) {
      rate *= effBpm / origBpm;
    }
    if (this.mods.halfTime) rate *= 0.5;
    if (this.mods.doubleTime) rate *= 2.0;

    let semis = Number(slot.tuneSemitones || 0);
    if (slot.isPitched && this.keyRoot >= 0 && this.keyRoot <= 11) {
      const sampleRootPc = ((Number(slot.rootMidiNote ?? 60) % 12) + 12) % 12;
      let diff = this.keyRoot - sampleRootPc;
      if (diff > 6) diff -= 12;
      if (diff < -6) diff += 12;
      semis += diff;
    }
    if (this.mods.pitchDrop) semis -= 5;
    if (this.mods.octaveUp) semis += 12;
    if (slot.slotIndex >= 24 && this.mods.articulation === 1) semis += 12;
    if (slot.slotIndex >= 24 && this.mods.articulation === 2) semis -= 12;

    return rate * Math.pow(2, semis / 12);
  }

  detectPitchRootMidi(audioBuffer) {
    if (!audioBuffer || audioBuffer.length < 512) return -1;
    const sr = audioBuffer.sampleRate || 44100;
    const data = audioBuffer.getChannelData(0);
    const total = data.length;
    const winSize = Math.min(4096, total);
    const scanLimit = Math.min(total - winSize, Math.floor(sr * 3));
    let bestStart = 0;
    let bestEnergy = 0;
    for (let s = 0; s <= scanLimit; s += Math.floor(winSize / 2)) {
      let e = 0;
      for (let i = 0; i < winSize; i += 4) {
        const v = data[s + i];
        e += v * v;
      }
      if (e > bestEnergy) {
        bestEnergy = e;
        bestStart = s;
      }
    }
    if (bestEnergy < 1e-6) return -1;

    const minLag = Math.max(16, Math.floor(sr / 900));
    const maxLag = Math.min(Math.floor(winSize / 2) - 1, Math.floor(sr / 55));
    if (maxLag <= minLag) return -1;

    let bestLag = -1;
    let bestCorr = 0;
    for (let lag = minLag; lag <= maxLag; lag++) {
      let num = 0, denA = 0, denB = 0;
      const limit = winSize - lag;
      for (let i = 0; i < limit; i += 2) {
        const a = data[bestStart + i];
        const b = data[bestStart + i + lag];
        num += a * b;
        denA += a * a;
        denB += b * b;
      }
      const denom = Math.sqrt(denA * denB);
      const r = denom > 1e-12 ? num / denom : 0;
      if (r > bestCorr) {
        bestCorr = r;
        bestLag = lag;
      }
    }
    if (bestCorr < 0.68 || bestLag <= 0) return -1;
    const freq = sr / bestLag;
    const midi = Math.round(69 + 12 * Math.log2(freq / 440));
    return Math.max(36, Math.min(84, midi));
  }

  // Update currently playing voices IMMEDIATELY when any of the 15 modifier buttons is clicked!
  onModifiersUpdated(allSlots) {
    if (!this.ctx) return;
    const now = this.ctx.currentTime;

    for (const [slotIdx, v] of this.activeVoices.entries()) {
      const slot = allSlots[slotIdx];
      if (!slot) continue;
      const targetRate = this._computeRateForSlot(slot);
      v.src.playbackRate.cancelScheduledValues(now);
      if (this.mods.tapeStop) {
        v.src.playbackRate.setTargetAtTime(0.06, now, 0.14);
      } else if (this.mods.pitchRise) {
        v.src.playbackRate.setTargetAtTime(targetRate * 2.0, now, 0.14);
      } else {
        v.src.playbackRate.setTargetAtTime(targetRate, now, 0.02);
      }
    }

    // Real-time Stutter (< 1/8, << 1/16) Beat-Slice Retrigger!
    if (this.stutterTimer) { clearInterval(this.stutterTimer); this.stutterTimer = null; }
    if (this.mods.stutter8 || this.mods.stutter16) {
      const div = this.mods.stutter16 ? 4 : 2;
      const ms = Math.max(45, (60000 / Math.max(40, this.busFx.bpm || 120)) / div);
      this.stutterTimer = setInterval(() => {
        const activeList = Array.from(this.activeVoices.keys());
        activeList.forEach((slotIdx) => {
          if (allSlots[slotIdx]) this.triggerSlot(allSlots[slotIdx], allSlots, 0.9, true);
        });
      }, ms);
    }
  }

  triggerSlot(slot, allSlots = [], velScale = 1.0, isStutterRetrigger = false) {
    this.ensureContext();
    if (!slot) return;
    const presetHasRealWav = Array.isArray(allSlots) && allSlots.some((s) => s && (s.sourceFilePath || s.cacheKey));
    if (presetHasRealWav && !slot.sourceFilePath && !slot.cacheKey) return;

    if (slot.chokeGroup > 0 && allSlots.length === 36 && !isStutterRetrigger) {
      for (const [idx] of this.activeVoices.entries()) {
        if (idx !== slot.slotIndex && allSlots[idx]?.chokeGroup === slot.chokeGroup) {
          this.stopSlot(idx, 0.008);
        }
      }
    }

    this.stopSlot(slot.slotIndex, isStutterRetrigger ? 0.005 : 0.012);

    let buf = (slot.cacheKey && this.bufferCache.get(slot.cacheKey)) || this.getOrCreateFallbackBuffer(slot.slotIndex);
    const reversed = Boolean(slot.reverse) !== Boolean(this.mods.reverse);
    if (reversed) buf = this.getReversedBuffer(buf);

    const src = this.ctx.createBufferSource();
    src.buffer = buf;
    src.loop = Boolean(slot.isLoop);

    const finalRate = this._computeRateForSlot(slot);
    src.playbackRate.value = finalRate;

    if (this.mods.tapeStop) {
      src.playbackRate.exponentialRampToValueAtTime(0.05, this.ctx.currentTime + 0.55);
    } else if (this.mods.pitchRise) {
      src.playbackRate.exponentialRampToValueAtTime(finalRate * 2.0, this.ctx.currentTime + 0.55);
    }

    const startSec = Math.max(0, (slot.startNorm || 0) * buf.duration);
    const endSec = Math.max(startSec + 0.02, (slot.endNorm ?? 1) * buf.duration);
    if (src.loop) {
      src.loopStart = startSec;
      src.loopEnd = endSec;
    }

    const hiCut = this.ctx.createBiquadFilter();
    const types = ['lowpass', 'highpass', 'bandpass'];
    hiCut.type = types[slot.filterMode || 0] || 'lowpass';
    hiCut.frequency.value = Number(slot.cutoffHz || 20000);
    hiCut.Q.value = Number(slot.resonance || 0.7);

    const loCut = this.ctx.createBiquadFilter();
    loCut.type = 'highpass';
    loCut.frequency.value = Number(slot.loCutHz || 20);

    const panner = this.ctx.createStereoPanner();
    panner.pan.value = Number(slot.pan || 0);

    const envGain = this.ctx.createGain();
    const dbGain = Math.pow(10, Number(slot.gainDb || 0) / 20) * velScale;
    const transientBoost = 1 + this.fxDetail.transAttack * 0.45;
    const now = this.ctx.currentTime;
    const att = Math.max(0.002, (slot.attackMs || 2) / 1000);
    envGain.gain.setValueAtTime(0.0001, now);
    envGain.gain.linearRampToValueAtTime(dbGain * transientBoost, now + att);

    src.connect(loCut);
    loCut.connect(hiCut);
    hiCut.connect(panner);
    panner.connect(envGain);
    envGain.connect(this.inputBus);

    const offset = (slot.slotIndex >= 12 && slot.slotIndex < 24 && this.mods.variation > 0)
      ? startSec + (endSec - startSec) * (this.mods.variation === 1 ? 0.25 : 0.5)
      : startSec;

    if (src.loop) src.start(now, offset);
    else src.start(now, offset, endSec - offset);

    const regionDur = Math.max(0.06, (endSec - startSec) / Math.max(0.1, finalRate));
    const voice = {
      src, envGain, slotIndex: slot.slotIndex, releaseMs: slot.releaseMs || 140,
      startTime: now, duration: regionDur, isLoop: Boolean(slot.isLoop)
    };
    this.activeVoices.set(slot.slotIndex, voice);

    // Articulation IIIt adds subtle flam slap on C4 one-shots
    if (slot.slotIndex >= 24 && this.mods.articulation === 2 && !isStutterRetrigger) {
      setTimeout(() => {
        if (this.ctx) {
          const flam = this.ctx.createBufferSource();
          flam.buffer = buf;
          flam.playbackRate.value = finalRate * 1.06;
          const fg = this.ctx.createGain();
          fg.gain.value = dbGain * 0.55;
          flam.connect(fg); fg.connect(this.inputBus);
          flam.start(this.ctx.currentTime, startSec, Math.min(0.4, endSec - startSec));
        }
      }, 32);
    }

    src.onended = () => {
      if (this.activeVoices.get(slot.slotIndex) === voice) {
        this.activeVoices.delete(slot.slotIndex);
      }
    };
  }

  stopSlot(slotIndex, customRelSec = null) {
    const v = this.activeVoices.get(slotIndex);
    if (!v || !this.ctx) return;
    const now = this.ctx.currentTime;
    const rel = customRelSec ?? Math.max(0.015, v.releaseMs / 1000);
    try {
      v.envGain.gain.cancelScheduledValues(now);
      v.envGain.gain.setValueAtTime(Math.max(0.0001, v.envGain.gain.value), now);
      v.envGain.gain.exponentialRampToValueAtTime(0.0001, now + rel);
      v.src.stop(now + rel + 0.01);
    } catch (_) {}
    this.activeVoices.delete(slotIndex);
  }

  stopAll() {
    if (this.stutterTimer) { clearInterval(this.stutterTimer); this.stutterTimer = null; }
    for (const k of Array.from(this.activeVoices.keys())) this.stopSlot(k);
  }

  getActiveSlotMask() {
    let lo = 0, hi = 0;
    for (const idx of this.activeVoices.keys()) {
      if (idx < 32) lo |= (1 << idx);
      else hi |= (1 << (idx - 32));
    }
    return { lo: lo >>> 0, hi: hi >>> 0 };
  }

  getSlotPlayheads() {
    const pcts = new Array(36).fill(0);
    if (!this.ctx) return pcts;
    const now = this.ctx.currentTime;
    for (const [idx, v] of this.activeVoices.entries()) {
      const elapsed = Math.max(0, now - (v.startTime || now));
      const raw = elapsed / Math.max(0.06, v.duration || 1);
      pcts[idx] = v.isLoop ? (raw % 1) : Math.min(1, raw);
    }
    return pcts;
  }

  getMeters() {
    if (!this.analyserL || !this.analyserR) return { l: 0, r: 0, bars: new Array(16).fill(0) };
    const arrL = new Uint8Array(this.analyserL.fftSize);
    const arrR = new Uint8Array(this.analyserR.fftSize);
    this.analyserL.getByteTimeDomainData(arrL);
    this.analyserR.getByteTimeDomainData(arrR);
    this.analyserL.getByteFrequencyData(this.freqData);

    let pkL = 0, pkR = 0;
    for (let i = 0; i < arrL.length; i++) {
      pkL = Math.max(pkL, Math.abs(arrL[i] - 128) / 128);
      pkR = Math.max(pkR, Math.abs(arrR[i] - 128) / 128);
    }
    const bars = [];
    for (let b = 0; b < 16; b++) bars.push((this.freqData[b * 2] || 0) / 255);
    return { l: pkL, r: pkR, bars };
  }
}
