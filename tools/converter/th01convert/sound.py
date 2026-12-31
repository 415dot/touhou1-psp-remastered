"""Converts the game's songs and sound effects to audio."""

import os
import struct
from array import array
from bisect import bisect_left, bisect_right
from concurrent.futures import ProcessPoolExecutor

from . import ConvertError, adpcm, chip
from .chip import RATE
from .driver import Driver

# Names of the entries in TH01.DAT. Those of a scene must be neighbours. The driver
# does not tell when a song repeats, so its length in seconds is noted here. It
# comes from comparing all notes of a recording of 330 seconds.
SONGS = {
    "title": ("REIMU.MDT", 94.708),
    "song0.stage": ("ST0.MDT", 86.4),
    "song0.boss": ("POSITIVE.MDT", 54.665),
    "song1.stage": ("ST1.MDT", 121.846),
    "song1.boss": ("LEGEND.MDT", 101.686),
    "song2.stage": ("ST2.MDT", 77.345),
    "song2.boss": ("LEGEND.MDT", 101.686),
    "song3.stage": ("ST3.MDT", 151.525),
    "song3.boss": ("KAMI2.MDT", 62.972),
    "song4.stage": ("ST4.MDT", 59.815),
    "song4.boss": ("KAMI.MDT", 62.972),
    "song5.stage": ("ST5.MDT", 55.634),
    "song5.boss": ("TENSI.MDT", 78.702),
    "song5.boss2": ("SYUGEN.MDT", 143.688),
    "song6.stage": ("ST6.MDT", 86.4),
    "song6.boss": ("ALICE.MDT", 97.960),
    "end.iris": ("IRIS.MDT", 51.951),
    "end.clear": ("ST1.MDT", 121.846),
}
EFFECTS = "ZIGOKU.MDE"
EFFECTS_USED = range(1, 18)
EFFECT_SECONDS_MAX = 3
# How long to record, in lengths of the loop. Each channel starts it at a time of its own.
RECORDED_LOOPS = 2.4
TOLERANCE = 0.015  # seconds, a little more than one step of the driver
# The end of a song leads back to here, when all notes from before it have ended.
LOOP_AFTER = 3.0
# The driver's steps make notes start a few milliseconds earlier or later every time.
# Without a crossfade, a song would click where it repeats.
CROSSFADE = round(0.03 * RATE)
SEGMENT = 128 * adpcm.BLOCK_SAMPLES  # samples that one process mixes at a time
# How much of what came before a segment still sounds in it, because of the echo.
WARM_UP = 56 * 1024

# Stereo and echo are the port's own, the original is mono. Six FM parts, then
# three square waves.
PLACES = (-0.05, -0.3, 0.3, -0.18, 0.18, 0.0, -0.35, 0.35, 0.05)
ECHO_LEFT = round(0.19 * RATE)
ECHO_RIGHT = round(0.27 * RATE)
ECHO_AGAIN = 0.25
ECHO_LEVEL = 0.2
ECHO_TONE = 0.3


def notes(writes):
    """Returns the time and pitch of every FM note, by channel."""
    registers = [0] * 512
    channels = {}
    for time, register, value in writes:
        registers[register] = value
        if register == 0x28 and value & 0xF0:
            channel = value & 7
            pitch_at = 0xA0 + (channel & 3) + (0x100 if channel & 4 else 0)
            channels.setdefault(channel, []).append(
                (time, (registers[pitch_at], registers[pitch_at + 4]))
            )
    return channels


def find_loop(writes, length, end):
    """Returns the loop's start and its exact length in seconds. From the start on,
    every note must come again after about [length] seconds."""
    start = 0.0
    distances = []
    for played in notes(writes).values():
        times = [time for time, _ in played]
        for time, tone in played:
            if time + length + TOLERANCE > end:
                break
            first = bisect_left(times, time + length - TOLERANCE)
            last = bisect_right(times, time + length + TOLERANCE)
            again = [t - time for t, other in played[first:last] if other == tone]
            if again:
                distances.append(min(again, key=lambda d: abs(d - length)))
            else:
                start = max(start, time + TOLERANCE)
    if not distances or end - length - start < length / 2:
        raise ConvertError("A song does not repeat as expected.")
    return start, sum(distances) / len(distances)


def record_song(program, data, length):
    """Returns what the driver writes and the loop's start and end in seconds."""
    driver = Driver(program)
    driver.play_song(data)
    end = length * RECORDED_LOOPS
    driver.run_until(end)
    start, length = find_loop(driver.writes, length, end)
    start += LOOP_AFTER
    return driver.writes, start, start + length


def record_effect(program, data, number):
    driver = Driver(program)
    driver.load_effects(data)
    if number == 6:
        # Effect 6 relies on FM operator registers initialized by an earlier effect
        # (such as shot sound 1); without priming, it renders completely silent.
        driver.play_effect(1)
        driver.run_until(1.5)
    start = driver.time
    driver.writes.clear()
    driver.play_effect(number)
    driver.run_until(start + EFFECT_SECONDS_MAX)
    return [(t - start, reg, val) for t, reg, val in driver.writes]


def render_part(writes, part, samples):
    if part < chip.FM_CHANNELS:
        return chip.render_fm(writes, part, samples)
    part -= chip.FM_CHANNELS
    if part < chip.SQUARE_CHANNELS:
        return chip.render_square(writes, part, samples)
    return chip.render_drums(writes, samples)


PARTS = chip.FM_CHANNELS + chip.SQUARE_CHANNELS + 1


def pitch(part):
    """A rough measure of how high a part plays, for finding the bass."""
    crossings = sum(a < 0 <= b for a, b in zip(part, part[1:]))
    return crossings / (sum(map(bool, part)) or 1)


def places(parts):
    """Where each part of a song stands, from -1 (left) to 1 (right)."""
    result = list(PLACES)
    fm = [i for i in range(chip.FM_CHANNELS) if parts[i] is not None]
    if fm:
        # Low notes belong in the middle.
        bass = min(fm, key=lambda i: pitch(parts[i]))
        center = min(fm, key=lambda i: abs(result[i]))
        result[bass], result[center] = result[center], result[bass]
    return result


def mix(parts, skip):
    """Adds the parts up and removes any constant offset, like the real output."""
    output = array("h")
    before = value = 0.0
    if not parts:
        return output
    for total in map(sum, zip(*parts)):
        value = value * 0.9985 + total - before
        before = total
        output.append(
            32767 if value > 32767 else -32768 if value < -32768 else int(value)
        )
    return output[skip:]


def mix_stereo(parts, skip):
    """[parts] are pairs of a place and samples, or None for the drums, which
    stand in the middle and get no echo. Left and right add up to the same sound
    that mix() gives, apart from the echo."""
    count = len(parts[0][1]) if parts else 0
    left = [0.0] * count
    right = [0.0] * count
    dry = [0] * count
    for place, samples in parts:
        if place is None:
            dry = samples
            continue
        to_left, to_right = 1 - place, 1 + place
        left = [a + b * to_left for a, b in zip(left, samples)]
        right = [a + b * to_right for a, b in zip(right, samples)]

    # Every echo comes back from the other side, softer and darker.
    line_left = [0.0] * ECHO_LEFT
    line_right = [0.0] * ECHO_RIGHT
    at_left = at_right = 0
    dark_left = dark_right = 0.0
    before_left = before_right = value_left = value_right = 0.0
    out_left, out_right = array("h"), array("h")
    for a, b, drums in zip(left, right, dry):
        # Like in mix(): no constant offset.
        total = a + drums
        value_left = value_left * 0.9985 + total - before_left
        before_left = total
        total = b + drums
        value_right = value_right * 0.9985 + total - before_right
        before_right = total

        echo_left, echo_right = line_left[at_left], line_right[at_right]
        dark_left += (value_right - drums + echo_right * ECHO_AGAIN - dark_left) * ECHO_TONE
        dark_right += (value_left - drums + echo_left * ECHO_AGAIN - dark_right) * ECHO_TONE
        line_left[at_left], line_right[at_right] = dark_left, dark_right
        at_left = at_left + 1 if at_left + 1 < ECHO_LEFT else 0
        at_right = at_right + 1 if at_right + 1 < ECHO_RIGHT else 0

        a = value_left + echo_left * ECHO_LEVEL
        b = value_right + echo_right * ECHO_LEVEL
        out_left.append(32767 if a > 32767 else -32768 if a < -32768 else int(a))
        out_right.append(32767 if b > 32767 else -32768 if b < -32768 else int(b))
    return out_left[skip:], out_right[skip:]


def crossfade(samples, into):
    """Fades the end of [samples] into [into], which comes before the loop's start."""
    count = min(len(samples), len(into))
    for i in range(1, count + 1):
        samples[-i] += (into[-i] - samples[-i]) * (count - i + 1) // count


def _mix_and_encode(parts, skip, before_loop=None):
    """Left and right blocks alternate."""
    mixed = mix_stereo(parts, skip)
    if before_loop:
        for samples, into in zip(mixed, before_loop):
            crossfade(samples, into)
    left, right = map(adpcm.encode, mixed)
    size = adpcm.BLOCK_BYTES
    return b"".join(
        left[at:at + size] + right[at:at + size] for at in range(0, len(left), size)
    )


def _render_effect(program, data, number):
    writes = record_effect(program, data, number)
    samples = EFFECT_SECONDS_MAX * RATE
    parts = [render_part(writes, part, samples) for part in range(PARTS)]
    mixed = mix([p for p in parts if p is not None], 0)
    end = len(mixed)
    while end and abs(mixed[end - 1]) < 24:
        end -= 1
    return adpcm.encode(mixed[:end]), end


def clip_entry(data, samples, loop_start, channels):
    """[loop_start] is the sample to go on with after the last, or -1 to stop."""
    return struct.pack("<2IiI", RATE, samples, loop_start, channels) + data


def convert(program, files, progress=lambda done: None):
    """Returns the clip of every song, by name, and those of the effects."""
    for name in [*(file for file, _ in SONGS.values()), EFFECTS]:
        if name not in files:
            raise ConvertError(f"The game's file {name} is missing.")
    # Windows can't wait for more than 61 processes.
    pool = ProcessPoolExecutor(min(os.cpu_count() or 1, 61))
    try:
        return _convert(pool, program, files, progress)
    finally:
        pool.shutdown(cancel_futures=True)


def _convert(pool, program, files, progress):
    effects = [
        pool.submit(_render_effect, program, files[EFFECTS], number)
        for number in EFFECTS_USED
    ]
    records = {
        name: pool.submit(record_song, program, files[file], length)
        for name, (file, length) in SONGS.items()
    }
    rendering = {}
    for at, (name, record) in enumerate(records.items()):
        writes, start, end = record.result()
        samples = round(end * RATE)
        writes = [w for w in writes if w[0] <= end]
        rendering[name] = round(start * RATE), samples, [
            pool.submit(render_part, writes, part, samples)
            for part in range(PARTS)
        ]
        progress(0.3 * (at + 1) / len(records))
    mixing = {}
    for done, (name, (start, samples, parts)) in enumerate(rendering.items()):
        parts = [part.result() for part in parts]
        parts = [
            (place, part)
            for place, part in zip(places(parts) + [None], parts)
            if part is not None
        ]

        def cut(begin, end):
            warm = max(0, begin - WARM_UP)
            return [(place, p[warm:end]) for place, p in parts], begin - warm

        before_loop = pool.submit(mix_stereo, *cut(start - CROSSFADE, start)).result()
        mixing[name] = start, samples, [
            pool.submit(
                _mix_and_encode, *cut(at, at + SEGMENT),
                before_loop if at + SEGMENT >= samples else None,
            )
            for at in range(0, samples, SEGMENT)
        ]
        progress(0.3 + 0.4 * (done + 1) / len(rendering))
    songs = {}
    for name, (start, samples, pieces) in mixing.items():
        data = b"".join(piece.result() for piece in pieces)
        songs[name] = clip_entry(data, samples, start, 2)
        progress(0.7 + 0.3 * len(songs) / len(mixing))
    clips = []
    for effect in effects:
        data, samples = effect.result()
        clips.append(clip_entry(data, samples, -1, 1))
    return songs, clips
