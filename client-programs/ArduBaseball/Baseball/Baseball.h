#ifndef BASEBALL_H
#define BASEBALL_H
#include <stdint.h>
class Baseball {
public:
 enum { Ready, Pitch, Live, Dead, Over };
 uint8_t phase,half,outs,balls,strikes,bases,active,forced,grounded,swing,kind,owner,throwBase,selected[2],pitchKind,order[2],messageTicks,settle,startBases,startScore,pitchLength,repeat,reached;
 // The duel, in plate units: the strike zone is -8..8 on both axes.
 enum { NoSwing, Normal, Power, Bunt, Checked };
 int8_t aim,aimY,batX,batY;  // Where the pitch crosses the plate, and the bat mark.
 int8_t bend;                // Extra break the pitcher has steered into a curve.
 uint8_t wind;               // Ticks of wind-up so far; 0 while choosing a pitch.
 uint8_t swingTick;          // Tick the bat reaches the plate.
 uint8_t closeUp;            // Show the duel rather than the field.
 uint8_t cpuSwing;           // Tick the computer batter starts its swing; 0 takes.
 uint8_t cpuWind;            // Wind-up the computer pitcher has chosen.
 int8_t cpuX,cpuY;           // Where the computer batter expects the pitch.
 uint16_t rng;     // Advanced by confirmed inputs only, so linked consoles agree.
 uint16_t ticks,runner[4];
 uint8_t target[4];
 const char* message;
 void reset();void update();void draw();void drawCloseUp();void drawField();void drawHud();void duel();void batter(uint16_t in,uint16_t down);void ready();void pitch(uint8_t type);void contact(uint8_t type,uint16_t input);void finish(const char* text);void nextBatter();void out(uint8_t runnerIndex,bool force);void award(uint8_t count);void throwTo(uint8_t base);void runners(uint16_t input);void fielders();void score();void end();
 uint8_t batting(){return half&1;}
 uint8_t seat(uint8_t team,uint8_t role);
 uint16_t input(uint8_t team,uint8_t role,bool edge=false);
 uint8_t random(uint8_t limit);void planSwing();uint16_t planPitch();
 bool claimed(uint8_t base,uint8_t n);
 void point(uint16_t path,int16_t& x,int16_t& y);
};
extern Baseball baseball;
// The field has nine fielders and one runner slot; the spare person holds the spot.
inline Person& landing(){return engine.people[9];}
#endif
