"""Merge PS4 stills with matched Steam publisher media, using FronkonGames CSV snapshots."""
import csv,re,json,sys,collections,unicodedata
from pathlib import Path
csv.field_size_limit(2000000)
def key(s):
 s=re.sub('TM(?=\\W|$)','',s).replace('™','').replace('®','').lower().replace('&','and')
 s=re.sub('[^a-z0-9]','',unicodedata.normalize('NFKD',s))
 s=re.sub('(digitaldeluxe|deluxe|complete|gold|ultimate|collectors|special|gameoftheyear|enhanced|definitive|standard)edition$','',s)
 return {'batmanarkhamasylum':'batmanarkhamasylum','deathstranding':'deathstrandingdirectorscut','bulletstorm':'bulletstormfullclipedition','discoelysium':'discoelysiumthefinalcut','dayofthetentacle':'dayofthetentacleremastered','alanwakeremastered':'alanwake','darksouls':'darksoulsremastered','crysis2':'crysis2remastered','darksidersii':'darksidersiideathinitiveedition','destroyallhumans2':'destroyallhumans2reprobed','amongthesleep':'amongthesleep','deadrising4franksbigpackage':'deadrising4','crisiscorefinalfantasyvii':'crisiscorefinalfantasyviireunion','thelastofuspartii':'thelastofuspartiiremastered','thelastofusremastered':'thelastofusparti','finalfantasyviiremake':'finalfantasyviiremakeintergrade','thelastofus':'thelastofusparti','godofwarragnarok':'godofwarragnarok','ghostoftsushima':'ghostoftsushimadirectorscut','spiderman':'marvelsspidermanremastered','marvelsspiderman':'marvelsspidermanremastered','horizonzerodawn':'horizonzerodawn','ratchetandclank':'ratchetandclank'}.get(s,s)
games=[re.findall('"([^"]*)"',line)[:2] for line in Path('generated/catalog.h').read_text().splitlines() if line.startswith('    {"CUSA')]
names=set(key(g[1]) for g in games)
aliases={
 "sekiroshadowsdietwice": "814380",
 "dragonquestxiechoesofanelusiveage": "742120",
 "finalfantasyxx2": "359870",
 "stalkerclearsky": "20510",
 "paperdolls": "1051310",
 "titanquest": "475150",
 "minecraftstorymodeseasontwothetelltaleseries": "639170",
 "neveralone": "295790",
 "carlyandthereaperman": "547480",
 "ninokuniwrathofthewhitewitch": "798460",
 "redfactionguerrilla": "667720",
 "grimfandango": "316790",
 "thecatchcarpandcoarse": "1237610",
 "asterixandobelixxxl2romanrumbleinlasvegum": "887060",
 "season": "695330",
 "disneyepicmickey": "1522160",
 "nightslashers": "2795750",
 "likeadragonpiratesinhawaii": "3061810",
 "trine": "35700",
 "fist": "1330470",
 "finalfantasyxv": "637650",
 "okami": "587620",
 "ninjagaiden3razorsedge": "1369760",
 "warhammertheendtimesvermintide": "235540",
 "devilmaycrytrilogy": "631510",
 "potioncraft": "1210320",
 "pipe": "815780",
 "ghostbustersthevideogame": "1449280",
 "masseffecttrilogy": "1328670",
 "spongebobsquarepantsbattleforbikinibottom": "969990",
 "yakuza3": "1088710",
 "kentuckyroutezero": "231200",
 "theeternalcastle": "963450",
 "endofeternity4khdedition": "645730",
 "likeadragonthemanwhoerasedhisname": "2375550",
 "tombraideriiii": "2478970",
 "skyrim": "489830",
 "tekkentm7": "389730"
}
def index(path):
 byid={v:k for k,v in aliases.items()}
 data=collections.defaultdict(dict)
 reader=csv.DictReader(open(path,encoding='utf-8-sig'))
 if 'DiscountDLC count' in reader.fieldnames:reader.fieldnames[7:8]=['Discount','DLC count']
 for r in reader:
  name=byid.get(r['AppID']) or key(r['Name'])
  if name in names and name:
   data[name][r['AppID']]=[r['Name'],r['Screenshots'],r['Movies'],r['Developers'],r['Publishers']]
 return data
if __name__=='__main__' and sys.argv[1]=='index':
 data=index(sys.argv[2]);print(len(data),sum(bool(g[2]) for d in data.values() for g in d.values()))
 Path(sys.argv[3]).write_text(json.dumps(data))

if __name__=='__main__' and sys.argv[1]=='merge':
 new,old=[json.load(open(f)) for f in sys.argv[2:4]]
 original=[re.findall('"([^"]+)"',l) for l in Path('generated/base_screens.h').read_text().splitlines() if l.startswith('{')]
 assert len(original)==len(games)
 byname={}
 for (_,name),urls in zip(games,original):
  if urls:byname.setdefault(key(name),urls)
 selected={
 'afterimage':'1701520','batmanarkhamasylum':'35140','batmanarkhamcity':'200260',
 'mafia':'1030840','thewitcher3wildhunt':'292030','shadowofthetombraider':'750920',
 'devilmaycry4':'329050','hitman':'236870','callofdutyadvancedwarfare':'209650',
 'thegoodlife':'1452500','toolsup':'1004490','lordsofthefallen':'265300',
 'spacehulkdeathwing':'816090','systemshock':'482400','easportsfc24':'2195250',
 'darklight':'1134520','samandmaxthedevilsplayhouse':'2648050',
 'journey':'638230','limbo':'48000','metroexodus':'412020','callofdutyblackopsiii':'311210','vanquish':'460810','darksiders':'50620','ashen':'649950','windbound':'1162130','callofdutywwii':'476600','doom3':'9050','easportsfc25':'2669320','finalfantasyvii':'39140'}
 selected.update(aliases)
 ps=json.loads(Path('generated/playstation.json').read_text())
 stills=[];movies=[];records=[]
 for (id,title),base in zip(games,original):
  name=key(title)
  current=new.get(name,{});before=old.get(name,{})
  ids=set(current)|set(before)
  app=selected.get(name,next(iter(ids)) if len(ids)==1 else None)
  if name in ('pt','ratchetandclank','flow','iai','ib','thelastofus','thelastofuspartii','dreams','godofwariii','spiderman'):app=None
  row=current.get(app) or before.get(app)
  links=base[:] or byname.get(name,[])[:]
  videos=[]
  if row:
   for url in row[1].split(','):
    if not re.match(r'https?://[a-z.]+\.steamstatic\.com/(store_item_assets/)?steam/apps/'+app+r'/[a-zA-Z0-9_./-]+\.jpg',url):continue
    url='https://shared.akamai.steamstatic.com/store_item_assets/steam/apps/'+url.split('/steam/apps/')[1].split('?')[0]
    if url not in links:links.append(url)
   for v in re.findall(r'/(\d+)/movie_max\.mp4',before.get(app,['','',''])[2]):
    if v not in videos:videos.append(v)
   records.append([id,title,app,row[0],row[3]])
  slug=re.sub('[^a-z0-9]+','-',title.replace('TM','').replace("\\?s ","s ").replace("'","").replace('&','and').lower()).strip('-')
  for url in ps.get(slug,[]):
   if url.startswith(('https://apollo2.dl.playstation.net/','https://vulcan.dl.playstation.net/')) and url.endswith('.mp4'):
    videos.append(url)
   elif url.startswith('https://image.api.playstation.com/') and url.split('?')[0] not in [v.split('?')[0] for v in links]:
    links.append(url+'?w=1280&thumb=false')
  stills.append(links[:10])
  movies.append(videos[:3])
 def write(file,field,rows,n):
  Path('generated/'+file+'.h').write_text('#pragma once\nstatic const char* const '+field+'[]['+str(n+1)+']={\n'+',\n'.join('{'+','.join(map(json.dumps,v))+'}' for v in rows)+'};\nstatic_assert(sizeof('+field+')/sizeof(*'+field+')==GAME_COUNT,"Rebuild media");\n')
 write('screens','screens',stills,10);write('movies','movieIds',movies,3)
 Path('generated/media-matches.json').write_text(json.dumps(records,ensure_ascii=False,indent=1))
 for data in [stills,movies]:print(sum(map(len,data)),collections.Counter(map(len,data)))
