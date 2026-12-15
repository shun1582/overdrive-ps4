#pragma once
// Coordinates are in 720p pixels. Rasterize the circular caps once at 4x
// coverage, then reuse their alpha masks across screens.
namespace guide {
enum Key {None,Cross,Circle,Square,Triangle,Pad,Horizontal,Vertical,DownKey,RightKey,
          LeftOne,RightOne,LeftTwo,RightTwo,LeftStick,RightStick,Bumpers,Options};
struct Token {const char* name;Key key;};
static const Token tokens[]={
 {"X",Cross},{"O",Circle},{"[]",Square},{"/\\",Triangle},{"D-pad",Pad},
 {"Left/Right",Horizontal},{"Up/Down",Vertical},{"Down",DownKey},{"Right",RightKey},
 {"L1",LeftOne},{"R1",RightOne},{"L2",LeftTwo},{"R2",RightTwo},{"L3",LeftStick},
 {"R3",RightStick},{"L1/R1",Bumpers},{"OPTIONS",Options}
};
static int width(Key key){
 if(key==None)return 0;
 if(key==Bumpers)return 84;
 if(key==Options)return 95;
 if(key>=LeftOne && key<=RightTwo)return 40;
 return 34;
}
static void cap(int x,int y,Key k){
 static unsigned char masks[10][34][34]={};
 static bool ready[10]={};
 if(!ready[k]){
  ready[k]=true;
  for(int j=0;j<136;j++)for(int i=0;i<136;i++){
   float u=(i-67.5f)*.25f,v=(j-67.5f)*.25f;
   float a=u<0?-u:u,b=v<0?-v:v;
   bool mark=false;
   if(k==Cross)mark=a<8 && b<8 && a-b<1.95f && b-a<1.95f;
   if(k==Circle)mark=u*u+v*v>=60 && u*u+v*v<=106;
   if(k==Square)mark=a<=8.6f && b<=8.6f && (a>=6.1f || b>=6.1f);
   if(k==Triangle){
    bool outside=v<=8.5f && v>=1.73f*a-11;
    bool inside=v<6 && v>1.73f*a-6;
    mark=outside && !inside;
   }
   if(k>=Pad){
    bool vert=(k==Pad || k==Vertical || (k==DownKey && v>0));
    bool horiz=(k==Pad || k==Horizontal || (k==RightKey && u>0));
    mark=(vert && b>=3 && b<12 && a<=4.5f && b+a<=12.5f) ||
         (horiz && a>=3 && a<12 && b<=4.5f && a+b<=12.5f);
   }
   if(mark)++masks[k][j/4][i/4];
  }
 }
 rect(x,y,34,34,rgb(114,119,130),17);
 rect(x+1,y+1,32,32,rgb(19,21,26),16);
 rect(x+2,y+2,30,28,rgb(42,45,52),14);
 if(k>=Pad){
  rect(x+12,y+5,10,24,rgb(85,89,99),2);
  rect(x+5,y+12,24,10,rgb(85,89,99),2);
 }
 uint32_t c=k==Triangle?rgb(100,241,194):k==Square?rgb(255,158,226):
            k==Circle?rgb(255,137,127):k==Cross?rgb(136,197,255):WHITE;
 for(int j=0;j<34;j++)for(int i=0;i<34;i++){
  auto& p=fb[(y+j)*WIDTH+x+i];p=blendGlass(p,c,masks[k][j][i]*16);
 }
}
static int labelWidth(const char* s,int scale){
 int w=0;
 for(;*s;s++){
  unsigned c=(unsigned char)*s;
  int i=(c>=32 && c<127?c:63)-32;
  w+=scale==3?CAP_ADVANCE[i]:FONT_ADVANCE[i];
 }
 return w;
}
static void button(int x,int y,Key k){
 if(k==None)return;
 if(k==Bumpers){button(x,y,LeftOne);button(x+44,y,RightOne);return;}
 if(k<=RightKey){cap(x,y,k);return;}
 if(k==Options){
  // The narrow oval OPTIONS switch, with the three menu strokes.
  rect(x+1,y+3,14,28,rgb(150,155,166),7);
  rect(x+2,y+4,12,26,rgb(35,37,43),6);
  for(int i=0;i<3;i++)rect(x+5,y+12+i*4,6,2,WHITE,1);
  text(x+20,y+5,"OPTIONS",WHITE,3);return;
 }
 bool right=k==RightOne || k==RightTwo || k==RightStick;
 bool trigger=k==LeftTwo || k==RightTwo;
 bool stick=k==LeftStick || k==RightStick;
 if(stick){
  rect(x,y,34,34,rgb(121,125,135),17);
  rect(x+1,y+1,32,32,rgb(15,16,20),16);
  rect(x+3,y+3,28,28,rgb(59,61,69),14);
 }else{
  // Mirrored shoulders. L2/R2 have a deeper curved crown and tapered base.
  static unsigned char rim[2][34][40],inside[2][34][40];
  static bool built[2]={};
  if(!built[trigger]){
   built[trigger]=true;
   for(int j=0;j<160;j++){
    float i=(j+.5f)*.25f,slope=40-i;
    float top=(trigger?1:5)+(trigger?slope*slope/210:slope*slope/370);
    float bottom=(trigger?32:29)-(trigger?i*i/400:0);
    float d=i<20?i:40-i;
    if(d<6){top+=(6-d)*(6-d)/4;bottom-=(6-d)*(6-d)/5;}
    for(int row=0;row<136;row++){
     float py=(row+.5f)*.25f;
     if(py<top || py>bottom)continue;
     if(d>1.3f && py>top+1.4f && py<bottom-1.4f)++inside[trigger][row/4][j/4];
     else ++rim[trigger][row/4][j/4];
    }
   }
  }
  for(int j=0;j<34;j++)for(int i=0;i<40;i++){
   auto& p=fb[(y+j)*WIDTH+x+(right?39-i:i)];
   int edge=rim[trigger][j][i],total=edge+inside[trigger][j][i];
   if(total)p=blendGlass(p,blendGlass(rgb(35,38,45),MUTED,edge*256/total),total*16);
  }
 }
 char s[]={right?'R':'L',stick?'3':trigger?'2':'1',0};
 text(x+(width(k)-labelWidth(s,3))/2,y+5,s,WHITE,3);
}
struct Hint {Key key;char label[96];int w;};
static int row(const char* hints,int y,bool exit=true){
 Hint parts[12]={};int n=0;
 while(*hints && n<11){
  while(*hints==' ')++hints;
  if(!*hints)break;
  auto& part=parts[n++];
  for(auto& token:tokens){
   int len=strlen(token.name);
   if(!strncmp(hints,token.name,len) && (!hints[len] || hints[len]==' ')){
    part.key=token.key;hints+=len;while(*hints==' ')++hints;break;
   }
  }
  int len=0;
  while(*hints && !(hints[0]==' ' && hints[1]==' ')){
   if(len<95)part.label[len++]=*hints;
   ++hints;
  }
 }
 if(exit){parts[n].key=Options;strcpy(parts[n++].label,"Exit");}
 if(!n)return 0;
 int scale=1,total=0,gap=10;
 for(int pass=0;pass<3;pass++){
  total=(n-1)*gap;
  for(int i=0;i<n;i++){
   auto& h=parts[i];
   h.w=width(h.key)+labelWidth(h.label,scale)+(h.key && *h.label?10:0)+(pass==2?20:30);
   total+=h.w;
  }
  if(total<=WIDTH-96)break;
  scale=3;gap=7;
 }
#ifndef __PS4__
 if(total>WIDTH-96 || y+48>HEIGHT){fprintf(stderr,"Guide overflow: %d at %d\n",total,y);__builtin_trap();}
#endif
 int left=(WIDTH-total)/2;
 if(left<0 || y<0 || y+48>HEIGHT)return -1;
 for(int i=0;i<n;i++){
  auto& h=parts[i];
  glass(left,y,h.w,48,24,false);
  int x=left+(h.w-width(h.key)-labelWidth(h.label,scale)-(h.key && *h.label?10:0))/2;
  button(x,y+7,h.key);
  if(*h.label)text(x+width(h.key)+(h.key?10:0),y+(scale==3?12:8),h.label,WHITE,scale,left+h.w);
  left+=h.w+gap;
 }
 return total;
}
}
