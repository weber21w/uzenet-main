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
 uint16_t homer,longest;     // Feet: this play's home run, and the white team's best.
 uint8_t bobble;             // Ticks until a fumbled ball can be picked up.
 uint8_t tired[2],relief[2]; // Work done by each side's pitcher, and relievers used.
 uint16_t rng;     // Advanced by confirmed inputs only, so linked consoles agree.
 uint16_t ticks,runner[4];
 uint8_t target[4];
 const char* message;
 void reset();void update();void draw();void drawCloseUp();void drawField();void drawHud();void duel();void batter(uint16_t in,uint16_t down);void ready();void pitch(uint8_t type);void contact(uint8_t type,uint16_t input);void finish(const char* text);void nextBatter();void out(uint8_t runnerIndex,bool force);void award(uint8_t count);void throwTo(uint8_t base);void runners(uint16_t input);void fielders();void score();void end();
 uint8_t batting(){return half&1;}
 bool lefty(){return 0x52>>(order[batting()]%9)&1;} // Second, fifth and seventh in each order.
 uint8_t innings();bool last(){return half/2+1>=innings();}
 bool walkOff(){return last() && batting() && engine.teams[1].score>engine.teams[0].score;}
 uint8_t seat(uint8_t team,uint8_t role);
 uint16_t input(uint8_t team,uint8_t role,bool edge=false);
 uint8_t random(uint8_t limit);void planSwing();uint16_t planPitch();
 bool claimed(uint8_t base,uint8_t n);
 // A runner between bases during the duel is stealing. Runners count from one.
 bool stealing(uint8_t n){return (bases&(1u<<(n-1))) && (runner[n]&255);}
 // 0 fresh to 4 spent. A full game of hard throwing spends one pitcher.
 uint8_t fatigue(uint8_t team){return min(4,tired[team]/(innings()*5));}
 bool rested(uint8_t team){return relief[team]<=engine.settings.matchHalfLength/2;} // Relievers left.
 bool relieve(uint8_t team);
 void leads();void chase(uint8_t holder);
 void point(uint16_t path,int16_t& x,int16_t& y);
};
extern Baseball baseball;
// The field has nine fielders and one runner slot; the spare person holds the spot.
inline Person& landing(){return engine.people[9];}
#endif
