"""Physical bicycle commands, guard bounce and finishing-announcer priority."""
from check_bike import exercise as check_bike


def exercise(api,symbols,reset):
    return check_bike(api,symbols,reset,edges=True)
