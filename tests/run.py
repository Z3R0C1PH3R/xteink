#!/usr/bin/env python3
"""Desktop checks for the X4C apps: python3 tests/run.py <runner> <build folder>

Every screen is run upright and turned both ways, at the size the X4C gives an
app. The apps report each piece of text they draw, so the checks read the
screen, and fail when text leaves it or runs into other text. A picture of
each screen is left in <build>/snaps, turned the way the reader holds it.
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
from urllib.parse import quote

RUNNER, OUT = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
SNAPS = os.path.join(OUT, "snaps")
NOW = "1798036200"
TURNS = {"portrait": "0", "keys-right": "1", "keys-left": "3"}
failures = []
checks = 0


def check(ok, what):
    global checks
    checks += 1
    if not ok:
        failures.append(what)
        print("FAIL", what)


class Text(str):
    box = None


class Run:
    def __init__(self, frames, status, stderr):
        self.frames, self.status, self.stderr = frames, status, stderr

    @property
    def last(self):
        return self.frames[-1] if self.frames else []

    def shows(self, text):
        return any(text in t for t in self.last)


def parse(out):
    """The visible text of each refreshed frame. A card hides what is under it."""
    frames, now = [], []
    for line in out.splitlines():
        m = re.match(r"describe \S+ \S+ (\w+)(.*?) \| (.*)$", line.strip())
        if m:
            box = tuple(int(v) for v in re.findall(r"[xywh]=(-?\d+)", m[2]))
            if m[1] == "card":
                x, y, w, h = box
                now = [t for t in now if not (x < t.box[0] + t.box[2] and t.box[0] < x + w
                                              and y < t.box[1] + t.box[3] and t.box[1] < y + h)]
            else:
                t = Text(m[3])
                t.box = box
                now.append(t)
        elif line.strip() == "refresh":
            frames.append(list(now))
    return frames


def run(app, keys, turn="0", fs=None, net=None, now=NOW, snap=None, hints=True, size="474x788", seed="1"):
    own = fs is None
    fs = fs or tempfile.mkdtemp()
    with open(os.path.join(fs, "x4c-screen.txt"), "w") as f:
        f.write(turn)
    env = dict(os.environ, DESSEN_FS_ROOT=fs, DESSEN_BOARD="buttons", DESSEN_SCREEN=size, DESSEN_SEED=seed,
               DESSEN_NOW=now, TZ="Asia/Kolkata")
    if hints:
        env["DESSEN_HINTS"] = "1"
    if net:
        env["DESSEN_NET_ROOT"] = net
    if snap:
        os.makedirs(SNAPS, exist_ok=True)
        snap = os.path.join(SNAPS, snap + ".png")
        env["DESSEN_SNAPSHOT"] = snap
    p = subprocess.run([RUNNER, os.path.join(OUT, app + ".bin")], input=keys, env=env, text=True,
                       capture_output=True, timeout=60)
    if snap and turn != "0" and os.path.exists(snap):
        try:
            from PIL import Image

            Image.open(snap).rotate(90 if turn == "1" else -90, expand=True).save(snap)
        except ImportError:
            pass
    if own:
        shutil.rmtree(fs)
    return Run(parse(p.stdout), p.returncode, p.stderr)


def layout(name, r, turn, size=(474, 788)):
    """No text off the screen, and none over other text."""
    w, h = size if turn == "0" else size[::-1]
    check(r.frames, name + ": drew nothing")
    texts = r.last
    for t in texts:
        x, y, tw, th = t.box
        check(x >= 8 and y >= 4 and x + tw <= w - 8 and y + th <= h - 4, "%s: %r at %s is off %dx%d" % (name, t, t.box, w, h))
    clash = []
    for i, a in enumerate(texts):
        for b in texts[i + 1:]:
            ax, ay, aw, ah = a.box
            bx, by, bw, bh = b.box
            hit = ax < bx + bw and bx < ax + aw and ay < by + bh and by < ay + ah
            if hit:
                clash.append("%r runs into %r" % (a, b))
    check(not clash, "%s: %s" % (name, "; ".join(clash)))


# ---- fixtures -----------------------------------------------------------------

PLACES = {
    "Hyderabad": '{"results":[{"id":1269843,"name":"Hyderabad","latitude":17.38405,"longitude":78.45636,'
                 '"country_id":1269750,"country":"India","admin1":"Telangana"},{"id":1176734,"name":"Hyder\u0101b\u0101d",'
                 '"latitude":25.39242,"longitude":68.37366,"country_id":1168579,"country":"Pakistan","admin1":"Sindh"}]}',
    "Paris": '{"results":[{"id":2988507,"name":"Paris","latitude":48.85341,"longitude":2.3488,"country":"France",'
             '"admin1":"\u00cele-de-France"},{"id":4717560,"name":"Paris","latitude":33.6609,"longitude":-95.55551,'
             '"country":"United States","admin1":"Texas"}]}',
    "Nowhere": '{"generationtime_ms":0.5}',
}
LONG = "Llanfairpwllgwyngyllgogerychwyrndrobwll"
PLACES[LONG] = '{"results":[{"id":1,"name":"%s","latitude":53.2,"longitude":-4.2,"country":"United Kingdom","admin1":"Wales"}]}' % LONG


def forecast(temp, code, hi, lo, codes, day=1, feels=None, start=23):
    dates = ["2026-12-%02d" % (start + i) for i in range(7)]
    lists = lambda v: "[" + ",".join(str(i) for i in v) + "]"
    return ('{"latitude":17.4,"current_units":{"temperature_2m":"\u00b0C"},"current":{"time":"2026-12-23T10:15","interval":900,'
            '"temperature_2m":%s,"apparent_temperature":%s,"relative_humidity_2m":54,"is_day":%d,"weather_code":%d,'
            '"wind_speed_10m":7.8},"daily_units":{"time":"iso8601"},"daily":{"time":%s,"weather_code":%s,'
            '"temperature_2m_max":%s,"temperature_2m_min":%s,"precipitation_probability_max":%s,"sunset":%s}}'
            % (temp, temp if feels is None else feels, day, code, lists('"%s"' % d for d in dates), lists(codes), lists(hi),
               lists(lo), lists([10, 0, 20, 85, 60, 5, 0]), lists('"%sT17:46"' % d for d in dates)))


WARM = forecast(24.7, 2, [29.0, 27.7, 27.5, 24.6, 25.3, 28.0, 28.1], [18.8, 18.3, 18.1, 17.9, 16.5, 17.0, 17.2],
                [2, 0, 3, 63, 95, 1, 0], feels=25.9)
COLD = forecast(-0.4, 73, [1.2, -3.4, -12.5, -10.0, -2.0, 0.4, 3.0], [-8.8, -14.3, -21.1, -17.9, -9.5, -4.0, -1.2],
                [73, 75, 45, 3, 51, 2, 0], day=0, feels=-11.2)

FROST = forecast(-41.6, 71, [-38.2, -39.0, -40.1, -41.0, -36.5, -35.0, -33.0], [-44.8, -45.3, -47.1, -46.0, -43.0, -41.0, -40.0],
                 [71, 73, 45, 0, 3, 2, 0], day=0, feels=-48.0)


def network(root, lat, lon, body):
    g = os.path.join(root, "geocoding-api.open-meteo.com/v1")
    f = os.path.join(root, "api.open-meteo.com/v1")
    os.makedirs(g, exist_ok=True)
    os.makedirs(f, exist_ok=True)
    for name, answer in PLACES.items():
        with open(os.path.join(g, "search%%3Fname=%s&count=10&language=en" % quote(name)), "w") as o:
            o.write(answer)
    with open(os.path.join(f, "forecast%%3Flatitude=%s&longitude=%s&current=temperature_2m,apparent_temperature,"
              "relative_humidity_2m,is_day,weather_code,wind_speed_10m&daily=weather_code,temperature_2m_max,"
              "temperature_2m_min,precipitation_probability_max,sunset&timezone=auto" % (lat, lon)), "w") as o:
        o.write(body)


def place(fs, text):
    with open(os.path.join(fs, "x4c-place.txt"), "w") as f:
        f.write(text)


def main():
    shutil.rmtree(SNAPS, ignore_errors=True)
    tmp = tempfile.mkdtemp()
    net = os.path.join(tmp, "net")
    network(net, "17.38405", "78.45636", WARM)
    network(net, "33.6609", "-95.55551", COLD)
    network(net, "53.2", "-4.2", WARM)
    network(net, "62.03", "129.73", FROST)
    fresh = lambda: tempfile.mkdtemp(dir=tmp)

    # ---- every screen, every way round ----
    for turn_name, turn in TURNS.items():
        def screen(name, app, keys, **k):
            full = name + "-" + turn_name
            r = run(app, keys, turn=turn, snap=full, **k)
            check(r.status == 0, "%s: ended with %s %s" % (full, r.status, r.stderr))
            layout(full, r, turn)
            return r

        r = screen("clock", "clock", "b")
        check(r.shows("Wednesday"), "clock: no weekday")
        screen("clock-late", "clock", "b", now="1798050480")
        screen("clock-menu", "clock", "c")
        r = screen("calendar", "calendar", "b")
        check(r.shows("December") and r.shows("2026"), "calendar: no month")
        check(r.shows("Week 52, day 357 of 365"), "calendar: wrong week or day")
        screen("calendar-six-weeks", "calendar", "b", now="1785810600")  # August 2026
        screen("calendar-menu", "calendar", "c")

        fs = fresh()
        screen("weather-empty", "weather", "b", fs=fs, net=net)
        screen("glance-empty", "glance", "b", fs=fs, net=net)
        r = screen("weather-choose", "weather", "cHyderabad\n", fs=fs, net=net)
        check(r.shows("Which one?") and r.shows("Hyder\u0101b\u0101d, Sindh, Pakistan"), "weather: no choice of cities")
        r = screen("weather", "weather", "cHyderabad\ncb", fs=fs, net=net)
        check(r.shows("25\u00b0") and r.shows("Partly cloudy") and r.shows("Hyderabad"), "weather: wrong forecast")
        check(r.shows("Updated"), "weather: no age")
        screen("weather-menu", "weather", "c", fs=fs, net=net)
        r = screen("glance", "glance", "b", fs=fs, net=net)
        check(r.shows("Hyderabad") and r.shows("25\u00b0"), "today: does not share the weather")
        screen("glance-menu", "glance", "c", fs=fs, net=net)
        fs = fresh()
        r = screen("weather-cold", "weather", "cParis, Texas\nb", fs=fs, net=net)
        check(r.shows("0\u00b0") and not r.shows("\u22120\u00b0"), "weather: minus zero")
        check(r.shows("\u221221\u00b0"), "weather: no minus sign")
        screen("glance-cold", "glance", "b", fs=fs, net=net)
        fs = fresh()
        r = screen("weather-frost", "weather", "c62.03, 129.73\nb", fs=fs, net=net)
        check(r.shows("\u221242\u00b0"), "weather: very cold")
        screen("glance-frost", "glance", "b", fs=fs, net=net)
        fs = fresh()
        screen("weather-long", "weather", "c%s\nb" % LONG, fs=fs, net=net)
        screen("glance-long", "glance", "b", fs=fs, net=net)

        fs = fresh()
        screen("2048-new", "2048", "b", fs=fs)
        os.makedirs(os.path.join(fs, "app"), exist_ok=True)
        game = os.path.join(fs, "app", "game.txt")
        for name, text in (("all", "bcdefghijklmnaab\n15872\n20480\n1\n"), ("over", "bcbccbcbbcbccbcb\n1204\n20480\n0\n"),
                           ("mid", "abcdaaefbbghacbi\n3120\n9876\n0\n")):
            with open(game, "w") as f:
                f.write(text)
            r = screen("2048-" + name, "2048", "b", fs=fs)
            if name == "over":
                check(r.shows("No moves left"), "2048: does not say it is over")
        screen("2048-menu", "2048", "c", fs=fs)

    # ---- without the host's hints, and with the panel wider than tall ----
    for size in ("480x800", "800x480"):
        for app in ("clock", "calendar", "weather", "glance", "2048"):
            r = run(app, "b", size=size, hints=False)
            layout("%s-%s" % (app, size), r, "0", tuple(int(v) for v in size.split("x")))

    # ---- weather ----
    fs = fresh()
    run("weather", "cHyderabad\ncb", fs=fs, net=net)
    with open(os.path.join(fs, "x4c-place.txt")) as f:
        check(f.read() == "Hyderabad\nTelangana, India\n17.38405\n78.45636\n", "weather: wrong place saved")
    r = run("weather", "b", fs=fs)
    check(r.shows("25\u00b0"), "weather: the saved forecast is not shown offline")
    r = run("weather", "nb", fs=fs, net=fresh())
    check(r.shows("25\u00b0") and r.shows("Couldn't reach"), "weather: a failed refresh loses the forecast")
    r = run("weather", "cnc40.5, -73.25\nb", fs=fs, net=net)
    check(r.shows("40.5, -73.25") and not r.shows("25\u00b0"), "weather: another place's forecast under a new name")
    r = run("weather", "cnc95, 10\nb", fs=fs, net=net)
    with open(os.path.join(fs, "x4c-place.txt")) as f:
        check(f.read().startswith("40.5, -73.25\n"), "weather: a bad latitude changed the place")
    r = run("weather", "cNowhere\nb", fs=fresh(), net=net)
    check(r.shows("No place found"), "weather: an unknown city is not explained")
    fs = fresh()
    run("weather", "cHyderabad\ncb", fs=fs, net=net)
    r = run("weather", "b", fs=fs, now=str(int(NOW) + 2 * 86400))
    check(r.shows("Updated 23 December") and r.shows("Today") and not r.shows("Wed"), "weather: past days still listed")

    # ---- calendar ----
    r = run("calendar", "nb")
    check(r.shows("January") and r.shows("2027"), "calendar: next month")
    r = run("calendar", "pb")
    check(r.shows("November"), "calendar: month before")

    # ---- 2048 ----
    fs = fresh()
    os.makedirs(os.path.join(fs, "app"))
    game = os.path.join(fs, "app", "game.txt")

    def play(board, keys, turn="0"):
        with open(game, "w") as f:
            f.write(board + "\n0\n0\n0\n")
        run("2048", keys + "b", fs=fs, turn=turn)
        with open(game) as f:
            return f.read().split("\n")

    # Column 1 of each row holds a pair; a swipe left joins them.
    b = play("bbbbaaaaaaaaaaaa", "<")
    check(b[0][:2] == "cc" and b[1] == "8", "2048: four equal tiles join as two pairs, got %s" % b[:2])
    b = play("bbcaaaaaaaaaaaaa", "<")
    check(b[0][:2] == "cc" and b[1] == "4", "2048: a merged tile joined again, got %s" % b[:2])
    b = play("baaaaaaaaaaaaaaa", "<")
    check(b[0] == "baaaaaaaaaaaaaaa", "2048: a move that moves nothing added a tile")
    # The same press points another way once the device is turned.
    b = play("aaaaabaaaaaaaaaa", "p")
    check(b[0][1] == "b", "2048: up key, upright: %s" % b[0])
    b = play("aaaaabaaaaaaaaaa", "p", "1")
    check(b[0][4] == "b", "2048: up key points left with the keys on the right: %s" % b[0])
    b = play("aaaaabaaaaaaaaaa", "p", "3")
    check(b[0][7] == "b", "2048: up key points right with the keys on the left: %s" % b[0])
    b = play("bcbcaaaaaaaaaaaa", "cnccb")
    check(b[0] == "bcbcaaaaaaaaaaaa", "2048: a new game must ask first")
    b = play("bcbcaaaaaaaaaaaa", "cncnc")
    check(b[0] != "bcbcaaaaaaaaaaaa", "2048: a new game after saying yes")

    # ---- turning ----
    for app, keys in (("clock", "cnc"), ("weather", None), ("2048", "cnnc")):
        if keys:
            fs = fresh()
            run(app, keys + "b", fs=fs)
            with open(os.path.join(fs, "x4c-screen.txt")) as f:
                check(f.read() == "1", app + ": the menu does not turn the screen")

    shutil.rmtree(tmp)
    print("%d checks, %d failed. Pictures in %s" % (checks, len(failures), SNAPS))
    sys.exit(1 if failures else 0)


main()
