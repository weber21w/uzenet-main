/* Controller-only attempt: no health, enemy, pin or timer edits after entry. */
static unsigned bot_frames;
static const int dxs[4]={-1,1,0,0},dys[4]={0,0,-1,1};
static const uint16_t bpads[4]={BTN_LEFT,BTN_RIGHT,BTN_UP,BTN_DOWN};
static void bstep(uint16_t p,uint16_t edge){tick(p,edge);assert(++bot_frames<12000);}
static int bfree(int x,int y){return x>=0&&x<10&&y>=0&&y<9&&!room_static_solid(x,y)&&!room_fixed_ball_hole(x,y)&&ball_at_cell(x,y)==BALL_NONE;}
static int bgo(int tx,int ty){
 for(int tries=0;tries<40;tries++){
  while(player_action==ACTION_HURT){bstep(0,0);if(!player_health)return 0;}
  if(player_cell_x==tx&&player_cell_y==ty)return 1;
  int dist[90],first[90],q[90],head=0,tail=0;
  for(int i=0;i<90;i++)dist[i]=-1;
  int start=player_cell_y*10+player_cell_x;dist[start]=0;q[tail++]=start;
  while(head<tail){int at=q[head++];for(int d=0;d<4;d++){
   int x=at%10+dxs[d],y=at/10+dys[d],n=y*10+x;
   if(!bfree(x,y)||dist[n]>=0)continue;
   if(!boss_air&&room5_enemies[0].alive&&x*16==room5_enemies[0].pixel_x&&y*16==room5_enemies[0].pixel_y)continue;
   dist[n]=dist[at]+1;first[n]=at==start?d:first[at];q[tail++]=n;
  }}
  if(tx<0||tx>=10||ty<0||ty>=9||dist[ty*10+tx]<0)return 0;
  bstep(bpads[first[ty*10+tx]],0);
  while(player_x!=target_x||player_y!=target_y){bstep(0,0);if(!player_health)return 0;}
 }
 return 0;
}
int main(void){
 reset_video();MoleVideoBegin();start_gameplay();room15_door_open=3;start_route_room(ROOM_BOSS_APPROACH,5,0);MoleVideoPresent();bstep(BTN_UP,0);
 unsigned last_hp=4;
 for(unsigned cycle=0;cycle<30&&!boss_won;cycle++){
  if(!boss_air){
   int best=-1,bestd=0,bestcost=999;
   for(int i=0;i<2;i++)for(int d=0;d<4;d++){
    int px=room_balls[i].cell_x,py=room_balls[i].cell_y;
    int x=px+dxs[d],y=py+dys[d],xx=x+dxs[d],yy=y+dys[d];
    if(!room_balls[i].active||!bfree(x,y)||!bfree(xx,yy))continue;
    int cost=abs(xx-player_cell_x)+abs(yy-player_cell_y);
    if(cost<bestcost){bestcost=cost;best=i;bestd=d;}
   }
   if(best>=0){int x=room_balls[best].cell_x+dxs[bestd],y=room_balls[best].cell_y+dys[bestd];
    if(bgo(x+dxs[bestd],y+dys[bestd]))bgo(x,y);}
   while(!boss_air&&!boss_won){bstep(0,0);if(!player_health)goto lost;}
  }
  printf("cycle %u health %u boss %u target %u,%u pins %u,%u %u,%u player %u,%u tick %u\n",cycle,player_health,boss_hp,boss_x/16,boss_y/16,room_balls[0].cell_x,room_balls[0].cell_y,room_balls[1].cell_x,room_balls[1].cell_y,player_cell_x,player_cell_y,boss_tick);fflush(stdout);
  for(int i=0;i<2;i++){
   int px=room_balls[i].cell_x,py=room_balls[i].cell_y,tx=boss_x/16,ty=boss_y/16;
   if(!room_balls[i].active||(px!=tx&&py!=ty)||(px==tx&&py==ty))continue;
   int dx=(tx>px)-(tx<px),dy=(ty>py)-(ty<py),d=dx<0?0:dx>0?1:dy<0?2:3;
   int n=abs(tx-px)+abs(ty-py);
   if(!bfree(tx+dx,ty+dy)||!bfree(px+dx,py+dy)||!bfree(px+2*dx,py+2*dy))continue;
   if(!bgo(px+2*dx,py+2*dy)||!bgo(px+dx,py+dy))continue;
   bstep(BTN_B,BTN_B);if(held_ball!=i){bstep(0,0);continue;}
   for(int k=0;k<n;k++){
    bstep(BTN_B|bpads[d],0);
    while(player_x!=target_x||player_y!=target_y||moving_ball!=BALL_NONE){bstep(BTN_B,0);if(!player_health)goto lost;}
   }
   bstep(0,0);break;
  }
  while(boss_air){bstep(0,0);if(!player_health)goto lost;}
  printf("landing health %u boss_hp %u\n",player_health,boss_hp);fflush(stdout);
  if(boss_hp>last_hp)goto lost;last_hp=boss_hp;
 }
 if(boss_won){printf("PASS unassisted controller-only boss win: health %u ticks %u\n",player_health,bot_frames);return 0;}
 lost:printf("FAILED controller attempt: health %u boss hp %u ticks %u\n",player_health,boss_hp,bot_frames);return 1;
}
