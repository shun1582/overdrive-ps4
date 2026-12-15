"""Regenerate with Segno 1.6.6. No runtime dependencies or network calls."""
import re,json,segno
from pathlib import Path
from urllib.parse import quote_plus
videos={
 'Celeste':[('Nintendo Switch trailer','iofYDsA2yqg')],
 'Undertale':[('Release trailer','1Hojv0m3TqA')],
 'Hades':[('Early access trailer','593xCDfumN0')],
 'Bloodborne':[('Story trailer','iTDvYvlyPaE')],
 'Persona 5':[('E3 trailer','Xtw4W0H7SbE'),('Accolades trailer','muTCkMmoUeE')],
 'Metal Gear Solid V The Phantom Pain':[('Launch trailer','HrdweuF8_Go')],
 'RESIDENT EVIL 2':[('Launch trailer','CWl0hOeJvzA')],
 "Uncharted 4: A Thief's End":[('Story trailer','hh5HV4iic1Y')],
 'God of War':[('Story trailer','K0u_kAWLJOA'),('Father and Son','TV07cZLWIjc')],
 'Grand Theft Auto V':[('Official trailer','hvoD7ehZPcM'),('Reveal trailer','QkkoHAzjnUs')],
 'Red Dead Redemption 2':[('Reveal trailer','gmA6MrX81z4')],
 'Minecraft':[('PS4 announcement','5QYaQw0cQYI')],
 'Hello Neighbor':[('Launch trailer','uXq6_0wUxi0')],
 'LIMBO':[('Gameplay teaser','Y4HSyVXKYz8')],
 'Downwell':[('Launch trailer','UygovwXlbsU')],
 'My Name is Mayo':[('Gameplay trailer','w2B5SUS-JQ8')],
 'Stardew Valley':[('Official trailer','ot7uXNQskhs')],
 'Hollow Knight':[('Voidheart Edition','FzzsWP2GWmg')],
 'INSIDE':[('PS4 trailer','y0uDLEG8Xao')],
 'Sekiro: Shadows Die Twice':[('Launch trailer','rXMX4YJ7Lks')],
 'Journey':[('Announcement','H7KOA_k79yo'),('Release date','1bD8elGDEoI')],
 'The Witcher 3: Wild Hunt':[('Game of the Year Edition','4n-4a8ftogg')],
 'The Last of Us Part II':[('Launch trailer','eOiUtRF8k28')],
}
rows=[];offsets=[0];matched=set()
for line in Path('generated/catalog.h').read_text().splitlines():
 if not line.startswith('    {"CUSA'):continue
 game,title=re.findall(r'"([^"]*)"',line)[:2]
 title=title.replace(r'\?',"'").replace('TM: ',': ').removesuffix('TM')
 links=[(name,'https://www.youtube.com/watch?v='+key) for name,key in videos.get(title,[])]
 if links:matched.add(title)
 links.append(('Search YouTube','https://www.youtube.com/results?search_query='+quote_plus(title+' PS4 official trailer')))
 for label,url in links:
  qr=segno.make_qr(url,error='m',boost_error=False)
  bits=[int(v) for row in qr.matrix for v in row]
  packed=bytes(sum(b<<i for i,b in enumerate(bits[k:k+8])) for k in range(0,len(bits),8))
  rows.append(' {'+json.dumps(label)+','+json.dumps(url)+','+str(len(qr.matrix))+',"'+''.join('\\x%02x'%b for b in packed)+'"},')
 offsets.append(len(rows))
assert not set(videos)-matched,set(videos)-matched
print(len(rows),len(offsets)-1,len(matched))
Path('generated/trailers.h').write_text('#pragma once\nstruct Trailer {const char* label;const char* url;int side;const char* bits;};\nstatic const Trailer clips[]={\n'+'\n'.join(rows)+'\n};\nstatic constexpr int clipStart[]={'+','.join(map(str,offsets))+'};\nstatic_assert(sizeof(clipStart)/sizeof(int)==GAME_COUNT+1,"Regenerate trailers");\n')
