"""Actual embedded victim voices and warm cache through pause/frontend loads."""
from check_frame_tail_storage import exercise as storage


def exercise(api,symbols,reset):
    return storage(api,symbols,reset,voice_payload=True)
