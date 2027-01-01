"""Sintetiza todos los sonidos del combate y de los pasos de Project Forge (propios, sin grabaciones de nadie).

    python3 Tools/Audio/make_sounds.py [ids…]        genera Tools/Audio/wav/S_<id>_<n>.wav (mono, 48 kHz, 16 bits)

La lista de sonidos y de variantes se lee de forge::soundCatalog() (Feel.cpp), para que nunca falte ninguno.
Es determinista: la semilla sale del nombre. Necesita numpy y scipy.

Un golpe que se siente fuerte son cuatro capas: chasquido seco (contacto), cuerpo (carne y cuero), grave que cae
(peso) y metal corto del guantelete. Los graves de verdad se reservan a los golpes grandes para que se noten."""
import re
import sys
import wave
import zlib
from pathlib import Path

import numpy as np
from scipy.signal import butter, fftconvolve, lfilter, sosfilt

SR = 48000
ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "Tools" / "Audio" / "wav"


# --- Piezas -----------------------------------------------------------------------------------------------------------
def secs(d):
    return np.arange(int(d * SR)) / SR


def curve(t, points):
    """Curva por tramos (tiempo, valor)."""
    xs, ys = zip(*points)
    return np.interp(t, xs, ys)


def tone(freq):
    """Seno de frecuencia variable (array en Hz)."""
    return np.sin(2 * np.pi * np.cumsum(freq) / SR)


def saw(freq):
    phase = np.cumsum(freq) / SR
    return 2 * (phase % 1) - 1


def band(x, lo, hi, order=2):
    """Paso de banda; lo o hi a None deja ese lado abierto."""
    if lo and hi:
        sos = butter(order, [lo, hi], "bandpass", fs=SR, output="sos")
    elif hi:
        sos = butter(order, hi, "lowpass", fs=SR, output="sos")
    else:
        sos = butter(order, lo, "highpass", fs=SR, output="sos")
    return sosfilt(sos, x)


def drive(x, amount):
    return np.tanh(x * amount) / np.tanh(amount)


def norm(x, peak=1.0):
    top = np.max(np.abs(x))
    return x * (peak / top) if top > 1e-9 else x


def mix(*layers):
    """Suma capas (señal, volumen, retraso en segundos)."""
    size = max(len(s) + int(d * SR) for s, _, d in layers)
    out = np.zeros(size)
    for s, gain, delay in layers:
        at = int(delay * SR)
        out[at:at + len(s)] += s * gain
    return out


class Kit:
    """Instrumentos con azar propio: cada variante es otra toma del mismo golpe."""

    def __init__(self, name):
        self.r = np.random.default_rng(zlib.crc32(name.encode()))

    def vary(self, amount=0.08):
        return 1 + self.r.uniform(-amount, amount)

    def noise(self, d):
        return self.r.standard_normal(int(d * SR))

    def thump(self, f0, f1, d, fall=0.045):
        """Grave que cae: el peso del golpe."""
        t = secs(d)
        f = f1 + (f0 - f1) * np.exp(-t / fall)
        env = np.minimum(t / 0.0015, 1) * np.exp(-t / (d * 0.17))
        return norm(drive(tone(f * self.vary(0.05)) * env, 1.7))

    def body(self, lo, hi, d, tau):
        """Cuerpo sordo: ruido grave corto."""
        t = secs(d)
        return norm(band(self.noise(d), lo, hi) * np.minimum(t / 0.001, 1) * np.exp(-t / tau))

    def crack(self, lo=1100, hi=6500, bursts=3, gap=0.0045, tau=0.006):
        """Chasquido: varias ráfagas muy juntas, como un latigazo de cuero."""
        d = 0.09
        t = secs(d)
        env = np.zeros_like(t)
        at = 0.0
        for i in range(bursts):
            on = t >= at
            env[on] += (0.6 + 0.4 * self.r.random()) * np.exp(-(t[on] - at) / (tau * (1 + 0.6 * i)))
            at += gap * self.r.uniform(0.6, 1.4)
        return norm(band(self.noise(d) * env, lo, hi))

    def metal(self, base, d, partials=9, spread=1.0, tau=0.12):
        """Placa golpeada: parciales que no encajan entre sí."""
        t = secs(d)
        ratios = np.array([1, 1.41, 1.83, 2.37, 2.93, 3.47, 4.31, 5.17, 6.43, 7.71, 9.1])[:partials]
        out = np.zeros_like(t)
        for i, ratio in enumerate(ratios):
            f = base * ratio * self.vary(0.03 * spread)
            if f > 15000:
                continue
            out += np.sin(2 * np.pi * f * t + self.r.uniform(0, 6.28)) * np.exp(-t / (tau * self.vary(0.3) / (1 + 0.35 * i))) / (1 + 0.45 * i)
        return norm(out * np.minimum(t / 0.0007, 1))

    def bell(self, base, d, tau):
        """Campanada limpia y brillante: premios (perfecto, crítico, carga lista)."""
        t = secs(d)
        out = np.zeros_like(t)
        for ratio, level in ((1, 1), (2.0, 0.55), (2.76, 0.4), (4.07, 0.28), (5.4, 0.22), (8.2, 0.1)):
            if base * ratio < 15000:
                for detune in (0.9985, 1.0015):
                    out += level * np.sin(2 * np.pi * base * ratio * detune * t) * np.exp(-t * (1 + 0.45 * ratio) / tau)
        return norm(out * np.minimum(t / 0.001, 1))

    def whoosh(self, d, lo, hi, peak=0.55, sharp=2.2, q=0.55):
        """Aire cortado: banda de ruido cuyo centro sube hasta el máximo y vuelve a caer."""
        n = int(d * SR)
        t = np.linspace(0, 1, n)
        shape = np.where(t < peak, t / peak, (1 - t) / (1 - peak))
        env = np.clip(shape, 0, 1) ** sharp
        centre = lo + (hi - lo) * np.clip(shape, 0, 1) ** 1.3
        # Filtro de estado variable (forma estable), muestra a muestra.
        x, out = self.noise(d), np.empty(n)
        g = np.tan(np.pi * np.minimum(centre, 14000) / SR)
        k, s1, s2 = q * 2, 0.0, 0.0
        for i in range(n):
            gi = g[i]
            v1 = (s1 + gi * (x[i] - s2)) / (1 + gi * (gi + k))
            v2 = s2 + gi * v1
            s1, s2 = 2 * v1 - s1, 2 * v2 - s2
            out[i] = v1
        return norm(out * env)

    def grains(self, d, count, lo, hi, tau=0.012, decay=0.3, low=False):
        """Granos sueltos: gravilla, astillas, cristales, brasas."""
        out = np.zeros(int((d + 0.12) * SR))
        t = secs(0.1)
        for _ in range(count):
            at = int(min(self.r.exponential(decay), 0.98) * d * SR)
            f = np.exp(self.r.uniform(np.log(lo), np.log(hi)))
            size = self.r.uniform(0.25, 1) ** 1.6
            env = np.exp(-t / (tau * self.r.uniform(0.5, 1.6)))
            grain = np.sin(2 * np.pi * f * t + self.r.uniform(0, 6)) * env
            grain += self.r.standard_normal(len(t)) * env ** 3 * (0.25 if low else 0.6)
            out[at:at + len(t)] += grain * size * (1 - 0.6 * at / (d * SR))
        return norm(out)

    def rumble(self, d, lo=28, hi=140, tau=None):
        t = secs(d)
        return norm(band(self.noise(d), lo, hi) * np.minimum(t / 0.006, 1) * np.exp(-t / (tau or d * 0.3)))

    def room(self, x, size=0.25, wet=0.16, dark=3800):
        """Cola de sala corta para que el golpe no suene pegado al oído."""
        t = secs(size * 1.6)
        tail = band(self.noise(size * 1.6), 160, dark) * np.exp(-t / (size * 0.28))
        tail[:int(0.008 * SR)] = 0
        w = fftconvolve(x, tail)
        dry = np.concatenate([x, np.zeros(len(w) - len(x))])
        return dry + norm(w, np.max(np.abs(x))) * wet

    def growl(self, d, f, formants, rough=30, breath=0.35):
        """Garganta enorme: varias sierras desafinadas que tiemblan, pasadas por resonancias."""
        t = secs(d)
        base = curve(t / d, f) * (1 + 0.03 * band(self.noise(d), None, 9) * 18)
        x = saw(base) + 0.8 * saw(base * 1.013) + 0.7 * saw(base * 0.502) + 0.4 * saw(base * 1.507)
        x += breath * self.noise(d) * 2.2
        x *= 0.62 + 0.38 * tone(np.full(len(t), float(rough)) * (1 + 0.12 * np.sin(2 * np.pi * 3.1 * t)))
        out = 0.45 * band(x, 40, 220)
        for centre, level in formants:
            out += level * band(x, centre * 0.78, centre * 1.28)
        return drive(norm(out), 2.4)

    def voice(self, d, f, env, closed, opened=None, mouth=((0, 0), (1, 1)), tilt=1.0, jitter=0.012, rough=0.0, flutter=(0, 0), breath=0.15, vibrato=(0, 0)):
        """Garganta de animal: pulsos de la glotis (con temblor, subarmónicos y aire) pasados por las resonancias de la boca.

        f, env y mouth son curvas (fracción de la duración, valor); closed y opened, resonancias (Hz, ancho, volumen) con la
        boca cerrada y abierta, y mouth dice cuánto se abre. rough mete voz rota; flutter (Hz, cuánto) es el ronroneo."""
        t = secs(d)
        u = t / d
        slow = band(self.noise(d), None, 24)
        slow /= np.max(np.abs(slow)) + 1e-9
        pitch = curve(u, f) * (1 + jitter * slow * 2.5) * (1 + vibrato[1] * np.sin(2 * np.pi * vibrato[0] * t))
        phase = 2 * np.pi * np.cumsum(pitch) / SR
        src = np.zeros_like(t)
        for h in range(1, max(2, int(11000 / np.max(pitch)) + 1)):
            src += np.sin(h * phase + 0.35 * h) / h ** tilt
        src = norm(src)
        # Cada ciclo sale con una fuerza distinta: es lo que separa una garganta de un sintetizador.
        cycle = (phase / (2 * np.pi)).astype(int)
        src *= (1 + 0.9 * rough * self.r.uniform(-1, 0.4, cycle[-1] + 1))[cycle] * (1 - rough * (0.5 + 0.5 * np.sin(phase / 2)))
        pulse = np.clip(0.5 + 0.5 * np.sin(phase), 0, 1) ** 2
        src = src * (1 - 0.5 * breath) + breath * 0.5 * self.noise(d) * (0.35 + 0.65 * pulse)
        if flutter[1]:
            wander = 2 * np.pi * np.cumsum(flutter[0] * (1 + 0.25 * np.roll(slow, SR // 9))) / SR
            src *= 1 - flutter[1] * (0.5 + 0.5 * np.sin(wander)) ** 1.5

        def throat(formants):
            out = np.zeros_like(src)
            for centre, width, level in formants:
                r = np.exp(-np.pi * width / SR)
                gain = (1 - r) * np.sqrt(1 - 2 * r * np.cos(4 * np.pi * centre / SR) + r * r)
                out += level * lfilter([gain], [1, -2 * r * np.cos(2 * np.pi * centre / SR), r * r], src)
            return out

        out = throat(closed)
        if opened:
            m = curve(u, mouth)
            out = out * (1 - m) + throat(opened) * m
        return norm(out * curve(u, env))

    def snort(self, d, lo, hi, rate, tau=None):
        """Aire a presión por el hocico, con las narices vibrando."""
        t = secs(d)
        flap = 0.45 + 0.55 * np.abs(np.sin(np.pi * np.cumsum(rate * (1 + 0.4 * np.exp(-t / 0.05))) / SR))
        env = np.minimum(t / 0.012, 1) * np.exp(-t / (tau or d * 0.35)) * np.minimum((d - t) / (0.3 * d), 1)
        return norm((band(self.noise(d), lo, hi) + 0.5 * band(self.noise(d), lo * 0.4, lo * 1.4)) * flap * env)

    def clicks(self, d, rate, lo, hi, tau=0.0022, swell=((0, 0.6), (0.5, 1), (1, 0.3))):
        """Mandíbulas: chasquidos secos muy seguidos, casi a compás."""
        out, t = np.zeros(int((d + 0.05) * SR)), secs(0.03)
        at = 0.0
        while at < d:
            f = np.exp(self.r.uniform(np.log(lo), np.log(hi)))
            tick = (np.sin(2 * np.pi * f * t) + 0.5 * np.sin(2 * np.pi * f * 1.73 * t)) * np.exp(-t / (tau * self.r.uniform(0.7, 1.5)))
            i = int(at * SR)
            out[i:i + len(t)] += tick * self.r.uniform(0.5, 1) * np.interp(at / d, *zip(*swell))
            at += self.r.uniform(0.75, 1.3) / rate
        return norm(out)


# --- Recetas ----------------------------------------------------------------------------------------------------------
def punch(k, weight, metal=0.3, crack=1.0):
    """weight 0 (jab) a 1 (remate)."""
    v = k.vary(0.07)
    d = 0.20 + 0.34 * weight
    layers = [
        (k.crack(1200 - 400 * weight, 7000, 2 + int(weight * 2), 0.004 + 0.003 * weight, 0.005 + 0.005 * weight), 0.85 * crack, 0),
        (k.body(120, 520 - 120 * weight, 0.18 + 0.2 * weight, 0.028 + 0.035 * weight), 0.95, 0.001),
        (k.body(420, 1500, 0.12, 0.016 + 0.01 * weight), 0.6, 0.0015),
        (k.thump((190 - 55 * weight) * v, 62 - 22 * weight, d, 0.028 + 0.03 * weight), 0.85 + 0.45 * weight, 0.001),
        (k.metal(880 * v, 0.28, tau=0.045 + 0.05 * weight), metal, 0.001),
    ]
    return mix(*layers)


def golpe_ligero(k, i):
    return k.room(drive(punch(k, 0.08 + 0.03 * i, 0.20), 1.6), 0.14, 0.10)


def golpe_medio(k, i):
    x = mix((punch(k, 0.42 + 0.04 * i, 0.26), 1, 0), (k.grains(0.12, 14, 900, 4200), 0.14, 0.012))
    return k.room(drive(x, 1.9), 0.2, 0.13)


def golpe_pesado(k, i):
    x = mix((punch(k, 0.8, 0.32), 1, 0), (k.thump(74, 33, 0.6, 0.09), 0.75, 0.004), (k.grains(0.3, 34, 500, 3600), 0.22, 0.02),
            (k.whoosh(0.22, 260, 1500, 0.12, 1.4), 0.25, 0.01))
    return k.room(drive(x, 2.3), 0.34, 0.18)


def golpe_remate(k, i):
    # Dos contactos casi juntos y un grave largo. El sonido empieza en el contacto: va clavado con la pausa del golpe.
    x = mix((punch(k, 1.0, 0.4), 1, 0), (k.crack(700, 9000, 4, 0.009, 0.013), 0.7, 0.004), (k.thump(92, 28, 1.0, 0.13), 1.05, 0.003),
            (k.rumble(0.9, 30, 170), 0.42, 0.01), (k.grains(0.6, 60, 420, 4200), 0.24, 0.03), (k.bell(587 * (1 + 0.12 * i), 1.0, 0.5), 0.13, 0.005))
    return k.room(drive(x, 2.6), 0.6, 0.24)


# De qué está hecho lo golpeado: capas cortas y flojas que suenan encima del golpe de siempre (forge::materialSound).
def toca_tela(k, i):
    flap = k.whoosh(0.11, 500, 2600 * k.vary(0.15), 0.2, 1.4)
    return mix((k.body(260, 1100, 0.1, 0.018), 1, 0), (flap, 0.45, 0.004), (k.grains(0.08, 8, 900, 3200, 0.004, 0.3), 0.25, 0.006))


def toca_pelo(k, i):
    return mix((k.body(140, 620, 0.16, 0.032), 1, 0), (k.thump(150 * k.vary(), 75, 0.16, 0.03), 0.5, 0), (k.whoosh(0.13, 350, 1500, 0.18, 1.6), 0.35, 0.006))


def toca_placa(k, i):
    plate = k.metal(430 * k.vary(0.12), 0.34, 9, 1.4, 0.07)
    rattle = k.metal(1150 * k.vary(0.15), 0.16, 6, 1.6, 0.03)
    return k.room(mix((plate, 1, 0), (k.crack(1500, 7000, 1, 0.002, 0.004), 0.5, 0), (rattle, 0.35, 0.028 * k.vary(0.3)), (k.body(160, 700, 0.1, 0.02), 0.6, 0)), 0.18, 0.08)


def toca_quitina(k, i):
    shell = k.metal(780 * k.vary(0.12), 0.09, 5, 1.8, 0.014)
    wet = k.grains(0.12, 16, 320, 1500, 0.008, 0.3)
    return mix((k.crack(1400, 6200, 3, 0.006, 0.004), 0.8, 0), (shell, 0.6, 0), (wet, 0.55, 0.008), (k.body(220, 900, 0.08, 0.014), 0.6, 0))


def toca_madera(k, i):
    knock = k.metal(240 * k.vary(0.12), 0.2, 5, tau=0.04)
    return k.room(mix((knock, 1, 0), (k.body(180, 800, 0.1, 0.016), 0.7, 0), (k.crack(900, 4200, 2, 0.004, 0.004), 0.45, 0), (k.grains(0.14, 7, 900, 3000, 0.005, 0.35), 0.25, 0.012)), 0.14, 0.08)


def spark(k, d, rate, lo, hi):
    """Electricidad: descargas muy cortas que se van espaciando, con un zumbido roto por debajo."""
    t = secs(d)
    snaps = np.zeros(len(t))
    at = 0.0
    while at < d:
        on = t >= at
        snaps[on] += k.r.uniform(0.35, 1) * np.exp(-(t[on] - at) / 0.0016)
        at += k.r.exponential(1 / rate) * (1 + 3 * at / d)
    buzz = np.sign(tone(np.full(len(t), 118.0 * k.vary(0.1)))) * band(k.noise(d), 900, 5200)
    return norm(band(k.noise(d) * snaps, lo, hi) + 0.25 * norm(buzz) * snaps)


def chispazo(k, i):
    d = 0.11
    fall = np.exp(-secs(d) / 0.03)
    return mix((spark(k, d, 160, 2400, 12000) * fall, 0.9, 0), (k.crack(3200, 13000, 2, 0.004, 0.003), 0.6, 0), (k.metal(3100, 0.12, tau=0.02), 0.18, 0.001))


def rayo(k, i):
    # El trallazo primero, seco; el trueno llega un pelo después y rueda por debajo.
    d = 0.42
    fall = np.exp(-secs(d) / 0.11)
    x = mix((k.crack(900, 13000, 6, 0.007, 0.012), 1, 0), (spark(k, d, 120, 1800, 11000) * fall, 0.55, 0.004), (k.thump(105, 34, 0.7, 0.09), 0.9, 0.006),
            (k.rumble(1.1, 34, 260, 0.30), 0.55, 0.02), (k.whoosh(0.35, 500, 5200, 0.08, 1.5), 0.3, 0.004))
    return k.room(drive(x, 2.2), 0.6, 0.22, 6500)


def contragolpe(k, i):
    # Todo se calla y vuelve de golpe: aspiración muy corta, contacto seco y una cola de aire que se abre.
    x = mix((punch(k, 0.95, 0.34), 1, 0), (k.thump(84, 30, 0.8, 0.11), 0.95, 0.003), (k.crack(900, 7500, 3, 0.008, 0.010), 0.5, 0.002),
            (k.whoosh(0.5, 240, 3400, 0.10, 1.4), 0.45, 0.01), (k.rumble(0.7, 34, 190), 0.3, 0.02))
    return k.room(drive(x, 2.2), 0.55, 0.22)


def critico(k, i):
    base = (1318, 1480, 1568)[i % 3]
    return k.room(mix((k.bell(base, 0.55, 0.26), 0.8, 0), (k.crack(2600, 11000, 2, 0.006, 0.006), 0.6, 0), (k.metal(2300, 0.3, tau=0.07), 0.3, 0)), 0.3, 0.2, 9000)


def ruptura(k, i):
    glass = mix((k.grains(0.7, 90, 2200, 9500, 0.02, 0.22), 0.9, 0), (k.bell(1046, 0.8, 0.35), 0.35, 0), (k.crack(1500, 10000, 5, 0.008, 0.01), 0.8, 0))
    x = mix((glass, 0.8, 0), (k.thump(130, 36, 0.8, 0.08), 0.95, 0), (k.body(150, 600, 0.3, 0.06), 0.5, 0), (k.whoosh(0.5, 300, 2600, 0.1, 1.5), 0.25, 0.01))
    return k.room(drive(x, 1.9), 0.5, 0.22, 8000)


def enemigo_cae(k, i):
    x = mix((k.whoosh(0.3, 200, 900, 0.3, 1.6), 0.35, 0), (k.thump(110, 42, 0.35, 0.05), 0.9, 0.16), (k.body(90, 420, 0.3, 0.06), 0.8, 0.16),
            (k.grains(0.35, 26, 1400, 6000, 0.02), 0.2, 0.18), (k.body(110, 700, 0.2, 0.03), 0.4, 0.27))
    return k.room(drive(x, 1.5), 0.25, 0.14)


def aire_ligero(k, i):
    return mix((k.whoosh(0.15 * k.vary(0.15), 420, 2500 * k.vary(0.15), 0.6, 2.4), 1, 0), (k.whoosh(0.13, 150, 520, 0.6, 2), 0.35, 0.005))


def aire_pesado(k, i):
    return mix((k.whoosh(0.27 * k.vary(0.1), 200, 1700 * k.vary(0.12), 0.62, 2.2), 1, 0), (k.whoosh(0.27, 70, 320, 0.62, 1.8), 0.7, 0),
               (k.whoosh(0.18, 1200, 5200, 0.7, 3), 0.18, 0.05))


def carga(k, i):
    d = 1.25
    t = secs(d)
    f = curve(t, [(0, 70), (1.2, 205), (d, 210)])
    hum = drive(tone(f) + 0.5 * tone(f * 1.503) + 0.35 * tone(f * 2.01), 1.6) * (0.75 + 0.25 * tone(curve(t, [(0, 7), (d, 26)])))
    env = curve(t, [(0, 0), (0.12, 0.35), (1.2, 1), (d, 0)])
    air = k.whoosh(d, 220, 2600, 0.96, 1.7)
    return mix((norm(hum * env), 0.75, 0), (air, 0.45, 0), (k.grains(1.1, 46, 1800, 7000, 0.007, 0.5), 0.12, 0))


def carga_lista(k, i):
    return k.room(mix((k.bell(784, 0.7, 0.32), 0.7, 0), (k.bell(1174, 0.6, 0.3), 0.5, 0.035), (k.metal(1500, 0.3, tau=0.06), 0.3, 0), (k.thump(120, 60, 0.25, 0.04), 0.6, 0)), 0.3, 0.2, 9000)


def ground(k, size, stones):
    return mix((k.thump(120 - 30 * size, 40 - 12 * size, 0.45 + 0.5 * size, 0.05 + 0.05 * size), 1.1, 0), (k.body(70, 380, 0.3 + 0.2 * size, 0.06 + 0.04 * size), 0.8, 0),
               (k.crack(500, 4200, 3, 0.009, 0.012), 0.5, 0), (k.rumble(0.5 + 0.8 * size, 28, 190), 0.35 + 0.25 * size, 0.01), (k.grains(0.4 + 0.5 * size, stones, 260, 3200, 0.014, 0.28), 0.34, 0.025))


def pisoton(k, i):
    return k.room(drive(ground(k, 0.4, 40), 2.0), 0.35, 0.16)


def suelo_roto(k, i):
    x = mix((ground(k, 1.0, 110), 1, 0), (k.crack(350, 6000, 6, 0.016, 0.018), 0.6, 0.004), (k.thump(70, 25, 1.4, 0.2), 0.7, 0.01), (punch(k, 1, 0.3), 0.6, 0))
    return k.room(drive(x, 2.6), 0.8, 0.24)


def torsion(k, i):
    x = mix((k.whoosh(0.22, 300, 2600, 0.45, 2), 0.9, 0), (k.whoosh(0.26, 220, 3200, 0.5, 2), 0.9, 0.12), (k.whoosh(0.46, 80, 380, 0.55, 1.6), 0.8, 0), (k.thump(90, 45, 0.3, 0.05), 0.35, 0.18))
    return k.room(x, 0.2, 0.1)


def palma(k, i):
    # Aire comprimido que estalla hueco.
    x = mix((k.thump(150, 38, 0.7, 0.07), 1.1, 0), (k.body(180, 900, 0.3, 0.045), 0.9, 0), (k.crack(900, 8000, 2, 0.004, 0.01), 0.7, 0),
            (k.whoosh(0.5, 200, 1900, 0.08, 1.5), 0.6, 0.005))
    return k.room(drive(x, 2.1), 0.45, 0.2)


def onda_lanzar(k, i):
    t = secs(0.4)
    sweep = tone(curve(t, [(0, 620 * k.vary(0.08)), (0.09, 240), (0.4, 90)])) * np.exp(-t / 0.09)
    x = mix((k.crack(900, 7500, 2, 0.004, 0.007), 0.6, 0), (norm(sweep), 0.55, 0), (k.whoosh(0.4, 260, 3000, 0.16, 1.5), 0.85, 0), (k.thump(140, 50, 0.3, 0.04), 0.8, 0))
    return k.room(drive(x, 1.6), 0.3, 0.16)


def onda_choque(k, i):
    x = mix((k.thump(165 * k.vary(), 45, 0.42, 0.05), 1, 0), (k.body(200, 1200, 0.22, 0.035), 0.8, 0), (k.whoosh(0.32, 300, 3600, 0.08, 1.4), 0.6, 0), (k.crack(1200, 8000, 2, 0.005, 0.007), 0.6, 0))
    return k.room(drive(x, 1.9), 0.3, 0.16)


def embestida(k, i):
    x = mix((k.body(80, 420, 0.2, 0.035), 0.7, 0), (k.whoosh(0.42, 240, 2400 * k.vary(), 0.28, 1.7), 1, 0), (k.whoosh(0.42, 70, 330, 0.3, 1.4), 0.8, 0), (k.grains(0.2, 16, 400, 2600), 0.15, 0.01))
    return k.room(x, 0.2, 0.1)


def postura(k, i):
    x = mix((k.whoosh(0.35, 180, 1300, 0.7, 1.8), 0.6, 0), (k.bell(392, 0.9, 0.5), 0.5, 0.2), (k.thump(95, 60, 0.4, 0.05), 0.7, 0.2))
    return k.room(x, 0.4, 0.2, 7000)


def definitiva(k, i):
    # Todo se recoge y luego se suelta.
    t = secs(1.5)
    pad = sum(saw(np.full(len(t), f)) for f in (73.4, 73.9, 110.2, 146.6, 220.5))
    pad = norm(band(pad, 60, 1500) * curve(t, [(0, 0), (0.42, 1), (0.6, 0.55), (1.5, 0)]))
    x = mix((k.whoosh(0.44, 160, 5200, 0.97, 1.6), 0.7, 0), (pad, 0.45, 0), (k.thump(105, 27, 1.3, 0.16), 1.2, 0.42), (k.crack(600, 9000, 5, 0.011, 0.014), 0.8, 0.42),
            (k.rumble(1.1, 28, 180), 0.5, 0.43), (k.whoosh(0.8, 260, 3600, 0.06, 1.6), 0.5, 0.42), (k.bell(440, 1.3, 0.7), 0.18, 0.42))
    return k.room(drive(x, 2.0), 0.8, 0.25, 7000)


def esquiva(k, i):
    return mix((k.whoosh(0.24 * k.vary(0.1), 320, 1900 * k.vary(0.12), 0.35, 1.9), 1, 0), (k.whoosh(0.2, 1500, 4600, 0.3, 2.6), 0.2, 0), (k.body(90, 400, 0.12, 0.02), 0.35, 0))


def deslizar(k, i):
    # A ras de suelo: el aire que se corta y la ropa arrastrando por la tierra.
    t = secs(0.34)
    drag = band(k.noise(0.34), 300, 2400 * k.vary(0.12)) * curve(t, [(0, 0), (0.04, 1), (0.2, 0.7), (0.34, 0)])
    return mix((k.whoosh(0.3 * k.vary(0.1), 260, 1700 * k.vary(0.12), 0.3, 1.8), 1, 0), (norm(drag), 0.5, 0.01), (k.grains(0.3, 26, 500, 2600), 0.25, 0.03), (k.body(80, 360, 0.14, 0.03), 0.6, 0))


def esquiva_perfecta(k, i):
    # El mundo se frena: aire que se hunde, campanada y latido grave.
    t = secs(0.7)
    drop = tone(curve(t, [(0, 880), (0.25, 330), (0.7, 160)])) * np.exp(-t / 0.18)
    x = mix((k.whoosh(0.3, 500, 6000, 0.2, 1.7), 0.7, 0), (norm(drop), 0.35, 0.01), (k.bell(988, 1.0, 0.55), 0.6, 0.02), (k.bell(1480, 0.9, 0.45), 0.35, 0.07), (k.thump(80, 36, 0.6, 0.08), 0.9, 0.02))
    return k.room(x, 0.6, 0.28, 9000)


def clang(k, base, ring):
    return mix((k.metal(base * k.vary(0.06), 0.25 + ring, 11, tau=0.06 + ring * 0.35), 0.8, 0), (k.crack(1800, 9500, 2, 0.003, 0.005), 0.7, 0), (k.body(130, 700, 0.18, 0.03), 0.8, 0), (k.thump(150, 65, 0.22, 0.03), 0.8, 0))


def bloqueo(k, i):
    return k.room(drive(clang(k, 520, 0.12), 1.6), 0.2, 0.13)


def bloqueo_perfecto(k, i):
    return k.room(drive(mix((clang(k, 760, 0.45), 0.9, 0), (k.bell((1174, 1318)[i % 2], 0.8, 0.4), 0.5, 0.004), (k.thump(100, 45, 0.4, 0.05), 0.6, 0)), 1.6), 0.4, 0.2, 9000)


def parry(k, i):
    x = mix((clang(k, 980, 0.8), 1, 0), (k.bell((1568, 1760)[i % 2], 1.1, 0.6), 0.5, 0.003), (k.whoosh(0.3, 900, 7000, 0.12, 1.8), 0.4, 0.005), (k.thump(120, 38, 0.6, 0.07), 0.85, 0))
    return k.room(drive(x, 1.8), 0.55, 0.24, 10000)


def guardia_rota(k, i):
    x = mix((clang(k, 330, 0.5), 0.8, 0), (k.crack(700, 7000, 5, 0.013, 0.014), 0.8, 0), (k.grains(0.5, 50, 900, 6500, 0.02), 0.4, 0.02), (k.thump(110, 32, 0.8, 0.1), 1.1, 0),
            (norm(tone(curve(secs(0.6), [(0, 300), (0.6, 70)])) * np.exp(-secs(0.6) / 0.16)), 0.3, 0.02))
    return k.room(drive(x, 2.2), 0.45, 0.2)


def recibido_ligero(k, i):
    # Más sordo que los tuyos: se oye «desde dentro» y no se confunde con acertar.
    x = mix((k.body(80, 360, 0.25, 0.05), 1, 0), (k.thump(125, 48, 0.3, 0.045), 1, 0), (k.crack(500, 2600, 2, 0.006, 0.008), 0.45, 0), (k.body(300, 900, 0.1, 0.02), 0.4, 0.002))
    return k.room(band(drive(x, 1.8), None, 4200), 0.16, 0.1, 2200)


def recibido_pesado(k, i):
    x = mix((k.body(60, 320, 0.4, 0.09), 1, 0), (k.thump(98, 30, 0.8, 0.1), 1.2, 0), (k.crack(400, 3200, 3, 0.01, 0.013), 0.55, 0), (k.rumble(0.6, 28, 120), 0.4, 0.01), (k.metal(300, 0.4, 7, tau=0.09), 0.18, 0))
    return k.room(band(drive(x, 2.4), None, 5000), 0.35, 0.16, 2200)


def enemigo_aire(k, i):
    return mix((k.whoosh(0.24 * k.vary(0.12), 260, 1500 * k.vary(0.15), 0.62, 2.1), 1, 0), (k.metal(1900, 0.25, 5, tau=0.05), 0.05, 0.12))


def enemigo_aire_pesado(k, i):
    return mix((k.whoosh(0.42, 110, 850, 0.65, 1.8), 1, 0), (k.whoosh(0.42, 50, 210, 0.65, 1.6), 0.9, 0))


def enemigo_suelo(k, i):
    x = mix((ground(k, 0.85, 80), 1, 0), (k.metal(210, 0.6, 8, tau=0.12), 0.2, 0))
    return k.room(drive(x, 2.3), 0.6, 0.2)


def aviso_imparable(k, i):
    # Corto, tenso y siempre igual: hay que reconocerlo sin mirar.
    t = secs(0.55)
    two = tone(np.full(len(t), 311.0)) + tone(np.full(len(t), 329.6)) + 0.6 * tone(np.full(len(t), 622.0))
    two = norm(drive(two * curve(t, [(0, 0), (0.02, 1), (0.16, 0.6), (0.55, 0)]), 2.2))
    x = mix((two, 0.6, 0), (k.metal(1250, 0.4, 8, tau=0.09), 0.5, 0), (k.whoosh(0.35, 400, 4200, 0.75, 1.8), 0.35, 0), (k.thump(88, 55, 0.3, 0.05), 0.8, 0))
    return k.room(x, 0.35, 0.2, 7000)


def jefe_rugido(k, i):
    d = 2.1 + 0.25 * i
    t = secs(d)
    f = [(0, 62), (0.12, 96 - 8 * i), (0.45, 84), (1, 42)]
    voice = k.growl(d, f, ((340, 1.0), (720, 0.75), (1350, 0.4), (2600, 0.18)), 29 + 3 * i)
    voice *= curve(t / d, [(0, 0), (0.07, 0.9), (0.2, 1), (0.6, 0.75), (1, 0)])
    x = mix((voice, 1, 0), (k.rumble(d, 26, 110, d * 0.5), 0.5, 0.03), (k.whoosh(d, 250, 1700, 0.25, 1.3), 0.16, 0))
    return k.room(drive(x, 1.7), 1.2, 0.3, 3000)


def jefe_paso(k, i):
    x = mix((k.thump(78 * k.vary(), 30, 0.55, 0.07), 1.2, 0), (k.body(55, 260, 0.3, 0.06), 0.8, 0), (k.grains(0.3, 26, 260, 2400), 0.25, 0.02))
    return k.room(drive(x, 1.8), 0.4, 0.15, 2500)


def jefe_caida(k, i):
    x = mix((ground(k, 1.0, 130), 1.1, 0), (k.thump(62, 23, 1.6, 0.22), 1, 0), (k.crack(300, 4500, 6, 0.02, 0.02), 0.5, 0.005))
    return k.room(drive(x, 2.4), 1.0, 0.25, 3000)


def step(k, heel, toe, gap):
    """Pisada: talón y, un instante después, la punta más floja."""
    return mix((heel, 1, 0), (toe, 0.45, gap * k.vary(0.25)))


def paso_hierba(k, i):
    def swish(d, tau):
        t = secs(d)
        flutter = 0.55 + 0.45 * np.abs(band(k.noise(d), None, 60)) * 14
        return norm(band(k.noise(d), 1300, 6200) * np.minimum(t / 0.012, 1) * np.exp(-t / tau) * np.clip(flutter, 0, 1.6))
    heel = mix((swish(0.16, 0.035), 0.55, 0), (k.body(70, 260, 0.12, 0.022), 0.8, 0))
    return step(k, heel, mix((swish(0.14, 0.03), 0.8, 0)), 0.065)


def paso_tierra(k, i):
    heel = mix((k.body(75, 330, 0.13, 0.022), 1, 0), (k.grains(0.06, 16, 700, 3400, 0.006, 0.3, True), 0.38, 0), (k.body(500, 1800, 0.08, 0.012), 0.3, 0))
    return step(k, heel, mix((k.grains(0.06, 12, 800, 3600, 0.006, 0.35, True), 0.6, 0), (k.body(100, 420, 0.08, 0.014), 0.5, 0)), 0.07)


def paso_piedra(k, i):
    heel = mix((k.crack(900, 5200, 1, 0.002, 0.004), 0.7, 0), (k.body(140, 600, 0.09, 0.012), 0.9, 0), (k.body(700, 1700, 0.06, 0.008), 0.5, 0))
    toe = mix((k.crack(1200, 6000, 2, 0.007, 0.006), 0.7, 0), (k.body(200, 800, 0.06, 0.01), 0.5, 0))
    return k.room(step(k, heel, toe, 0.06), 0.3, 0.16, 4500)


def paso_madera(k, i):
    knock = k.metal(165 * k.vary(0.1), 0.16, 5, tau=0.035)
    heel = mix((knock, 0.8, 0), (k.body(110, 500, 0.12, 0.018), 0.8, 0), (k.crack(800, 3600, 1, 0.002, 0.004), 0.35, 0))
    return k.room(step(k, heel, mix((k.metal(230 * k.vary(0.1), 0.1, 4, tau=0.02), 0.6, 0), (k.body(200, 900, 0.06, 0.01), 0.5, 0)), 0.065), 0.16, 0.12)


def salto(k, i):
    return mix((k.body(90, 420, 0.12, 0.02), 0.7, 0), (k.whoosh(0.22, 260, 1300, 0.4, 1.9), 0.6, 0.01))


def aterrizaje(k, i):
    x = mix((k.thump(105 * k.vary(), 46, 0.3, 0.04), 1, 0), (k.body(80, 420, 0.2, 0.035), 0.9, 0), (k.grains(0.14, 20, 500, 3000, 0.008), 0.3, 0.008), (k.body(120, 600, 0.12, 0.02), 0.45, 0.05))
    return k.room(drive(x, 1.6), 0.2, 0.1)


# Pies de cada cuerpo: suenan encima de la pisada del suelo (hierba, tierra, piedra o madera).
def pata(k, i):
    # Almohadilla blanda y uñas.
    x = mix((k.body(90, 420, 0.09, 0.014), 1, 0), (k.body(500, 1500, 0.05, 0.008), 0.3, 0.001), (k.clicks(0.02, 130, 2600, 5200, 0.0012), 0.22, 0.006))
    return x


def pezuna(k, i):
    # Pezuña partida en suelo blando: dos golpes sordos casi juntos.
    v = k.vary(0.1)
    x = mix((k.thump(170 * v, 72, 0.16, 0.02), 1, 0), (k.body(140, 620, 0.1, 0.014), 0.9, 0), (k.body(200, 800, 0.07, 0.01), 0.45, 0.014), (k.grains(0.08, 10, 500, 2600, 0.006, 0.3, True), 0.2, 0.01))
    return drive(x, 1.4)


def pezuna_dura(k, i):
    # En piedra o madera, el casco repica.
    v = k.vary(0.1)
    clack = mix((k.metal(620 * v, 0.09, 5, tau=0.014), 0.8, 0), (k.crack(1200, 6000, 1, 0.002, 0.003), 0.7, 0), (k.body(220, 900, 0.07, 0.009), 0.9, 0))
    return k.room(mix((clack, 1, 0), (clack, 0.45, 0.013 * v)), 0.22, 0.14, 4500)


def bota_pesada(k, i):
    # Bruto con armadura: peso y chapas que se acomodan un instante después.
    x = mix((k.thump(120 * k.vary(), 48, 0.26, 0.035), 1.1, 0), (k.body(80, 380, 0.16, 0.03), 0.9, 0), (k.metal(410 * k.vary(0.15), 0.16, 7, tau=0.03), 0.22, 0.035), (k.metal(730 * k.vary(0.15), 0.12, 6, tau=0.02), 0.14, 0.07))
    return k.room(drive(x, 1.5), 0.18, 0.1, 3500)


def patitas(k, i):
    # El par de patas de un anillo: dos puntas de quitina y el roce del vientre.
    x = mix((k.clicks(0.012, 90, 1500, 3200, 0.003), 1, 0), (k.clicks(0.012, 90, 1300, 2800, 0.003), 0.8, 0.018 * k.vary(0.4)), (k.body(260, 900, 0.09, 0.02), 0.4, 0))
    return x


# Lo que se oye cuando te alcanza cada arma o cada boca, además de tu propio golpe recibido.
def corte(k, i):
    x = mix((k.whoosh(0.12, 1400, 7500, 0.25, 1.6), 0.7, 0), (k.crack(1800, 9000, 3, 0.006, 0.008), 0.8, 0.004), (k.body(300, 1500, 0.16, 0.03), 0.7, 0.008), (k.metal(2600 * k.vary(), 0.3, 6, tau=0.06), 0.16, 0))
    return k.room(drive(x, 1.6), 0.18, 0.1)


def mazazo(k, i):
    x = mix((k.thump(105 * k.vary(), 34, 0.6, 0.07), 1.2, 0), (k.body(80, 460, 0.3, 0.06), 1, 0), (k.crack(500, 3600, 4, 0.008, 0.01), 0.6, 0), (k.metal(240, 0.5, 8, tau=0.09), 0.35, 0.002))
    return k.room(drive(x, 2.2), 0.35, 0.16, 3500)


def jabalina_clava(k, i):
    t = secs(0.32)
    shaft = np.sin(2 * np.pi * 118 * k.vary() * t) * np.exp(-t / 0.07) * (0.6 + 0.4 * np.sin(2 * np.pi * 31 * t))  # El asta queda vibrando
    x = mix((k.crack(1300, 7000, 2, 0.003, 0.005), 0.8, 0), (k.body(180, 900, 0.14, 0.022), 1, 0.001), (k.thump(160, 60, 0.2, 0.03), 0.8, 0), (shaft, 0.5, 0.01))
    return k.room(drive(x, 1.7), 0.16, 0.1)


def mordisco(k, i):
    # Dentellada: los dientes cierran y la carne cede.
    snap = mix((k.crack(1500, 7000, 2, 0.004, 0.004), 1, 0), (k.metal(1350 * k.vary(), 0.06, 5, tau=0.008), 0.5, 0))
    tear = k.grains(0.16, 34, 400, 2600, 0.006, 0.4, True)
    growl = k.voice(0.3, [(0, 165), (1, 105)], [(0, 0.6), (0.2, 1), (1, 0)], ((520, 160, 1), (1250, 260, 0.7), (2500, 500, 0.35)), rough=0.6, breath=0.4)
    return k.room(drive(mix((snap, 1, 0), (k.body(160, 700, 0.14, 0.025), 0.8, 0.002), (tear, 0.4, 0.015), (growl, 0.55, 0)), 1.7), 0.16, 0.1)


def cornada(k, i):
    # Cien kilos de golpe: cuerpo, colmillo y bufido.
    x = mix((k.thump(118 * k.vary(), 36, 0.6, 0.07), 1.2, 0), (k.body(90, 480, 0.28, 0.055), 1, 0), (k.crack(700, 4800, 3, 0.007, 0.009), 0.7, 0), (k.snort(0.3, 500, 2200, 38), 0.4, 0.03))
    return k.room(drive(x, 2.1), 0.3, 0.15, 3800)


def mordisco_larva(k, i):
    wet = k.grains(0.18, 26, 300, 1500, 0.01, 0.4)
    x = mix((k.clicks(0.03, 80, 1700, 3000, 0.004), 1, 0), (k.crack(1200, 6000, 2, 0.01, 0.005), 0.6, 0), (wet, 0.6, 0.008), (k.bell(2350 * k.vary(0.1), 0.35, 0.15), 0.12, 0.005))
    return k.room(drive(x, 1.5), 0.16, 0.12)


def zarpazo(k, i):
    # Cuatro garras, una tras otra.
    claws = mix(*[(k.crack(900, 6500, 2, 0.005, 0.008), 1 - 0.15 * n, 0.013 * n) for n in range(4)])
    x = mix((claws, 0.9, 0), (k.thump(110, 32, 0.6, 0.08), 1.1, 0), (k.body(90, 560, 0.3, 0.06), 0.9, 0), (k.whoosh(0.25, 500, 3000, 0.2, 1.5), 0.4, 0))
    return k.room(drive(x, 2.1), 0.35, 0.16, 5000)


# Lobo: garganta de unos 17 cm.
LOBO = ((420, 110, 1.0), (1150, 200, 0.55), (2400, 380, 0.25))
LOBO_ABIERTA = ((760, 160, 1.0), (1500, 240, 0.9), (2800, 420, 0.6), (4100, 700, 0.3))


def lobo_aullido(k, i):
    # Sube, se sostiene con un leve temblor y cae al final; casi sin armónicos, con eco del llano.
    d, top = (2.5, 2.1)[i % 2], (560, 640)[i % 2]
    x = k.voice(d, [(0, top * 0.52), (0.1, top * 0.72), (0.2, top), (0.55, top * 0.97), (0.8, top * 0.88), (1, top * 0.6)],
                [(0, 0), (0.08, 0.5), (0.22, 1), (0.7, 0.85), (1, 0)], ((520, 260, 1), (1050, 260, 0.35), (1900, 400, 0.1)), tilt=2.0, jitter=0.006, breath=0.06, vibrato=(5.2, 0.008))
    return k.room(x, 1.1, 0.4, 2600)


def lobo_grunido(k, i):
    d = 1.15 + 0.2 * i
    return k.voice(d, [(0, 78), (0.3, 96 + 6 * i), (0.7, 88), (1, 70)], [(0, 0), (0.15, 0.8), (0.6, 1), (1, 0)], LOBO, LOBO_ABIERTA, ((0, 0), (0.6, 0.35), (1, 0.1)),
                   tilt=0.8, jitter=0.05, rough=0.75, flutter=(27 + 2 * i, 0.55), breath=0.4)


def lobo_ladrido(k, i):
    # Ladrido ronco de aviso, uno o dos.
    def bark(top):
        return k.voice(0.2, [(0, top * 0.75), (0.2, top), (1, top * 0.5)], [(0, 0), (0.06, 1), (0.45, 0.7), (1, 0)], LOBO, LOBO_ABIERTA, ((0, 0.2), (0.25, 1), (1, 0.1)), tilt=0.85, jitter=0.03, rough=0.45, breath=0.4)
    x = bark(420 + 25 * i)
    if i % 2:
        x = mix((x, 0.9, 0), (bark(450), 1, 0.27))
    return k.room(drive(x, 1.8), 0.35, 0.16, 4000)


def lobo_ataque(k, i):
    # Gruñido que revienta en dentellada: crece durante el aviso del golpe.
    d = 0.55
    x = k.voice(d, [(0, 120), (0.5, 210 + 20 * i), (0.75, 300), (1, 150)], [(0, 0.15), (0.6, 0.8), (0.75, 1), (1, 0)], LOBO, LOBO_ABIERTA, ((0, 0.2), (0.7, 1), (1, 0.4)),
                tilt=0.7, jitter=0.05, rough=0.7, flutter=(34, 0.35), breath=0.5)
    return k.room(drive(x, 2.2), 0.2, 0.12, 4500)


def lobo_dolor(k, i):
    # Gañido agudo y corto.
    top = 1050 + 120 * i
    return k.room(k.voice(0.26, [(0, top * 0.7), (0.15, top), (1, top * 0.5)], [(0, 0), (0.06, 1), (0.5, 0.6), (1, 0)], LOBO_ABIERTA, tilt=1.3, jitter=0.015, rough=0.15, breath=0.18), 0.2, 0.12)


def lobo_muerte(k, i):
    cry = k.voice(0.45, [(0, 700), (0.12, 980 - 90 * i), (1, 420)], [(0, 0), (0.06, 1), (0.6, 0.6), (1, 0)], LOBO_ABIERTA, tilt=1.3, jitter=0.02, rough=0.25, breath=0.2)
    out = k.voice(0.8, [(0, 210), (1, 85)], [(0, 0), (0.15, 0.8), (1, 0)], LOBO, tilt=1.1, jitter=0.06, rough=0.7, breath=0.8)
    return k.room(mix((cry, 1, 0), (out, 0.6, 0.4)), 0.35, 0.16)


# Jabalí: pecho enorme y hocico largo, siempre a golpes de aire.
JABALI = ((290, 90, 1.0), (680, 150, 0.6), (1500, 300, 0.25))
JABALI_ABIERTA = ((620, 170, 1.0), (1350, 260, 0.9), (2700, 420, 0.7), (3900, 700, 0.45))


def oink(k, d, top, wet=0.5):
    return mix((k.voice(d, [(0, top * 0.8), (0.3, top), (1, top * 0.65)], [(0, 0), (0.12, 1), (0.6, 0.7), (1, 0)], JABALI, tilt=0.75, jitter=0.06, rough=0.7, breath=0.35), 1, 0),
               (k.snort(d, 700, 2600, 42), wet, 0.01))


def jabali_grunido(k, i):
    # Gruñidos sueltos mientras hoza.
    x = oink(k, 0.24, 92 + 8 * i)
    if i % 2:
        x = mix((x, 1, 0), (oink(k, 0.18, 108), 0.75, 0.3))
    return k.room(drive(x, 1.6), 0.18, 0.1, 3000)


def jabali_bufido(k, i):
    x = mix((k.snort(0.42, 600, 3200, 33 + 3 * i), 1, 0), (oink(k, 0.3, 125, 0.2), 0.7, 0.02))
    return k.room(drive(x, 1.6), 0.2, 0.12, 3800)


def jabali_furia(k, i):
    # Aviso de la embestida: bufidos cada vez más seguidos, pezuña que escarba y un rugido que crece.
    d = 0.98
    rise = k.voice(d, [(0, 85), (0.6, 140), (1, 230)], [(0, 0.1), (0.7, 0.7), (0.95, 1), (1, 0.6)], JABALI, JABALI_ABIERTA, ((0, 0), (0.6, 0.3), (1, 1)), tilt=0.7, jitter=0.05, rough=0.75, flutter=(26, 0.5), breath=0.45)
    layers = [(rise, 0.9, 0)]
    for at, size in ((0.02, 0.8), (0.36, 0.9), (0.62, 1.0)):
        layers.append((k.snort(0.24, 600, 3000, 38), size, at))
        layers.append((k.grains(0.14, 26, 350, 2400, 0.01, 0.4, True), 0.4, at + 0.07))
    return drive(mix(*layers), 1.8)


def jabali_carga(k, i):
    # Embiste chillando de rabia, con golpes de aire al compás del galope.
    d = 1.05
    top = 820 + 90 * i
    squeal = k.voice(d, [(0, top * 0.45), (0.1, top), (0.4, top * 1.12), (0.7, top * 0.95), (1, top * 0.5)], [(0, 0.3), (0.08, 1), (0.75, 0.85), (1, 0)], JABALI_ABIERTA, tilt=0.8, jitter=0.05, rough=0.6, flutter=(31, 0.35), breath=0.35)
    chest = k.voice(d, [(0, 150), (0.3, 190), (1, 110)], [(0, 0.5), (0.2, 1), (1, 0)], JABALI, tilt=0.7, jitter=0.06, rough=0.8, flutter=(24, 0.5), breath=0.4)
    puffs = [(k.snort(0.16, 500, 2400, 45), 0.4, 0.05 + 0.24 * n) for n in range(4)]
    return k.room(drive(mix((squeal, 0.8, 0), (chest, 0.9, 0), *puffs), 2.0), 0.3, 0.15, 4500)


def jabali_dolor(k, i):
    top = 980 + 130 * i
    x = k.voice(0.34, [(0, top * 0.6), (0.15, top), (0.6, top * 0.85), (1, top * 0.5)], [(0, 0), (0.05, 1), (0.6, 0.7), (1, 0)], JABALI_ABIERTA, tilt=0.95, jitter=0.04, rough=0.5, breath=0.3)
    return k.room(drive(mix((x, 1, 0), (oink(k, 0.24, 130), 0.5, 0.03)), 1.6), 0.2, 0.12)


def jabali_muerte(k, i):
    top = 900 - 80 * i
    cry = k.voice(0.8, [(0, top * 0.6), (0.1, top), (0.45, top * 0.8), (1, top * 0.3)], [(0, 0), (0.05, 1), (0.6, 0.65), (1, 0)], JABALI_ABIERTA, tilt=0.9, jitter=0.05, rough=0.6, breath=0.35)
    last = k.voice(0.9, [(0, 105), (1, 48)], [(0, 0), (0.12, 1), (1, 0)], JABALI, tilt=0.8, jitter=0.07, rough=0.8, breath=0.6)
    return k.room(drive(mix((cry, 0.9, 0), (last, 0.8, 0.65), (k.snort(0.5, 400, 1800, 24), 0.35, 0.8)), 1.6), 0.35, 0.16)


# Ciervo: cuello largo, voz limpia y nasal.
CIERVO = ((360, 100, 1.0), (980, 170, 0.6), (2100, 300, 0.3))
CIERVO_ABIERTA = ((640, 140, 1.0), (1350, 220, 0.8), (2650, 380, 0.4))


def ciervo_balido(k, i):
    # Llamada tranquila mientras pasta.
    top = 330 + 35 * i
    x = k.voice(0.55, [(0, top * 0.85), (0.25, top), (0.7, top * 0.95), (1, top * 0.75)], [(0, 0), (0.15, 0.9), (0.6, 1), (1, 0)], CIERVO, CIERVO_ABIERTA, ((0, 0), (0.4, 0.6), (1, 0.1)), tilt=1.05, jitter=0.012, rough=0.12, breath=0.15, vibrato=(9, 0.018))
    return k.room(x, 0.35, 0.14)


def ciervo_alarma(k, i):
    # Ladrido seco de alarma: avisa a los demás antes de salir corriendo.
    top = 520 + 40 * i
    x = k.voice(0.28, [(0, top * 0.7), (0.15, top), (1, top * 0.45)], [(0, 0), (0.05, 1), (0.4, 0.7), (1, 0)], CIERVO, CIERVO_ABIERTA, ((0, 0.4), (0.2, 1), (1, 0.2)), tilt=0.9, jitter=0.02, rough=0.35, breath=0.35)
    return k.room(drive(mix((x, 1, 0), (k.snort(0.2, 900, 3800, 50), 0.3, 0.12)), 1.5), 0.6, 0.22, 3500)


def ciervo_dolor(k, i):
    top = 760 + 90 * i
    return k.room(k.voice(0.36, [(0, top * 0.7), (0.2, top), (1, top * 0.6)], [(0, 0), (0.06, 1), (0.6, 0.7), (1, 0)], CIERVO_ABIERTA, tilt=1.0, jitter=0.03, rough=0.35, breath=0.22, vibrato=(11, 0.02)), 0.3, 0.14)


def ciervo_muerte(k, i):
    top = 640 - 50 * i
    cry = k.voice(0.75, [(0, top * 0.7), (0.12, top), (0.5, top * 0.75), (1, top * 0.4)], [(0, 0), (0.06, 1), (0.6, 0.6), (1, 0)], CIERVO_ABIERTA, CIERVO, tilt=1.0, jitter=0.03, rough=0.35, breath=0.25, vibrato=(8, 0.025))
    return k.room(mix((cry, 1, 0), (k.snort(0.5, 350, 1700, 22), 0.35, 0.6)), 0.45, 0.18)


# Larva: nada de garganta; mandíbulas, aire a presión y cristal.
def shriek(k, d, f, env, rasp):
    """Chillido de insecto: dos tonos que rozan entre sí, cortados muy deprisa."""
    t = secs(d)
    slow = band(k.noise(d), None, 40)
    slow /= np.max(np.abs(slow)) + 1e-9
    base = curve(t / d, f) * (1 + 0.05 * slow)
    x = tone(base + 0.35 * base * tone(base * 0.51)) + 0.6 * tone(base * 1.37) + 0.35 * band(k.noise(d), 2200, 8000)
    return norm(x * (0.35 + 0.65 * (tone(np.full(len(t), float(rasp))) > -0.2)) * curve(t / d, env))


def larva_chasquido(k, i):
    x = mix((k.clicks(0.3 + 0.07 * i, 26 + 5 * i, 1500, 3400), 1, 0), (k.clicks(0.2, 60, 2600, 5200, 0.0012), 0.3, 0.08))
    return k.room(x, 0.25, 0.16)


def larva_siseo(k, i):
    d = 0.62
    t = secs(d)
    hiss = band(k.noise(d), 1700, 7800) * (0.55 + 0.45 * tone(np.full(len(t), 58.0 + 7 * i))) * curve(t / d, [(0, 0), (0.12, 1), (0.6, 0.6), (1, 0)])
    return k.room(mix((norm(hiss), 0.9, 0), (k.clicks(0.4, 42, 1300, 2800), 0.55, 0.05), (shriek(k, 0.4, [(0, 900), (1, 1350)], [(0, 0), (0.5, 0.6), (1, 0)], 62), 0.3, 0.05)), 0.25, 0.14)


def larva_ataque(k, i):
    top = 1450 + 140 * i
    x = mix((shriek(k, 0.42, [(0, top * 0.55), (0.55, top), (1, top * 0.7)], [(0, 0.1), (0.6, 1), (1, 0)], 74), 0.9, 0), (k.clicks(0.22, 48, 1500, 3000), 0.5, 0), (k.whoosh(0.35, 900, 5200, 0.7, 1.8), 0.4, 0.05))
    return k.room(drive(x, 1.4), 0.2, 0.12)


def larva_dolor(k, i):
    top = 2000 + 180 * i
    return k.room(mix((shriek(k, 0.2, [(0, top), (1, top * 0.55)], [(0, 1), (0.4, 0.7), (1, 0)], 88), 0.8, 0), (k.crack(1500, 6500, 2, 0.006, 0.005), 0.5, 0), (k.grains(0.12, 14, 400, 1800, 0.008), 0.4, 0.01)), 0.18, 0.12)


def larva_muerte(k, i):
    # Se desinfla chillando y los cristales se rompen.
    top = 1900 - 150 * i
    x = mix((shriek(k, 0.7, [(0, top), (0.3, top * 0.8), (1, top * 0.25)], [(0, 1), (0.5, 0.6), (1, 0)], 66), 0.8, 0), (k.grains(0.35, 40, 260, 1300, 0.012, 0.4), 0.55, 0.05), (k.grains(0.5, 34, 2600, 8500, 0.02, 0.35), 0.4, 0.22), (k.clicks(0.5, 14, 1300, 2600), 0.35, 0.35))
    return k.room(x, 0.35, 0.18, 8000)


def jefe_furia(k, i):
    # Aviso de su embestida: un gruñido que crece hasta romper, con las zarpas rascando el suelo.
    d = 1.12
    x = k.growl(d, [(0, 44), (0.6, 70), (1, 112 + 8 * i)], ((300, 1.0), (640, 0.8), (1250, 0.5), (2500, 0.22)), 25 + 3 * i, 0.45) * curve(secs(d) / d, [(0, 0.08), (0.65, 0.7), (0.95, 1), (1, 0.3)])
    return k.room(drive(mix((x, 1, 0), (k.rumble(d, 26, 110, d * 0.8), 0.4, 0), (k.grains(0.3, 40, 260, 2200, 0.012, 0.4, True), 0.3, 0.1), (k.grains(0.3, 40, 260, 2200, 0.012, 0.4, True), 0.4, 0.55)), 1.7), 0.7, 0.2, 3000)


# --- Pueblo: suenan de fondo, así que son blandos y sin picos ----------------------------------------------------------
def loop_edges(x, fade=0.6):
    """Entrada y salida largas: dos tomas seguidas se solapan sin que se note la unión."""
    n = int(fade * SR)
    x[:n] *= np.sin(np.linspace(0, np.pi / 2, n))
    x[-n:] *= np.cos(np.linspace(0, np.pi / 2, n))
    return x


def yunque_golpe(k, i):
    # Martillo sobre hierro caliente: golpe corto y timbre del yunque, que se apaga pronto porque la pieza lo ahoga.
    hit = mix((k.thump(210 * k.vary(), 95, 0.16, 0.02), 0.6, 0), (k.crack(1400, 5200, 1, tau=0.004), 0.35, 0))
    ring = mix((k.metal(1180 * k.vary(0.05), 0.75, 6, 0.5, 0.17), 0.5, 0), (k.bell(2050 * k.vary(0.04), 0.6, 0.35), 0.18, 0.001))
    return k.room(mix((hit, 1, 0), (ring, 0.8, 0.001)), 0.4, 0.2, 3400)


def sierra(k, i):
    # Una ida: los dientes muerden cada vez más deprisa y frenan al final.
    d = 0.42 * k.vary(0.12)
    t = secs(d)
    u = t / d
    speed = np.sin(np.pi * np.clip(u, 0, 1)) ** 0.7
    teeth = 0.5 + 0.5 * np.sin(2 * np.pi * np.cumsum(55 + 90 * speed) / SR)
    x = (band(k.noise(d), 700, 3200) + 0.5 * band(k.noise(d), 250, 800)) * (0.35 + 0.65 * teeth) * speed
    return k.room(norm(x), 0.2, 0.12, 3000)


def fuego(k, i):
    # Llama baja y constante, con chasquidos sueltos de la leña.
    d = 5.0 + 0.6 * i
    slow = band(k.noise(d), None, 3)
    slow = slow / (np.max(np.abs(slow)) + 1e-9)
    base = norm(band(k.noise(d), 70, 420)) * (0.7 + 0.3 * slow)
    pops = np.zeros(int((d + 0.2) * SR))
    for _ in range(11 + 2 * i):
        at = int(k.r.uniform(0.2, d - 0.3) * SR)
        c = k.crack(900, 4500, 1, tau=0.003) * k.r.uniform(0.15, 0.6)
        pops[at:at + len(c)] += c
    return loop_edges(mix((base, 0.6, 0), (pops, 0.45, 0))[:int(d * SR)])


GALLINA = ((900, 180, 1.0), (1900, 300, 0.7), (3300, 500, 0.3))


def gallina(k, i):
    # Cloqueo bajo: dos a cuatro sílabas cortas; la última, a veces, más larga y alta.
    out, at = [], 0.0
    for n in range(2 + i % 3):
        last = n == 1 + i % 3
        d = 0.16 if last and i % 2 else 0.075
        f = 430 * k.vary(0.1) * (1.25 if last and i % 2 else 1)
        out.append((k.voice(d, [(0, f * 0.85), (0.3, f), (1, f * 0.75)], [(0, 0), (0.15, 1), (0.6, 0.6), (1, 0)], GALLINA, tilt=1.1, jitter=0.02, rough=0.3, breath=0.12), k.r.uniform(0.6, 1), at))
        at += d + k.r.uniform(0.10, 0.24)
    return k.room(mix(*out), 0.15, 0.08, 3500)


def taberna_murmullo(k, i):
    # Voces detrás de una pared: varias gargantas a la vez, sin palabras y sin agudos.
    d = 5.5 + 0.5 * i
    out = np.zeros(int((d + 0.5) * SR))
    for who in range(5):
        low = k.r.uniform(95, 190)
        at = k.r.uniform(0, 0.8)
        while at < d - 0.6:
            for _ in range(k.r.integers(3, 8)):
                s = k.r.uniform(0.12, 0.24)
                if at + s >= d:
                    break
                f = low * k.r.uniform(0.85, 1.25)
                first, second = k.r.uniform(320, 700), k.r.uniform(850, 1700)
                v = k.voice(s, [(0, f), (1, f * 0.9)], [(0, 0), (0.25, 1), (0.7, 0.8), (1, 0)], ((first, 90, 1), (second, 160, 0.45)), tilt=1.4, jitter=0.012, breath=0.1)
                n = int(at * SR)
                out[n:n + len(v)] += v * k.r.uniform(0.3, 0.8)
                at += s * k.r.uniform(0.9, 1.15)
            at += k.r.uniform(0.4, 1.5)
    return loop_edges(band(out[:int(d * SR)], 110, 850, 3))


def taberna_crujido(k, i):
    # Madera que cede: tirones cada vez más separados que hacen resonar la tabla.
    d = 0.7 + 0.2 * i
    out, at, gap, t = np.zeros(int((d + 0.2) * SR)), 0.02, 0.011 * k.vary(0.2), secs(0.05)
    f = 340 * k.vary(0.15)
    while at < d:
        tick = (np.sin(2 * np.pi * f * t) + 0.5 * np.sin(2 * np.pi * f * 2.3 * t)) * np.exp(-t / 0.009)
        n = int(at * SR)
        out[n:n + len(t)] += tick * np.sin(np.pi * at / d) * k.r.uniform(0.5, 1)
        gap *= k.r.uniform(0.98, 1.09)
        at += gap
    return k.room(norm(out), 0.25, 0.15, 2200)


def campana(k, i):
    # Dos campanadas de bronce: zumbido, fundamental, tercera menor, quinta y octava, cada una con su caída.
    def toll(d):
        t = secs(d)
        x = np.zeros_like(t)
        for ratio, level, tau in ((0.5, 0.55, 3.2), (1, 0.8, 2.2), (1.19, 0.6, 1.6), (1.5, 0.3, 1.2), (2, 0.7, 1.1), (2.66, 0.25, 0.6), (4.1, 0.14, 0.3)):
            for beat in (0.9988, 1.0012):
                x += level * np.sin(2 * np.pi * 262 * ratio * beat * t) * np.exp(-t / tau)
        return norm(x * np.minimum(t / 0.004, 1))
    x = mix((toll(5.5), 1, 0), (toll(5.5), 0.85, 2.3), (k.body(300, 1500, 0.06, 0.012), 0.25, 0), (k.body(300, 1500, 0.06, 0.012), 0.2, 2.3))
    x = k.room(x, 1.2, 0.25, 2200)
    x[-int(1.2 * SR):] *= np.linspace(1, 0, int(1.2 * SR)) ** 2
    return x


# --- Mezcla -----------------------------------------------------------------------------------------------------------
# Reparto de energía de cada sonido (%): menos de 80 Hz, 80–250, 250–1000 y más de 1000. Sin esto el grave se come el
# contacto y el golpe suena a bombo lejano. Cuanto más grande el golpe, más grave; los premios, más brillo.
SHARES = {
    "toca_tela": (2, 18, 48, 32), "toca_pelo": (8, 42, 36, 14), "toca_placa": (4, 18, 40, 38), "toca_quitina": (2, 14, 36, 48), "toca_madera": (4, 30, 44, 22),
    "chispazo": (3, 17, 42, 38), "rayo": (28, 26, 21, 25),
    "golpe_ligero": (14, 42, 26, 18), "golpe_medio": (24, 38, 23, 15), "golpe_pesado": (34, 33, 20, 13), "golpe_remate": (38, 30, 18, 14), "contragolpe": (36, 30, 19, 15),
    "ruptura": (30, 20, 16, 34), "enemigo_cae": (28, 40, 20, 12), "pisoton": (38, 33, 18, 11), "suelo_roto": (42, 30, 17, 11),
    "palma": (34, 30, 20, 16), "onda_lanzar": (18, 28, 24, 30), "onda_choque": (26, 32, 22, 20), "definitiva": (38, 28, 18, 16),
    "deslizar": (6, 34, 38, 22), "postura": (28, 22, 30, 20), "esquiva_perfecta": (26, 12, 32, 30), "carga_lista": (16, 24, 25, 35), "carga": (4, 56, 24, 16),
    "bloqueo": (16, 34, 25, 25), "bloqueo_perfecto": (18, 20, 24, 38), "parry": (20, 16, 24, 40), "guardia_rota": (32, 26, 21, 21),
    "recibido_ligero": (26, 46, 22, 6), "recibido_pesado": (32, 42, 20, 6), "enemigo_suelo": (44, 31, 16, 9), "aviso_imparable": (14, 8, 55, 23),
    "jefe_paso": (52, 32, 12, 4), "jefe_caida": (46, 31, 15, 8), "jefe_rugido": (16, 38, 34, 12), "aterrizaje": (26, 42, 22, 10),
    "torsion": (14, 20, 30, 36),
    "paso_hierba": (3, 40, 15, 42), "paso_tierra": (4, 42, 34, 20), "paso_piedra": (3, 28, 38, 31), "paso_madera": (3, 45, 36, 16),
    "pata": (3, 50, 27, 20), "pezuna": (12, 52, 26, 10), "pezuna_dura": (3, 26, 41, 30), "bota_pesada": (26, 44, 18, 12), "patitas": (0, 6, 30, 64),
    "corte": (8, 26, 28, 38), "mazazo": (36, 38, 16, 10), "jabalina_clava": (12, 38, 28, 22), "mordisco": (8, 32, 32, 28), "cornada": (30, 38, 20, 12),
    "mordisco_larva": (4, 18, 34, 44), "zarpazo": (28, 32, 20, 20),
}


def balance(x, shares):
    rest, bands = x, []
    for cut in (80, 250, 1000):
        low = band(rest, None, cut)
        bands.append(low)
        rest = rest - low
    bands.append(rest)
    out = np.zeros_like(x)
    for part, share in zip(bands, shares):
        energy = np.sum(part ** 2)
        if energy > 1e-9:
            out += part * np.sqrt(share / energy)
    return norm(out)


# --- Salida -----------------------------------------------------------------------------------------------------------
def loudness(x):
    """Sonoridad aproximada: la media de los 60 ms más fuertes, descontando los graves que casi no se oyen."""
    y = band(x, 90, None, 1) ** 2
    w = min(int(0.06 * SR), len(y))
    return float(np.sqrt(np.max(np.convolve(y, np.ones(w) / w, "valid"))))


def master(x, target=0.25):
    """Quita lo que no suena, iguala la sonoridad (el volumen de cada sonido lo pone el catálogo) y cuida los bordes."""
    x = band(x, 22, None)
    x = x * (target / loudness(x))
    x = np.tanh(x / 0.93) * 0.93 if np.max(np.abs(x)) > 0.6 else x  # Limitador suave
    loud = np.flatnonzero(np.abs(x) > 0.0012)
    x = x[:loud[-1] + 1]
    fade = min(int(0.012 * SR), len(x) // 4)
    x[-fade:] *= np.linspace(1, 0, fade) ** 2
    x[:16] *= np.linspace(0, 1, 16)
    return x


def catalog():
    text = (ROOT / "Source/ForgeCore/Private/Feel.cpp").read_text(encoding="utf-8")
    block = text[text.index("soundCatalog() {"):]
    block = block[:block.index("return cues")]
    return [(i, int(n)) for i, n in re.findall(r'\{"(\w+)", (\d+),', block)]


def main():
    wanted = sys.argv[1:]
    OUT.mkdir(parents=True, exist_ok=True)
    cues = catalog()
    if not wanted:
        names = {f"S_{i}_{n + 1}.wav" for i, count in cues for n in range(count)}
        for old in OUT.glob("S_*.wav"):
            if old.name not in names:
                old.unlink()
    for cue, count in cues:
        if wanted and cue not in wanted:
            continue
        for n in range(count):
            x = globals()[cue](Kit(f"{cue}{n}"), n)
            x = master(balance(x, SHARES[cue]) if cue in SHARES else x)
            with wave.open(str(OUT / f"S_{cue}_{n + 1}.wav"), "wb") as w:
                w.setnchannels(1)
                w.setsampwidth(2)
                w.setframerate(SR)
                w.writeframes((np.clip(x, -1, 1) * 32767).astype("<i2").tobytes())


if __name__ == "__main__":
    main()
