# Start the isolated WSL test installation and its bundled FujiNet-PC.
$ErrorActionPreference = 'Stop'
& wsl.exe -d Ubuntu -- python3 /home/datastream/.local/opt/fujisan-uzenet-2.0.5/launch.py
exit $LASTEXITCODE
