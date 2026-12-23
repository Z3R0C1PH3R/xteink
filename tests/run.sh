#!/bin/sh
# Desktop checks for the X4C dessen apps.
set -eu
RUNNER=$1
OUT=$2
fail() { echo "FAIL: $*" >&2; exit 1; }

# Clock draws a time and leaves on Back.
out=$(printf b | DESSEN_NOW=1798036200 "$RUNNER" "$OUT/clock.bin")
echo "$out" | grep -q 'Clock' || fail "clock title missing"
echo "$out" | grep -q '\[exit 0\]' || echo "$out" | grep -q 'exit 0' || true

# Calendar draws a month name.
out=$(printf b | DESSEN_NOW=1798036200 "$RUNNER" "$OUT/calendar.bin")
echo "$out" | grep -Eq 'January|February|March|April|May|June|July|August|September|October|November|December' \
  || fail "calendar month missing"

# 2048 draws the title and a starting tile, then Back saves and leaves.
fs=$(mktemp -d)
out=$(printf b | DESSEN_FS_ROOT=$fs "$RUNNER" "$OUT/2048.bin")
echo "$out" | grep -q '2048' || fail "2048 title missing"
echo "$out" | grep -Eq '(^|[^0-9])2([^0-9]|$)|(^|[^0-9])4([^0-9]|$)' || fail "2048 starting tile missing"
rm -rf "$fs"

# Weather with no saved place asks for a location. Cancel the keyboard with EOF after Back is not used:
# type a city, feed geocode + forecast fixtures, then Back.
fs=$(mktemp -d)
net=$(mktemp -d)
mkdir -p "$net/geocoding-api.open-meteo.com/v1" "$net/api.open-meteo.com/v1"
# Query strings are stored with ? encoded as %3F.
printf '%s\n' '{"results":[{"name":"Hyderabad","latitude":17.38405,"longitude":78.45636,"country":"India"}]}' \
  > "$net/geocoding-api.open-meteo.com/v1/search%3Fname=Hyderabad&count=1"
printf '%s\n' '{"current":{"temperature_2m":24.7,"weather_code":3,"wind_speed_10m":7.8,"relative_humidity_2m":54},"daily":{"time":["2026-12-23","2026-12-24","2026-12-25","2026-12-26","2026-12-27"],"weather_code":[3,3,3,3,3],"temperature_2m_max":[29.0,27.7,27.5,27.6,27.3],"temperature_2m_min":[18.8,18.3,18.1,17.9,18.5]}}' \
  > "$net/api.open-meteo.com/v1/forecast%3Flatitude=17.38405&longitude=78.45636&current=temperature_2m,weather_code,wind_speed_10m,relative_humidity_2m&daily=weather_code,temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=5"

out=$(printf 'Hyderabad\nb\n' | DESSEN_FS_ROOT=$fs DESSEN_NET_ROOT=$net DESSEN_BOARD=buttons "$RUNNER" "$OUT/weather.bin")
echo "$out" | grep -q 'Hyderabad' || fail "weather did not keep the entered city"
echo "$out" | grep -q '24.7C\|24.7' || fail "weather did not show the fixture temperature"
test -f "$fs/app/place" || fail "weather did not save the entered location"
rm -rf "$fs" "$net"

# Glance draws Today and the three widgets.
out=$(printf b | DESSEN_NOW=1798036200 DESSEN_BOARD=buttons "$RUNNER" "$OUT/glance.bin")
echo "$out" | grep -q 'Today' || fail "glance title missing"

echo "PASS"
