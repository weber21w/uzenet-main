#ifndef UZENET_AUDIT_NATIVE_H
#define UZENET_AUDIT_NATIVE_H
/* Metadata only. emit never waits for a collector or filesystem. */
void ua_actor(const char *component, unsigned uid);
void ua_event(const char *event, const char *key, const char *value, int status);
#endif
