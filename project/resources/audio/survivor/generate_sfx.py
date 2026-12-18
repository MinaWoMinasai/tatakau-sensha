"""無限の場の効果音を合成する（Python + NumPy。録音や素材は使わない）。

ネオンの見た目に合わせて、どの音も「明るいシンセの音＋短い残響」でそろえる。
このファイルを実行すると、同じフォルダに 16bit の wav を書き出す。
音を足すときは、関数を1つ書いて SOUNDS の表に1行足し、survivor_endless.json の audio の cues から file で指す。
"""
from pathlib import Path
import wave

import numpy as np

SR = 48_000
OUT = Path(__file__).resolve().parent


# ---- 部品 ----------------------------------------------------------------

def time(seconds):
    return np.arange(round(seconds * SR), dtype=np.float64) / SR


def hz(midi):
    return 440.0 * 2.0 ** ((midi - 69) / 12.0)


def phase(frequency):
    """周波数（配列でも可）から位相を作る。音の高さを動かすときに使う。"""
    return 2 * np.pi * np.cumsum(frequency) / SR


def sine(frequency, length):
    f = np.full(length, frequency, dtype=np.float64) if np.isscalar(frequency) else frequency
    return np.sin(phase(f))


def square(frequency, length, softness=6):
    """角の丸い矩形波（倍音を softness 本まで足す）。ゲームらしい明るい音。"""
    f = np.full(length, frequency, dtype=np.float64) if np.isscalar(frequency) else frequency
    p = phase(f)
    out = np.zeros(length)
    for k in range(1, softness * 2, 2):
        out += np.sin(k * p) / k
    return out * 4 / np.pi


def saw(frequency, length, harmonics=10):
    f = np.full(length, frequency, dtype=np.float64) if np.isscalar(frequency) else frequency
    p = phase(f)
    out = np.zeros(length)
    for k in range(1, harmonics + 1):
        out += np.sin(k * p) / k
    return out * 2 / np.pi


def noise(length, seed, low=0.0, high=12_000.0):
    """low〜high の帯の雑音（なめらかに切る）。"""
    raw = np.random.default_rng(seed).standard_normal(length)
    freqs = np.fft.rfftfreq(length, 1.0 / SR)
    filt = np.exp(-((freqs / high) ** 4))
    if low > 0:
        filt *= 1 - np.exp(-((freqs / low) ** 4))
    shaped = np.fft.irfft(np.fft.rfft(raw) * filt, n=length)
    return shaped / max(np.std(shaped), 1e-12)


def decay(t, seconds):
    return np.exp(-t / seconds)


def attack(t, seconds):
    return 1 - np.exp(-t / max(seconds, 1e-5))


def lowpass(sound, cutoff):
    freqs = np.fft.rfftfreq(len(sound), 1.0 / SR)
    return np.fft.irfft(np.fft.rfft(sound) * np.exp(-((freqs / cutoff) ** 2)), n=len(sound))


def reverb(sound, seconds=0.6, mix=0.18, seed=7, bright=6000.0):
    """短い残響（減っていく雑音を畳み込む）。音の後ろに seconds だけ伸ばす。"""
    tail = time(seconds)
    ir = noise(len(tail), seed, 200, bright) * decay(tail, seconds / 5.0)
    ir /= np.sqrt(np.sum(ir ** 2))
    padded = np.concatenate([sound, np.zeros(len(tail))])
    n = len(padded) + len(ir)
    wet = np.fft.irfft(np.fft.rfft(padded, n) * np.fft.rfft(ir, n), n)[: len(padded)]
    return padded * (1 - mix) + wet * mix * 2.5


def place(target, start_seconds, sound, gain=1.0):
    start = round(start_seconds * SR)
    end = min(len(target), start + len(sound))
    target[start:end] += sound[: end - start] * gain


def finish(sound, peak_db=-3.0, fade_ms=4.0, tail_ms=30.0):
    sound = sound - np.mean(sound)
    a = min(round(SR * fade_ms / 1000), len(sound) // 2)
    r = min(round(SR * tail_ms / 1000), len(sound) // 2)
    sound[:a] *= np.sin(np.linspace(0, np.pi / 2, a)) ** 2
    sound[-r:] *= np.cos(np.linspace(0, np.pi / 2, r)) ** 2
    return sound * (10 ** (peak_db / 20)) / max(np.max(np.abs(sound)), 1e-12)


def note(midi, seconds, shape='square', bright=5000.0, fall=0.2):
    t = time(seconds)
    n = len(t)
    wave_ = {'square': square(hz(midi), n), 'saw': saw(hz(midi), n), 'sine': sine(hz(midi), n)}[shape]
    return lowpass(wave_ * attack(t, 0.003) * decay(t, fall), bright)


# ---- 戦闘 ----------------------------------------------------------------

def shot():
    """自機の弾（何度も鳴るので、短く軽い「ピュッ」）。"""
    t = time(0.09)
    n = len(t)
    body = square(900 + 1300 * decay(t, 0.012), n, 4) * decay(t, 0.025)
    click = noise(n, 11, 2500, 9000) * decay(t, 0.004)
    return finish(lowpass(0.7 * body + 0.25 * click, 7000), -6, 1, 15)


def hit():
    """弾が当たった（小さな「チッ」）。"""
    t = time(0.06)
    n = len(t)
    tick = sine(2600 - 900 * (1 - decay(t, 0.01)), n) * decay(t, 0.012)
    grit = noise(n, 12, 3000, 10000) * decay(t, 0.006)
    return finish(0.6 * tick + 0.4 * grit, -8, 0.5, 10)


def kill():
    """敵を倒した（「パシュッ」とはじけて、きらっと残る）。"""
    t = time(0.22)
    n = len(t)
    pop = sine(140 + 700 * decay(t, 0.018), n) * decay(t, 0.05)
    crack = noise(n, 13, 1200, 9000) * decay(t, 0.02)
    glint = (sine(hz(96), n) + 0.5 * sine(hz(103), n)) * decay(t, 0.05) * attack(t, 0.006)
    return finish(reverb(0.8 * pop + 0.45 * crack + 0.18 * glint, 0.35, 0.15, 13), -5, 0.5, 40)


def explosion():
    """爆発（低い「ドン」と、ざらざらした広がり）。"""
    t = time(0.7)
    n = len(t)
    thump = sine(45 + 120 * decay(t, 0.03), n) * decay(t, 0.16)
    body = lowpass(noise(n, 14, 40, 5000), 2200) * decay(t, 0.18) * attack(t, 0.004)
    crackle = noise(n, 15, 2000, 9000) * decay(t, 0.05)
    return finish(reverb(0.9 * thump + 0.6 * body + 0.2 * crackle, 0.5, 0.2, 14, 3000), -3, 1, 80)


def player_hurt():
    """自機が被弾（低くつぶれた「ガッ」。警告の意味も込めて少し不快に）。"""
    t = time(0.3)
    n = len(t)
    low = square(90 + 160 * decay(t, 0.03), n, 5) * decay(t, 0.09)
    crunch = np.tanh(3 * noise(n, 16, 300, 4000)) * decay(t, 0.05)
    beat = sine(55, n) * decay(t, 0.12)
    return finish(np.tanh(1.5 * (0.6 * low + 0.4 * crunch + 0.6 * beat)), -3, 0.5, 40)


def slash():
    """斬撃（空気を切る「シュッ」）。"""
    t = time(0.18)
    n = len(t)
    sweep = noise(n, 17, 800, 9000) * attack(t, 0.02) * decay(t, 0.04)
    edge = sine(3500 - 2200 * (1 - decay(t, 0.05)), n) * decay(t, 0.04)
    return finish(0.8 * sweep + 0.2 * edge, -6, 1, 30)


def ability():
    """必殺技を使った（「ブワッ」と力がたまって放つ）。"""
    t = time(0.6)
    n = len(t)
    rise = saw(hz(43) * (1 + 2.5 * (1 - decay(t, 0.12))), n, 12) * attack(t, 0.08) * decay(t, 0.2)
    air = noise(n, 18, 300, 6000) * attack(t, 0.05) * decay(t, 0.15)
    sub = sine(55, n) * decay(t, 0.25)
    return finish(reverb(lowpass(0.5 * rise + 0.4 * air, 5000) + 0.6 * sub, 0.6, 0.22, 18), -3, 2, 80)


def ultimate_ready():
    """必殺技のゲージが満タン（きらきら上がる和音）。"""
    out = np.zeros(round(0.9 * SR))
    for i, m in enumerate([72, 76, 79, 84, 88]):
        place(out, 0.045 * i, note(m, 0.5, 'sine', 9000, 0.18) + 0.3 * note(m + 12, 0.5, 'sine', 9000, 0.1), 0.6)
    return finish(reverb(out, 0.6, 0.25, 19), -6, 1, 80)


def heal():
    """回復（やわらかく上がる音）。"""
    out = np.zeros(round(0.5 * SR))
    for i, m in enumerate([79, 83, 86]):
        place(out, 0.06 * i, note(m, 0.3, 'sine', 8000, 0.12))
    return finish(reverb(out, 0.4, 0.2, 20), -8, 1, 60)


def warp():
    """瞬間移動（高さが一気に動く「ヒュン」）。"""
    t = time(0.25)
    n = len(t)
    zip_ = sine(300 + 2500 * (t / t[-1]) ** 2, n) * decay(t, 0.12)
    return finish(reverb(0.7 * zip_ + 0.2 * noise(n, 21, 2000, 8000) * decay(t, 0.05), 0.3, 0.2, 21), -8, 1, 40)


# ---- 拾う・育つ ------------------------------------------------------------

def pickup():
    """経験値を拾った（短く高い「ピッ」。続けて拾うと、ゲーム側で少しずつ高くする）。"""
    t = time(0.08)
    n = len(t)
    blip = (sine(hz(88), n) + 0.25 * sine(hz(100), n)) * attack(t, 0.002) * decay(t, 0.025)
    return finish(blip, -8, 0.5, 20)


def merge():
    """欠片がくっついて育った（小さな「チリン」）。"""
    t = time(0.35)
    n = len(t)
    bell = (sine(hz(91), n) + 0.5 * sine(hz(91) * 2.76, n) + 0.25 * sine(hz(91) * 5.4, n)) * decay(t, 0.09) * attack(t, 0.002)
    return finish(reverb(bell, 0.3, 0.2, 22), -10, 0.5, 50)


def level_up():
    """レベルアップ（明るく駆け上がる4つの音と、光る和音）。"""
    out = np.zeros(round(1.1 * SR))
    for i, m in enumerate([72, 76, 79, 84]):
        place(out, 0.06 * i, note(m, 0.25, 'square', 6000, 0.08), 0.5)
    for m in [84, 88, 91]:
        place(out, 0.26, note(m, 0.7, 'saw', 5000, 0.25), 0.22)
    sparkle = noise(round(0.6 * SR), 23, 5000, 12000) * decay(time(0.6), 0.15)
    place(out, 0.26, sparkle, 0.08)
    return finish(reverb(out, 0.6, 0.22, 23), -4, 1, 100)


def card_pick():
    """強化の札を選んだ（「シャキーン」と決まる）。"""
    t = time(0.5)
    n = len(t)
    shing = (sine(hz(96), n) + 0.6 * sine(hz(103), n) + 0.3 * sine(hz(108), n)) * decay(t, 0.12) * attack(t, 0.002)
    swish = noise(n, 24, 3000, 11000) * attack(t, 0.01) * decay(t, 0.04)
    punch = sine(200 + 300 * decay(t, 0.02), n) * decay(t, 0.05)
    return finish(reverb(0.5 * shing + 0.3 * swish + 0.5 * punch, 0.5, 0.2, 24), -4, 0.5, 80)


# ---- 画面・メニュー --------------------------------------------------------

def ui_move():
    """カーソルを動かした（とても短い「コッ」）。"""
    t = time(0.04)
    n = len(t)
    return finish(sine(hz(81), n) * decay(t, 0.008) + 0.2 * noise(n, 25, 3000, 9000) * decay(t, 0.003), -12, 0.3, 8)


def ui_click():
    """決定（上がる2つの音「ピロッ」）。"""
    out = np.zeros(round(0.2 * SR))
    place(out, 0.0, note(79, 0.08, 'square', 6000, 0.03), 0.6)
    place(out, 0.05, note(86, 0.12, 'square', 6000, 0.04), 0.6)
    return finish(reverb(out, 0.2, 0.15, 26), -8, 0.5, 30)


def ui_drop():
    """戻る・取り消し（下がる2つの音）。"""
    out = np.zeros(round(0.2 * SR))
    place(out, 0.0, note(79, 0.08, 'square', 5000, 0.03), 0.6)
    place(out, 0.05, note(72, 0.12, 'square', 5000, 0.04), 0.6)
    return finish(reverb(out, 0.2, 0.15, 27), -9, 0.5, 30)


def whoosh():
    """画面が切り替わる（「シュワッ」と通り過ぎる）。"""
    t = time(0.5)
    n = len(t)
    shape = np.sin(np.pi * np.clip(t / 0.42, 0, 1)) ** 2
    # 低い風から高い風へ、2つの帯を入れ替えて、通り過ぎる感じにする。
    sweep = t / t[-1]
    air = (noise(n, 28, 300, 2500) * (1 - sweep) + noise(n, 33, 1500, 9000) * sweep) * shape
    tone = sine(200 + 600 * t / t[-1], n) * shape
    return finish(reverb(0.8 * air + 0.15 * tone, 0.3, 0.15, 28), -8, 2, 40)


def game_start():
    """タイトルで始める（力強い決定と、上がる光）。"""
    t = time(0.9)
    n = len(t)
    hit_ = sine(60 + 200 * decay(t, 0.03), n) * decay(t, 0.15)
    rise = saw(hz(60) * (1 + (t / t[-1])), n, 8) * attack(t, 0.2) * decay(t, 0.3)
    shine = np.zeros(n)
    for m in [84, 91, 96]:
        place(shine, 0.05, note(m, 0.8, 'sine', 10000, 0.3), 0.3)
    return finish(reverb(0.7 * hit_ + 0.25 * lowpass(rise, 4000) + shine, 0.8, 0.25, 29), -3, 1, 120)


# ---- ボス・区切り ----------------------------------------------------------

def boss_warning():
    """ボスが来る（低いサイレンが2回）。"""
    out = np.zeros(round(1.4 * SR))
    for i in range(2):
        t = time(0.55)
        n = len(t)
        wobble = hz(45) * (1 + 0.35 * np.sin(np.pi * t / t[-1]))
        siren = lowpass(saw(wobble, n, 14), 2500) * np.sin(np.pi * t / t[-1]) ** 0.5
        place(out, 0.6 * i, siren, 0.8)
        place(out, 0.6 * i, sine(55, n) * decay(t, 0.3), 0.6)
    return finish(reverb(out, 0.5, 0.2, 30, 3000), -3, 2, 100)


def boss_defeat():
    """ボスを倒した（大きな爆発と、長く残る明るい和音）。"""
    out = np.zeros(round(2.6 * SR))
    place(out, 0.0, explosion(), 1.0)
    place(out, 0.15, explosion(), 0.6)
    for m in [60, 67, 72, 76, 79]:
        place(out, 0.35, note(m, 2.0, 'saw', 3500, 0.8), 0.12)
    sparkle = noise(round(1.5 * SR), 31, 5000, 12000) * decay(time(1.5), 0.4)
    place(out, 0.35, sparkle, 0.05)
    return finish(reverb(out, 1.0, 0.25, 31), -2, 1, 200)


def stage_clear():
    """区切りを越えた（短いファンファーレ）。"""
    out = np.zeros(round(1.4 * SR))
    for start, m, length in [(0.0, 72, 0.12), (0.12, 72, 0.12), (0.24, 72, 0.12), (0.36, 79, 0.6)]:
        place(out, start, note(m, length + 0.2, 'square', 5000, length), 0.45)
        place(out, start, note(m - 12, length + 0.2, 'saw', 3000, length), 0.25)
    for m in [76, 84]:
        place(out, 0.36, note(m, 0.8, 'sine', 8000, 0.4), 0.3)
    return finish(reverb(out, 0.7, 0.22, 32), -4, 1, 120)


SOUNDS = {
    'shot.wav': shot,
    'hit.wav': hit,
    'kill.wav': kill,
    'explosion.wav': explosion,
    'player_hurt.wav': player_hurt,
    'slash.wav': slash,
    'ability.wav': ability,
    'ultimate_ready.wav': ultimate_ready,
    'heal.wav': heal,
    'warp.wav': warp,
    'pickup.wav': pickup,
    'merge.wav': merge,
    'level_up.wav': level_up,
    'card_pick.wav': card_pick,
    'ui_move.wav': ui_move,
    'ui_click.wav': ui_click,
    'ui_drop.wav': ui_drop,
    'whoosh.wav': whoosh,
    'game_start.wav': game_start,
    'boss_warning.wav': boss_warning,
    'boss_defeat.wav': boss_defeat,
    'stage_clear.wav': stage_clear,
}


def write(name, data):
    assert np.all(np.isfinite(data)) and np.max(np.abs(data)) < 1.0
    pcm = np.round(data * 32767).astype('<i2')
    with wave.open(str(OUT / name), 'wb') as handle:
        handle.setnchannels(1)
        handle.setsampwidth(2)
        handle.setframerate(SR)
        handle.writeframes(pcm.tobytes())


def main():
    for name, make in SOUNDS.items():
        data = make()
        write(name, data)
        print(f'{name}: {len(data) / SR:.2f}s')
    # 全部を並べた試聴用（ゲームでは使わない）。
    gap = np.zeros(round(0.35 * SR))
    demo = np.concatenate([np.concatenate([make(), gap]) for make in SOUNDS.values()])
    write('_preview_all.wav', demo * 0.95 / max(np.max(np.abs(demo)), 1e-12))


if __name__ == '__main__':
    main()
