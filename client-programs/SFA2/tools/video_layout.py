"""Visible scanline mapping; asset and gameplay coordinates remain 160x128."""
HUD_LINES=6
SOURCE_ROWS=list(range(HUD_LINES))+list(range(16,128))
VISIBLE_HEIGHT=len(SOURCE_ROWS)
FIRST_RENDER_LINE=36+(192-VISIBLE_HEIGHT)//2
