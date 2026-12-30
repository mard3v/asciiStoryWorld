#!/bin/sh
# Headless tests for the registry, region format and edit command language.
set -u
cd "$(dirname "$0")/.."
BIN=./build/asciigame
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
fail=0
ok()   { echo "ok   - $1"; }
bad()  { echo "FAIL - $1"; fail=1; }

$BIN --check >/dev/null && ok "registry check" || bad "registry check"

$BIN --dump-legend --json > "$TMP/legend.json" && python3 -c "import json,sys; json.load(open(sys.argv[1]))" "$TMP/legend.json" 2>/dev/null \
  && ok "legend is valid JSON" || bad "legend is valid JSON (or python3 missing)"

$BIN --region "$TMP/none.txt" --apply tests/fixtures/example_edits.txt --out "$TMP/a.txt" 2>/dev/null \
  && ok "apply example script" || bad "apply example script"

# round trip: load + save must be byte-identical
printf '' > "$TMP/empty.txt"
$BIN --region "$TMP/a.txt" --apply "$TMP/empty.txt" --out "$TMP/b.txt" 2>/dev/null
cmp -s "$TMP/a.txt" "$TMP/b.txt" && ok "save/load round trip is lossless" || bad "save/load round trip"

grep -q 'name="Old Gardener"' "$TMP/a.txt" && grep -q 'type=fishing_rod' "$TMP/a.txt" \
  && ok "entity props and specific types persisted" || bad "entity props persisted"

printf 'place dragon 1 1\nterrain 99 1 grass\nbrush 1 1 0 dirt\n' > "$TMP/badcmds.txt"
$BIN --region "$TMP/a.txt" --apply "$TMP/badcmds.txt" --out "$TMP/c.txt" 2>"$TMP/err.txt"
[ $? -eq 2 ] && grep -q "2 failed" "$TMP/err.txt" && ok "bad commands reported, good ones applied" || bad "bad command reporting"

$BIN --region tests/fixtures/llm_style.txt --print 2>/dev/null > "$TMP/p.txt"
head -4 "$TMP/p.txt" | sed -n '3p' | grep -q '^\.\."@"' && ok "LLM-style doc (fences, entity glyphs in grid, short grid)" \
  || bad "LLM-style doc parse"

# layers: base and features are independent
printf 'rect 0 0 49 49 water\nterrain 5 5 bridge\nterrain 6 6 dirt\nterrain 6 6 tree\nterrain 6 6 water\n' > "$TMP/layers.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/layers.txt" --out "$TMP/l.txt" 2>/dev/null
$BIN --region "$TMP/l.txt" --print 2>/dev/null > "$TMP/lp.txt"
sed -n '6p' "$TMP/lp.txt" | grep -q '^~~~~~=~' && sed -n '7p' "$TMP/lp.txt" | grep -q '^~~~~~~~' \
  && ok "bridge over water; repainting base removes the dependent tree" || bad "feature layer"

# noise: deterministic, respects weights, keeps features that fit the new base
printf 'terrain 1 1 stones\nnoise 42 12 sand:1 dirt:1\n' > "$TMP/noise.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/noise.txt" --out "$TMP/n1.txt" 2>/dev/null
$BIN --region "$TMP/none.txt" --apply "$TMP/noise.txt" --out "$TMP/n2.txt" 2>/dev/null
cmp -s "$TMP/n1.txt" "$TMP/n2.txt" && ok "noise is deterministic for a seed" || bad "noise determinism"
sand=$(sed -n '/^base:/,/^features:/p' "$TMP/n1.txt" | tr -cd ':' | wc -c)
[ "$sand" -ge 1200 ] && [ "$sand" -le 1300 ] && ok "noise weights 1:1 give ~half the map ($sand/2500)" || bad "noise weights ($sand)"
$BIN --region "$TMP/n1.txt" --print 2>/dev/null | sed -n '2p' | cut -c2 | grep -q "\^" && ok "noise keeps features that fit" || bad "noise keeps features"

# constraints: cactus only on sand; changing the base removes invalid features
printf 'terrain 2 2 cactus\n' > "$TMP/c1.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/c1.txt" --out "$TMP/c1o.txt" 2>"$TMP/c1e.txt"
[ $? -eq 2 ] && grep -q "only be placed on: sand" "$TMP/c1e.txt" && ok "cactus refused on dirt, error names allowed bases" || bad "cactus constraint"
printf 'rect 0 0 9 0 sand\nrect 0 0 19 0 cactus\nterrain 0 0 water\n' > "$TMP/c2.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/c2.txt" --out "$TMP/c2o.txt" 2>/dev/null
$BIN --region "$TMP/c2o.txt" --print 2>/dev/null | sed -n '1p' | grep -q '^~""""""""",,,,,,,,,,' \
  && ok "brush skips disallowed tiles; base change clears invalid feature" || bad "constraint area/base change"

# cover layer: cascade when base changes, eraser targets layers
printf 'terrain 3 3 tree\nerase 3 3 0 cover\nterrain 4 4 tree\nterrain 4 4 sand\nterrain 5 5 tree\nerase 5 5 0 feature,entity\n' > "$TMP/cv.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/cv.txt" --out "$TMP/cv.o" 2>/dev/null
$BIN --region "$TMP/cv.o" --print 2>/dev/null > "$TMP/cvp.txt"
sed -n '4p' "$TMP/cvp.txt" | cut -c4 | grep -q 'T' && sed -n '5p' "$TMP/cvp.txt" | cut -c5 | grep -q ':' \
  && sed -n '6p' "$TMP/cvp.txt" | cut -c6 | grep -q ',' \
  && ok "erase cover keeps tree on dirt; base paint removes cover+tree; erase feature keeps grass" || bad "cover cascade/erase"

# noise on cover + features: deterministic, constraint-respecting, keeps walls
printf 'noise 3 10 sand:1 dirt:1 stone:1\nterrain 5 5 dirt\nterrain 5 5 stone_wall\ncover_noise 4 8 none:1 grass:2 moss:1\nfeature_noise 9 6 none:1 tree:1 cactus:1 stones:1\n' > "$TMP/fn.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/fn.txt" --out "$TMP/f1.txt" 2>/dev/null
$BIN --region "$TMP/none.txt" --apply "$TMP/fn.txt" --out "$TMP/f2.txt" 2>/dev/null
cmp -s "$TMP/f1.txt" "$TMP/f2.txt" && ok "cover/feature noise is deterministic" || bad "noise determinism"
$BIN --region "$TMP/f1.txt" --print 2>/dev/null | sed -n '6p' | cut -c6 | grep -q '#' && ok "feature noise keeps unlisted features (walls)" || bad "feature noise keeps walls"
$BIN --dump-legend --json > "$TMP/legend.json" 2>/dev/null
PYTHONPATH=tests python3 - "$TMP/f1.txt" "$TMP/legend.json" <<'PY' && ok "cover/feature noise respects allowed_on" || bad "noise allowed_on"
import sys, region_types
g = region_types.load(sys.argv[1], sys.argv[2])
cover_ok = {"grass": {"dirt"}, "moss": {"dirt", "stone"}}
feat_ok = {"cactus": {"sand"}, "tree": {"dirt", "grass", "moss"}, "stones": {"dirt", "sand", "stone", "grass", "moss"}}
for y in range(50):
    for x in range(50):
        b, c, f = g["base"][y][x], g["cover"][y][x], g["feature"][y][x]
        if c in cover_ok and b not in cover_ok[c]: sys.exit(1)
        if f in feat_ok and (b not in feat_ok[f] or (c is not None and c not in feat_ok[f])): sys.exit(1)
PY

# regression: a type dropped from the bands disappears on re-roll
printf 'cover_noise 4 8 none:1 grass:2 moss:1\ncover_noise 4 8 none:1 moss:1\nfeature_noise 9 6 none:1 tree:1 stones:1\nfeature_noise 9 6 none:1 stones:1\n' > "$TMP/rm.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/rm.txt" --out "$TMP/rm.o" 2>/dev/null
$BIN --dump-legend --json > "$TMP/legend.json" 2>/dev/null
set -- $(PYTHONPATH=tests python3 -c "
import sys, region_types
g = region_types.load('$TMP/rm.o', '$TMP/legend.json')
print(sum(r.count('grass') for r in g['cover']), sum(r.count('tree') for r in g['feature']))"); g=$1; t=$2
[ "$g" -eq 0 ] && [ "$t" -eq 0 ] && ok "types removed from noise bands vanish on re-roll" || bad "removed band persists (grass=$g trees=$t)"

# ecology: deterministic, re-roll replaces, only= filter, predators near prey
printf 'populate 11\n' > "$TMP/pop.txt"
$BIN --region "$TMP/a.txt" --apply "$TMP/pop.txt" --out "$TMP/e1.txt" 2>/dev/null
$BIN --region "$TMP/a.txt" --apply "$TMP/pop.txt" --out "$TMP/e2.txt" 2>/dev/null
cmp -s "$TMP/e1.txt" "$TMP/e2.txt" && ok "populate is deterministic" || bad "populate determinism"
$BIN --region "$TMP/e1.txt" --apply "$TMP/pop.txt" --out "$TMP/e3.txt" 2>/dev/null
cmp -s "$TMP/e1.txt" "$TMP/e3.txt" && ok "populate re-roll replaces creatures (no duplicates)" || bad "populate re-roll"
printf 'populate 11 only=deer\n' > "$TMP/pop2.txt"
$BIN --region "$TMP/e1.txt" --apply "$TMP/pop2.txt" --out "$TMP/e4.txt" 2>/dev/null
grep -q 'type=deer' "$TMP/e4.txt" && ! grep -q 'type=wolf' "$TMP/e4.txt" && ok "populate only=deer (disabled creatures removed)" || bad "populate only="
python3 - "$TMP/e1.txt" <<'PY' && ok "every wolf has >=2 deer within 10 tiles" || bad "wolf prey rule"
import sys, re
ents = [(t, int(x), int(y)) for x, y, t in re.findall(r"^\S (\d+) (\d+) type=(\w+)", open(sys.argv[1]).read(), re.M)]
wolves = [e for e in ents if e[0] == "wolf"]
deer = [e for e in ents if e[0] == "deer"]
assert wolves, "no wolves spawned"
for _, wx, wy in wolves:
    assert sum(1 for _, dx, dy in deer if abs(dx - wx) <= 10 and abs(dy - wy) <= 10) >= 2
PY

# walkability: water/trees/boulders passable; lava, walls, fences, locked doors, closed gates not
printf 'terrain 0 0 water\nterrain 1 0 tree\nterrain 2 0 boulder\nterrain 3 0 lava\nterrain 4 0 stone_wall\nterrain 5 0 fence\nterrain 6 0 door_locked\nterrain 7 0 gate\nterrain 8 0 gate_open\nterrain 9 0 cobblestone\n' > "$TMP/w.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/w.txt" --out "$TMP/w.o" 2>/dev/null
$BIN --region "$TMP/w.o" --walkmap 2>/dev/null | head -1 | cut -c1-10 | grep -q '^\.\.\.#####\.\.' && ok "walkability rules (water/tree/boulder/gate_open/cobble pass; lava/wall/fence/locked/gate block)" || bad "walkability rules"

# rectangle replace: from->to on one layer, any/none, to=none deletes, cascade
printf 'rect 0 0 9 9 tree\nreplace 0 0 4 9 tree pine\nreplace 0 0 9 9 grass snow\nreplace 0 0 2 2 pine none\n' > "$TMP/rp.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/rp.txt" --out "$TMP/rp.o" 2>/dev/null
$BIN --region "$TMP/rp.o" --print 2>/dev/null > "$TMP/rpp.txt"
sed -n '1p' "$TMP/rpp.txt" | grep -q '^]]]TT]]]]],' && sed -n '5p' "$TMP/rpp.txt" | grep -q '^TTTTT]]]]],' \
  && ok "replace swaps types in a rectangle (cascade removes trees on snow, keeps pines)" || bad "replace rect"
printf 'replace 0 0 9 9 any none\n' > "$TMP/rp2.txt"
$BIN --region "$TMP/rp.o" --apply "$TMP/rp2.txt" --out "$TMP/rp2.o" 2>"$TMP/rp2e.txt"; [ $? -eq 2 ] && ok "replace any->none rejected with guidance" || bad "replace any->none"

# regression: re-rolling the base never leaves trees on stone (even via moss/snow cover)
bad_seeds=0
for sd in 1 2 3 4 5 6 7 8 9 10 11 12; do
  printf "noise 1 16 water:2 sand:1 dirt:7 stone:2\ncover_noise 5 12 none:2 grass:6 snow:1 gravel:1 moss:3\nfeature_noise 8 8 none:6 tall_grass:2 tree:3 pine:2 cactus:1\nnoise $sd 16 water:2 sand:1 dirt:7 stone:2\n" > "$TMP/rs.txt"
  $BIN --region "$TMP/none.txt" --apply "$TMP/rs.txt" --out "$TMP/rs.o" 2>/dev/null
  python3 - "$TMP/rs.o" <<'PY' || bad_seeds=$((bad_seeds+1))
import sys
t = open(sys.argv[1]).read().split("\n")
def g(n):
    i = t.index(n + ":"); return [r.ljust(50) for r in t[i + 1:i + 51]]
b, f = g("base"), g("features")
sys.exit(1 if any(f[y][x] in "TPV" and b[y][x] != {"T": ".", "P": ".", "V": ":"}[f[y][x]] for y in range(50) for x in range(50)) else 0)
PY
done
[ $bad_seeds -eq 0 ] && ok "base re-rolls never leave trees/cacti on the wrong ground (12 seeds)" || bad "trees on wrong ground after re-roll ($bad_seeds seeds)"

# generation tools
printf 'clear 0 0 49 49 cover\nmaze 0 0 48 48 cell=3\n' > "$TMP/g1.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/g1.txt" --out "$TMP/g1.o" 2>/dev/null
python3 - "$TMP/g1.o" <<'PY' && ok "maze has exactly one entrance on its border" || bad "maze entrance"
import sys
t = open(sys.argv[1]).read().split("\n")
f = [r.ljust(50) for r in t[t.index("features:") + 1:t.index("features:") + 51]]
border = [(x, 0) for x in range(49)] + [(x, 48) for x in range(49)] + [(0, y) for y in range(49)] + [(48, y) for y in range(49)]
corners = {(0, 0), (0, 48), (48, 0), (48, 48)}
opens = {p for p in border if f[p[1]][p[0]] != "#" and p not in corners}
sys.exit(0 if len(opens) == 1 else 1)
PY
printf 'clear 0 0 49 49 cover\nbuilding 2 2 30 20 shape=L walls=brick_wall\npartition 10 2 10 20 walls=brick_wall\npartition 2 10 30 10 walls=brick_wall\ndress 3 3 29 19 crate:20@wall barrel:15@any table:6@center bed:8@wall\nbuilding 2 24 30 46 shape=cross walls=stone_wall\nspawn 40 40\n' > "$TMP/g2.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/g2.txt" --out "$TMP/g2.o" 2>"$TMP/g2e.txt"
$BIN --region "$TMP/g2.o" --validate | grep -q " 0 unreachable entities" && ok "shaped building + partitions + heavy dressing: everything reachable" || bad "shapes/partition/dress connectivity"
printf 'rect 0 0 49 49 dirt\noutline 10 10 30 30 stone_wall\noutline 34 34 45 45 hedge\nrect 0 20 49 21 deep_water\nspawn 2 2\nconnect\n' > "$TMP/g6.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/g6.txt" --out "$TMP/g6.o" 2>/dev/null
! $BIN --region "$TMP/g6.o" --validate | grep -q "unreachable areas" && ok "connect opens walls/hedges and bridges water so every area is reachable" || bad "connect"
printf 'rect 0 0 49 49 water\nbuilding 10 10 20 20 walls=stone_wall\n' > "$TMP/g7.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/g7.txt" --out "$TMP/g7.o" 2>"$TMP/g7e.txt"
grep -q "could not stand" "$TMP/g7e.txt" && ok "building over water fails with an explanation" || bad "building constraint error"
printf 'path 0,25 49,25 type=deep_water width=3 wobble=3 bank=sand\nspawn 5 5\nconnect\n' > "$TMP/g3.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/g3.txt" --out "$TMP/g3.o" 2>/dev/null
[ "$(sed -n '/^features:/,/^entities:/p' "$TMP/g3.o" | tr -cd '=' | wc -c)" -ge 1 ] && ! $BIN --region "$TMP/g3.o" --validate | grep -q "unreachable areas" \
  && ok "deep-water river via path; connect bridges it only where needed" || bad "river + connect bridge"
printf 'blob 25 25 6 water jitter=0\nblob 25 25 3 deep_water jitter=0\noutline 25 25 stone_wall\n' > "$TMP/g8.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/g8.txt" --out "$TMP/g8.o" 2>/dev/null
[ "$(sed -n '/^features:/,/^entities:/p' "$TMP/g8.o" | tr -cd '#' | wc -c)" -ge 30 ] && ok "outline on a pool rings the whole pool (shallow + deep) from outside" || bad "outline pool"
printf 'for i 0 4\n  place lamp_post ${2 + i*10} 2\nend\nset n 3\nfor j 1 ${n}\n  terrain ${j} 10 tree\nend\n' > "$TMP/g9.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/g9.txt" --out "$TMP/g9.o" 2>/dev/null
[ "$(grep -c 'type=lamp_post' "$TMP/g9.o")" -eq 5 ] && $BIN --region "$TMP/g9.o" --print 2>/dev/null | sed -n '11p' | grep -q '^,TTT,' \
  && ok "script loops, variables and expressions" || bad "script language"
printf 'cave 0 0 49 49 seed=3\nspawn 25 25\nclear 25 25 25 25 feature\n' > "$TMP/g4.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/g4.txt" --out "$TMP/g4.o" 2>/dev/null
$BIN --region "$TMP/g4.o" --walkmap 2>/dev/null | tr -cd '.' | wc -c > "$TMP/g4w"
[ "$(cat "$TMP/g4w")" -gt 500 ] && ok "cave carves a sizeable open system" || bad "cave"
printf 'clear 0 0 49 49 cover\nbuilding 10 10 16 15 walls=stone_wall\nbuilding 18 10 24 15 walls=stone_wall\n' > "$TMP/g5.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/g5.txt" --out "$TMP/g5.o" 2>/dev/null
python3 - "$TMP/g5.o" <<'PY' && ok "building doors never face another wall" || bad "door orientation"
import sys
t = open(sys.argv[1]).read().split("\n")
f = [r.ljust(50) for r in t[t.index("features:") + 1:t.index("features:") + 51]]
for y in range(50):
    for x in range(50):
        if f[y][x] == "+":
            outs = [(x + dx, y + dy) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)) if f[y + dy][x + dx] not in "#_"]
            for (ox, oy) in outs:
                if f[oy][ox] == "#": sys.exit(1)
            if f[y][x + 1] == " " and f[y][x + 2] == "#": sys.exit(1)
            if f[y][x - 1] == " " and f[y][x - 2] == "#": sys.exit(1)
PY

# ---- round 5: road crossings, joins, rows, routing, door fronts, outline gaps
printf 'clear 0 0 49 49 cover\npath 25,49 25,0 type=cobblestone width=1\nbuilding 20 18 30 30 walls=stone_wall door=none\n' > "$TMP/r1.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/r1.txt" --out "$TMP/r1.o" 2>/dev/null
[ "$(sed -n '/^features:/,/^entities:/p' "$TMP/r1.o" | tr -cd '/' | wc -c)" -eq 2 ] && ok "a road crossing a building gets one doorway at each wall" || bad "pass-through doors"
printf 'clear 0 0 49 49 cover\nbuilding 10 10 20 20 walls=stone_wall door=w\nbuilding 20 10 30 20 walls=stone_wall door=none\nplace @ 15 15\n' > "$TMP/r2.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/r2.txt" --out "$TMP/r2.o" 2>/dev/null
! $BIN --region "$TMP/r2.o" --validate | grep -q "unreachable areas" && ok "join: a doorless wing opens into its neighbour through the shared wall" || bad "building join"
printf 'clear 0 0 49 49 cover\nbuilding 10 10 24 24 walls=stone_wall door=s\ndress 11 11 23 23 bench:40@rows\n' > "$TMP/r3.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/r3.txt" --out "$TMP/r3.o" 2>/dev/null
python3 - "$TMP/r3.o" <<'PY' && ok "dress @rows lines benches up in rows with a centre aisle" || bad "dress rows"
import sys, re
t = open(sys.argv[1]).read()
pos = [(int(x), int(y)) for x, y in re.findall(r"(\d+) (\d+) type=bench", t)]
rows = {}
for x, y in pos: rows.setdefault(y, []).append(x)
ok = len(pos) >= 20 and all(len(v) >= 8 for v in rows.values()) and all(17 not in v for v in rows.values())
sys.exit(0 if ok else 1)
PY
printf 'clear 0 0 49 49 cover\nblob 25 25 5 water jitter=0\npath 25,49 25,0 type=gravel route\n' > "$TMP/r4.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/r4.txt" --out "$TMP/r4.o" 2>/dev/null
[ "$(sed -n '/^cover:/,/^features:/p' "$TMP/r4.o" | tr -cd "'" | wc -c)" -ge 50 ] && ok "routed path goes around water instead of stopping at it" || bad "path route"
printf 'clear 0 0 49 49 cover\nbuilding 10 10 16 16 walls=wood_wall door=s\nrect 0 17 49 30 tree\nspawn 13 40\nconnect\n' > "$TMP/r5.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/r5.txt" --out "$TMP/r5.o" 2>/dev/null
! $BIN --region "$TMP/r5.o" --validate | grep -q "door fronts blocked" && ok "connect clears trees in front of doors" || bad "door fronts"
printf 'clear 0 0 49 49 cover\npath 25,49 25,0 type=gravel\noutline 10 10 40 40 fence\noutline 5 5 45 45 hedge\n' > "$TMP/r6.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/r6.txt" --out "$TMP/r6.o" 2>/dev/null
[ "$(sed -n '/^features:/,/^feature_types:/p' "$TMP/r6.o" | tr -cd '+' | wc -c)" -eq 2 ] && ok "outline leaves gates/gaps where it crosses a road" || bad "outline road gaps"
printf 'clear 0 0 49 49 cover\nbuilding 10 10 20 20 walls=stone_wall door=s\npath 0,15 49,15 type=dirt width=2 clear wear\n' > "$TMP/r7.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/r7.txt" --out "$TMP/r7.o" 2>/dev/null
[ "$(sed -n '/^features:/,/^entities:/p' "$TMP/r7.o" | tr -cd '#' | wc -c)" -ge 38 ] && ok "paths never knock down walls" || bad "path vs walls"

# ---- class glyphs: exact types survive save/load via the type grids
printf 'terrain 1 1 pine\nterrain 2 1 palm\nterrain 3 1 tree\nterrain 4 4 moss\nterrain 5 5 carpet\nterrain 6 6 hedge\n' > "$TMP/c1.txt"
$BIN --region "$TMP/none.txt" --apply "$TMP/c1.txt" --out "$TMP/c1.o" 2>/dev/null
$BIN --region "$TMP/c1.o" --apply /dev/null --out "$TMP/c1b.o" 2>/dev/null
cmp -s "$TMP/c1.o" "$TMP/c1b.o" && grep -q '^REGION v2' "$TMP/c1.o" && sed -n '/^features:/,/^feature_types:/p' "$TMP/c1.o" | grep -q '^ TTT' \
  && sed -n '/^feature_types:/,/^entities:/p' "$TMP/c1.o" | grep -q '^ pa' && grep -q '^cover_types:' "$TMP/c1.o" \
  && ok "class glyphs + type grids: lossless round trip" || bad "class glyph round trip"

[ $fail -eq 0 ] && echo "all tests passed" || echo "SOME TESTS FAILED"
exit $fail
