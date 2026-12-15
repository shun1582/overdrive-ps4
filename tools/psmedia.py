import re,json,urllib.request,time,html,urllib.error
from pathlib import Path
from media import games
from concurrent.futures import ThreadPoolExecutor
from threading import Event
stop=Event()
def slug(t):
 s=t.replace('TM','').replace("\\?s ","s ").replace("'","").replace('&','and').lower()
 return re.sub('[^a-z0-9]+','-',s).strip('-')
shots=Path('generated/screens.h').read_text().splitlines()[2:]
movies=Path('generated/movies.h').read_text().splitlines()[2:]
entries=sorted({slug(t) for (_,t),s,m in zip(games,shots,movies) if m.startswith('{}') or s.startswith('{}')},key=lambda x:(x not in ('minecraft','bloodborne','persona-5','uncharted-4-a-thiefs-end','shadow-of-the-colossus','ratchet-and-clank','the-last-guardian','gravity-rush-2','knack-2','dreams','resogun','the-last-of-us-part-ii','littlebigplanet3'),x not in {slug(t) for (_,t),s in zip(games,shots) if s.startswith('{}')},x))
out=Path('generated/playstation.json')
results=json.loads(out.read_text()) if out.exists() else {}
def lookup(name):
 if not name or stop.is_set():return
 if name in results and any(x.endswith('.mp4') for x in results[name]):return
 try:
  page=urllib.request.urlopen('https://www.playstation.com/en-us/games/'+name+'/',timeout=6)
  s=page.read(1700000).decode('utf8','replace')
  title=html.unescape(re.search('<title>(.*?)</title>',s,re.S)[1]).replace('™','').replace('®','')
  if not (slug(title)==name or slug(title).startswith(name+"-")):return
  media=re.findall('"role":"(SCREENSHOT|PREVIEW)","type":"(IMAGE|VIDEO)","url":"(https://[^"]+)"',s)
  found=[]
  for role,kind,url in media:
   if (role=='SCREENSHOT' and url.startswith('https://image.api.playstation.com/') or role=='PREVIEW' and url.startswith(('https://apollo2.dl.playstation.net/','https://vulcan.dl.playstation.net/')) and url.endswith('.mp4')) and url not in found:found.append(url)
  if found:
   return found
 except urllib.error.HTTPError as e:
  if e.code in (403,429):stop.set()
 except (OSError,TypeError):pass
 finally:time.sleep(.35)

if __name__=='__main__':
 with ThreadPoolExecutor(4) as pool:
  work=[(n,pool.submit(lookup,n)) for n in entries]
  for n,w in work:
   found=w.result()
   if found:
    results[n]=found
    out.write_text(json.dumps(results,indent=1))
    print(n,len(found),flush=True)
