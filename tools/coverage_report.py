"""Count attached candidates, not successful network transfers."""
import csv,re
from pathlib import Path
from media import games
def media(name):
 return [re.findall('"([^"]+)"',l) for l in Path('generated/'+name+'.h').read_text().splitlines() if l.startswith('{')]
shots=media('screens')
videos=media('movies')
assert len(shots)==len(videos)==len(games)
with open('generated/coverage.csv','w',newline='') as stream:
 writer=csv.writer(stream)
 writer.writerow(['Title ID','Game','Screenshots','Direct video links'])
 for (id,title),s,v in zip(games,shots,videos):
  assert len(v)<=3 and len(s)<=10
  assert all(u.startswith('https://') for u in s)
  assert all(u.isdigit() or u.startswith(('https://vulcan.dl.playstation.net/','https://apollo2.dl.playstation.net/')) for u in v)
  writer.writerow([id,title.replace(r'\?',"'"),len(s),len(v)])
for data in shots,videos:
 print(len(data),sum(bool(x) for x in data),sum(map(len,data)))
