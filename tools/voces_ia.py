"""Announcers and crowd of the show, made with free AI voices. Runs on GitHub
Actions (voces.yml), never on the PC of a player.

  base   Kokoro-82M (Apache 2.0): a sample of each announcer, and the crowd: a few
         hundred voices shouting at once inside a stadium.
  decir  Chatterbox Multilingual (MIT): every line of voces.txt, with emotion.
         Several tries; the one that Whisper understands best stays.
  mezclar  The sound of a stadium for everything, as OGG in media/.
"""
import difflib, glob, os, re, sys, unicodedata
import numpy as np
import soundfile as sf
from scipy import signal

RATE = 24000
LINES = [l.rstrip("\n").split("|") for l in open("tools/voces.txt", encoding="utf-8") if l.strip() and not l.startswith("#")]
VOICES = "af_heart af_bella af_nicole af_aoede af_kore af_sarah af_nova af_sky am_fenrir am_michael am_puck am_echo am_eric am_liam am_onyx bf_emma bf_isabella bm_george bm_fable bm_daniel ef_dora em_alex em_santa ff_siwis hf_alpha hm_omega if_sara im_nicola pf_dora pm_alex pm_santa".split()


def hall(rng, seconds, rate=RATE):
    """Echo of a big open place."""
    n = int(seconds * rate); t = np.arange(n) / rate
    ir = rng.standard_normal(n) * np.exp(-t * 6.9 / seconds)
    ir = signal.sosfilt(signal.butter(2, [180, 3800], "bandpass", fs=rate, output="sos"), ir)
    ir[: int(.018 * rate)] = 0
    return ir / np.sqrt((ir ** 2).sum())


def loud(x, target, peak=.93):
    x = x * target / (np.sqrt((x ** 2).mean()) + 1e-9)
    return np.tanh(x / peak) * peak


def fade(x, a, b):
    k = int(a * RATE); j = int(b * RATE); x = x.copy()
    x[:k] *= np.linspace(0, 1, k); x[-j:] *= np.linspace(1, 0, j) ** 1.5
    return x


def base():
    from kokoro import KPipeline
    os.makedirs("crudo", exist_ok=True); pipe = KPipeline(lang_code="e"); rng = np.random.default_rng(7)
    say = lambda text, voice, speed=1.0: np.concatenate([np.asarray(r[2]) for r in pipe(text, voice=voice, speed=speed)])
    text = "¡Señoras y señores, bienvenidos al gran coliseo! ¡Esta noche se va a caer el estadio! ¡No se despeguen de sus asientos, porque esto apenas comienza! ¡Vamos, vamos, vamos!"
    for name, voice, up in (("Pablo", "em_alex", 1.07), ("Laura", "ef_dora", 1.06)):
        x = say(text, voice, 1.08); sf.write(f"crudo/ref_{name}.wav", signal.resample(x, int(len(x) / up)), RATE)
    shouts = {"gol": ["¡Eeeeeeeh!", "¡Sííííí!", "¡Uooooooh!", "¡Eeeeso!", "¡Vamoooos!", "¡Gooooooool!"], "guau": ["¡Guaaaau!", "¡Uooooooh!", "¡Oooooooh!"],
              "uuh": ["¡Uuuuuuuuh!", "¡Aaaaay!", "¡Uuuuuy!"], "campeon": ["¡Campeón! ¡Campeón! ¡Campeón!"]}
    bank = {}
    for kind, texts in shouts.items():
        bank[kind] = []
        for v in VOICES:
            for t in texts:
                try: x = say(t, v, .72 if kind != "campeon" else .95)
                except Exception as e: print("sin", v, t, e); continue
                on = np.flatnonzero(np.abs(x) > .02)
                if len(on): bank[kind].append(x[on[0]:on[-1] + 1].astype(np.float32))
        print(kind, len(bank[kind]))
    def crowd(kind, seconds, people, spread, stretch=(.8, 1.35), tail=0.0):
        """spread: how many seconds until everybody has joined."""
        out = np.zeros(int((seconds + 6) * RATE), np.float32)
        for _ in range(people):
            x = bank[kind][rng.integers(len(bank[kind]))]; f = rng.uniform(*stretch); x = signal.resample(x, max(64, int(len(x) * f)))
            at = int(min(seconds - .3, abs(rng.normal(0, spread)) + (rng.uniform(0, tail) if tail else 0)) * RATE)
            far = rng.uniform(.25, 1) ** 1.7; x = signal.lfilter([.25 + .6 * far], [1, -(.75 - .6 * far)], x)
            out[at:at + len(x)] += x[: len(out) - at] * far
        wet = signal.fftconvolve(out, hall(rng, 2.6))[: len(out)]
        air = signal.sosfilt(signal.butter(2, [350, 5200], "bandpass", fs=RATE, output="sos"), rng.standard_normal(len(out)))
        level = np.sqrt(signal.fftconvolve(wet ** 2, np.ones(4800) / 4800, "same").clip(0)); mix = wet + .35 * out * wet.std() / (out.std() + 1e-9) + .45 * air * level
        return mix[: int(seconds * RATE)]
    np.savez("crudo/publico.npz", rugido=fade(crowd("gol", 6.5, 520, .35, tail=3.2), .02, 2.6), guau=fade(crowd("guau", 3.2, 260, .16), .02, 1.2),
             uuh=fade(crowd("uuh", 2.8, 240, .14), .02, 1.1), campeon=fade(crowd("campeon", 5.5, 300, .06, (.95, 1.05)), .02, 1.4))
    bed = crowd("gol", 16, 700, .1, (.9, 1.6), tail=15.5); k = 3 * RATE  # a murmur that closes on itself
    bed = signal.sosfilt(signal.butter(2, 1600, "lowpass", fs=RATE, output="sos"), bed); w = np.linspace(0, 1, k)
    loop = bed[:-k].copy(); loop[:k] = loop[:k] * np.sqrt(w) + bed[-k:] * np.sqrt(1 - w); np.savez("crudo/ambiente.npz", ambiente=loop)


def plain(s):
    s = unicodedata.normalize("NFD", s.lower()); return re.sub(r"[^a-z0-9 ]", "", "".join(c for c in s if unicodedata.category(c) != "Mn"))


def recorded(name):
    return os.path.exists(f"media/voz/{name}.ogg")  # to say a line again, delete its sound


def decir(part, parts):
    lines = [l for l in LINES if not recorded(l[0])][part::parts]; os.makedirs("crudo", exist_ok=True)
    if not lines: return
    import torch, librosa
    from chatterbox.mtl_tts import ChatterboxMultilingualTTS
    from faster_whisper import WhisperModel
    torch.set_num_threads(os.cpu_count()); tts = ChatterboxMultilingualTTS.from_pretrained(device="cpu"); ears = WhisperModel("small", compute_type="int8")
    for n, (name, voice, _, _, text) in enumerate(lines):
        best = None
        for t in range(4):
            torch.manual_seed(100 * n + t)
            try: x = tts.generate(text, language_id="es", audio_prompt_path=f"crudo/ref_{voice}.wav", exaggeration=(.95, .8, 1.1, .6)[t], cfg_weight=(.4, .5, .35, .5)[t], temperature=.8).squeeze(0).cpu().numpy()
            except Exception as e: print("fallo", name, e); continue
            heard = " ".join(s.text for s in ears.transcribe(librosa.resample(x, orig_sr=tts.sr, target_sr=16000), language="es")[0])
            like = difflib.SequenceMatcher(None, plain(text), plain(heard)).ratio(); long = len(x) / tts.sr
            f0 = librosa.yin(x, fmin=80, fmax=600, sr=tts.sr); lively = float(np.std(np.log2(np.clip(f0, 80, 600))))
            score = min(like, .93) + .25 * min(lively, .6) - max(0, long - (1.2 + len(text) * .1)) * .2
            print(f"{name} #{t} parecido {like:.2f} viveza {lively:.2f} {long:.1f}s oyo: {heard}", flush=True)
            if best is None or score > best[0]: best = (score, x, like)
            if t >= 1 and best[2] > .88: break
        if best: sf.write(f"crudo/{name}.wav", best[1], tts.sr)
        print(f"== {name} {best[2] if best else 0:.2f}", flush=True)


def mezclar():
    rng = np.random.default_rng(3); room = hall(rng, 1.3); os.makedirs("media/voz", exist_ok=True); os.makedirs("media/publico", exist_ok=True)
    missing = [l[0] for l in LINES if not recorded(l[0]) and not os.path.exists(f"crudo/{l[0]}.wav")]
    for name, *_ in LINES:
        if not os.path.exists(f"crudo/{name}.wav"): continue
        x, rate = sf.read(f"crudo/{name}.wav"); x = signal.resample_poly(x, RATE, rate) if rate != RATE else x
        on = np.flatnonzero(np.abs(x) > .02 * np.abs(x).max()); x = x[max(0, on[0] - 240):on[-1] + 1200]
        x = signal.sosfilt(signal.butter(2, 110, "highpass", fs=RATE, output="sos"), x)
        env = np.sqrt(signal.fftconvolve(x ** 2, np.ones(720) / 720, "same").clip(1e-8)); x = x / env ** .45  # evens out the loud and the quiet
        x = x + .35 * signal.sosfilt(signal.butter(2, [2200, 6500], "bandpass", fs=RATE, output="sos"), x)
        dry = np.concatenate([x / x.std(), np.zeros(int(.7 * RATE))]); wet = signal.fftconvolve(dry, room)[: len(dry)]; slap = np.zeros_like(dry); d = int(.115 * RATE); slap[d:] = dry[:-d]
        y = fade(dry + .3 * wet / wet.std() + .1 * slap, .004, .5); sf.write(f"media/voz/{name}.ogg", loud(y, .19), RATE, format="OGG", subtype="VORBIS")
    for pack, level in (("publico", .2), ("ambiente", .12)):
        for k, v in np.load(f"crudo/{pack}.npz").items():
            if not os.path.exists(f"media/publico/{k}.ogg"): sf.write(f"media/publico/{k}.ogg", loud(v, level), RATE, format="OGG", subtype="VORBIS")
    print("faltan", missing); assert not missing
    for f in glob.glob("media/voz/*.qoa"): os.remove(f)


if __name__ == "__main__":
    {"base": base, "mezclar": mezclar, "decir": lambda: decir(int(sys.argv[2]), int(sys.argv[3]))}[sys.argv[1]]()
