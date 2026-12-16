// Nightfall local time trials. Included once by menus.cpp.
namespace nightfall {
struct Point {int x,y;};
struct Route {const char *name; int count,gold; Point gates[14];};
const Route routes[]={
 {"南街初夜",6,14000,{{40,88},{40,56},{72,56},{72,88},{104,88},{104,56}}},
 {"末班列车",9,22000,{{40,88},{72,88},{72,56},{40,56},{40,24},{72,24},{104,24},{104,56},{104,88}}},
 {"环城夜行",12,28000,{{40,88},{40,56},{40,24},{72,24},{104,24},{104,56},{104,88},{72,88},{72,56},{40,56},{40,88},{40,107}}}
};
struct Record { int best, runs, last; };
Record rec[3]={};
struct Match {char map[40];int score,falls;};
Match rounds[5]={};
bool historyLoaded=false;
void history(){
 if(historyLoaded)return;
 historyLoaded=true;
 stream *f=openfile("config/nightfall-games.dat","rb");
 if(!f)return;
 if(f->read(rounds,sizeof(rounds))!=sizeof(rounds))memset(rounds,0,sizeof(rounds));
 delete f;
 loopi(5)rounds[i].map[39]=0;
}
void addround(){
 history();
 for(int i=4;i>0;i--)rounds[i]=rounds[i-1];
 copystring(rounds[0].map,behindpath(getclientmap()),40);
 rounds[0].score=player1->frags;rounds[0].falls=player1->deaths;
 stream *f=openfile("config/nightfall-games.dat","wb");
 if(!f||f->write(rounds,sizeof(rounds))!=sizeof(rounds))conoutf("对局记录保存失败");
 delete f;
}
bool loaded=false, fresh=false, recorded=false;
int pending=-1,route=-1,gate=0,elapsed=0,flash=0;
float mx=0,my=0;
bool pointer=false;
const int ice=0x75fff3,lilac=0xcab4ff,faint=0xb8bbd8;
bool page(const char *s){return curmenu && !strcmp(curmenu->name,s);}
bool special(){return page("last_select")||page("last_pause")||page("last_end")||page("main")||page("nf_history")||page("nf_solo")||page("nf_routes")||page("nf_records")||page("nf_finish")||page("nf_pause")||page("nf_quit");}
bool active(){return route>=0 && !multiplayer(NULL) && !watchingdemo && !editmode && !intermission;}
bool finished(){return route>=0 && gate>=routes[route].count;}
void readstats(){
 if(loaded)return;
 loaded=true;
 stream *f=openfile("config/nightfall-v1.dat","rb");
 if(!f)return;
 Record tmp[3];
 if(f->read(tmp,sizeof(tmp))==sizeof(tmp)){
  loopi(3) if(tmp[i].best>=0 && tmp[i].last>=tmp[i].best && tmp[i].runs>=0 && tmp[i].runs<10000000)rec[i]=tmp[i];
 }
 delete f;
}
void complete(){
 readstats();
 Record &r=rec[route];
 fresh=!r.best || elapsed<r.best;
 if(fresh)r.best=elapsed;
 ++r.runs; r.last=elapsed;
 stream *f=openfile("config/nightfall-v1.dat","wb");
 recorded=f && f->write(rec,sizeof(rec))==sizeof(rec);
 delete f;
 audiomgr.playsound(S_MENUENTER,SP_HIGHEST);
 closemenu(NULL);showmenu("nf_finish");
}
void reset(int id){
 route=id; gate=elapsed=flash=0;
 player1->o=vec(40,107,player1->maxeyeheight);
 player1->yaw=player1->pitch=player1->roll=0;
 player1->vel=vec(0,0,0);
 player1->move=player1->strafe=0;player1->resetinterp();
 closemenu(NULL);
}
void start(int *id){
 if(multiplayer(NULL)||watchingdemo||*id<0||*id>2)return;
 if(active()){reset(*id);return;}
 pending=*id;closemenu(NULL);
 execute("mode 0; map nf_city");
}
void exittrial(){pending=route=-1;closemenu(NULL);showmenu("main");}
void retry(){if(active())reset(route);}
void tick(){
 if(route<0)return;
 if(!active()){route=-1;return;}
 if(finished()||curmenu||getcurcommand(NULL))return;
 if(player1->state!=CS_ALIVE){elapsed=gate=0;return;}
 if(!elapsed && !player1->move && !player1->strafe){
  player1->o=vec(40,107,player1->eyeheight);player1->vel=vec(0,0,0);player1->resetinterp();return;
 }
 elapsed+=curtime;
 Point p=routes[route].gates[gate];
 float dx=player1->o.x-p.x,dy=player1->o.y-p.y;
 if(dx*dx+dy*dy<14.44f && player1->o.z<9){
  flash=totalmillis+640;
  if(++gate==routes[route].count)complete();
  else audiomgr.playsound(S_MENUSELECT,SP_HIGHEST);
 }
}
int width(){return int(900.f*screenw/max(1,screenh));}
int top(){return page("main")?264:344;}
int row(){return page("main")?61:76;}
int left(){return max(48,int(width()*.072f));}
int hit(){
 if(!curmenu||mx<left()||mx>left()+411||my<top())return -1;
 int i=int(my-top())/row();
 return curmenu->items.inrange(i) && my-top()-i*row()<row()-6?i:-1;
}
void ink(int c,int a=255){glColor4ub(c>>16,(c>>8)&255,c&255,a);}
void box(float x,float y,float w,float h,int c,int a=255,float skew=0){
 glDisable(GL_TEXTURE_2D); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA); ink(c,a);
 glBegin(GL_QUADS);glVertex2f(x+skew,y);glVertex2f(x+w+skew,y);glVertex2f(x+w,y+h);glVertex2f(x,y+h);glEnd();
}
void txt(const char *s,float x,float y,float size,int c=0xffffff,bool center=false){
 glEnable(GL_TEXTURE_2D);glPushMatrix();glTranslatef(x,y,0);glScalef(size/FONTH,size/FONTH,1);
 draw_text(s,center?-text_width(s)/2:0,0,c>>16,(c>>8)&255,c&255);glPopMatrix();
}
void art(const char *file,float x,float y,float w,float h){
 Texture *t=textureload(file,3);
 glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,t->id);ink(0xffffff);
 glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glBegin(GL_QUADS);
 glTexCoord2f(0,0);glVertex2f(x,y);glTexCoord2f(1,0);glVertex2f(x+w,y);
 glTexCoord2f(1,1);glVertex2f(x+w,y+h);glTexCoord2f(0,1);glVertex2f(x,y+h);glEnd();
}
void background(int w){
 float span=max(1600,w);
 art("packages/misc/nf_city.jpg",(w-span)*.64f,0,span,900);
 glDisable(GL_TEXTURE_2D);glBegin(GL_LINES);
 loopi(180){
  float x=(i*487)%w,y=(i*673+(totalmillis%9600)*(i%5+5)/10)%960-40;
  ink(0xaccaff,0);glVertex2f(x,y);ink(0xe6deff,56);glVertex2f(x-4,y+22);
 }
 glEnd();
}
void timefmt(char *out,int ms){
 if(ms<=0){copystring(out,"--:--.--",32);return;}
 snprintf(out,32,"%02d:%02d.%02d",ms/60000,ms/1000%60,ms/10%100);
}
const char *medal(int i,int t){return !t?"未完成":t<=routes[i].gold?"金牌":t<=routes[i].gold*3/2?"银牌":"铜牌";}
void menu(){
 readstats();
 int w=width(),x=left(),index=curmenu->menusel;
 background(w);
 int n=0;loopi(3)n+=rec[i].runs;
 defformatstring(level)("LV. %02d    /    已完成 %d 次",1+n/3,n);
 txt(level,w-377,53,23);
 if(page("main")){
  art("packages/misc/nf_logo.png",x-14,53,587,162);
  txt("夜 行 版     /     3.0",x+5,211,20,lilac);
 }else{
  art("packages/misc/nf_logo.png",x-8,53,346,96);
  const char *title=page("nf_history")?"最近单人对局":page("nf_solo")?"单人游戏":page("nf_routes")?"霓虹旧城":page("nf_finish")?"抵达终点":page("nf_records")?"个人档案":page("nf_pause")?"挑战暂停":"退出游戏？";
  txt(title,x,179,67);
  txt(page("nf_history")?"保留最近五场完整的机器人对局":page("nf_solo")?(index==0?"5 分钟   /   5 名机器人   /   中等难度":index==1?"自由设置地图、人数和难度":index==2?"三条路线，挑战个人最佳时间":index==3?"霓虹旧城   /   5 分钟   /   5 名机器人":"返回游戏首页"):page("nf_routes")?"选择路线，依次穿过发光圆环":page("nf_pause")?"本次计时已暂停":page("nf_finish")?(recorded?(fresh?"刷新个人最佳纪录":"已保存本次成绩"):"保存失败，请检查目录权限"):page("nf_records")?"每完成三次路线提升一级":"已完成的挑战成绩会保留",x+3,267,27,ice);
 }
 loopv(curmenu->items){
  int y=top()+row()*i;
  bool on=i==index;
  if(on){
   box(x,y,407,row()-6,0xcbb4ff,252,9);box(x-10,y,5,row()-6,ice,255,9);
   txt(">",x+367,y+(row()-44)*.5f,34,0x252046);
  }
  txt(curmenu->items[i]->gettext(),x+28,y+(row()-42)*.5f,32,on?0x16102e:0xe5e6ff);
 }
 if(page("main")){
  const char *descs[]={"末班车    /    单人恐怖逃生","选择地图和机器人难度","浏览服务器，加入对局","查看个人最佳和奖牌","画面、声音与控制","观看已保存的对局","进入地图编辑工具","查看游戏帮助","返回桌面"};
  txt(descs[clamp(index,0,8)],w-498,746,27,0xf9f6ff);
 }else if(page("nf_history")){
  history();
  int rx=max(left()+452,w-580);
  box(rx-22,371,530,399,0x0e0f26,232);
  txt("地图",rx,402,25,lilac);txt("得分",rx+293,402,25,lilac);txt("倒地",rx+412,402,25,lilac);
  if(!rounds[0].map[0])txt("完成一场单人对局后在此查看",rx,490,25);
  loopi(5)if(rounds[i].map[0]){
   int yy=463+58*i;
   defformatstring(points)("%d",rounds[i].score);defformatstring(falls)("%d",rounds[i].falls);
   txt(!strcmp(rounds[i].map,"nf_city")?"霓虹旧城":rounds[i].map,rx,yy,min(27.f,260.f*FONTH/max(1,text_width(rounds[i].map))));txt(points,rx+293,yy,26,ice);txt(falls,rx+412,yy,26);
  }
 }else if(page("nf_records")||page("nf_routes")||page("nf_finish")||page("nf_pause")){
  int rx=max(x+460,w-577);
  if(w<1030)rx=x+434;
  if(page("nf_records")){
   box(rx-24,472,516,290,0x0e0f26,229);
   txt("路线",rx,498,24,lilac);txt("最佳时间",rx+145,498,24,lilac);txt("次数 / 奖牌",rx+332,498,24,lilac);
   loopi(3){
    char t[32];timefmt(t,rec[i].best);int yy=558+60*i;
    txt(routes[i].name,rx,yy,26);txt(t,rx+145,yy,26,ice);
    defformatstring(v)("%d   %s",rec[i].runs,medal(i,rec[i].best));txt(v,rx+332,yy,23);
   }
  }else{
   int id=page("nf_routes")?clamp(index,0,2):clamp(route,0,2);
   char t[32],best[32];timefmt(t,page("nf_routes")?routes[id].gold:elapsed);timefmt(best,rec[id].best);
   box(rx-24,562,509,215,0x0e0f26,229);box(rx-24,562,5,215,ice);
   defformatstring(a)("%s     /     %d 个光环",routes[id].name,routes[id].count);txt(a,rx,585,29);
   txt(t,rx,634,54,ice);txt(page("nf_routes")?"金牌目标":page("nf_finish")?medal(id,elapsed):"当前用时",rx+278,653,28,lilac);
   defformatstring(b)("个人最佳      %s",best);txt(b,rx,718,25,faint);
  }
 }
 box(x,831,w-2*x,1,0x9490bd,125);
 txt("方向键 / 滚轮  选择        回车 / 左键  确认        Esc  返回",x,850,22,faint);
 if(pointer){
  glDisable(GL_TEXTURE_2D);ink(ice);glBegin(GL_TRIANGLES);
  glVertex2f(mx,my);glVertex2f(mx+5,my+26);glVertex2f(mx+19,my+17);glEnd();
 }
}

void hud(){
 int w=width(),x=w-245;
 const Route &r=routes[route]; Point p=r.gates[gate];
 float dx=p.x-player1->o.x,dy=p.y-player1->o.y;
 char t[32];timefmt(t,elapsed);if(!elapsed)copystring(t,"00:00.00",32);
 box(32,32,282,111,0x080c22,213);box(32,32,5,111,ice);
 txt(r.name,54,44,24,lilac);txt(t,54,77,46);
 box(x,32,214,235,0x080c22,217);
 loopi(3){box(x+49+i*64,54,15,193,0x454368);box(x+20,69+i*64,178,15,0x454368);}
 loopi(r.count){
  Point q=r.gates[i];
  box(x+(q.x-12)*2-3,((q.y-12)*2)+49,7,7,i<gate?0x7b729c:0xbcb4e0);
 }
 box(x+(p.x-12)*2-7,45+(p.y-12)*2,15,15,ice);
 float a=player1->yaw*RAD;
 glPushMatrix();glTranslatef(x+(player1->o.x-12)*2,52+(player1->o.y-12)*2,0);glRotatef(player1->yaw,0,0,1);
 ink(0xff81ad);glBegin(GL_TRIANGLES);glVertex2f(0,-12);glVertex2f(-8,9);glVertex2f(8,9);glEnd();glPopMatrix();
 float dir=atan2f(dx,-dy)-a;
 dir=atan2f(sinf(dir),cosf(dir));
 defformatstring(hint)("光环   %02d / %02d      距离  %.0f",gate+1,r.count,sqrtf(dx*dx+dy*dy));
 box(w/2-205,36,410,60,0x090d25,209,9); txt(hint,w/2+5,47,28,0xffffff,true);
 glPushMatrix();glTranslatef(w/2,136,0);glRotatef(dir/RAD,0,0,1);
 glDisable(GL_TEXTURE_2D);ink(ice);glBegin(GL_TRIANGLES);glVertex2f(0,-21);glVertex2f(-18,12);glVertex2f(18,12);glEnd();glPopMatrix();
 if(!elapsed || flash>totalmillis){
  box(w/2-340,682,680,68,0x0a0c22,223,8);
  defformatstring(pass)("已通过   %02d / %02d",gate,r.count);
  txt(!elapsed?"W A S D 移动即开始计时，跟随箭头穿过光环":pass,w/2,701,28,ice,true);
 }
 box(29,822,273,51,0x090d25,199);txt("Esc  暂停     R  重试",44,834,23);
 loopi(r.count)box(w/2-r.count*19+i*38,835,30,7,i<gate?ice:0x81799e);
}
} // namespace
#include "lasttrain.h"
void nfsavegame(){nightfall::addround();}
void nfstart(int *id){nightfall::start(id);}
COMMAND(nfstart,"i");
COMMANDF(nfretry,"",(){nightfall::retry();});
COMMANDF(nfhome,"",(){nightfall::exittrial();});
bool nfactive(){return nightfall::active()||lasttrain::playing();}
bool nffrozen(){return lasttrain::locked()||(nightfall::active()&&(curmenu||nightfall::finished()||getcurcommand(NULL)));}
void nfmap(const char *name){
 lasttrain::ready(name);
 using namespace nightfall;
 route=-1;
 if(pending>=0 && !strcmp(behindpath(name),"nf_city")&&!multiplayer(NULL)&&!watchingdemo)reset(pending);
 pending=-1;
}
void nfupdate(){
 lasttrain::update();
 if(nightfall::route>=0 && !nightfall::active()){
  if(nightfall::special()&&!nightfall::page("main"))closemenu(NULL);
  nightfall::route=-1;
 }
 nightfall::tick();
}

bool nfmouse(int dx,int dy){
 using namespace nightfall;
 if(!special())return false;
 if(!pointer){mx=left()+270.f;my=top()+row()*(curmenu->menusel+.5f);}
 pointer=true;
 float scale=900.f/max(screenh,1);
 mx=clamp(mx+dx*scale,0.f,float(width()-1));my=clamp(my+dy*scale,0.f,899.f);
 int i=hit();if(i>=0)menuselect(curmenu,i);
 return true;
}
bool nfkey(int key,bool down){
 if(lasttrain::key(key,down))return true;
 if((key==SDLK_ESCAPE||key==SDL_AC_BUTTON_RIGHT)&&nightfall::page("last_end")){if(down)lasttrain::home();return true;}
 using namespace nightfall;
 if(!curmenu && active()){
  if(finished()){showmenu("nf_finish");return true;}
  if(key==SDLK_ESCAPE){if(down)showmenu("nf_pause");return true;}
  if(key==SDLK_r){if(down)retry();return true;}
  if(key==SDL_AC_BUTTON_LEFT || key==SDL_AC_BUTTON_RIGHT)return true;
 }
 if(!special())return false;
 if(key==SDL_AC_BUTTON_LEFT && pointer && hit()!=curmenu->menusel)return true;
 if(!down && (key==SDL_AC_BUTTON_LEFT || key==SDLK_RETURN || key==SDLK_SPACE))pointer=false;
 if(key!=SDL_AC_BUTTON_LEFT && key!=SDL_AC_BUTTON_MIDDLE)pointer=false;
 if((key==SDLK_ESCAPE||key==SDL_AC_BUTTON_RIGHT)&&page("nf_finish")){if(down)exittrial();return true;}
 return false;
}
void nfworld(){
 if(lasttrain::playing()){lasttrain::worldpass();return;}
 using namespace nightfall;
 bool race=active()&&!finished();
 if(!race&&(!m_botmode||strcmp(behindpath(getclientmap()),"nf_city")))return;
 glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_CURRENT_BIT|GL_LINE_BIT);
 glDisable(GL_TEXTURE_2D);glDisable(GL_CULL_FACE);glDisable(GL_FOG);
 glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE);glDepthMask(GL_FALSE);
 if(race){
 Point p=routes[route].gates[gate];
 float yaw=atan2f(float(p.y)-camera1->o.y,float(p.x)-camera1->o.x);
 float tx=-sinf(yaw),ty=cosf(yaw);
 loopj(4){
  float r=3.35f;
  float band=j==0?.68f:j==1?.34f:j==2?.12f:.048f;
  ink(j==3?0xffffff:ice,j==0?28:j==1?76:210);
  glBegin(GL_QUAD_STRIP);
  for(int k=0;k<=80;k++){
   float a=k*2*PI/80;
   loopi(2){
    float rad=r+(i?band:-band),s=rad*cosf(a);
    glVertex3f(p.x+tx*s,p.y+ty*s,3.55f+rad*sinf(a));
   }
  }
  glEnd();
 }
 }
 glBegin(GL_LINES);
 loopi(420){
  float x=player1->o.x+(i*113%79)-39,y=player1->o.y+(i*73%83)-41;
  float z=(i*5329-(totalmillis%18000)*32%18000+18000)%18000*.001f;
  ink(0xbbcaff,75);glVertex3f(x,y,z);ink(0xbbcaff,0);glVertex3f(x+.09f,y,z+.92f);
 }
 glEnd();glPopAttrib();
}
bool nfdraw(bool loading){
 using namespace nightfall;
 if(!loading && getcurcommand(NULL))return false;
 bool classic=page("Settings")||page("singleplayer")||page("botskill")||page("enemies")||page("help")||page("Play demo");
 if(!loading&&!classic&&!special()&&!(lasttrain::playing()&&!curmenu)&&(!active()||curmenu||finished()))return false;
 int w=width();
 glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);
 glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,w,900,0,-1,1);
 glMatrixMode(GL_MODELVIEW);glLoadIdentity();
 if(loading){background(w);art("packages/misc/nf_logo.png",left(),260,610,169);txt("正在载入 ...",left()+18,510,28,lilac);}
 else if(classic){background(w);box(0,0,w,900,0x080a20,137);art("packages/misc/nf_logo.png",left(),45,340,94);txt("方向键 / 滚轮  选择        回车  确认        Esc  返回",left(),847,23,faint);glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,VIRTW*2,VIRTH*2,0,-1,1);rendermenu();glMatrixMode(GL_MODELVIEW);}
 else if(lasttrain::special())lasttrain::menu();else if(special())menu();else if(lasttrain::playing())lasttrain::overlay();else hud();
 glColor4f(1,1,1,1);glDisable(GL_BLEND);glDisable(GL_TEXTURE_2D);glEnable(GL_DEPTH_TEST);
 return true;
}
