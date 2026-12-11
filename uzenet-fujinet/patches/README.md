# Local patches

`fujitzee-local-only.patch` disables production mode and lobby registration and
binds HTTP to loopback. Preparation normalizes line endings in the temporary
main.go copy before applying the patch with zero fuzz. The original checkout is
unchanged. Gameplay and wire serialization are not patched.
