from pathlib import Path
root = Path(__file__).resolve().parents[1]
main = (root / 'main.c').read_text()
assert 'ba_title_menu.prev = BA_ReadTitleInput();' in main
assert 'ba_title_menu.prev = 0u;' not in main[main.index('static void BA_EnterTitle'):main.index('static void BA_StartOfflineSelection')]
print('title transition input latch: held pause/result press cannot fall through')
