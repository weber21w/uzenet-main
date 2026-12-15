#include <assert.h>
#include <stdio.h>
#include "../Flight.h"
int main(void){
    QFlight b={124*256,92*256,0,0};assert(Flight_Threat(b,15)==255);
    b.vx=-512;assert(Flight_Threat(b,15)==0);
    uint16_t ticks;assert(Flight_Arrival(b,15,&ticks)==0 && ticks==50);
    b.vx=512;assert(Flight_Threat(b,15)==1);
    b.vx=0;b.vy=-512;assert(Flight_Threat(b,15)==2);
    b.vy=512;assert(Flight_Threat(b,15)==3);
    b.vy=0;b.vx=-512;assert(Flight_Threat(b,14)==1);
    b.vx=512;assert(Flight_Threat(b,13)==0);
    b.vx=0;b.vy=-512;assert(Flight_Threat(b,11)==3);
    b.vy=512;assert(Flight_Threat(b,7)==2);
    b.vx=512;b.vy=512;assert(Flight_Threat(b,0)==255);
    b=(QFlight){70*256,92*256,0,-512};assert(Flight_Threat(b,15)==255);
    b.x=QP_GOAL_X_MIN*256;assert(Flight_Threat(b,15)==2);
    b.x=180*256;b.vy=512;assert(Flight_Threat(b,15)==255);
    puts("PASS defensive flight forecast: four approaches, closed-goal reflections and bounded closed paths");
}
