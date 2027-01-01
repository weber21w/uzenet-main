"""Fresh Liu Kang profile with the normal pixel/input/cadence assertions."""
from check_render import exercise as render


def exercise(api,symbols,reset):
    return render(api,symbols,reset,roster=(5,),presentations=120,profile_fighter=5)
