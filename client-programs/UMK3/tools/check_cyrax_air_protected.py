"""Cyrax's explicit combo counters stay raw when bar_reducer halves damage."""
from check_cyrax_air import exercise as check_air


def exercise(api,symbols,reset):
    return check_air(api,symbols,reset,protected=True)
