export class Sound {
  constructor() {
    this.clips = new Map();
    this.fallbackScores = new Map();
    this.loops = new Map();
    this.noiseBuffer = null;
    this.boot = 0;
    this.music = true;
    this.effects = true;
  }

  unlock() {
    const Audio = globalThis.AudioContext ?? globalThis.webkitAudioContext;
    if (Audio) {
      try {
        if (!this.context) {
          const audio = (this.context = new Audio());
          audio.addEventListener("statechange", () => this.onStateChange?.());
        }
        const audio = this.context;
        if (audio.state !== "running") {
          audio.resume().catch(() => this.onStateChange?.());
          // A short silent buffer unlocks Web Audio on browsers that need playback
          // to start directly inside the tap handler.
          const prime = audio.createBufferSource();
          prime.buffer = audio.createBuffer(1, 1, audio.sampleRate);
          prime.connect(audio.destination);
          prime.start();
        }
      } catch {
        this.onStateChange?.();
      }
    }
    for (const entry of this.fallbackScores.values()) {
      if (entry.active) this.playFallback(entry);
    }
  }

  needsGesture() {
    if (!this.music && !this.effects) return false;
    return Boolean(
      (this.context && this.context.state !== "running") ||
        [...this.fallbackScores.values()].some((entry) => entry.active && entry.blocked),
    );
  }

  async decode(name, raw) {
    if (this.context) {
      try {
        const buffer = await this.context.decodeAudioData(raw.slice().buffer);
        this.clips.set(name, buffer);
        return;
      } catch {
        // Use the browser media player if Web Audio rejects a chapter MP3.
      }
    }
    if (name.startsWith("score_")) {
      const player = new Audio(URL.createObjectURL(new Blob([raw], { type: "audio/mpeg" })));
      player.loop = true;
      player.preload = "auto";
      this.fallbackScores.set(name, { player, active: false, blocked: false, pending: false });
    }
  }

  playFallback(entry) {
    if (entry.pending || !entry.player.paused) return;
    entry.pending = true;
    entry.player
      .play()
      .then(
        () => {
          entry.blocked = false;
          if (!entry.active) entry.player.pause();
        },
        (error) => {
          entry.blocked = error.name === "NotAllowedError";
        },
      )
      .finally(() => {
        entry.pending = false;
        this.onStateChange?.();
      });
  }

  updateScore(name, gain) {
    const entry = this.fallbackScores.get(name);
    if (!entry) {
      this.loop(name, gain);
      return;
    }
    const active = gain > 0;
    entry.player.volume = Math.min(1, Math.max(0, gain));
    if (entry.active === active) return;
    entry.active = active;
    if (active) this.playFallback(entry);
    else {
      entry.player.pause();
      entry.blocked = false;
    }
  }

  loop(name, gain, pan = 0) {
    const audio = this.context;
    if (!audio) return;
    let loop = this.loops.get(name);
    if (!loop && gain > 0 && this.clips.has(name)) {
      const source = audio.createBufferSource();
      source.buffer = this.clips.get(name);
      source.loop = true;
      const volume = audio.createGain();
      const stereo = audio.createStereoPanner?.();
      volume.gain.value = 0;
      source.connect(volume);
      if (stereo) volume.connect(stereo).connect(audio.destination);
      else volume.connect(audio.destination);
      source.start();
      loop = { volume, stereo, gain: 0, pan: 0 };
      this.loops.set(name, loop);
    }
    if (!loop) return;
    if (Math.abs(loop.gain - gain) > 0.005) {
      loop.volume.gain.setTargetAtTime(gain, audio.currentTime, 0.16);
      loop.gain = gain;
    }
    if (loop.stereo && Math.abs(loop.pan - pan) > 0.02) {
      loop.stereo.pan.setTargetAtTime(pan, audio.currentTime, 0.1);
      loop.pan = pan;
    }
  }

  ambience(hud, active) {
    const vale = hud[12] >= 7 && hud[12] <= 14;
    const score = active && this.music ? 0.56 - hud[29] * 0.12 : 0;
    const fx = active && this.effects ? 1 : 0;
    this.updateScore("score_vale", vale ? score : 0);
    this.updateScore("score_citadel", vale ? 0 : score);
    this.loop("vale_wind", fx * 0.18);
    this.loop("vale_fire", fx * hud[30] * 0.65, hud[31]);
    this.loop("vale_drips", fx * hud[32] * 0.70, hud[33]);
  }

  getNoise() {
    const audio = this.context;
    if (!this.noiseBuffer && audio) {
      const len = Math.floor(audio.sampleRate * 0.4);
      const buf = audio.createBuffer(1, len, audio.sampleRate);
      const ch = buf.getChannelData(0);
      for (let i = 0; i < len; i++) ch[i] = Math.random() * 2 - 1;
      this.noiseBuffer = buf;
    }
    return this.noiseBuffer;
  }

  whoosh(hzStart, hzEnd, length, gain) {
    const audio = this.context;
    const buf = this.getNoise();
    if (!audio || !buf) return;
    const time = audio.currentTime;
    const src = audio.createBufferSource();
    src.buffer = buf;
    const filter = audio.createBiquadFilter();
    filter.type = "bandpass";
    filter.Q.value = 1.6;
    filter.frequency.setValueAtTime(hzStart, time);
    filter.frequency.exponentialRampToValueAtTime(Math.max(80, hzEnd), time + length);
    const level = audio.createGain();
    level.gain.setValueAtTime(0.0001, time);
    level.gain.exponentialRampToValueAtTime(gain, time + 0.02);
    level.gain.exponentialRampToValueAtTime(0.0001, time + length);
    src.connect(filter).connect(level).connect(audio.destination);
    src.start(time);
    src.stop(time + length);
  }

  note(hz, length, gain, type = "triangle", end = hz / 2) {
    const audio = this.context;
    const time = audio.currentTime;
    const source = audio.createOscillator();
    const level = audio.createGain();
    source.type = type;
    source.frequency.setValueAtTime(hz, time);
    source.frequency.exponentialRampToValueAtTime(Math.max(20, end), time + length);
    level.gain.setValueAtTime(0.0001, time);
    level.gain.exponentialRampToValueAtTime(gain, time + 0.01);
    level.gain.exponentialRampToValueAtTime(0.0001, time + length);
    source.connect(level).connect(audio.destination);
    source.start(time);
    source.stop(time + length);
  }

  play(name, gain, pitch = 1) {
    const audio = this.context;
    const clip = this.clips.get(name);
    if (!clip) return false;
    const source = audio.createBufferSource();
    const volume = audio.createGain();
    source.buffer = clip;
    source.playbackRate.value = pitch;
    volume.gain.value = gain;
    source.connect(volume).connect(audio.destination);
    source.start();
    return true;
  }

  events(flags) {
    if (this.context?.state !== "running" || !this.effects) return;
    if (flags & (1 << 0)) {
      this.whoosh(1600, 320, 0.14, 0.42);
      this.note(260, 0.11, 0.16, "triangle", 110);
    }
    if (flags & (1 << 1)) {
      this.whoosh(950, 220, 0.12, 0.52);
      this.note(145, 0.15, 0.44, "sawtooth", 48);
      this.note(520, 0.07, 0.18, "square", 180);
    }
    if (flags & (1 << 3)) {
      this.whoosh(650, 140, 0.18, 0.55);
      this.note(110, 0.22, 0.48, "sawtooth", 38);
    }
    if (flags & (1 << 4)) {
      this.whoosh(520, 110, 0.26, 0.42);
      this.note(160, 0.34, 0.36, "triangle", 44);
    }
    if (flags & (1 << 7)) {
      this.whoosh(1100, 380, 0.13, 0.38);
    }
    if (flags & (1 << 10)) {
      this.note(310, 0.30, 0.24, "sawtooth", 620);
      this.note(465, 0.28, 0.16, "triangle", 740);
    }
    if (flags & (1 << 15)) {
      this.note(980, 0.26, 0.24, "sine", 1470);
      this.note(1480, 0.22, 0.18, "triangle", 1960);
    }
    if (flags & (1 << 16)) {
      this.note(740, 0.22, 0.24, "triangle", 1180);
    }
    if (flags & (1 << 22)) {
      this.play("vale_bell_3", 0.65, 0.79);
      this.note(196, 1.1, 0.16, "sine", 195);
      this.note(294, 0.82, 0.12, "sine", 294);
    }
    if (flags & (1 << 23)) this.note(525, 0.37, 0.14, "sine", 785);
    if (flags & (1 << 24)) {
      this.play("vale_bell_1", 0.58, 0.54);
      this.note(135, 0.92, 0.20, "triangle", 39);
    }
    if (flags & (1 << 25)) this.play("vale_bell_2", 0.48, 1.12);

    const maps = {
      2: "vale_clank",
      12: "vale_bell_1",
      13: "vale_bell_2",
      14: "vale_bell_3",
      15: "vale_clank",
      16: "vale_clank",
      17: "vale_gate",
    };
    const steps = { 5: ["earth", 6], 6: ["stone", 6], 18: ["stone", 6], 19: ["water", 2], 21: ["wood", 3] };
    const notes = {
      8: [330, 0.28, 0.22, "sine", 630],
      9: [420, 0.45, 0.24, "sine", 660],
      11: [140, 0.10, 0.16],
      20: [520, 0.36, 0.22, "sine", 790],
    };
    for (let bit = 0; bit <= 21; bit++) {
      if (!(flags & (1 << bit))) continue;
      if (maps[bit]) {
        if (!this.play(maps[bit], 0.85, bit === 15 ? 1.09 : 1)) {
          this.note(680, 0.18, 0.26, "triangle", 320);
        }
      } else if (steps[bit]) {
        const [surface, count] = steps[bit];
        this.play(
          `boots/${surface}_${1 + (this.boot++ % count)}`,
          bit === 6 ? 0.32 : 0.52,
          bit === 6 ? 0.88 : 0.98 + Math.random() * 0.06,
        );
      } else if (notes[bit]) this.note(...notes[bit]);
    }
  }
}
