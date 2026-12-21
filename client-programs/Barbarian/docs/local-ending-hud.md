# Local ending and HUD corrections

After either completed ending, a fresh Start, B or Y press returns to mode
selection through the original `arret`/`GOTOU=36` path. Ending input bypasses
the pause handler and latches in the simulation clock, including a field that
does not advance the 50 Hz simulation. Holding a button through the transition
does not select another game.

The three-row HUD keeps steel only under the two 48-pixel life gauges. Its
four-pixel outer margins and 56-pixel middle gap are black. Both framebuffers
receive that initial row; subsequent health updates retain the staggered
changed-player writes.

The boss-stage packer expands the baked Drax head/body removal bounds to cover
the custom scaled artwork. It applies this cleanup to packed data and preserves
the editable PNG inputs. The victory overlay also clears the full custom
balcony figure, replacing the smaller original-art mask.

Rebuilt as `default/BARBARIN.UZE`. Tests were not rerun at the user's request.
Public build 20 is unchanged.
