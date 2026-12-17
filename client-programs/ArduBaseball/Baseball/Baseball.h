#ifndef BASEBALL_H
#define BASEBALL_H
#include <stdint.h>
class Baseball {
public:
 enum { Ready, Pitch, Live, Dead, Over };
 uint8_t phase,half,outs,balls,strikes,bases,active,forced,grounded,swing,kind,owner,throwBase,selected[2],pitchKind,order[2],messageTicks,settle,startBases,startScore,pitchLength,repeat,reached;
 int8_t aim;
 uint8_t cpuSwing; // Tick the computer batter swings on, or 0 to take the pitch.
 uint16_t rng;     // Advanced by confirmed inputs only, so linked consoles agree.
 uint16_t ticks,runner[4];
 uint8_t target[4];
 const char* message;
 void reset();void update();void draw();void ready();void pitch(uint8_t type);void contact(uint8_t type,uint16_t input);void finish(const char* text);void nextBatter();void out(uint8_t runnerIndex,bool force);void award(uint8_t count);void throwTo(uint8_t base);void runners(uint16_t input);void fielders();void score();void end();
 uint8_t batting(){return half&1;}
 uint8_t seat(uint8_t team,uint8_t role);
 uint16_t input(uint8_t team,uint8_t role,bool edge=false);
 uint8_t random(uint8_t limit);void planSwing();uint16_t planPitch();
 bool claimed(uint8_t base,uint8_t n);
 void point(uint16_t path,int16_t& x,int16_t& y);
};
extern Baseball baseball;
#endif
