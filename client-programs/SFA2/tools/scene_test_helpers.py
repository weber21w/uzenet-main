"""The first combat-compositor presentation now follows streaming playback.
Movie skip and held Start are tested independently by check_streaming_intro.
"""
def skip_intro(api,sym):
 def read(n):return api.memory('SRAM',sym[n],1)[0]
 assert read('game_menu')==2 and read('loaded_music')==255
 assert not read('spiram_adpcm_music_active')
