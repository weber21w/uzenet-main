# 3dBilliards

- Keep physics, gameplay input and Uzenet wire behavior identical to the pinned coordinated Uze8Ball revision for crossplay. The build verifies the shared core contract.
- Distribute one padded `.uze` with its concatenated payload using packrom `dependency=`. Never require separate runtime SD data files.
- Build and run relevant checks before source uploads. Do not publish this prototype over the Uze8Ball rolling release.
- The frozen kernel and packrom are included.

- Source uploads must pass `make test`. Keep `.github/workflows/3dbilliards.yml` building and publishing a single `3DBILLRD.UZE` for this client after checks pass.
