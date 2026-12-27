static uint8_t model[30][20];static bool dead;
static void model_flood(unsigned x,unsigned y,bool question){
    if(model[x][y]!=OPEN&&!(question&&model[x][y]==QUESTION))return;
    unsigned qx[600],qy[600],read=0,count=1;qx[0]=x;qy[0]=y;
    model[x][y]=GetGrid(x,y)==MINE?MINERED:GetGrid(x,y);
    if(model[x][y]==MINERED){dead=true;return;}
    while(read<count){
        x=qx[read];y=qy[read++];if(GetGrid(x,y)!=1)continue;
        for(int nx=(int)x-1;nx<=(int)x+1;nx++)for(int ny=(int)y-1;ny<=(int)y+1;ny++){
            if(nx<0||ny<0||nx>=fwidth||ny>=fheight||model[nx][ny]!=OPEN)continue;
            assert(GetGrid(nx,ny)!=MINE);model[nx][ny]=GetGrid(nx,ny);qx[count]=nx;qy[count++]=ny;
        }
    }
}
static void model_command(uint16_t c){
    unsigned a=(c>>10)&7,x=c&31,y=(c>>5)&31;
    if(!(c&0x8000)||x>=fwidth||y>=fheight||dead)return;
    unsigned v=model[x][y];
    if(a==NET_MARK){if(v==OPEN||v==FLAG||v==QUESTION){unsigned target=(c>>13)&3;model[x][y]=target==0?FLAG:target==1?QUESTION:OPEN;}return;}

    if(a!=NET_REVEAL&&a!=NET_CHORD)return;
    if(v>=2&&v<=9){
        unsigned marked=0;
        for(int dx=-1;dx<=1;dx++)for(int dy=-1;dy<=1;dy++){
            int nx=x+dx,ny=y+dy;
            if((dx||dy)&&nx>=0&&ny>=0&&nx<fwidth&&ny<fheight&&model[nx][ny]==FLAG)marked++;
        }
        if(marked!=v-1)return;
        // Match the documented canonical row-major neighbour action order.
        for(int dy=-1;dy<=1&&!dead;dy++)for(int dx=-1;dx<=1&&!dead;dx++){
            int nx=x+dx,ny=y+dy;
            if((dx||dy)&&nx>=0&&ny>=0&&nx<fwidth&&ny<fheight)model_flood(nx,ny,true);
        }
    }else if(a==NET_REVEAL&&v==OPEN)model_flood(x,y,false);
}
