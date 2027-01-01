"""Controller mapping, stamina HUD and native idle pixels on one ROM."""
from check_input_run import exercise as controls
from check_idle import exercise as idle


def exercise(api,symbols,reset):
    a=controls(api,symbols,reset);b=idle(api,symbols,reset)
    return dict(passed=a['passed'] and b['passed'],cases=a['cases']+b['cases'],controls=a,idle=b)
