"""Complete supported robot air throws, pursuit and protected recovery."""
from check_cyrax_air import exercise as cyrax
from check_smoke_air import exercise as smoke
from check_robot_recovery import exercise as recovery


def exercise(api,symbols,reset):
    results={name:run(api,symbols,reset) for name,run in (('cyrax',cyrax),('smoke',smoke),('recovery',recovery))}
    return dict(passed=all(r['passed'] for r in results.values()),
        cases=[case for r in results.values() for case in r['cases']],**results)
