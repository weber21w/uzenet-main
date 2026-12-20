"""Per-course viewport; simulation camera remains native."""
HEIGHTS=(160,160,160,140,160,160)
def height(course,manager=False):return 160 if manager else HEIGHTS[course]
