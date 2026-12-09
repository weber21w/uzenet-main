"""Exercise bootstrap decisions with a fake Git command and harmless installer."""
import os
from pathlib import Path
import subprocess
import tempfile

SCRIPT = Path(__file__).resolve().parents[1] / 'uzenet-site/install-server.sh'
with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    tools = root / 'bin'
    tools.mkdir()
    git = tools / 'git'
    git.write_text('''#!/bin/bash
set -eu
echo "$*" >> "$GIT_TEST_LOG"
if [[ "$1" == clone ]]; then
 target="${@: -1}"
 mkdir -p "$target/.git"
 if [[ "$FIXTURE" == ready ]]; then
  printf '#!/bin/bash\nprintf "INSTALL CALLED: %%s\\n" "$*"\n' > "$target/install-uzenet-core.sh"
 fi
 exit 0
fi
shift 2
case "$1" in
 remote) echo "${ORIGIN:-https://github.com/weber21w/uzenet-main.git}";;
 symbolic-ref) echo main;;
 status) echo "${DIRTY:-}";;
 pull) exit "${PULL_EXIT:-0}";;
 rev-parse) echo test-revision;;
 *) exit 99;;
esac
''')
    git.chmod(0o755)
    env = dict(os.environ, PATH=str(tools)+':'+os.environ['PATH'],
               GIT_TEST_LOG=str(root/'git.log'), FIXTURE='missing')
    checkout = root/'checkout'
    def run(**extra):
        return subprocess.run(['bash',str(SCRIPT),'--checkout',str(checkout),
                               '--domain','example.org','--cert-email','test@example.org'],
                              env={**env,**extra}, text=True,capture_output=True)
    result = run()
    assert result.returncode and 'does not contain' in result.stderr, result
    (checkout/'install-uzenet-core.sh').write_text('#!/bin/bash\necho "INSTALL CALLED: $*"\n')
    result = run(DIRTY=' M source.c')
    assert result.returncode and 'local changes' in result.stderr
    result = run(ORIGIN='https://other.example/repo.git')
    assert result.returncode and 'not the official' in result.stderr
    result = run(PULL_EXIT='1')
    assert result.returncode and 'INSTALL CALLED' not in result.stdout
    result = run()
    assert result.returncode == 0 and 'INSTALL CALLED: --domain example.org --cert-email test@example.org' in result.stdout, result
    assert 'pull --ff-only origin main' in (root/'git.log').read_text()
    help_result = subprocess.run(['bash',str(SCRIPT),'--help'],capture_output=True,text=True)
    assert help_result.returncode == 0 and 'Download this script' in help_result.stdout
print('PASS: missing source, dirty checkout, wrong origin, divergent update, successful update, help')
