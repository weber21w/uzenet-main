#include "testlib.h"
typedef struct { int x, y; } vec2;
typedef struct entity {
    vec2 pos, vel;
    short hp;
    unsigned char flags;
    char name[6];
    struct entity *next;
} entity;
union bits { int i; unsigned char b[4]; short s[2]; };
entity ents[3];
entity *head;
vec2 origin = { 3, -4 };
int table[] = { 5, 6, 7 };
int *tp = &table[1];
vec2 *op = &origin;
struct { int a; char b; int c; } mixed = { 1, 'x', 3 };
static void step(entity *e) { e->pos.x += e->vel.x; e->pos.y += e->vel.y; e->hp--; }
static int dot(const vec2 *a, const vec2 *b) { return a->x * b->x + a->y * b->y; }
int main(void)
{
    int i;
    entity *e;
    union bits u;
    vec2 v = { 7, 8 }, w;
    for (i = 0; i < 3; i++) {
        ents[i].pos.x = i; ents[i].pos.y = i * 2;
        ents[i].vel.x = 1; ents[i].vel.y = -1;
        ents[i].hp = 10 + i;
        ents[i].flags = (unsigned char)(0xF0 | i);
        ents[i].name[0] = 'A' + i; ents[i].name[1] = 0;
        ents[i].next = i < 2 ? &ents[i + 1] : 0;
    }
    head = &ents[0];
    for (i = 0; i < 4; i++) for (e = head; e; e = e->next) step(e);
    for (e = head; e; e = e->next) { put(e->pos.x); put(e->pos.y); put(e->hp); put(e->flags); put(e->name[0]); }
    put(dot(&ents[1].pos, &ents[2].vel));
    w = v; w.x += 100;
    put(v.x); put(w.x); put(w.y);
    ents[0].vel = w;
    put(ents[0].vel.x + ents[0].vel.y);
    u.i = 0x11223344;
    put(u.b[0]); put(u.b[3]); put(u.s[1]);
    put(origin.x); put(origin.y); put(*tp); put(tp[1]); put(op->y);
    put(mixed.a); put(mixed.b); put(mixed.c);
    put((int)sizeof(vec2)); put((int)sizeof(union bits));
    return 0;
}
