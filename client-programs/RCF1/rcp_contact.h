#pragma once
#include <stdint.h>
#include "car_physics.h"

/*
 * Pass 225: car-to-car contact.
 *
 * R.C. Pro-Am treated cars as boxes that traded a fixed recoil and a speed
 * cut, whatever the geometry. Here every car is a capsule (two 4 px circles,
 * 3 px ahead of / behind the centre on its heading), and a contact is a real
 * two-body impulse:
 *   - overlap is removed by pushing both cars apart along the contact normal
 *     (wall-safe, so a car is never shoved into a wall);
 *   - the closing speed along the normal is exchanged with restitution 1/2
 *     (equal masses): a car rear-ended at speed is shoved forward, the hitter
 *     loses speed; a head-on stops both;
 *   - the impulse is split into the part along each car's direction of travel
 *     (changes speed) and the part across it (a sideways shove, through the
 *     NES recoil vector, so it decays exactly like a wall bounce);
 *   - the impulse acting off-centre gives a yaw kick (r x J): tagging a
 *     rival's rear quarter turns it (and turns you a bit too), a clean
 *     side-by-side rub barely rotates anyone.
 */
/* Collide all pairs. Returns the strongest closing speed seen this frame
 * (0 = no contact) and sets *hit_mask bit i for each car that took a hit. */
uint8_t RcpCarsCollide(RcpCar *cars,uint8_t n,uint8_t *hit_mask);

uint8_t RcpCarsCollideOwned(RcpCar *cars,uint8_t n,uint8_t *hit_mask,uint8_t owned);
