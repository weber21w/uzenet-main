#!/usr/bin/env python3
"""Reviewed Room changes required by sustained RC Pro-Am TLS gameplay."""
import argparse, difflib
from pathlib import Path
def departure_fix(text):
    # A pending late join does not own an active frame slot and must not be
    # able to cancel the current racers by leaving its waiting screen.
    text=text.replace('if(profile.abort_on_leave && c->rsvp_id && rsvps[c->rsvp_id].active)\n',
        'if(profile.abort_on_leave && c->rsvp_id && rsvps[c->rsvp_id].active &&\n'
        '\t   (rsvps[c->rsvp_id].st != RSVP_RUNNING ||\n'
        '\t    (c->local_mask & rsvps[c->rsvp_id].run_mask)))\n')
    if 'room_game_profile_t departure_profile=' in text:
        return text.replace('if(departure_profile.abort_on_leave){',
                            'if(departure_profile.abort_on_leave && (r->run_mask & (1u << s))){')
    old='\t\t\t\tif(r->game_profile == ROOM_GAME_PROFILE_PAIR8){\n\t\t\t\t\t/* Deterministic fixed-input games pause naturally'
    new=('\t\t\t\troom_game_profile_t departure_profile=room_game_profile_for_rom(r->rom8);\n'
         '\t\t\t\tif(departure_profile.abort_on_leave && (r->run_mask & (1u << s))){\n'
         '\t\t\t\t\t/* RC Pro-Am cannot resume a reset console inside an old race. */\n'
         '\t\t\t\t\trsvp_abort_locked(r, 1);\n\t\t\t\t\tbreak;\n'
         '\t\t\t\t}else if(r->game_profile == ROOM_GAME_PROFILE_PAIR8){\n'
         '\t\t\t\t\t/* Deterministic fixed-input games pause naturally')
    if text.count(old)!=1: raise ValueError('Unexpected Room detach policy')
    return text.replace(old,new,1)
def fixed_source(text):
    if 'uint8_t abort_on_leave;' in text:
        assert 'c->tls_read_error=SSL_get_error' in text
        return departure_fix(text)
    def replace(old,new):
        nonlocal text
        if text.count(old)!=1: raise ValueError('Unexpected Room source at '+old[:70])
        text=text.replace(old,new,1)
    replace('pthread_mutex_t send_lock;',
            'pthread_mutex_t send_lock;\n\tint tls_read_error; /* captured before another thread uses SSL */')
    replace('uint8_t seat_beacon;',
            'uint8_t seat_beacon;\n\tuint8_t abort_on_leave; /* endless races discard their room on explicit exit */')
    replace('ROOM_PAIR_FIFO_MAX_FRAMES, 1, 4, UN_FRAME_MODE_FIXED_SLOTS, 1 },',
            'ROOM_PAIR_FIFO_MAX_FRAMES, 1, 4, UN_FRAME_MODE_FIXED_SLOTS, 1, 1 },')
    replace('ROOM_PAIR_FIFO_MEGABOMBER_FRAMES, 1, 4, UN_FRAME_MODE_FIXED_SLOTS, 1 },',
            'ROOM_PAIR_FIFO_MEGABOMBER_FRAMES, 1, 4, UN_FRAME_MODE_FIXED_SLOTS, 1, 0 },')
    replace('ROOM_GAME_PROFILE_GENERIC, 0, 0, 0, 0, 0 };',
            'ROOM_GAME_PROFILE_GENERIC, 0, 0, 0, 0, 0, 0 };')
    replace('if(c->using_tls) return SSL_read(c->ssl, buf, (int)len);',
            'if(c->using_tls){\n'
            '\t\t/* SSL objects and their error state cannot be read while a\n'
            '\t\t * different Room thread writes a frame to the same connection. */\n'
            '\t\tpthread_mutex_lock(&c->send_lock);\n'
            '\t\tint r=SSL_read(c->ssl, buf, (int)len);\n'
            '\t\tc->tls_read_error=SSL_get_error(c->ssl, r);\n'
            '\t\tpthread_mutex_unlock(&c->send_lock);\n\t\treturn r;\n\t}')
    if text.count('int e = SSL_get_error(c->ssl, r);')!=3: raise ValueError('Unexpected receive error paths')
    text=text.replace('int e = SSL_get_error(c->ssl, r);','int e = c->tls_read_error;')
    replace('static void compact_leave(int client_index){\n\tpthread_mutex_lock(&g_lock);\n\tclient_t *c = &clients[client_index];',
            'static void compact_leave(int client_index){\n\tpthread_mutex_lock(&g_lock);\n\tclient_t *c = &clients[client_index];\n'
            '\troom_game_profile_t profile=room_game_profile_for_rom(c->rom8);\n'
            '\tif(profile.abort_on_leave && c->rsvp_id && rsvps[c->rsvp_id].active)\n'
            '\t\trsvp_abort_locked(&rsvps[c->rsvp_id], 1);')
    replace('signal(SIGINT, signal_handler);',
            'signal(SIGINT, signal_handler);\n\tsignal(SIGPIPE, SIG_IGN); /* a departed socket must not kill Room */')
    return departure_fix(text)
def main():
    p=argparse.ArgumentParser(); p.add_argument('source',type=Path)
    p.add_argument('--apply',action='store_true'); p.add_argument('--patch',type=Path)
    a=p.parse_args(); raw=a.source.read_bytes(); nl='\r\n' if b'\r\n' in raw else '\n'
    original=raw.decode().replace('\r\n','\n'); updated=fixed_source(original)
    if a.patch:
        a.patch.write_text(''.join(difflib.unified_diff(original.splitlines(True),updated.splitlines(True),
            fromfile='a/uzenet-room/uzenet-room-server.c',tofile='b/uzenet-room/uzenet-room-server.c')))
    if a.apply: a.source.write_bytes(updated.replace('\n',nl).encode())
    print('Room TLS/leave changes '+('installed.' if a.apply else 'verified; no shared source changed.'))
if __name__=='__main__': main()
