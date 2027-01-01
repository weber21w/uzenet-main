"""Full supported roster, using the common renderer/pixel/input fixture."""
from check_render import exercise as render
ROSTER=(1,2,3,5,6,4,7,8)
def exercise(api,symbols,reset):
    return render(api,symbols,reset,roster=ROSTER,presentations=120)
