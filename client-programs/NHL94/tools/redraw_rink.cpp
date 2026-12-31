// Complete native-resolution arena interpretation. The reference locates rink geometry;
// line/ellipse primitives are rasterized directly, without resampling or dithering.
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <vector>

constexpr int W=192,H=340;
using Pixels=std::array<uint8_t,W*H>;
static Pixels rink,original;
static std::array<uint8_t,16> palette;
static uint8_t ice=6,red=4,blue=9,crease=3;
static bool logo(int,int){return false;}
static void pixel(int x,int y,uint8_t c){if(x>=0&&x<W&&y>=0&&y<H&&!logo(x,y))rink[y*W+x]=c;}
static void line(int x0,int y0,int x1,int y1,uint8_t c){
 int dx=std::abs(x1-x0),sx=x0<x1?1:-1,dy=-std::abs(y1-y0),sy=y0<y1?1:-1,e=dx+dy;
 for(;;){pixel(x0,y0,c);if(x0==x1&&y0==y1)break;int n=2*e;if(n>=dy){e+=dy;x0+=sx;}if(n<=dx){e+=dx;y0+=sy;}}
}
static void rect(int x0,int y0,int x1,int y1,uint8_t c){for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++)pixel(x,y,c);}
static void erase_ring(int cx,int cy,int rx,int ry,int half=0){
 for(int y=cy-ry-3;y<=cy+ry+3;y++)for(int x=cx-rx-3;x<=cx+rx+3;x++){
  if(x<28||x>163||(half>0&&y<cy)||(half<0&&y>cy))continue;
  double d=std::hypot(double(x-cx)/rx,double(y-cy)/ry);
  if(std::abs(d-1.0)<=0.15)pixel(x,y,ice);
 }
}
static void ellipse(int cx,int cy,int rx,int ry,uint8_t c,int half=0){
 int lastx=cx+rx,lasty=cy;
 for(int n=1;n<=1024;n++){
  double t=n*6.2831853071795864769/1024;
  int x=std::lround(cx+rx*std::cos(t)),y=std::lround(cy+ry*std::sin(t));
  if((!half||(half>0&&y>=cy&&lasty>=cy)||(half<0&&y<=cy&&lasty<=cy))&&x>=28&&x<=163&&lastx>=28&&lastx<=163)line(lastx,lasty,x,y,c);
  lastx=x;lasty=y;
 }
}
static void dot(int x,int y){rect(x-2,y-2,x+2,y+2,ice);line(x-1,y,x+1,y,red);line(x,y-1,x,y+1,red);}
static void faceoff(int cx,int cy){
 erase_ring(cx,cy,21,17);ellipse(cx,cy,21,17,red);dot(cx,cy);
 for(int dy:{-4,4})for(int side:{-1,1})line(cx+side*20,cy+dy,cx+side*24,cy+dy,red);
}
static void goal_crease(int cy,int direction){
 int a=direction>0?cy-6:cy-19,b=direction>0?cy+19:cy+6;
 rect(73,a,119,b,ice);
 // A flat blue goal-mouth rectangle and half-ellipse in front of the goal line.
 rect(86,direction>0?cy-5:cy,106,direction>0?cy:cy+5,crease);
 for(int dy=0;dy<=16;dy++){
  int span=std::floor(21*std::sqrt(1.0-double(dy*dy)/256));
  line(96-span,cy+direction*dy,96+span,cy+direction*dy,crease);
 }
 ellipse(96,cy,21,16,red,direction);
}
// Arena props are authored at final resolution. Repeated seat/fan clusters
// read as people in rows rather than scattered downsampled highlights.
static bool rounded(int x,int y,int l,int t,int r,int b,int radius){
 int cx=x<l+radius?l+radius:x>r-radius?r-radius:x;
 int cy=y<t+radius?t+radius:y>b-radius?b-radius:y;
 return x>=l&&x<=r&&y>=t&&y<=b&&(x-cx)*(x-cx)+(y-cy)*(y-cy)<=radius*radius;
}
static void fan(int x,int y,int variant){
 uint8_t coat=variant%5==0?4:variant%5==1?9:variant%5==2?2:variant%5==3?3:8;
 rect(x-1,y+2,x+2,y+4,coat);line(x-1,y+5,x+2,y+5,11);
 rect(x,y,x+1,y+1,13);line(x,y-1,x+1,y-1,1);
 if(variant%3==0)pixel(x+2,y+3,15);
}
static void bench(int y0,int y1,bool home){
 rect(10,y0,24,y1,8);rect(12,y0+2,23,y1-2,11);
 line(11,y0,11,y1,2);line(24,y0,24,y1,2);
 for(int y=y0+5;y<y1-3;y+=9){
  rect(13,y-2,20,y+3,7);rect(16,y-1,19,y+3,home?2:5);
  line(16,y+1,19,y+1,home?4:2);rect(17,y-3,18,y-2,2);
  pixel(19,y-2,13);line(21,y-2,21,y+5,7);line(21,y+5,23,y+5,1);
 }
 // A clear opening and yellow kickplate separate the bench from the ice.
 line(25,y0,25,y1,14);line(26,y0,26,y1,15);
 for(int y:{y0,y1})line(22,y,27,y,5);
}
static void penalty_box(int y0,int y1){
 rect(168,y0,181,y1,5);rect(169,y0+1,180,y1-1,11);
 line(169,y0+2,179,y0+2,7);line(170,y0+3,170,y1-2,8);
 line(178,y0+3,178,y1-2,8);line(180,y0+1,180,y1-1,14);
 for(int y=y0+6;y<y1-3;y+=7){line(172,y,177,y,7);line(172,y+1,177,y+1,1);}
 line(166,y0,166,y1,15);line(167,y0,167,y1,2);
}
static void arena(void){
 rink.fill(11);
 for(int y=3;y<H;y+=8)for(int x=2;x<W-2;x+=6){
  if(rounded(x,y,18,23,173,339,37))continue;
  rect(x-1,y+1,x+2,y+5,5);fan(x,y,((x/6)+(y/8)*2)%5);
 }
 // Stepped access aisles and their handrails retain the corner layout.
 for(int side:{-1,1}){
  int edge=side<0?0:191;
  for(int t=0;t<27;t++){
   int x=edge-side*t,y=t;
   for(int d=-2;d<=2;d++)pixel(x,y+d,5);
   pixel(x,y-3,14);if(t%4==0)line(x-1,y-1,x+1,y-1,8);
  }
 }
 rect(89,0,102,23,5);for(int y=2;y<23;y+=4)line(90,y,101,y,8);
 line(87,0,87,25,14);line(104,0,104,25,14);
 // Continuous rounded boards: dark outer edge, white rail, glass, kickplate.
 for(int y=23;y<H;y++)for(int x=18;x<=173;x++){
  if(rounded(x,y,22,28,169,339,36))pixel(x,y,1);
  if(rounded(x,y,23,29,168,338,35))pixel(x,y,5);
  if(rounded(x,y,24,30,167,337,34))pixel(x,y,2);
  if(rounded(x,y,25,31,166,336,33))pixel(x,y,8);
  if(rounded(x,y,26,32,165,335,32))pixel(x,y,14);
  if(rounded(x,y,27,33,164,334,31))pixel(x,y,15);
  if(rounded(x,y,28,34,163,333,30))pixel(x,y,ice);
 }
 for(int y=65;y<304;y+=20)for(int x:{24,167})line(x,y,x+1,y+5,5);
 for(int x=62;x<137;x+=18){line(x,29,x,32,5);line(x+3,31,x+9,31,9);}
 bench(117,166,false);bench(182,234,true);
 penalty_box(148,174);penalty_box(190,217);
 rect(169,177,181,187,8);rect(171,179,179,183,1);rect(174,176,175,178,13);
 // Sparse connected skate cuts replace the old checkerboard patches.
 for(auto p:std::array<std::array<int,2>,8>{{{{47,111}},{{142,115}},{{69,126}},{{122,157}},{{48,208}},{{143,244}},{{68,260}},{{121,299}}}}){
  line(p[0],p[1],p[0]+3,p[1]-3,14);line(p[0]+4,p[1]+1,p[0]+7,p[1]-2,14);
 }
}
static void center_crest(void){
 for(int y=177;y<=191;y++)for(int x=81;x<=111;x++){
  int dx=x-96,dy=y-184;
  if(dx*dx*49+dy*dy*225<=11025)pixel(x,y,11);
  if(dx*dx*36+dy*dy*169<=6084)pixel(x,y,14);
 }
 line(88,180,103,188,7);line(104,180,89,188,7);
 line(103,188,107,188,1);line(89,188,85,188,1);
 rect(94,183,98,185,1);line(95,182,97,182,8);
}
static std::array<int,3> rgb(uint8_t v){return {int(v&7)*255/7,int(v>>3&7)*255/7,int(v>>6)*255/3};}
static void ppm(const char*name,const Pixels& p){std::ofstream o(name,std::ios::binary);o<<"P6\n"<<W<<" "<<H<<"\n255\n";for(auto c:p){auto a=rgb(palette[c]);for(int v:a)o.put(char(v));}}
int main(int argc,char**argv){
 if(argc!=6){std::fprintf(stderr,"reference.4bpp palette.bin output.4bpp before.ppm after.ppm\n");return 2;}
 std::ifstream in(argv[1],std::ios::binary),pal(argv[2],std::ios::binary);std::vector<uint8_t> packed((std::istreambuf_iterator<char>(in)),{});
 if(packed.size()!=W*H/2||!pal.read(reinterpret_cast<char*>(palette.data()),16))return 2;
 // The port shares these existing DAC colors with sprites; no palette remapping.
 if(palette[ice]!=245||palette[red]!=6||palette[blue]!=128||palette[crease]!=162){
  std::fprintf(stderr,"Shared palette changed; update the rink ink slots before regenerating artwork.\n");return 2;
 }
 for(int i=0;i<W*H/2;i++){rink[i*2]=packed[i]>>4;rink[i*2+1]=packed[i]&15;}original=rink;
 arena();
 // Paint official markings over the authored ice, at the original coordinates.
 for(int y:{141,227})rect(28,y-1,163,y+1,ice);
 rect(28,182,163,186,ice);
 for(int y:{52,315})rect(32,y-1,159,y+1,ice);
 goal_crease(52,1);goal_crease(315,-1);
 for(int cy:{80,288})for(int cx:{60,132})faceoff(cx,cy);
 for(int cy:{148,220})for(int cx:{60,132})dot(cx,cy);
 erase_ring(96,184,21,17);ellipse(96,184,21,17,blue);
 // Referee's semicircle at the right boards: clip the outline to the ice.
 erase_ring(171,184,21,17);ellipse(171,184,21,17,red);
 line(28,140,163,140,blue);line(28,141,163,141,blue);
 line(28,227,163,227,blue);line(28,228,163,228,blue);
 line(28,183,163,183,red);line(28,184,163,184,red);
 line(32,52,159,52,red);line(32,315,159,315,red);
 // Circle outlines cross the center line; the native hockey crest is painted last.
 ellipse(96,184,21,17,blue);ellipse(171,184,21,17,red);
 center_crest();
 std::ofstream out(argv[3],std::ios::binary);for(int i=0;i<W*H;i+=2)out.put(char(rink[i]<<4|rink[i+1]));
 ppm(argv[4],original);ppm(argv[5],rink);
 unsigned changed=0;for(int i=0;i<W*H;i++)changed+=rink[i]!=original[i];
 std::printf("Native rink redraw: %u changed pixels; same 192x340 layout, palette and 32640-byte payload.\n",changed);
 return out.good()?0:2;
}
