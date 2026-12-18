# Upstream checkouts

Run `python3 fujinet/integration/prepare.py` from the UzeNet project root to fetch
the revision recorded in `../sources.json`. Checkouts are ignored by the parent
repository and retain their own Git history and upstream files. Do not edit them
to implement UzeNet integration; keep reviewable patches in `../patches/`.
