"""Run from the repo root with the three public Kaggle ZIPs in build/.
isaacmenard.zip: isaacmenard/playstation-games-info-2152025
evgeny1928.zip: evgeny1928/playstation-games-info
metacritic.zip: deepcontractor/top-video-games-19952021-metacritic
"""
import csv, io, json, re, unicodedata, zipfile
from pathlib import Path

def key(name):
    name = unicodedata.normalize('NFKD', name.replace('™','').replace('&',' and '))
    return re.sub('[^a-z0-9]', '', name.lower())

def rows(archive, file, sep=','):
    with zipfile.ZipFile('build/'+archive+'.zip') as z:
        with io.TextIOWrapper(z.open(file), encoding='utf-8-sig') as f:
            yield from csv.DictReader(f, delimiter=sep)

ratings = {}
def save(title, score, stars):
    if not key(title):
        return
    pair = ratings.setdefault(key(title), [0,0])
    if score and not pair[0] and score.isdigit() and 0<int(score)<=100:
        pair[0] = int(score)
    if stars and not pair[1] and re.fullmatch(r'[0-5](?:\.\d+)?', stars) and 0<float(stars)<=5:
        pair[1] = round(float(stars)*100)

for r in rows('metacritic','all_games.csv'):
    if r['platform'].strip() == 'PlayStation 4':
        save(r['name'], r['meta_score'], None)
for r in rows('isaacmenard','game_details.csv',';'):
    if r['platform'] == 'PS4':
        save(r['game_name'], r['metacritic_score'], r['playstation_score'])
for r in rows('evgeny1928','games.csv'):
    if 'PS4' in r['platforms']:
        save(r['title'], None, r['rating'])
games = json.loads(Path('generated/catalog.json').read_text())
assert [g['id'] for g in games]==re.findall(r'^    \{"([^"]+)"',Path('generated/catalog.h').read_text(),re.M)
scores = [ratings.get(key(g['title']), [0,0]) for g in games]
print('Metacritic and PS coverage', [sum(bool(s[i]) for s in scores) for i in range(2)])
print([(games[i]['title'],scores[i]) for i in [543,1084,564,856,662,581,232,607,1277,593,644,774]])
with open('generated/ratings.h','w') as out:
    print('#pragma once\n// Offline PS4 snapshots. See tools/ratings.py for provenance.',file=out)
    print('static constexpr struct Rating {unsigned short meta,stars;} ratings[]={',file=out)
    for score,stars in scores:
        print(' {%d,%d},'%(score,stars),file=out)
    print('};\nstatic_assert(sizeof(ratings)/sizeof(*ratings)==GAME_COUNT,"Rebuild ratings");',file=out)
