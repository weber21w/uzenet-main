Place registered/full Wolfenstein 3D raw maps here.

Generate them from your own DOS data from default/ with:

	make extract-full-maps

By default, this reads:

	../Assets/RegisteredData/MAPHEAD.WL6
	../Assets/RegisteredData/GAMEMAPS.WL6

You can still override the paths:

	make extract-full-maps MAPHEAD=/path/to/MAPHEAD.WL6 GAMEMAPS=/path/to/GAMEMAPS.WL6

Then build the full-map PAK with:

	make clean
	make WOLF3D_MAPSET=full

Do not commit or redistribute registered map data unless you have the right to do so.
