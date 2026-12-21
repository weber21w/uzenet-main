"""Keep original Bison victory artwork on a common, origin-aligned canvas.

The renderer clamps whole sprites at the viewport edge. Different tight crops
of the original cape animation otherwise move Bison's stationary body.
"""
from PIL import Image

VICTORY_ORIGINS = {16: (-39, -79), 17: (-56, -93),
                   18: (-59, -93), 19: (-56, -93), 20: (-59, -93)}

def canvas(name, pose, image):
    if name != 'm-bison' or pose not in VICTORY_ORIGINS:
        return image
    x, y = VICTORY_ORIGINS[pose]
    result = Image.new('RGBA', (89, 101))
    result.paste(image, (x + 59, y + 93))
    return result

def anchor(name, pose, original):
    if name == 'm-bison' and pose in VICTORY_ORIGINS:
        return dict(dx=-59, dy=-93)
    return original
