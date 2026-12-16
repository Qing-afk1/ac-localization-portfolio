// Local-only Last Departure. Included in menus.cpp, outside namespace nightfall.
namespace lasttrain {
using nightfall::txt;
using nightfall::art;
using nightfall::box;
using nightfall::ink;
using nightfall::page;
using nightfall::width;
using nightfall::left;
using nightfall::timefmt;
const int white=0xe5e5d8, red=0xff765f, jade=0x86e2d1, amber=0xfbd28c;
const char *names[]={"断电之夜","别回头","最后一班"};
const char *faces[]={"packages/misc/last/face0.png","packages/misc/last/face1.png","packages/misc/last/face2.png"};
const char *signs[]={"packages/misc/last/object0.png","packages/misc/last/object1.png","packages/misc/last/object2.png"};
const char *rules[]={"白面会追着你跑，按 F 用强光定住它","笑脸怕被看见，转身盯住它就会停下","多眼会突然加速，留好你的强光"};
const char *calls[]={"last/snap","last/howl","last/rush","last/step","last/lock","last/ring","last/noise","last/pulse","last/wake","last/flash","last/fail"};
enum {FOOT=3,OK,RING,HUM,BEAT,ESCAPED,FLASH,FAIL};
struct Spot {float x,y;int kind;bool done;};
struct Save {int wins,best;};
Save records[3]={};
int pending=-1,mode=-1,now=0,limit=0,count=0,solved=0,hearts=0,hold=0,nearId=-1,focus=-1;
int stun=0,charge=0,panic=0,soundAt=0,ambientAt=0,pulseAt=0,ringAt=0,flashAt=0,scareStart=0,scareEnd=0,scareType=0,scareSide=0,blackout=0;
int nextEvent=0,warningEnd=0,stalkAt=0,endState=0,faceAt=0,lastVariant=-1,proofAt=0;
bool usingE=false,mild=false,loaded=false,saveOk=false,started=false,visible=false;
float ex=0,ey=0,range=100,dir=0;
const char *hint="";
Spot spots[6];
int audio[11];
bool special(){return page("last_select")||page("last_pause")||page("last_end");}
bool playing(){return mode>=0&&!multiplayer(NULL)&&!watchingdemo&&!intermission&&!editmode;}
bool locked(){return playing()&&(curmenu||endState||getcurcommand(NULL)||scareEnd>now);}
float distance(float x,float y,float u,float v){return sqrtf((x-u)*(x-u)+(y-v)*(y-v));}
float dist(float x,float y){return distance(player1->o.x,player1->o.y,x,y);}
float direction(float x,float y){
 float a=atan2f(x-player1->o.x,player1->o.y-y)-player1->yaw*RAD;
 return atan2f(sinf(a),cosf(a));
}
void say(const char *s,int ms=1900){hint=s;warningEnd=now+ms;}
void load(){
 if(loaded)return;
 loaded=true;
 stream *f=openfile("config/last317.dat","rb");
 if(!f)return;
 Save copy[3];
 if(f->read(copy,sizeof(copy))==sizeof(copy)){
  loopi(3)if(copy[i].wins>0&&copy[i].wins<1000000&&copy[i].best>0)records[i]=copy[i];
 }
 delete f;
}
void save(){
 load();
 Save &s=records[mode];
 s.wins++;
 if(!s.best||now<s.best)s.best=now;
 stream *f=openfile("config/last317.dat","wb");
 saveOk=f&&f->write(records,sizeof(records))==sizeof(records);
 delete f;
}
void play(int sound){
 if(sound<0||sound>=11||audio[sound]<0)return;
 audiomgr.playsound(audio[sound],sound<3?SP_HIGHEST:SP_HIGH);
}
void leave(){
 pending=mode=-1;usingE=false;endState=0;
}
void home(){leave();closemenu(NULL);showmenu("main");}
void relocate(){
 float d=0;
 loopi(9){
  float x=40+32*(i%3),y=24+32*(i/3);
  float score=dist(x,y)+rnd(32);
  if(score>d){d=score;ex=x;ey=y;}
 }
}
int flow[32][32],flowAt=0;
bool road(int x,int y){
 if(x<4||y<4||x>=28||y>=28)return false;
 sqr *cell=S((x*4+2),(y*4+2));return !SOLID(cell)&&cell->floor<=2;
}
bool clear(float x,float y,float u,float v){
 int n=int(distance(x,y,u,v))+1;
 loopi(n){
  float t=float(i)/n;
  int a=int(x+(u-x)*t),b=int(y+(v-y)*t);
  if(a<1||b<1||a>=ssize-1||b>=ssize-1)return false;
  sqr *p=S(a,b);if(SOLID(p)||p->floor>3)return false;
 }
 return true;
}
const int dx[]={-1,1,0,0},dy[]={0,0,-1,1};
void field(){
 int q[1024],head=0,tail=0;
 loopi(32)loopj(32)flow[i][j]=9999;
 int a=clamp(int(player1->o.x/4),4,27),b=clamp(int(player1->o.y/4),4,27);
 flow[a][b]=0;q[tail++]=a+b*32;
 while(head<tail){
  int v=q[head++],x=v%32,y=v/32;
  loopi(4){
   int u=x+dx[i],w=y+dy[i];
   if(road(u,w)&&flow[u][w]>flow[x][y]+1){
    flow[u][w]=flow[x][y]+1;q[tail++]=u+w*32;
   }
  }
 }
 flowAt=now+170;
}
void hunt(int dt){
 float px=player1->o.x,py=player1->o.y;
 range=dist(ex,ey);dir=direction(ex,ey);
 visible=clear(ex,ey,px,py);
 bool watched=visible&&fabsf(dir)<.65f&&fabsf(player1->pitch)<46;
 if(now<stun||now<stalkAt||(mode==1&&watched))return;
 if(!visible){
  if(now>=flowAt)field();
  int a=clamp(int(ex/4),4,27),b=clamp(int(ey/4),4,27),best=9999;
  px=4*a+2;py=4*b+2;
  loopi(4){
   int u=a+dx[i],v=b+dy[i];
   if(flow[u][v]<best&&clear(ex,ey,u*4+2,v*4+2)){
    best=flow[u][v];px=u*4+2;py=v*4+2;
   }
  }
 }
 float step=(mode==0?7.3f:mode==1?10.4f:9.1f)+solved*.8f;
 if(mode==2&&now%8200>6650)step+=9;
 if(solved==count)step+=1.7f;
 float k=min(1.f,step*.001f*dt/max(.001f,distance(ex,ey,px,py)));
 ex+=(px-ex)*k;ey+=(py-ey)*k;
}
void reset(int id){
 closemenu(NULL);mode=id;pending=-1;
 now=solved=hold=stun=charge=panic=warningEnd=blackout=endState=flowAt=faceAt=proofAt=0;
 flashAt=-2000;scareEnd=scareStart=0;nearId=focus=lastVariant=-1;
 started=usingE=visible=false;ambientAt=pulseAt=soundAt=ringAt=0;
 limit=id==2?105000:130000;count=id==2?4:3;hearts=id==2?2:3;
 stalkAt=5400;nextEvent=4600+rnd(2700);
 player1->o=vec(40,107,player1->eyeheight);player1->vel=vec(0,0,0);
 player1->move=player1->strafe=0;player1->yaw=player1->pitch=player1->roll=0;player1->resetinterp();
 int pool[]={0,1,2,3,4,5,7,8};
 loopi(8){int j=i+rnd(8-i),t=pool[i];pool[i]=pool[j];pool[j]=t;}
 spots[0]={40,88,id==1?1:0,false};
 for(int i=1;i<=count;i++){
  int a=pool[i-1];spots[i]={40.f+32*(a%3),24.f+32*(a/3),i==count?2:((i+id)%2),false};
 }
 range=100;relocate();load();
 loopi(11)audio[i]=audiomgr.addsound(calls[i],i<3?(mild?36:73):65,0,false,gamesounds,true,0);
 loopi(3){textureload(faces[i],3);textureload(signs[i],3);}
 textureload("packages/misc/last/torch.png",3);textureload("packages/misc/last/peril.png",3);
}
void start(int id){
 if(id<0||id>2||multiplayer(NULL)||watchingdemo)return;
 if(playing()){reset(id);return;}
 pending=id;closemenu(NULL);execute("mode 0; map last317");
}
void ready(const char *name){
 int id=pending;leave();
 if(id>=0&&!strcmp(behindpath(name),"last317")&&!multiplayer(NULL)&&!watchingdemo)reset(id);
}
void finish(int reason){
 endState=reason;usingE=false;hold=0;
 if(reason==1){save();play(ESCAPED);}
 else play(FAIL);
 closemenu(NULL);showmenu("last_end");menuselect(curmenu,0);
}
void fright(bool hurt){
 if(hurt){hearts--;relocate();stun=now+3600;charge=0;hold=0;panic=now+3100;}
 int t=hurt?mode:rnd(3);
 if(!hurt&&t==lastVariant)t=(t+1+rnd(2))%3;
 lastVariant=scareType=t;scareSide=rnd(2)?1:-1;
 scareStart=now;scareEnd=now+(mild?460:hurt?1100:820);usingE=false;
 play(t);nextEvent=now+9700+rnd(6900);faceAt=0;
 if(hurt)say("被抓住了，强光已恢复",3200);
}
float meter(){return .5f+.47f*sinf(now*.0041f);}
void complete(){
 if(nearId==count){finish(1);return;}
 spots[nearId].done=true;solved++;hold=0;usingE=false;play(OK);
 say(solved==count?"车站已开门，快去出口！":"信号接通，它听见了",2350);
 if(solved==1 || solved==count)faceAt=now+470+rnd(780);
 else {blackout=now+1300;play(FOOT);}
}
void update(){
 if(mode<0)return;
 if(!playing()){leave();return;}
 if(endState){if(!curmenu)showmenu("last_end");return;}
 if(curmenu||getcurcommand(NULL)){usingE=false;return;}
 if(!started){
  if(player1->move||player1->strafe)started=true;
  else {player1->o=vec(40,107,player1->eyeheight);player1->vel=vec(0,0,0);player1->resetinterp();}
 }
 int dt=clamp(curtime,0,120);
 if(started)now+=dt;
 if(scareEnd>now)return;
 if(hearts<1){finish(2);return;}
 if(now>=limit){finish(3);return;}
 if(player1->state!=CS_ALIVE){finish(2);return;}
 if(now>=ambientAt){play(HUM);ambientAt=now+3960;}
 float nearest=10000;focus=nearId=-1;
 loopi(count+1){
  Spot &s=spots[i];if(s.done||(i==count&&solved<count))continue;
  float d=dist(s.x,s.y);if(d<nearest){nearest=d;focus=i;}
  if(d<5.4f)nearId=i;
 }
 if(!started)return;
 hunt(dt);
 if(range<2.85f&&visible&&now>stun){fright(true);return;}
 if(range<29&&now>pulseAt){play(BEAT);pulseAt=now+int(444+range*28);}
 if(now>=soundAt&&now>stun&&range<36){play(FOOT);soundAt=now+870+rnd(480);}
 if(focus>=0&&spots[focus].kind==1&&nearest<27&&now>ringAt){play(RING);ringAt=now+3800;}
 if(faceAt&&now>=faceAt){fright(false);return;}
 if(now>=nextEvent&&!faceAt){
  int event=rnd(4);
  if(event==0||(solved==0&&now<8500)){fright(false);return;}
  if(event==1){blackout=now+1090;play(FAIL);}
  if(event==2){play(RING);say("电话里传来了你自己的声音");}
  if(event==3){play(FOOT);say("别回头。");proofAt=now+2700;}
  nextEvent=now+6300+rnd(6400);
 }
 if(proofAt&&now<proofAt&&fabsf(dir)<.63f&&range<36){proofAt=0;fright(false);return;}
 if(nearId>=0&&usingE&&spots[nearId].kind==1){
  hold+=dt;if(hold>=1650)complete();
 }else hold=0;
}
bool key(int k,bool down){
 if(!playing()||curmenu)return false;
 if(k==SDLK_ESCAPE){if(down){usingE=false;hold=0;showmenu("last_pause");menuselect(curmenu,0);}return true;}
 if(k==SDLK_e){
  if(!down){usingE=false;return true;}
  if(scareEnd>now||usingE||endState)return true;
  usingE=true;
  if(nearId<0){say("靠近发光的设备再按 E");return true;}
  int kind=spots[nearId].kind;
  if(kind==2||(kind==0&&fabsf(meter()-.5f)<.207f))complete();
  else if(kind==0){play(FAIL);say("错过了，再试一次",780);}
  return true;
 }
 if(k==SDLK_f||k==SDL_AC_BUTTON_LEFT){
  if(down&&started&&now>=charge&&scareEnd<=now&&!endState){
   flashAt=now;charge=now+8800;play(FLASH);
   if(visible&&range<42&&fabsf(dir)<1.10f){
    stun=now+4200;say("它停下了，快走！");
   }else say("强光没有照到它",1100);
  }
  return true;
 }
 if(k==SDL_AC_BUTTON_RIGHT||k==SDLK_r||k==SDLK_TAB)return true;
 return false;
}

// The watcher has a jointed gait, with an articulated head turned toward the player.
void bone(float x,float y,float z,float u,float v,float w,float r,float end){
 glBegin(GL_QUAD_STRIP);
 for(int j=0;j<=10;j++){
  float a=2*PI*j/10,c=cosf(a),s=sinf(a);
  glColor3ub(12+9*c,15+12*c,17+13*c);
  glVertex3f(x+c*r,y+s*r,z);glVertex3f(u+c*end,v+s*end,w);
 }
 glEnd();
}
void sheet(const char *path,float sx,float sz,float floor,float tilt=0){
 glPushMatrix();glTranslatef(0,0,floor+sz*.5f);glRotatef(tilt,0,1,0);
 glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,textureload(path,3)->id);
 glColor4ub(255,255,255,255);
 glBegin(GL_QUADS);
 glTexCoord2f(0,1);glVertex3f(-sx/2,0,-sz/2);glTexCoord2f(1,1);glVertex3f(sx/2,0,-sz/2);
 glTexCoord2f(1,0);glVertex3f(sx/2,0,sz/2);glTexCoord2f(0,0);glVertex3f(-sx/2,0,sz/2);
 glEnd();glPopMatrix();
}
void stand(float x,float y){
 glPushMatrix();glTranslatef(x,y,0);
 glRotatef(atan2f(y-camera1->o.y,x-camera1->o.x)/RAD+90,0,0,1);
}
void worldpass(){
 if(!playing()||curmenu)return;
 glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_CURRENT_BIT|GL_LINE_BIT);
 glDisable(GL_CULL_FACE);glDisable(GL_FOG);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
 glMatrixMode(GL_MODELVIEW);
 loopi(count+1){
  Spot &s=spots[i];if(s.done||(i==count&&solved<count))continue;
  stand(s.x,s.y);
  sheet(signs[s.kind],s.kind==2?4:3,s.kind==2?8:6,0);
  glDisable(GL_TEXTURE_2D);ink(s.kind==2?red:s.kind?jade:amber,160);
  glBegin(GL_TRIANGLES);
  float h=(s.kind==2?9:7)+sinf(now*.004f)*.28f;
  glVertex3f(-.63f,0,h+.7f);glVertex3f(.63f,0,h+.7f);glVertex3f(0,0,h);
  glEnd();glPopMatrix();
 }
 stand(ex,ey);glDisable(GL_TEXTURE_2D);
 float t=now<stun?0:now*.012f,lean=sinf(t*.5f)*.28f;
 glTranslatef(0,0,.16f+.25f*fabsf(sinf(t)));
 if(mode==2)glScalef(1.34f,1.2f,.8f);
 bone(lean,0,5.75f,0,0,2.9f,1,.61f);
 bone(lean,0,6.5f,lean,0,5,.37f,.67f);
 for(int j=-1;j<=1;j+=2){
  float a=j*sinf(t),b=j*.39f;
  bone(b,0,3.3f,b,a*.9f,1.6f,.37f,.23f);
  bone(b,a*.9f,1.6f,b,1.4f*a,.05f+max(0.f,.51f*j*cosf(t)),.22f,.12f);
  bone(lean+j*.81f,0,5.59f,lean+j*1.5f,-a,3.75f,.39f,.21f);
  bone(lean+j*1.5f,-a,3.75f,j*1.55f,-1.5f*a,1.84f,.22f,.115f);
  loopi(4)bone(j*1.55f,-1.5f*a,1.86f,j*(1.28f+i*.16f),-1.4f*a,1.13f+.09f*i,.063f,.012f);
 }
 glTranslatef(lean,-.49f,0);
 sheet(faces[mode],2.26f,2.65f,5.14f,now<stun?52:14*sinf(now*.003f));
 glPopMatrix();glPopAttrib();
}
void scare(int w){
 float f=float(now-scareStart)/max(1,scareEnd-scareStart);
 int j=scareType;
 float a=min(1.f,f*4.8f);
 float s=mild?560.f:(570+900*(1-powf(1-a,3))+65*sinf(15*f));
 float offset=(1-a)*scareSide*(j==0?0:640);
 if(!mild)box(0,0,w,900,0x020407,241);
 glPushMatrix();
 glTranslatef(w/2+offset+(mild?0:10*sinf(f*65)),435+(1-a)*(j==0?-490:180),0);
 glRotatef(scareSide*(mild?4:7+28*(1-a)+4*sinf(f*17)),0,0,1);
 art(faces[j],-s*.51f,-s*.5f,s*1.02f,s);
 glPopMatrix();
 if(!mild){
  for(int y=0;y<900;y+=7)box(0,y,w,2,0x010202,54);
  loopi(11)box((i*175+now/10)%w,(i*243+now/19)%900,90+i*13,2,i%2?red:white,58);
  if(f>.8f)box(0,0,w,900,0x020404,int(254*(f-.8f)*5));
 }
}
void overlay(){
 int w=width(),cx=w/2;
 art("packages/misc/last/torch.png",0,0,w,900);
 if(range<29||panic>now)art("packages/misc/last/peril.png",0,0,w,900);
 if(blackout>now)box(0,0,w,900,0x010304,min(215,(blackout-now)/2));
 if(flashAt+360>now)box(0,0,w,900,0xb9d8cf,int((flashAt+360-now)*(mild?.18f:.46f)));
 if(scareEnd>now){scare(w);return;}
 box(37,35,310,111,0x060b0d,221);box(37,35,4,111,red);
 char timer[32];timefmt(timer,limit-now);timer[5]=0;
 txt(timer,56,42,48,limit-now<30000?red:white);
 defformatstring(seq)("信号   %d / %d",solved,count);txt(seq,56,103,24,white);
 loopi(mode==2?2:3)box(245+i*27,109,19,19,i<hearts?red:0x524542);
 // street schematic: unlit intersections remain visible, no enemy radar
 int x=w-249,y=30;
 box(x,y,214,224,0x03090b,215);
 loopi(3){
  box(x+47+60*i,y+24,8,182,0x3e4f51);
  box(x+12,y+38+i*60,185,8,0x3e4f51);
 }
 loopi(count+1){
  Spot &s=spots[i];if(s.done||(i==count&&solved<count))continue;
  float u=x+51+(s.x-40)*1.875f,v=y+42+(s.y-24)*1.875f;
  if(i==focus)box(u-13,v-13,26,26,white,65);
  box(u-7,v-7,14,14,s.kind==2?red:s.kind?jade:amber);
 }
 glPushMatrix();glTranslatef(x+51+(player1->o.x-40)*1.875f,y+42+(player1->o.y-24)*1.875f,0);glRotatef(player1->yaw,0,0,1);
 glDisable(GL_TEXTURE_2D);ink(0xffffff);glBegin(GL_TRIANGLES);glVertex2f(0,-12);glVertex2f(-8,9);glVertex2f(8,9);glEnd();glPopMatrix();
 if(focus>=0){
  Spot &s=spots[focus];float a=direction(s.x,s.y);
  defformatstring(action)("%s   %.0f",s.kind==0?"电箱":s.kind==1?"电话":"车站出口",dist(s.x,s.y));
  int c=s.kind==0?amber:s.kind==1?jade:red;
  box(cx-125,37,250,55,0x060a0b,226);
  txt(action,cx,48,29,c,true);
  glDisable(GL_TEXTURE_2D);glPushMatrix();glTranslatef(cx,117,0);glRotatef(a/RAD,0,0,1);
  glBegin(GL_TRIANGLES);ink(c);glVertex2f(0,-14);glVertex2f(-12,9);glVertex2f(12,9);glEnd();glPopMatrix();
 }
 if(range<28&&now>=stun){
  txt(mode==1&&visible&&fabsf(dir)<.65f?"保持注视":fabsf(dir)>1.95f?"它在身后":dir<0?"左侧有脚步":"右侧有脚步",cx,173,29,red,true);
 }
 if(nearId>=0){
  int k=spots[nearId].kind;
  box(cx-266,626,532,111,0x030708,224);
  txt(k==0?"指针进入亮区时按 E 合闸":k==1?"按住 E 接听，不要松手":"按 E 上车",cx,650,30,k==0?amber:k==1?jade:red,true);
  if(k!=2){
   box(cx-201,704,402,10,0x41484a);
   if(k==0){box(cx-83,704,166,10,amber);box(cx-204+402*meter(),697,7,24,white);}
   else box(cx-201,704,402*hold/1650.f,10,jade);
  }
 }else if(!started||now<5000){
  box(cx-364,663,728,107,0x030708,222);
  txt(!started?"W A S D 移动开始    /    找到电箱和电话":"接通信号，赶在倒计时结束前上车",cx,676,29,white,true);
  txt(rules[mode],cx,721,26,amber,true);
 }
 if(warningEnd>now)txt(hint,cx,573,30,jade,true);
 box(36,807,323,61,0x080c0d,222);
 defformatstring(light)("F   强光   %s",now>=charge?"就绪":"充电中");txt(light,54,822,25,now>=charge?jade:white);
 box(36,864,323*clamp(1-(charge-now)/8800.f,0.f,1.f),4,jade);
 txt("Esc  暂停",w-183,822,25,white);
}

void menu(){
 load();int w=width(),x=left(),i=curmenu->menusel;
 bool choose=page("last_select"),pause=page("last_pause");
 int id=choose?clamp(i,0,2):clamp(mode,0,2);
 art("packages/misc/last/poster.jpg",0,0,w,900);
 box(0,0,w,900,0x020607,34);
 art("packages/misc/last/title.png",x-4,70,684,138);
 const char *status=choose?"恐怖逃生     /     请选择一个夜晚":pause?"已暂停":endState==1?"你赶上了末班车":endState==2?"你被留在了旧城":"末班车已经开走";
 txt(status,x,234,choose?32:42,endState==1?jade:white);
 loopv(curmenu->items){
  bool sel=curmenu->menusel==i;int y=nightfall::top()+nightfall::row()*i;
  if(sel){box(x,y,410,66,0xede6d3);box(x-11,y,7,66,red);}
  txt(choose&&i==3?(mild?"惊吓强度    缓和":"惊吓强度    强烈"):curmenu->items[i]->gettext(),x+22,y+14,32,sel?0x141c1a:white);
 }
 int rx=max(x+458,w-672);
 box(rx-22,597,w-rx-18,191,0x030908,224);
 box(rx-22,597,4,191,red);
 if(choose&&i>=3){
  txt(i==3?"回车切换强度":"返回夜行版",rx,621,32,white);
  txt("缓和模式会缩小鬼脸并降低惊吓音量",rx,686,25,jade);
 }else{
  char tm[32];timefmt(tm,records[id].best);
  defformatstring(rec)("逃出 %d 次     最快 %s",records[id].wins,tm);
  defformatstring(info)("%s    /    %d 处信号    /    %d 秒",names[id],id==2?4:3,id==2?105:130);
  txt(info,rx,620,27,white);
  txt(rules[id],rx,675,26,amber);
  txt(endState==1&&!saveOk?"成绩写入失败":rec,rx,734,24,jade);
 }
 box(x,812,w-2*x,1,0x91aea5,133);
 txt(choose?"含突然出现的近景鬼脸与音效，请先调低音量":"方向键选择     回车确认     Esc 返回",x,835,25,choose?red:white);
 if(nightfall::pointer){
  float a=nightfall::mx,b=nightfall::my;
  glDisable(GL_TEXTURE_2D);ink(white);glBegin(GL_TRIANGLES);glVertex2f(a,b);glVertex2f(a+5,b+26);glVertex2f(a+19,b+17);glEnd();
 }
}
}
void laststart(int *id){lasttrain::start(*id);}
COMMAND(laststart,"i");
COMMANDF(lasthome,"",(){lasttrain::home();});
COMMANDF(lastagain,"",(){lasttrain::start(lasttrain::mode);});
COMMANDF(lastselect,"",(){lasttrain::leave();closemenu(NULL);showmenu("main");showmenu("last_select");menuselect(curmenu,0);});
COMMANDF(lastmild,"",(){lasttrain::mild=!lasttrain::mild;intret(-1);});
