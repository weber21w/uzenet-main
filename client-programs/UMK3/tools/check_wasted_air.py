"""All supported Kano air-throw pairings, including native bounce cries."""
from check_air_slam import exercise as air_slam


def exercise(api,symbols,reset):
    result=air_slam(api,symbols,reset,voices=True)
    assert len(result['cases'])==32
    result['scope']='All8 victims, both controllers and both facings. Original source flight/pictures/damage oracle plus exactly one actual victim voice callback at first impact, none at capture or second bounce, and published clip from the victim voice group.'
    return result
