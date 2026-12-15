"""Build static PS4 shelves against the exact compiled catalog."""
import re,json,sys
from pathlib import Path
data={}
for line in Path(sys.argv[1]).read_text().splitlines():
 if not re.match(r'\s*\{ "id":',line):continue
 g=json.loads(re.sub(r'\\x([0-9a-fA-F]{2})',lambda m:'\\u00'+m[1],line.strip().rstrip(',')))
 if g.get('platform')=='ps4':data[g['id']]=g
rows=[l for l in Path('generated/catalog.h').read_text().splitlines() if l.startswith('    {"CUSA')]
games=[re.findall(r'"([^"]*)"',l)[:11] for l in rows]
# A hand-picked PS4 collection, not scores from other platforms.
critics='CUSA01154 CUSA17419 CUSA00694 CUSA11302 CUSA27387 CUSA02754 CUSA03173 CUSA10249 CUSA00341 CUSA08801 CUSA13801 CUSA05571 CUSA09171 CUSA13285'.split()
scores=[len(critics)-critics.index(g[0]) if g[0] in critics else 0 for g in games]
picks=['CUSA07410','CUSA03041','CUSA00419','CUSA00265']
picks+=['CUSA00694', 'CUSA27387', 'CUSA11302', 'CUSA13285', 'CUSA06840', 'CUSA10960', 'CUSA02754', 'CUSA01369']
hero=[next(i for i,g in enumerate(games) if g[0]==k) for k in picks]
print(len(rows),[(i,games[i][1]) for i in hero])
shelves=[]
def shelf(title,condition):
 ids=[];seen=set()
 for i in sorted(range(len(rows)),key=lambda i:(0 if title=='Top rated' else not games[i][10],-scores[i] if title=='Top rated' else 0,games[i][1])):
  g=games[i]
  if not condition(i,g) or not g[9] or g[1].lower() in seen:continue
  seen.add(g[1].lower());ids.append(i)
 if len(ids)>=2:shelves.append((title,ids))
shelf('Top rated',lambda i,g:scores[i]>0 and i not in hero[:4])
for genre in ('Action','Adventure','Role Playing','Horror','Racing','Puzzle','Shooter','Sport','Strategy','Simulation'):
 shelf(genre,lambda i,g:genre in g[6])
for studio in ('FromSoftware','Capcom','Ubisoft','Rockstar Games','Square Enix','Ryu Ga Gotoku Studio','Team Cherry'):
 shelf('By '+studio,lambda i,g:studio.lower() in g[2].lower())
def arr(a):return ','.join(map(str,a))
out=['#pragma once','static_assert(GAME_COUNT==%d,"Rebuild discovery data");'%len(games),'static constexpr int featured[]={'+arr(hero)+'};']
for n,(name,ids) in enumerate(shelves):out.append(f'static constexpr int row{n}[]={{'+arr(ids)+'};')
out.append('struct Shelf {const char* name;const int* ids;int count;};\nstatic constexpr Shelf shelves[]={')
for n,(name,ids) in enumerate(shelves):out.append(f' {{"{name}",row{n},{len(ids)}}},')
out.append('};')
Path('generated/discovery.h').write_text('\n'.join(out)+'\n')
print([(name,len(ids)) for name,ids in shelves])
print([(games[i][1],scores[i]) for i in shelves[0][1][:6]])

# Prefer publisher artwork when the primary catalog cover is missing.
fallback=[data.get(g[0],{}).get('art',{}).get('cover','') for g in games]
Path('generated/alt_covers.h').write_text('#pragma once\nstatic const char* const altCovers[]={\n'+',\n'.join(map(json.dumps,fallback))+'};\n')
pages=Path(sys.argv[1]).parent/'pages'
shots=[]
for g in games:
 p=pages/(g[0]+'.json')
 urls=[s['url'] for s in json.loads(p.read_text()).get('shots',[]) if s.get('url','').startswith('https://')] if p.exists() else []
 shots.append(list(dict.fromkeys(urls))[:10])
print('Screenshots:',sum(map(len,shots)),sum(bool(v) for v in shots))
Path('generated/base_screens.h').write_text('#pragma once\nstatic const char* const screens[][11]={\n'+',\n'.join('{'+','.join(map(json.dumps,v))+'}' for v in shots)+'};\n')
