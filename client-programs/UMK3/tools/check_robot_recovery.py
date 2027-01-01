"""Robot pursuit cancellation and protected air-slam counter regression."""
from check_cyrax_pursuit import exercise as pursuit
from check_cyrax_air_protected import exercise as protected


def exercise(api,symbols,reset):
    a=pursuit(api,symbols,reset);b=protected(api,symbols,reset)
    return dict(passed=a['passed'] and b['passed'],cases=a['cases']+b['cases'],
        pursuit=a,protected_air_slam=b)
